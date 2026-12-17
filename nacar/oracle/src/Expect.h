/*
 * Copyright (c) nacar contributors.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include <cmath>
#include <cstddef>
#include <string>

#include "nacar/oracle/src/Layout.h"

namespace nacar::oracle {

/** Every layout field of `live` equals `fresh` bit for bit. */
inline void
expectSameLayout(YGNodeConstRef live, YGNodeConstRef fresh, const char* label) {
  const auto actual = readLayout(live);
  const auto expected = readLayout(fresh);
  for (std::size_t field = 0; field < LAYOUT_FIELD_COUNT; ++field) {
    EXPECT_EQ(bitsOf(actual[field]), bitsOf(expected[field]))
        << label << " " << LAYOUT_FIELD_NAMES[field]
        << " live=" << actual[field] << " fresh=" << expected[field];
  }
}

/** No layout field of `node` is NaN or infinite. */
inline void expectFiniteLayout(YGNodeConstRef node, const char* label) {
  const auto values = readLayout(node);
  for (std::size_t field = 0; field < LAYOUT_FIELD_COUNT; ++field) {
    EXPECT_TRUE(std::isfinite(values[field]))
        << label << " " << LAYOUT_FIELD_NAMES[field] << " is " << values[field];
  }
}

} // namespace nacar::oracle
