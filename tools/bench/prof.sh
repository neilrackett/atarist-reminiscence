#!/bin/bash
# prof.sh OUT MACHINE SCENARIO - a Hatari profile of one recorded session
#
# Plays SCENARIO as replay.sh does, at real speed, with the profiler on
# from its level's load to its end, and saves the profile to OUT, as
# tools/cutbench/prof.sh does for a scene; tools/cutbench/prof.py OUT
# reads it. It profiles dist/FLASHBAK.TOS, with the symbols built with
# it: build first. The machines are machine.sh's.
#
#   CFG   extra RS.CFG lines, ;-separated
#   MEM   Hatari --memsize, as replay.sh takes it
set -u
OUT=$(cd "$(dirname "$1")" && pwd)/$(basename "$1"); M=$2; S=$3
REPO="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$REPO"
. tools/bench/machine.sh
bench_machine "$M" "${MEM:-4}"
D=tmp/bench/runs/prof_${M}_$S
PROG=dist/FLASHBAK.TOS bench_dir "$D" "replay=1;music=false"
cp tmp/bench/scenarios/"$S"/*.SAV tmp/bench/scenarios/"$S"/REC01.DEM "$D"/
bench_profile "prof_${M}_$S" "$D" "$OUT" REPLAY.done Game__ST_replayDone level.loaded REPLAY.done
wait
grep -h 'REPLAY done' "$D"/RS.LOG
