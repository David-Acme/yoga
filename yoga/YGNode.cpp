/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <yoga/Yoga.h>

#include <algorithm>
#include <cstdint>

#include <yoga/algorithm/Cache.h>
#include <yoga/algorithm/CalculateLayout.h>
#include <yoga/algorithm/PixelGrid.h>
#include <yoga/debug/AssertFatal.h>
#include <yoga/debug/Log.h>
#include <yoga/event/event.h>
#include <yoga/node/Node.h>
#include <yoga/node/RoundingEpoch.h>

using namespace facebook;
using namespace facebook::yoga;

namespace {

// A node without a depth record reads its depth from its owner's last layout,
// so it has none once its owner changes
void forgetBorrowedDepth(yoga::Node* node) {
  if (node->depthSource() != DepthSource::Record) {
    node->setDepthSource(DepthSource::None);
  }
}

// Takes a child from the only owner it has, which it may outlive
void detachOwnedChild(yoga::Node* child) {
  child->setLayout({}); // layout is no longer valid
  child->setOwner(nullptr);
  // Mark dirty to invalidate cache, but suppress the dirtied callback
  // since the node is being detached from the tree and should not
  // propagate dirty signals through external callback mechanisms.
  auto dirtiedFunc = child->getDirtiedFunc();
  child->setDirtiedFunc(nullptr);
  child->setDirty(true);
  child->setDirtiedFunc(dirtiedFunc);
}

} // namespace

YGNodeRef YGNodeNew(void) {
  return YGNodeNewWithConfig(YGConfigGetDefault());
}

YGNodeRef YGNodeNewWithConfig(const YGConfigConstRef config) {
  auto* node = new yoga::Node{resolveRef(config)};
  yoga::assertFatal(
      config != nullptr, "Tried to construct YGNode with null config");
  Event::publish<Event::NodeAllocation>(node, {config});

  return node;
}

YGNodeRef YGNodeClone(YGNodeConstRef oldNodeRef) {
  auto oldNode = resolveRef(oldNodeRef);
  // Numbered before the copy, which takes the number with everything else
  oldNode->stampForClone();
  const auto node = new yoga::Node(*oldNode);
  Event::publish<Event::NodeAllocation>(node, {node->getConfig()});
  node->setOwner(nullptr);
  return node;
}

namespace {

// The owner gives up a child. If another tree may hold the owner's children, it
// holds this one, and now sees what happens to it.
void leaveOwner(const yoga::Node* owner, const yoga::Node* child) {
  if (owner->isMarkedShared()) {
    child->markShared();
    invalidateRounding();
  }
}

// The owner takes a child that another tree may still hold
void joinOwner(const yoga::Node* owner, const yoga::Node* child) {
  if (child->isMarkedShared() ||
      (child->hasOwner() && !child->isOwnedBy(owner))) {
    child->markShared();
    owner->markShared();
  }
}

// The list of a node that has none, while nobody owns its children: the owner
// written at once shows a second time in the list, so no mark is needed. False
// at the first child with an owner, which only the marks can place
bool takeUnownedChildren(
    yoga::Node* owner,
    const std::vector<yoga::Node*>& children) {
  for (yoga::Node* child : children) {
    if (child->hasOwner()) {
      return false;
    }
    forgetBorrowedDepth(child);
    // With no owner, only a child already shared has anything to join
    if (child->isMarkedShared()) {
      joinOwner(owner, child);
    }
    child->storeOwner(owner);
  }
  return true;
}

// What YGNodeSetChildren stores as the owner of a child it has taken into the
// list, until it is done. Only a call on that owner writes it, and getOwner
// drops the bit
static_assert(alignof(yoga::Node) > 1);
yoga::Node* keptMark(const yoga::Node* owner) {
  return reinterpret_cast<yoga::Node*>(reinterpret_cast<uintptr_t>(owner) | 1U);
}

} // namespace

