#!/bin/sh
# Build the tools into digital/build/tools. usage: build.sh [target ...]
# targets: frames frames-stats sweep trace rollcheck plancost probe_rest probe_drop probe_check probe_ramp
set -e
T=$(cd "$(dirname "$0")" && pwd)
C=$T/../core
O=$T/../build/tools
mkdir -p "$O"
CC="${CC:-gcc} -std=gnu99 -O2 -I$C/include"
SRC=$(ls "$C"/src/*.c | grep -v '/main.c$')       # core without the game loop
ENGINE="$C/src/physics.c $C/src/collision.c $C/src/fp_math.c"
for t in ${@:-frames sweep trace rollcheck plancost probe_rest probe_drop probe_check probe_ramp}; do
    case $t in
    frames)       $CC "$T/frames.c" "$C"/src/*.c -lm -o "$O/frames" ;;
    frames-stats) python3 "$T/instrument.py" "$O/inst" tris
                  $CC -DTRI_STATS "$T/frames.c" "$O"/inst/*.c -lm -o "$O/frames-stats" ;;
    sweep)        $CC "$T/sweep.c" $SRC -lm -o "$O/sweep" ;;
    trace)        $CC "$T/trace.c" $SRC -lm -o "$O/trace" ;;
    rollcheck)    $CC "$T/rollcheck.c" $SRC -lm -o "$O/rollcheck" ;;
    plancost)     python3 "$T/instrument.py" "$O/plan" plan; rm -f "$O/plan/main.c"
                  $CC "$T/plancost.c" "$O"/plan/*.c -lm -o "$O/plancost" ;;
    probe_*)      $CC "$T/$t.c" $ENGINE -lm -o "$O/$t" ;;
    *) echo "unknown target $t"; exit 1 ;;
    esac
    echo "built $O/$t"
done
