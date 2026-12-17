# Copyright (c) nacar contributors.
#
# This source code is licensed under the MIT license found in the
# LICENSE file in the root directory of this source tree.

add_executable(nacar_determinism determinism.c)
target_link_libraries(nacar_determinism yogacore)
