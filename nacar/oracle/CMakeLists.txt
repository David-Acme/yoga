# Copyright (c) nacar contributors.
#
# This source code is licensed under the MIT license found in the
# LICENSE file in the root directory of this source tree.

if(NOT TARGET yogacore)
  message(FATAL_ERROR "nacar/oracle needs the yogacore target")
endif()

set(NACAR_ORACLE_SOURCE_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../..)

# Detect the newer API on the Yoga being built, so one oracle runs on both
# the current tree and older tags.
function(nacar_oracle_feature header regex result)
  file(STRINGS ${NACAR_ORACLE_SOURCE_ROOT}/yoga/${header} lines REGEX "${regex}")
  if(lines)
    set(${result} 1 PARENT_SCOPE)
  else()
    set(${result} 0 PARENT_SCOPE)
  endif()
endfunction()
nacar_oracle_feature(YGNodeStyle.h YGNodeStyleSetOrder NACAR_ORACLE_HAS_ORDER)
nacar_oracle_feature(YGNodeStyle.h YGNodeStyleSetGridArea NACAR_ORACLE_HAS_GRID)
nacar_oracle_feature(YGEnums.h YGDisplayGridLanes NACAR_ORACLE_HAS_GRID_LANES)
nacar_oracle_feature(YGEnums.h YGJustifyAuto NACAR_ORACLE_HAS_CSS_NORMAL)
nacar_oracle_feature(YGNodeStyle.h "YGValue +YGNodeStyleGetGap" NACAR_ORACLE_HAS_GAP_VALUE)
nacar_oracle_feature(algorithm/PixelGrid.h isRoundedAsByFullPass NACAR_ORACLE_HAS_ROUNDING_CHECK)
set(NACAR_ORACLE_HAS_DEPTH_LEAVES 0)
if(EXISTS ${NACAR_ORACLE_SOURCE_ROOT}/yoga/YGNodeDepth.h)
  set(NACAR_ORACLE_HAS_DEPTH 1)
  nacar_oracle_feature(YGNodeDepth.h YGNodeSetMeasureFunc3D NACAR_ORACLE_HAS_DEPTH_LEAVES)
else()
  set(NACAR_ORACLE_HAS_DEPTH 0)
endif()
nacar_oracle_feature(YGNode.h YGNodeClone NACAR_ORACLE_HAS_CLONE)
nacar_oracle_feature(YGNode.h YGNodeSetNodeType NACAR_ORACLE_HAS_NODE_TYPE)
nacar_oracle_feature(YGConfig.h YGConfigSetErrata NACAR_ORACLE_HAS_ERRATA_SET)
if(NACAR_ORACLE_HAS_CLONE AND NACAR_ORACLE_HAS_NODE_TYPE AND NACAR_ORACLE_HAS_ERRATA_SET)
  set(NACAR_ORACLE_HAS_EXTENDED 1)
else()
  set(NACAR_ORACLE_HAS_EXTENDED 0)
endif()

add_library(nacar_oracle STATIC
  src/Engine.cpp
  src/Extended.cpp
  src/Model.cpp
  src/Properties.cpp
  src/Repro.cpp
  src/Scenario.cpp
  src/Shrink.cpp
)
target_include_directories(nacar_oracle PUBLIC ${NACAR_ORACLE_SOURCE_ROOT})
target_link_libraries(nacar_oracle PUBLIC yogacore)
target_compile_definitions(nacar_oracle PUBLIC
  NACAR_ORACLE_HAS_ORDER=${NACAR_ORACLE_HAS_ORDER}
  NACAR_ORACLE_HAS_GRID=${NACAR_ORACLE_HAS_GRID}
  NACAR_ORACLE_HAS_GRID_LANES=${NACAR_ORACLE_HAS_GRID_LANES}
  NACAR_ORACLE_HAS_CSS_NORMAL=${NACAR_ORACLE_HAS_CSS_NORMAL}
  NACAR_ORACLE_HAS_GAP_VALUE=${NACAR_ORACLE_HAS_GAP_VALUE}
  NACAR_ORACLE_HAS_EXTENDED=${NACAR_ORACLE_HAS_EXTENDED}
  NACAR_ORACLE_HAS_DEPTH=${NACAR_ORACLE_HAS_DEPTH}
  NACAR_ORACLE_HAS_DEPTH_LEAVES=${NACAR_ORACLE_HAS_DEPTH_LEAVES}
  NACAR_ORACLE_HAS_ROUNDING_CHECK=${NACAR_ORACLE_HAS_ROUNDING_CHECK})

add_executable(nacar_oracle_run src/Cli.cpp)
target_link_libraries(nacar_oracle_run PRIVATE nacar_oracle)

if(NOT TARGET GTest::gtest_main)
  find_package(GTest REQUIRED)
endif()
include(GoogleTest)
enable_testing()

add_executable(nacar_oracle_test
  test/FiniteLayoutTest.cpp
  test/FlexBasisHistoryTest.cpp
  test/GridRuleTest.cpp
  test/HistoryTest.cpp)
target_link_libraries(nacar_oracle_test PRIVATE nacar_oracle GTest::gtest_main)
target_compile_definitions(nacar_oracle_test PRIVATE
  "NACAR_ORACLE_FLEX_BASELINE=\"${CMAKE_CURRENT_SOURCE_DIR}/flex-baseline.txt\""
  "NACAR_ORACLE_GRID_BASELINE=\"${CMAKE_CURRENT_SOURCE_DIR}/grid-baseline.txt\""
  "NACAR_ORACLE_GRID_LANES_BASELINE=\"${CMAKE_CURRENT_SOURCE_DIR}/grid-lanes-baseline.txt\""
  "NACAR_ORACLE_EXTENDED_BASELINE=\"${CMAKE_CURRENT_SOURCE_DIR}/extended-baseline.txt\"")
# Every test is in the CI gate, so every test carries the oracle label. The
# timeout leaves more than twice the slowest Clang Debug time (about 150 s).
gtest_discover_tests(
  nacar_oracle_test DISCOVERY_TIMEOUT 120 PROPERTIES LABELS oracle TIMEOUT 600)

option(NACAR_ORACLE_FUZZ "Build the libFuzzer target of the oracle (Clang only)" OFF)
if(NACAR_ORACLE_FUZZ)
  if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    message(FATAL_ERROR "NACAR_ORACLE_FUZZ needs Clang")
  endif()
  add_executable(nacar_oracle_fuzz fuzz/FuzzOracle.cpp)
  target_compile_options(nacar_oracle_fuzz PRIVATE -fsanitize=fuzzer)
  target_link_options(nacar_oracle_fuzz PRIVATE -fsanitize=fuzzer)
  target_link_libraries(nacar_oracle_fuzz PRIVATE nacar_oracle)
endif()
