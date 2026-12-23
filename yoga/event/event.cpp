/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "event.h"
#include <atomic>
#include <memory>

namespace facebook::yoga {

const char* LayoutPassReasonToString(const LayoutPassReason value) {
  switch (value) {
    case LayoutPassReason::kInitial:
      return "initial";
    case LayoutPassReason::kAbsLayout:
      return "abs_layout";
    case LayoutPassReason::kStretch:
      return "stretch";
    case LayoutPassReason::kMultilineStretch:
      return "multiline_stretch";
    case LayoutPassReason::kFlexLayout:
      return "flex_layout";
    case LayoutPassReason::kMeasureChild:
      return "measure";
    case LayoutPassReason::kAbsMeasureChild:
      return "abs_measure";
    case LayoutPassReason::kFlexMeasure:
      return "flex_measure";
    case LayoutPassReason::kGridLayout:
      return "grid_layout";
    default:
      return "unknown";
  }
}

struct Event::Subscription {
  std::function<Subscriber> subscriber;
  Subscription* next = nullptr;
};

constinit std::atomic<Event::Subscription*> Event::subscribers_{nullptr};

void Event::reset() {
  auto head = subscribers_.exchange(nullptr, std::memory_order_acquire);
  while (head != nullptr) {
    auto current = head;
    head = head->next;
    delete current;
  }
}

void Event::subscribe(std::function<Subscriber>&& subscriber) {
  auto* subscription = new Subscription{std::move(subscriber)};
  subscription->next = subscribers_.load(std::memory_order_relaxed);
  while (!subscribers_.compare_exchange_weak(
      subscription->next,
      subscription,
      std::memory_order_release,
      std::memory_order_relaxed)) {
  }
}

void Event::publish(
    YGNodeConstRef node,
    Type eventType,
    const Data& eventData) {
  for (auto subscription = subscribers_.load(std::memory_order_acquire);
       subscription != nullptr;
       subscription = subscription->next) {
    subscription->subscriber(node, eventType, eventData);
  }
}

} // namespace facebook::yoga
