#!/usr/bin/env python3
# Copyright (c) nacar contributors.
#
# This source code is licensed under the MIT license found in the
# LICENSE file in the root directory of this source tree.

"""Fails when the Release library's code is above its compiler's ceiling.

A flattened function that starts to take in a cold one shows here
(yoga/algorithm/Flatten.h). A compiler without a ceiling prints its size.

Usage: check_size.py <libyogacore.a> <compiler id> <compiler version>
"""

import subprocess
import sys

# Bytes of code as binutils `size` counts them, with 3% of room. A change that
# raises one says in its commit which code needs the bytes
CEILINGS = {"GNU-13": 499715, "GNU-16": 529711, "Clang-23": 422311}

library, compiler, version = sys.argv[1:]
key = f"{compiler}-{version.split('.')[0]}"
output = subprocess.run(
    ["size", "-t", library], capture_output=True, text=True, check=True
).stdout
text = int(output.splitlines()[-1].split()[0])
ceiling = CEILINGS.get(key)
print(f"{key}: {text} bytes of code, ceiling {ceiling or 'not recorded'}")
sys.exit(1 if ceiling and text > ceiling else 0)