void YGNodeFree(const YGNodeRef nodeRef) {
  const auto node = resolveRef(nodeRef);

  if (auto owner = node->getOwner()) {
    owner->removeChild(node);
    node->setOwner(nullptr);
    owner->markDirtyAndPropagate();
  }

  const size_t childCount = node->getChildCount();
  for (size_t i = 0; i < childCount; i++) {
    auto child = node->getChild(i);
    if (child->getOwner() == node) {
      // Copies of the node keep the children it leaves behind
      if (node->isMarkedShared()) {
        child->markShared();
      }
      child->setOwner(nullptr);
    }
  }

  node->clearChildren();

  Event::publish<Event::NodeDeallocation>(node, {YGNodeGetConfig(node)});
  delete resolveRef(node);
}

void YGNodeFreeRecursive(YGNodeRef rootRef) {
  const auto root = resolveRef(rootRef);

  // The first child leaves as any removed child does, which is where the
  // dirtied functions run
  yoga::Node* first = nullptr;
  for (size_t i = 0; i < root->getChildCount() && first == nullptr; i++) {
    if (root->getChild(i)->getOwner() == root) {
      first = root->getChild(i);
      YGNodeRemoveChild(root, first);
    }
  }
  // The others leave together: removing them one by one from the front moves
  // the rest of the list each time. All are detached before any is freed, so
  // that one listed twice is freed once. Shared nodes that we don't own stay
  auto children = root->releaseChildren();
  size_t owned = 0;
  for (yoga::Node* child : children) {
    if (child->getOwner() == root) {
      leaveOwner(root, child);
      detachOwnedChild(child);
      children[owned++] = child;
    }
  }
  if (first != nullptr) {
    YGNodeFreeRecursive(first);
  }
  for (size_t i = 0; i < owned; i++) {
    YGNodeFreeRecursive(children[i]);
  }
  YGNodeFree(root);
}

void YGNodeFinalize(const YGNodeRef node) {
  Event::publish<Event::NodeDeallocation>(node, {YGNodeGetConfig(node)});
  delete resolveRef(node);
}

void YGNodeReset(YGNodeRef node) {
  resolveRef(node)->reset();
}

void YGNodeCalculateLayout(
    const YGNodeRef node,
    const float ownerWidth,
    const float ownerHeight,
    const YGDirection ownerDirection) {
  yoga::Node* const layoutRoot = resolveRef(node);
  if (layoutRoot->getOwner() != nullptr) {
    yoga::showConfigChangesToOwners(layoutRoot);
  }
  yoga::calculateLayout(
      layoutRoot, ownerWidth, ownerHeight, scopedEnum(ownerDirection));
}

bool YGNodeGetHasNewLayout(YGNodeConstRef node) {
  return resolveRef(node)->getHasNewLayout();
}

void YGNodeSetHasNewLayout(YGNodeRef node, bool hasNewLayout) {
  resolveRef(node)->setHasNewLayout(hasNewLayout);
}

bool YGNodeIsDirty(YGNodeConstRef node) {
  return resolveRef(node)->isDirty();
}

void YGNodeMarkDirty(const YGNodeRef nodeRef) {
  const auto node = resolveRef(nodeRef);

  yoga::assertFatalWithNode(
      node,
      node->hasMeasureFunc(),
      "Only leaf nodes with custom measure functions "
      "should manually mark themselves as dirty");

  node->markDirtyAndPropagate();
}

void YGNodeSetDirtiedFunc(YGNodeRef node, YGDirtiedFunc dirtiedFunc) {
  resolveRef(node)->setDirtiedFunc(dirtiedFunc);
}

YGDirtiedFunc YGNodeGetDirtiedFunc(YGNodeConstRef node) {
  return resolveRef(node)->getDirtiedFunc();
}

