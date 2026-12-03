#!/bin/bash
# porta's and amp's C (amps_dsp.h) on a computer: sim_amps.cpp's nineteen runs (porta at its corners, every amp
# voicing at a low and a high gain, with and without the cabinet) must print the kept hashes, the sound unchanged
# since amps 3; post_bounds_test.cpp holds the shortcuts of amps_post.s to the C over every input they can meet.
# The assembly is the same sound bit for bit: it was held to these hashes in a Blackfin simulator and, in the
# emulated firmware, block for block to the C (BUILDING.md).
# Run from anywhere:  amps/tests/check.sh     (needs clang++)
set -euo pipefail
T=$(cd "$(dirname "$0")" && pwd)
A=$(cd "$T/.." && pwd)
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
clang++ -std=c++11 -O1 -Wall -Wno-unused-function -DON_MAC -I "$A" "$T/sim_amps.cpp" -o "$W/sa"
want="425772293 2523794989 1124732845 1264494949 1307262717 2087978661 3283940301 3859935509 1242303189 838311501 2873113013 2056039829 851356741 4239106493 4053725749 3843414077 1039426629 2745740949 65932069"
got=$("$W/sa" | grep hash | sed 's/.*hash //' | tr '\n' ' ' | sed 's/ $//')
fail=0
[ "$got" = "$want" ] && echo "sound: the kept hashes, all 19 runs" || { echo "FAIL: the sound changed: $got"; fail=1; }
clang++ -std=c++11 -O2 -DON_MAC -I "$A" "$T/post_bounds_test.cpp" -o "$W/pb"
"$W/pb" > "$W/pb.txt" && echo "shortcuts: $(tail -1 "$W/pb.txt")" || { echo "FAIL: the shortcuts"; cat "$W/pb.txt"; fail=1; }
exit $fail
