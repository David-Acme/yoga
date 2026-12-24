# Copyright (c) nacar contributors.
#
# This source code is licensed under the MIT license found in the
# LICENSE file in the root directory of this source tree.

add_executable(nacar_determinism determinism.c)
target_link_libraries(nacar_determinism yogacore)

# The checks that keep the guarantee: ctest -L determinism from the top of the
# build tree.
find_package(Python3 REQUIRED COMPONENTS Interpreter)

add_test(NAME determinism_hash
    COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/check.py hash
        $<TARGET_FILE:nacar_determinism>
        ${CMAKE_CURRENT_SOURCE_DIR}/expected-sha256.txt)
set_tests_properties(determinism_hash PROPERTIES LABELS determinism)

# Visual Studio generators write no compile_commands.json.
if(CMAKE_GENERATOR MATCHES "Ninja|Makefiles")
  add_test(NAME determinism_fp_contract
      COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/check.py flags
          ${CMAKE_BINARY_DIR}/compile_commands.json ${CMAKE_SOURCE_DIR})
  set_tests_properties(determinism_fp_contract PROPERTIES LABELS determinism)
endif()