void YGNodeInsertChild(
    const YGNodeRef ownerRef,
    const YGNodeRef childRef,
    const size_t index) {
  auto owner = resolveRef(ownerRef);
  auto child = resolveRef(childRef);

  yoga::assertFatalWithNode(
      owner,
      child->getOwner() == nullptr,
      "Child already has a owner, it must be removed first.");

  yoga::assertFatalWithNode(
      owner,
      !owner->hasMeasureFunc(),
      "Cannot add child: Nodes with measure functions cannot have children.");

  yoga::assertFatalWithNode(
      owner,
      index <= owner->getChildCount(),
      "Cannot insert child: index out of bounds.");

  joinOwner(owner, child);
  owner->insertChild(child, index);
  child->setOwner(owner);
  forgetBorrowedDepth(child);
  owner->markDirtyAndPropagate();
}

void YGNodeSwapChild(
    const YGNodeRef ownerRef,
    const YGNodeRef childRef,
    const size_t index) {
  auto owner = resolveRef(ownerRef);
  auto child = resolveRef(childRef);

  yoga::assertFatalWithNode(
      owner,
      index < owner->getChildCount(),
      "Cannot swap child: index out of bounds.");

  yoga::Node* previous = owner->getChild(index);
  if (child->getOwner() != owner) {
    forgetBorrowedDepth(child);
  }
  // A clean clone put in place of its original keeps the cache
  const bool isStale = !owner->isDirty() && !child->laysOutAs(*previous);

  if (previous != child) {
    leaveOwner(owner, previous);
  }
  joinOwner(owner, child);
  owner->replaceChild(child, index);
  child->setOwner(owner);

  // As in YGNodeRemoveChild, a shared child is left to its owner. One that two
  // swaps are moving to another index is still a child, which only a list that
  // may hold a child twice can show
  if (previous != child && previous->getOwner() == owner &&
      !(owner->mayListChildTwice() &&
        std::ranges::find(owner->getChildren(), previous) !=
            owner->getChildren().end())) {
    detachOwnedChild(previous);
  }
  if (isStale) {
    owner->markDirtyAndPropagate();
  }
}

void YGNodeRemoveChild(
    const YGNodeRef ownerRef,
    const YGNodeRef excludedChildRef) {
  auto owner = resolveRef(ownerRef);
  auto excludedChild = resolveRef(excludedChildRef);

  if (owner->getChildCount() == 0) {
    // This is an empty set. Nothing to remove.
    return;
  }

  // Children may be shared between parents, which is indicated by not having an
  // owner. We only want to reset the child completely if it is owned
  // exclusively by one node.
  auto childOwner = excludedChild->getOwner();
  if (owner->removeChild(excludedChild)) {
    if (owner == childOwner) {
      leaveOwner(owner, excludedChild);
      detachOwnedChild(excludedChild);
    }
    owner->markDirtyAndPropagate();
  }
}

void YGNodeRemoveAllChildren(const YGNodeRef ownerRef) {
  auto owner = resolveRef(ownerRef);

  const size_t childCount = owner->getChildCount();
  if (childCount == 0) {
    // This is an empty set already. Nothing to do.
    return;
  }
  for (size_t i = 0; i < childCount; i++) {
    yoga::Node* oldChild = owner->getChild(i);
    if (oldChild->getOwner() == owner) {
      leaveOwner(owner, oldChild);
      detachOwnedChild(oldChild);
    }
  }
  owner->setChildren({});
  owner->markDirtyAndPropagate();
}

