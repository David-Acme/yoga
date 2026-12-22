/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <memory>

#include <yoga/Yoga.h>
#include <yoga/numeric/FloatOptional.h>

namespace facebook::yoga {

// The values of a node that few nodes set. Each default is the value
// initialised one, which is what a node without the block reports.
struct NodeRareData {
  YGMinContentMeasureFunc minContentMeasureFunc = nullptr;
  YGBaselineFunc baselineFunc = nullptr;
  YGDirtiedFunc dirtiedFunc = nullptr;
  FloatOptional minContentWidth{};
  FloatOptional minContentHeight{};
};

// The NodeRareData of a node, absent until a value other than the default is
// set. A copy of the node gets its own block, and a move takes it.
class NodeRareDataStorage {
 public:
  NodeRareDataStorage() = default;
  NodeRareDataStorage(NodeRareDataStorage&&) noexcept = default;
  NodeRareDataStorage& operator=(NodeRareDataStorage&&) noexcept = default;
  NodeRareDataStorage(const NodeRareDataStorage& other)
      : data_{
            other.data_ == nullptr
                ? nullptr
                : std::make_unique<NodeRareData>(*other.data_)} {}
  ~NodeRareDataStorage() = default;

  template <typename Value>
  Value get(Value NodeRareData::* field) const noexcept {
    return data_ == nullptr ? Value{} : data_.get()->*field;
  }

  template <typename Value>
  void set(Value NodeRareData::* field, Value value) {
    if (data_ == nullptr) {
      if (value == Value{}) {
        return;
      }
      data_ = std::make_unique<NodeRareData>();
    }
    data_.get()->*field = value;
  }

 private:
  std::unique_ptr<NodeRareData> data_;
};

} // namespace facebook::yoga
