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

# Hardware counters of the same scenarios, for `run_scenarios.py cycles`.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  add_executable(nacar-bench-counters ${CMAKE_CURRENT_SOURCE_DIR}/Counters.cpp)
  target_link_libraries(nacar-bench-counters yogacore)
  target_include_directories(nacar-bench-counters
      PRIVATE
      ${NACAR_BENCH_VALGRIND_INCLUDE_DIR})
else()
  message(STATUS
    "nacar-bench-counters needs Linux perf events, so it is not built here")
endif()

find_package(Python3 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
  add_test(NAME bench_tools
      COMMAND Python3::Interpreter -B -m unittest discover
          -s ${CMAKE_CURRENT_SOURCE_DIR})
  set_tests_properties(bench_tools PROPERTIES LABELS bench)
  # The ceilings are bytes of optimized code once linked, as binutils `size`
  # counts them
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_BUILD_TYPE STREQUAL "Release")
    add_test(NAME library_size
        COMMAND Python3::Interpreter -B
            ${CMAKE_CURRENT_SOURCE_DIR}/check_size.py $<TARGET_FILE:yogacore>
            ${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION})
    set_tests_properties(library_size PROPERTIES LABELS bench)
  endif()
endif()
