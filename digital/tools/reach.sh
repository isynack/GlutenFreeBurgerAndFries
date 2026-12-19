#!/bin/sh
# Reachability: the whole check, as described in docs/reachability.md.
#   usage: reach.sh [levels=18] [seeds=100]
# Builds what it needs, then runs
#   1. test_course        the repo's own test: layout, ramps, children, tunnel walls, and a smaller sweep
#   2. sweep, 4 policies  good and worst-edge must never die. never-steer and reckless must always die.
#   3. plancost           what planning a platform costs
# Exits non-zero if anything is off.
set -e
LEVELS=${1:-18}
SEEDS=${2:-100}
T=$(cd "$(dirname "$0")" && pwd)
D=$T/..
"$T/build.sh" sweep plancost >/dev/null
cmake -S "$D" -B "$D/build/reach" -DCMAKE_BUILD_TYPE=Debug >/dev/null
cmake --build "$D/build/reach" --target test_course -j"$(nproc)" >/dev/null

echo "== 1. test_course"
"$D/build/reach/test_course"

echo "== 2. sweep: $SEEDS seeds x $LEVELS levels per policy"
OUT=$("$D/build/tools/sweep" "$LEVELS" "$SEEDS" 0 0 3 | grep '^mode')
echo "$OUT"
FAIL=0
# mode 0 good, 1 worst edge: no deaths, no fallback pads
for m in 0 1; do
    echo "$OUT" | grep "^mode $m: 0/" | grep -q ", 0 fallback pads" || { echo "FAIL: mode $m died or fell back"; FAIL=1; }
done
# mode 2 never steer, 3 reckless: every run must die, or the check proves nothing
for m in 2 3; do
    echo "$OUT" | grep "^mode $m: $SEEDS/$SEEDS " >/dev/null || { echo "FAIL: mode $m did not die every time"; FAIL=1; }
done

echo "== 3. planning cost"
"$D/build/tools/plancost"
[ $FAIL -eq 0 ] && echo "reachability: OK" || { echo "reachability: FAILED"; exit 1; }