void YGNodeSetChildren(
    const YGNodeRef ownerRef,
    const YGNodeRef* childrenRefs,
    const size_t count) {
  auto owner = resolveRef(ownerRef);
  auto children = reinterpret_cast<yoga::Node* const*>(childrenRefs);

  if (owner == nullptr) {
    return;
  }

  std::vector<yoga::Node*> childrenVector = {children, children + count};
  // Clean clones put in place of their originals keep the cache, as in a swap.
  // Read before a child is dropped, which dirties it
  const bool isStale = !owner->isDirty() &&
      !std::ranges::equal(
          childrenVector,
          owner->getChildren(),
          [](const yoga::Node* child, const yoga::Node* previous) {
            return child->laysOutAs(*previous);
          });

  // Until takeChildren has removed every mark, nothing below allocates, throws
  // or calls the caller back
  bool isListedTwice = false;
  if (owner->getChildCount() > 0 ||
      !takeUnownedChildren(owner, childrenVector)) {
    // Each child of the new list is taken and left marked, so that a second
    // time in the list and the old children that stay both show
    yoga::Node* const kept = keptMark(owner);
    // Read before a child of another tree joins: it says what the dropped ones,
    // which leave first, were held by
    const bool wasShared = owner->isMarkedShared();
    for (yoga::Node*& child : childrenVector) {
      if (!child->isOwnedBy(owner)) {
        // Only an earlier turn of this loop can have written that
        if (child->isOwnedBy(kept)) {
          isListedTwice = true;
          child = nullptr;
          continue;
        }
        forgetBorrowedDepth(child);
        joinOwner(owner, child);
      }
      child->storeOwner(kept);
    }
    for (auto* oldChild : owner->getChildren()) {
      // Owned, and not in the new list
      if (oldChild->isOwnedBy(owner)) {
        if (wasShared) {
          leaveOwner(owner, oldChild);
        }
        detachOwnedChild(oldChild);
      }
    }
    if (isListedTwice) {
      std::erase(childrenVector, nullptr);
    }
  }

  // Which removes the marks
  if (owner->takeChildren(std::move(childrenVector))) {
    owner->ensureDepth();
  }
  if (isStale || isListedTwice) {
    owner->markDirtyAndPropagate();
  }
  // Reported with the list whole: each node once
  yoga::assertFatalWithNode(
      owner, !isListedTwice, "Cannot set children: a node is listed twice.");
}

YGNodeRef YGNodeGetChild(const YGNodeRef nodeRef, const size_t index) {
  const auto node = resolveRef(nodeRef);

  if (index < node->getChildren().size()) {
    return node->getChild(index);
  }
  return nullptr;
}

size_t YGNodeGetChildCount(const YGNodeConstRef node) {
  return resolveRef(node)->getChildren().size();
}

YGNodeRef YGNodeGetOwner(const YGNodeRef node) {
  return resolveRef(node)->getOwner();
}

YGNodeRef YGNodeGetParent(const YGNodeRef node) {
  return resolveRef(node)->getOwner();
}

void YGNodeSetConfig(YGNodeRef node, YGConfigRef config) {
  resolveRef(node)->setConfig(resolveRef(config));
}

YGConfigConstRef YGNodeGetConfig(YGNodeRef node) {
  return resolveRef(node)->getConfig();
}

void YGNodeSetContext(YGNodeRef node, void* context) {
  return resolveRef(node)->setContext(context);
}

void* YGNodeGetContext(YGNodeConstRef node) {
  return resolveRef(node)->getContext();
}

void YGNodeSetMeasureFunc(YGNodeRef nodeRef, YGMeasureFunc measureFunc) {
  const auto node = resolveRef(nodeRef);
  // Only a change dirties: hosts set the same function again
  const bool isChange = node->getMeasureFunc() != measureFunc;
  node->setMeasureFunc(measureFunc);
  if (isChange) {
    node->markDirtyAndPropagate();
  }
}

bool YGNodeHasMeasureFunc(YGNodeConstRef node) {
  return resolveRef(node)->hasMeasureFunc();
}

void YGNodeSetMinContentMeasureFunc(
    YGNodeRef nodeRef,
    YGMinContentMeasureFunc minContentMeasureFunc) {
  const auto node = resolveRef(nodeRef);
  if (node->getMinContentMeasureFunc() != minContentMeasureFunc) {
    node->setMinContentMeasureFunc(minContentMeasureFunc);
    node->markDirtyAndPropagate();
  }
}

