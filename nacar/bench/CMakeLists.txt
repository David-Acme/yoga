# Copyright (c) nacar contributors.
#
# This source code is licensed under the MIT license found in the
# LICENSE file in the root directory of this source tree.

# Scenario benchmark for cachegrind. Included by the root CMakeLists.txt when
# NACAR_BENCH is ON. Needs the Valgrind client request headers.
find_path(NACAR_BENCH_VALGRIND_INCLUDE_DIR valgrind/cachegrind.h)
if(NOT NACAR_BENCH_VALGRIND_INCLUDE_DIR)
  message(FATAL_ERROR
    "nacar-bench needs valgrind/cachegrind.h. Set "
    "NACAR_BENCH_VALGRIND_INCLUDE_DIR to the include directory of Valgrind.")
endif()

add_executable(nacar-bench ${CMAKE_CURRENT_SOURCE_DIR}/Scenarios.cpp)
target_link_libraries(nacar-bench yogacore)
target_include_directories(nacar-bench
    PRIVATE
    ${NACAR_BENCH_VALGRIND_INCLUDE_DIR})

add_executable(nacar-footprint ${CMAKE_CURRENT_SOURCE_DIR}/Footprint.cpp)
target_link_libraries(nacar-footprint yogacore)
