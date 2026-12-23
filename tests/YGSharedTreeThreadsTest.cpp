/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

// The calls that may run at once on trees that share nodes, as
// nacar/docs/reference/threads.md lists them. Two threads work on their own
// clones of one tree while a third copies each of its nodes, which reads all of
// them, so ThreadSanitizer reports every write to the tree that is not atomic.
// Without it the tests check that the tree keeps its results.

#include <gtest/gtest.h>
#include <yoga/Yoga.h>
#include <yoga/node/Node.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <initializer_list>
#include <thread>
#include <vector>

namespace {

YGSize measure(
    YGNodeConstRef /*node*/,
    float width,
    YGMeasureMode widthMode,
    float /*height*/,
    YGMeasureMode /*heightMode*/) {
  return {widthMode == YGMeasureModeUndefined ? 33.0f : width, 7.0f};
}

// A box 30 wide, 20 high and 80 deep that shrinks to the depth offered
YGSize3D solid(
    YGNodeConstRef /*node*/,
    float width,
    YGMeasureMode widthMode,
    float height,
    YGMeasureMode heightMode,
    float depth,
    YGMeasureMode depthMode) {
  const float scale = depthMode == YGMeasureModeUndefined || depth >= 80.0f
      ? 1.0f
      : depth / 80.0f;
  return {
      widthMode == YGMeasureModeExactly ? width : 30.0f * scale,
      heightMode == YGMeasureModeExactly ? height : 20.0f * scale,
      80.0f * scale};
}

float baseline(YGNodeConstRef /*node*/, float /*width*/, float height) {
  return height / 2.0f;
}

// How the source came to hold its nodes: built, a laid out clone of a built
// tree that still shares the deeper nodes with it, or a clone of a freed tree,
// whose children no node owns
enum class Shape { Built, Cloned, Ownerless };

// Frees a tree and the copies of nodes below it, but no node that `keep` names
template <typename Keep>
void freeCopies(const Keep& keep, YGNodeRef node) {
  for (size_t i = YGNodeGetChildCount(node); i > 0; i--) {
    const YGNodeRef child = YGNodeGetChild(node, i - 1);
    if (YGNodeGetOwner(child) == node && !keep(child)) {
      freeCopies(keep, child);
    }
  }
  YGNodeFree(node);
}

bool contains(const std::vector<YGNodeRef>& nodes, YGNodeConstRef node) {
  return std::find(nodes.begin(), nodes.end(), node) != nodes.end();
}

// A tree with the layout modes that copy shared nodes on their own: flex lines
// with baselines, display: contents and none, grid, an absolute box below a
// static one, max-content, order, right to left and percentages
class Source {
 public:
  Source(bool depth, Shape shape) : depth_{depth} {
    YGConfigSetPointScaleFactor(config, 2.0f);
    // Without a width of its own, so that another width lays the children out
    root = newNode();

    const YGNodeRef lines = add(root);
    YGNodeStyleSetFlexDirection(lines, YGFlexDirectionRow);
    YGNodeStyleSetFlexWrap(lines, YGWrapWrap);
    YGNodeStyleSetAlignItems(lines, YGAlignBaseline);
    for (int i = 0; i < 4; i++) {
      const YGNodeRef text = add(lines, 90);
      YGNodeSetMeasureFunc(text, measure);
      YGNodeSetBaselineFunc(text, baseline);
    }

    const YGNodeRef contents = add(root);
    YGNodeStyleSetDisplay(contents, YGDisplayContents);
    add(contents, 10.3f, 11);
    add(contents, 12, 13);

    const YGNodeRef hidden = add(root);
    YGNodeStyleSetDisplay(hidden, YGDisplayNone);
    add(hidden, 5, 5);

    const YGNodeRef grid = add(root);
    YGNodeStyleSetDisplay(grid, YGDisplayGrid);
    YGNodeStyleSetGridTemplateColumnsCount(grid, 2);
    YGNodeStyleSetGridTemplateColumn(grid, 0, YGGridTrackTypeFr, 1);
    YGNodeStyleSetGridTemplateColumn(grid, 1, YGGridTrackTypeAuto, 0);
    for (int i = 0; i < 3; i++) {
      add(add(grid), 17, 9);
    }

    const YGNodeRef box = add(root, 100, 40);
    const YGNodeRef between = add(box);
    YGNodeStyleSetPositionType(between, YGPositionTypeStatic);
    const YGNodeRef absolute = add(between);
    YGNodeStyleSetPositionType(absolute, YGPositionTypeAbsolute);
    YGNodeStyleSetWidthPercent(absolute, 50);
    YGNodeStyleSetHeight(absolute, 4);
    add(absolute, 3, 3);

    const YGNodeRef maxContent = add(root);
    YGNodeStyleSetWidthMaxContent(maxContent);
    add(maxContent, 41.3f, 8);

    const YGNodeRef reversed = add(root);
    YGNodeStyleSetDirection(reversed, YGDirectionRTL);
    YGNodeStyleSetFlexDirection(reversed, YGFlexDirectionRow);
    YGNodeStyleSetOrder(reversed, 1);
    add(reversed, 20.7f, 6);

    const YGNodeRef leaf = add(root, 25, 5);

    const YGNodeRef percent = add(root);
    YGNodeStyleSetFlexDirection(percent, YGFlexDirectionRow);
    const YGNodeRef half = add(percent);
    YGNodeStyleSetWidthPercent(half, 50);
    YGNodeStyleSetPaddingPercent(half, YGEdgeLeft, 5);
    YGNodeStyleSetWidthPercent(add(add(half), YGUndefined, 3), 30);

    // Leaves with a 3D measure function, one that the 2D layout measures and
    // one of a fixed size
    const YGNodeRef models = add(root);
    const YGNodeRef model = add(models);
    const YGNodeRef fixedModel = add(models, 41, 8);

    if (depth) {
      YGNodeStyleSetDepth(root, 50);
      YGNodeStyleSetDepth(lines, 20);
      YGNodeStyleSetDepth(absolute, 6);
      YGNodeStyleSetDepth(YGNodeGetChild(grid, 0), 9);
      YGNodeStyleSetDepthPercent(leaf, 50);
      YGNodeSetMeasureFunc3D(model, solid);
      YGNodeSetMeasureFunc3D(fixedModel, solid);
    }
    layout(root, 300);

    if (shape != Shape::Built) {
      const YGNodeRef held = YGNodeClone(root);
      if (shape == Shape::Cloned) {
        layout(held, 250);
      } else {
        std::replace(built.begin(), built.end(), root, held);
        YGNodeFree(root);
      }
      root = held;
    }
    nodes = {root};
    for (size_t i = 0; i < nodes.size(); i++) {
      for (size_t j = 0; j < YGNodeGetChildCount(nodes[i]); j++) {
        nodes.push_back(YGNodeGetChild(nodes[i], j));
      }
    }
    for (size_t i = 0; i < YGNodeGetChildCount(root); i++) {
      children.push_back(YGNodeGetChild(root, i));
    }
  }

