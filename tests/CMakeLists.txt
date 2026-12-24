# Copyright (c) Meta Platforms, Inc. and affiliates.
#
# This source code is licensed under the MIT license found in the
# LICENSE file in the root directory of this source tree.


cmake_minimum_required(VERSION 3.16...3.26)
project(tests)
option(YOGA_USE_SYSTEM_GTEST "Build using system's GTest" OFF)
set(CMAKE_VERBOSE_MAKEFILE on)

include(GoogleTest)

set(YOGA_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/..)
include(${YOGA_ROOT}/cmake/project-defaults.cmake)

if(YOGA_USE_SYSTEM_GTEST)
  find_package(GTest REQUIRED)
else()
  # Fetch GTest
  include(FetchContent)
  FetchContent_Declare(
    googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.18.0.zip
  )
  FetchContent_MakeAvailable(googletest)
endif()

add_subdirectory(${YOGA_ROOT}/yoga ${CMAKE_CURRENT_BINARY_DIR}/yoga)

file(GLOB SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/**/*.cpp)

enable_testing()

add_executable(yogatests ${SOURCES})

# The generated tests are many small files, and almost all of their compile time
# is gtest.h. They are compiled in groups; a file's name decides its group, so a
# new test changes only one of them.
if(NOT CMAKE_VERSION VERSION_LESS 3.18)
  foreach(source IN LISTS SOURCES)
    if(source MATCHES "/generated/([^/]+)$")
      string(MD5 hash "${CMAKE_MATCH_1}")
      string(SUBSTRING ${hash} 0 6 hash)
      math(EXPR group "0x${hash} % 24")
      set_source_files_properties(${source} PROPERTIES UNITY_GROUP generated${group})
    endif()
  endforeach()
  set_target_properties(yogatests PROPERTIES UNITY_BUILD ON UNITY_BUILD_MODE GROUP)
  if(MSVC)
    target_compile_options(yogatests PRIVATE /bigobj)
  endif()
endif()
target_link_libraries(yogatests yogacore GTest::gtest_main)

gtest_discover_tests(yogatests DISCOVERY_TIMEOUT 120)

# The tests that run threads, on their own, so that a ThreadSanitizer build
# needs no other test
add_executable(yogathreadtests EXCLUDE_FROM_ALL
    YGConfigThreadsTest.cpp
    YGNodeOwnerTest.cpp
    YGNodeSwapChildTest.cpp
    YGSharedTreeThreadsTest.cpp
    util/TestUtil.cpp)
target_link_libraries(yogathreadtests yogacore GTest::gtest_main)
