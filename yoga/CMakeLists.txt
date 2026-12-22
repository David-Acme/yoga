# Copyright (c) Meta Platforms, Inc. and affiliates.
#
# This source code is licensed under the MIT license found in the
# LICENSE file in the root directory of this source tree.


cmake_minimum_required(VERSION 3.13...3.26)
project(yogacore)
set(CMAKE_VERBOSE_MAKEFILE on)

if(TARGET yogacore)
    return()
endif()

include(CheckIPOSupported)

set(YOGA_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/..)
include(${YOGA_ROOT}/cmake/project-defaults.cmake)


file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp)

add_library(yogacore STATIC ${SOURCES})

# The same layout bits from every compiler needs floating-point contraction off:
# GCC and Clang may otherwise join a multiply and an add into one FMA, which
# rounds once. It also needs fast math off: it assumes there is no NaN, and an
# undefined value is one. These options follow CMAKE_CXX_FLAGS on the command
# line.
if(MSVC)
  # Visual Studio 2022 stopped contracting under /fp:precise. Older versions
  # contract there too, and only /fp:strict turns that off on the command line.
  if(MSVC_VERSION LESS 1930)
    target_compile_options(yogacore PRIVATE /fp:strict)
  else()
    target_compile_options(yogacore PRIVATE /fp:precise)
  endif()
  # clang-cl reads /fp:precise as Clang's model, which contracts.
  if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    target_compile_options(yogacore PRIVATE
      /clang:-fno-fast-math /clang:-ffp-contract=off)
  endif()
else()
  # In this order: in Clang, -fno-fast-math can set the contraction too.
  target_compile_options(yogacore PRIVATE -fno-fast-math -ffp-contract=off)
endif()

# Yoga conditionally uses <android/log> when building for Android
if (ANDROID)
    target_link_libraries(yogacore log)
endif()

check_ipo_supported(RESULT result)
if(result)
  set_target_properties(yogacore PROPERTIES
    CMAKE_INTERPROCEDURAL_OPTIMIZATION true)
endif()

target_include_directories(yogacore
    PUBLIC
    $<BUILD_INTERFACE:${YOGA_ROOT}>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_PREFIX}/include/yoga>)