  // The copies of a clone, then the built tree, parents before their children:
  // a taken node has no owner while its parent still lists it
  ~Source() {
    for (const YGNodeRef node : nodes) {
      if (!contains(built, node)) {
        YGNodeFree(node);
      }
    }
    for (const YGNodeRef node : built) {
      YGNodeFree(node);
    }
    YGConfigFree(config);
  }

  Source(const Source&) = delete;
  Source& operator=(const Source&) = delete;

  void layout(YGNodeRef node, float width, float depth = 50) const {
    if (depth_) {
      YGNodeCalculateLayout3D(node, width, 200, depth, YGDirectionLTR);
    } else {
      YGNodeCalculateLayout(node, width, 200, YGDirectionLTR);
    }
  }

  bool holds(YGNodeConstRef node) const {
    return contains(nodes, node);
  }

  std::vector<float> results() const {
    std::vector<float> values;
    for (const YGNodeRef node : nodes) {
      values.insert(
          values.end(),
          {YGNodeLayoutGetLeft(node),
           YGNodeLayoutGetTop(node),
           YGNodeLayoutGetWidth(node),
           YGNodeLayoutGetHeight(node)});
    }
    return values;
  }

  std::vector<YGNodeRef> owners() const {
    std::vector<YGNodeRef> values;
    for (const YGNodeRef node : nodes) {
      values.push_back(YGNodeGetOwner(node));
    }
    return values;
  }

