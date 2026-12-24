/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <memory>

#include <yoga/Yoga.h>
#include <yoga/node/NodeDepth.h>
#include <yoga/numeric/FloatOptional.h>

namespace facebook::yoga {

// A unique_ptr whose copy copies the value.
template <typename Value>
class ClonedPtr {
 public:
  ClonedPtr() = default;
  ClonedPtr(ClonedPtr&&) noexcept = default;
  ClonedPtr& operator=(ClonedPtr&&) noexcept = default;
  ClonedPtr(const ClonedPtr& other)
      : value_{
            other.value_ == nullptr ? nullptr
                                    : std::make_unique<Value>(*other.value_)} {}
  ~ClonedPtr() = default;

  Value* get() const noexcept {
    return value_.get();
  }

  Value& ensure() {
    if (value_ == nullptr) {
      value_ = std::make_unique<Value>();
    }
    return *value_;
  }

 private:
  std::unique_ptr<Value> value_;
};

// The values of a node that few nodes set. Each default is the value
// initialised one, which is what a node without the block reports.
struct NodeRareData {
  YGMinContentMeasureFunc minContentMeasureFunc = nullptr;
  YGBaselineFunc baselineFunc = nullptr;
  YGDirtiedFunc dirtiedFunc = nullptr;
  FloatOptional minContentWidth{};
  FloatOptional minContentHeight{};
  ClonedPtr<NodeDepth> depth{};
};

// The NodeRareData of a node, absent until a value other than the default is
// set. A copy of the node gets its own block, and a move takes it.
class NodeRareDataStorage {
 public:
  template <typename Value>
  Value get(Value NodeRareData::* field) const noexcept {
    return data_.get() == nullptr ? Value{} : data_.get()->*field;
  }

  template <typename Value>
  void set(Value NodeRareData::* field, Value value) {
    if (data_.get() == nullptr && value == Value{}) {
      return;
    }
    data_.ensure().*field = value;
  }

  NodeDepth* depth() const noexcept {
    return data_.get() == nullptr ? nullptr : data_.get()->depth.get();
  }

  NodeDepth& ensureDepth() {
    return data_.ensure().depth.ensure();
  }

 private:
  ClonedPtr<NodeRareData> data_;
};

} // namespace facebook::yoga
