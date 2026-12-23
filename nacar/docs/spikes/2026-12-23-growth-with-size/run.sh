#!/bin/bash
# Copyright (c) nacar contributors.
#
# This source code is licensed under the MIT license found in the
# LICENSE file in the root directory of this source tree.

# Usage: run.sh <growth binary> <results file> [scenario ...]
# One process per scenario and size. A line of the results is
#   <scenario> <step> <n> <user instructions> <user cycles>
# A size that fails or passes the time limit is written as such, and larger ones
# are left out.
bin=$1 out=$2
shift 2
[ $# -gt 0 ] || set -- $("$bin" list)
: >"$out"
# A scenario that runs out of memory aborts: no core file of that size
ulimit -c 0
ulimit -v 16000000
for scenario in "$@"; do
  for n in 250 1000 4000 16000; do
    if result=$(timeout 300 "$bin" "$scenario" "$n" 2>/dev/null); then
      echo "$result" | while read -r step size instructions cycles; do
        echo "$scenario $step $size $instructions $cycles"
      done >>"$out"
    else
      echo "$scenario failed $n $? 0" >>"$out"
      break
    fi
  done
done
echo done >>"$out"