  std::vector<float> depths() const {
    std::vector<float> values;
    for (const YGNodeRef node : nodes) {
      values.insert(
          values.end(), {YGNodeLayoutGetDepth(node), YGNodeLayoutGetZ(node)});
    }
    return values;
  }

  YGNodeRef newNode(float width = YGUndefined, float height = YGUndefined)
      const {
    const YGNodeRef node = YGNodeNewWithConfig(config);
    if (!YGFloatIsUndefined(width)) {
      YGNodeStyleSetWidth(node, width);
    }
    if (!YGFloatIsUndefined(height)) {
      YGNodeStyleSetHeight(node, height);
    }
    return node;
  }

  const YGConfigRef config = YGConfigNew();
  YGNodeRef root{};
  std::vector<YGNodeRef> children;

 private:
  YGNodeRef
  add(YGNodeRef parent, float width = YGUndefined, float height = YGUndefined) {
    if (built.empty()) {
      built.push_back(parent);
    }
    const YGNodeRef node = newNode(width, height);
    YGNodeInsertChild(parent, node, YGNodeGetChildCount(parent));
    built.push_back(node);
    return node;
  }

  const bool depth_;
  std::vector<YGNodeRef> built;
  std::vector<YGNodeRef> nodes;
};

// Frees a clone and the copies of shared nodes it made. The nodes of the source
// that it took are left to the source.
void freeClone(const Source& source, YGNodeRef clone) {
  freeCopies([&](YGNodeConstRef node) { return source.holds(node); }, clone);
}

struct Case {
  bool depth;
  Shape shape;
};

std::vector<Case> cases(std::initializer_list<Shape> shapes) {
  std::vector<Case> all;
  for (const bool depth : {false, true}) {
    for (const Shape shape : shapes) {
      all.push_back({depth, shape});
    }
  }
  return all;
}

struct Turn {
  size_t thread;
  int number;
};

// Runs `edit` on clones of the root of `source`, on two threads at once
template <typename Edit>
void editClones(const Source& source, bool readDepth, const Edit& edit) {
  constexpr int kEdits = 12;
  std::atomic<int> running{2};
  std::thread reader([&] {
    do {
      std::vector<YGNodeRef> pending{source.root};
      while (!pending.empty()) {
        const YGNodeRef node = pending.back();
        pending.pop_back();
        const facebook::yoga::Node copy{*facebook::yoga::resolveRef(node)};
        // Read through the owner, so only while no edit moves the nodes
        if (readDepth) {
          EXPECT_GE(YGNodeLayoutGetDepth(node), 0.0f);
        }
        for (size_t i = 0; i < copy.getChildCount(); i++) {
          pending.push_back(copy.getChild(i));
        }
      }
    } while (running.load(std::memory_order_relaxed) > 0);
  });

  std::vector<std::thread> editors;
  for (size_t thread = 0; thread < 2; thread++) {
    editors.emplace_back([&, thread] {
      for (int i = 0; i < kEdits; i++) {
        const YGNodeRef clone = YGNodeClone(source.root);
        std::vector<YGNodeRef> made;
        edit(clone, Turn{thread, i}, made);
        // Freeing these first takes them out of the clone
        for (const YGNodeRef node : made) {
          freeClone(source, node);
        }
        freeClone(source, clone);
      }
      running.fetch_sub(1, std::memory_order_relaxed);
    });
  }
  for (std::thread& editor : editors) {
    editor.join();
  }
  reader.join();
}

// For each edit, trees with and without depth. An edit that takes nodes of the
// source moves them, so their owners, and their depth, read from the owner, are
// not compared.
template <typename Edit>
void expectSourceKept(
    const Edit& edit,
    bool takes,
    std::initializer_list<Shape> shapes = {Shape::Built, Shape::Cloned}) {
  for (const auto& [depth, shape] : cases(shapes)) {
    SCOPED_TRACE(testing::Message() << depth << ' ' << static_cast<int>(shape));
    const Source source{depth, shape};
    const std::vector<float> results = source.results();
    const std::vector<float> depths = source.depths();
    const std::vector<YGNodeRef> owners = source.owners();
    editClones(
        source,
        !takes,
        [&](YGNodeRef clone, Turn turn, std::vector<YGNodeRef>& made) {
          edit(source, clone, turn, made);
        });
    EXPECT_EQ(source.results(), results);
    if (!takes) {
      EXPECT_EQ(source.depths(), depths);
      EXPECT_EQ(source.owners(), owners);
    }
  }
}

} // namespace