bool YGNodeHasMinContentMeasureFunc(YGNodeConstRef node) {
  return resolveRef(node)->hasMinContentMeasureFunc();
}

void YGNodeSetMinContentWidth(YGNodeRef nodeRef, float minContentWidth) {
  const auto node = resolveRef(nodeRef);
  const FloatOptional value{minContentWidth};
  if (node->getMinContentWidth() != value) {
    node->setMinContentWidth(value);
    node->markDirtyAndPropagate();
  }
}

void YGNodeSetMinContentHeight(YGNodeRef nodeRef, float minContentHeight) {
  const auto node = resolveRef(nodeRef);
  const FloatOptional value{minContentHeight};
  if (node->getMinContentHeight() != value) {
    node->setMinContentHeight(value);
    node->markDirtyAndPropagate();
  }
}

float YGNodeGetMinContentWidth(YGNodeConstRef node) {
  return resolveRef(node)->getMinContentWidth().unwrapOrDefault(YGUndefined);
}

float YGNodeGetMinContentHeight(YGNodeConstRef node) {
  return resolveRef(node)->getMinContentHeight().unwrapOrDefault(YGUndefined);
}

void YGNodeSetBaselineFunc(YGNodeRef node, YGBaselineFunc baselineFunc) {
  resolveRef(node)->setBaselineFunc(baselineFunc);
}

bool YGNodeHasBaselineFunc(YGNodeConstRef node) {
  return resolveRef(node)->hasBaselineFunc();
}

void YGNodeSetIsReferenceBaseline(YGNodeRef nodeRef, bool isReferenceBaseline) {
  const auto node = resolveRef(nodeRef);
  if (node->isReferenceBaseline() != isReferenceBaseline) {
    node->setIsReferenceBaseline(isReferenceBaseline);
    node->markDirtyAndPropagate();
  }
}

bool YGNodeIsReferenceBaseline(YGNodeConstRef node) {
  return resolveRef(node)->isReferenceBaseline();
}

void YGNodeSetNodeType(YGNodeRef node, YGNodeType nodeType) {
  auto* const resolved = resolveRef(node);
  if (resolved->getNodeType() != scopedEnum(nodeType)) {
    resolved->setNodeType(scopedEnum(nodeType));
    // Pixel rounding depends on the type, so the next layout must round again.
    resolved->markDirtyAndPropagate();
  }
}

YGNodeType YGNodeGetNodeType(YGNodeConstRef node) {
  return unscopedEnum(resolveRef(node)->getNodeType());
}

void YGNodeSetAlwaysFormsContainingBlock(
    YGNodeRef node,
    bool alwaysFormsContainingBlock) {
  resolveRef(node)->setAlwaysFormsContainingBlock(alwaysFormsContainingBlock);
}

bool YGNodeGetAlwaysFormsContainingBlock(YGNodeConstRef node) {
  return resolveRef(node)->alwaysFormsContainingBlock();
}

// TODO: This leaks internal details to the public API. Remove after removing
// ComponentKit usage of it.
bool YGNodeCanUseCachedMeasurement(
    YGMeasureMode widthMode,
    float availableWidth,
    YGMeasureMode heightMode,
    float availableHeight,
    YGMeasureMode lastWidthMode,
    float lastAvailableWidth,
    YGMeasureMode lastHeightMode,
    float lastAvailableHeight,
    float lastComputedWidth,
    float lastComputedHeight,
    float marginRow,
    float marginColumn,
    YGConfigRef config) {
  return yoga::canUseCachedMeasurement(
      sizingMode(scopedEnum(widthMode)),
      availableWidth,
      sizingMode(scopedEnum(heightMode)),
      availableHeight,
      sizingMode(scopedEnum(lastWidthMode)),
      lastAvailableWidth,
      sizingMode(scopedEnum(lastHeightMode)),
      lastAvailableHeight,
      lastComputedWidth,
      lastComputedHeight,
      marginRow,
      marginColumn,
      resolveRef(config));
}
