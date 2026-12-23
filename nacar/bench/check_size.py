#!/usr/bin/env python3
# Copyright (c) nacar contributors.
#
# This source code is licensed under the MIT license found in the
# LICENSE file in the root directory of this source tree.

"""Fails when the Release library's code is above its compiler's ceiling.

A flattened function that starts to take in a cold one shows here
(yoga/algorithm/Flatten.h). A compiler without a ceiling prints its size.

The library is linked first. Each object file of the archive holds its own copy
of the inline functions it calls, and the linker keeps one, so the archive
counts bytes that no program gets.

Usage: check_size.py <libyogacore.a> <compiler id> <compiler version>
"""

import os
import subprocess
import sys
import tempfile

# Bytes of code as binutils `size` counts them, with 3% of room. A change that
# raises one says in its commit which code needs the bytes
CEILINGS = {"GNU-13": 491299, "GNU-16": 504883, "Clang-23": 384239}

library, compiler, version = sys.argv[1:]
key = f"{compiler}-{version.split('.')[0]}"
with tempfile.TemporaryDirectory() as directory:
    linked = os.path.join(directory, "libyoga.so")
    whole = ["-Wl,--whole-archive", library, "-Wl,--no-whole-archive"]
    subprocess.run(
        ["c++", "-shared", "-Wl,--gc-sections", *whole, "-o", linked], check=True
    )
    output = subprocess.run(
        ["size", linked], capture_output=True, text=True, check=True
    ).stdout
text = int(output.splitlines()[-1].split()[0])
ceiling = CEILINGS.get(key)
print(f"{key}: {text} bytes of code, ceiling {ceiling or 'not recorded'}")
sys.exit(1 if ceiling and text > ceiling else 0)