TEST(YGSharedTreeThreadsTest, layouts_of_clones) {
  expectSourceKept(
      [](const Source& source, YGNodeRef clone, Turn turn, auto& /*made*/) {
        // Another depth around the clone offers its 3D leaves another limit
        source.layout(
            clone,
            280.0f + static_cast<float>(turn.number % 3),
            40.0f + 20.0f * static_cast<float>(turn.number % 2));
        // Copied, down to the children of its children
        const YGNodeRef lines = YGNodeGetChild(clone, 0);
        EXPECT_EQ(YGNodeGetOwner(lines), clone);
        EXPECT_EQ(YGNodeGetOwner(YGNodeGetChild(lines, 0)), lines);
      },
      false);
}

// Answered from the cache, so that only rounding walks the shared nodes
TEST(YGSharedTreeThreadsTest, layouts_of_clones_that_only_move) {
  expectSourceKept(
      [](const Source& source, YGNodeRef clone, Turn turn, auto& /*made*/) {
        YGNodeStyleSetMargin(
            clone, YGEdgeTop, 0.25f * static_cast<float>(turn.number % 3));
        source.layout(clone, 300);
      },
      false);
}

TEST(YGSharedTreeThreadsTest, edits_of_the_nodes_a_layout_copied) {
  expectSourceKept(
      [](const Source& source, YGNodeRef clone, Turn /*turn*/, auto& made) {
        source.layout(clone, 270);
        const YGNodeRef lines = YGNodeGetChild(clone, 0);
        const YGNodeRef text = YGNodeGetChild(lines, 0);
        EXPECT_EQ(YGNodeGetOwner(text), lines);
        YGNodeRemoveChild(lines, text);
        made.push_back(text);
        const YGNodeRef grid = YGNodeGetChild(clone, 3);
        while (YGNodeGetChildCount(grid) > 0) {
          const YGNodeRef item = YGNodeGetChild(grid, 0);
          YGNodeRemoveChild(grid, item);
          made.push_back(item);
        }
        source.layout(clone, 260);
      },
      false);
}

TEST(YGSharedTreeThreadsTest, swap_child_takes_the_children) {
  expectSourceKept(
      [](const Source& source, YGNodeRef clone, Turn /*turn*/, auto& /*made*/) {
        for (size_t i = 0; i < source.children.size(); i++) {
          YGNodeSwapChild(clone, source.children[i], i);
        }
      },
      true);
}

TEST(YGSharedTreeThreadsTest, set_children_takes_the_children) {
  expectSourceKept(
      [](const Source& source, YGNodeRef clone, Turn /*turn*/, auto& /*made*/) {
        YGNodeSetChildren(
            clone, source.children.data(), source.children.size());
      },
      true);
}

// The second call writes the owner of each child it keeps twice, while the
// other threads copy and take those nodes
TEST(YGSharedTreeThreadsTest, set_children_reorders_the_children_it_took) {
  expectSourceKept(
      [](const Source& source, YGNodeRef clone, Turn /*turn*/, auto& /*made*/) {
        YGNodeSetChildren(
            clone, source.children.data(), source.children.size());
        const std::vector<YGNodeRef> reversed{
            source.children.rbegin(), source.children.rend()};
        YGNodeSetChildren(clone, reversed.data(), reversed.size());
      },
      true);
}

// While a call keeps a child, a thread that holds it too still reads an owner
// that is a node: the clone that has it. Only pointers are compared, so a wrong
// answer fails instead of crashing
TEST(YGSharedTreeThreadsTest, set_children_shows_a_reader_only_owners) {
  for (const size_t writers : {1, 2}) {
    SCOPED_TRACE(writers);
    const YGNodeRef root = YGNodeNew();
    std::array<YGNodeRef, 64> children{};
    std::ranges::generate(children, [] { return YGNodeNew(); });
    YGNodeSetChildren(root, children.data(), children.size());
    auto reversed = children;
    std::ranges::reverse(reversed);
    const std::array<YGNodeRef, 2> clones{YGNodeClone(root), YGNodeClone(root)};
    YGNodeSetChildren(clones[0], children.data(), children.size());

    std::atomic<size_t> running{writers};
    std::atomic<size_t> passes{0};
    size_t wrong = 0;
    std::thread reader([&] {
      while (running.load(std::memory_order_relaxed) > 0) {
        for (const YGNodeRef child : children) {
          for (const YGNodeRef owner :
               {YGNodeGetOwner(child), YGNodeGetParent(child)}) {
            if (owner != clones[0] && (writers == 1 || owner != clones[1])) {
              wrong++;
            }
          }
        }
        passes.fetch_add(1, std::memory_order_relaxed);
      }
    });
    std::vector<std::thread> editors;
    for (size_t writer = 0; writer < writers; writer++) {
      editors.emplace_back([&, writer] {
        for (int i = 0;
             i < 1000 || passes.load(std::memory_order_relaxed) < 100;
             i++) {
          const auto& list = i % 2 == 0 ? reversed : children;
          YGNodeSetChildren(clones[writer], list.data(), list.size());
        }
        running.fetch_sub(1, std::memory_order_relaxed);
      });
    }
    for (std::thread& editor : editors) {
      editor.join();
    }
    reader.join();
    EXPECT_EQ(wrong, 0u);

    // The children are of the clone that set them last
    const YGNodeRef last = YGNodeGetOwner(children[0]);
    YGNodeFree(root);
    for (const YGNodeRef clone : clones) {
      if (clone != last) {
        YGNodeFree(clone);
      }
    }
    YGNodeFreeRecursive(last);
  }
}

// InsertChild takes only a node without an owner, so each thread takes its own
TEST(YGSharedTreeThreadsTest, insert_child_takes_an_ownerless_child) {
  expectSourceKept(
      [](const Source& source, YGNodeRef /*clone*/, Turn turn, auto& made) {
        const YGNodeRef other = source.newNode();
        made.push_back(other);
        YGNodeInsertChild(other, source.children[turn.thread], 0);
      },
      true,
      {Shape::Ownerless});
}

TEST(YGSharedTreeThreadsTest, set_children_clears_a_clone) {
  expectSourceKept(
      [](const Source& /*source*/,
         YGNodeRef clone,
         Turn /*turn*/,
         auto& /*made*/) { YGNodeSetChildren(clone, nullptr, 0); },
      false);
}

TEST(YGSharedTreeThreadsTest, set_children_drops_children_of_a_clone) {
  expectSourceKept(
      [](const Source& source, YGNodeRef clone, Turn /*turn*/, auto& made) {
        const YGNodeRef added = source.newNode(1, 1);
        made.push_back(added);
        const YGNodeRef children[] = {added};
        YGNodeSetChildren(clone, children, 1);
        YGNodeSetChildren(clone, nullptr, 0);
      },
      false);
}

TEST(YGSharedTreeThreadsTest, a_clone_removes_replaces_and_adds_children) {
  expectSourceKept(
      [](const Source& source, YGNodeRef clone, Turn turn, auto& made) {
        const size_t index =
            static_cast<size_t>(turn.number) % source.children.size();
        YGNodeRemoveChild(clone, source.children[index]);
        const YGNodeRef swapped = source.newNode(1, 1);
        const YGNodeRef inserted = source.newNode(2, 2);
        made.insert(made.end(), {swapped, inserted});
        YGNodeSwapChild(clone, swapped, 0);
        YGNodeInsertChild(clone, inserted, 1);
        source.layout(clone, 300);
        const YGNodeRef other = YGNodeClone(source.root);
        made.push_back(other);
        YGNodeRemoveAllChildren(other);
      },
      false);
}

TEST(YGSharedTreeThreadsTest, a_clone_is_freed_or_reset) {
  expectSourceKept(
      [](const Source& source, YGNodeRef clone, Turn turn, auto& /*made*/) {
        if (turn.number % 2 == 0) {
          const YGNodeRef other = YGNodeClone(clone);
          source.layout(other, 290);
          YGNodeFreeRecursive(other);
        } else {
          YGNodeRemoveAllChildren(clone);
          YGNodeReset(clone);
        }
      },
      false);
}
