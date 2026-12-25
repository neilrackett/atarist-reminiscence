#!/bin/bash
# prof.sh OUT MACHINE SCENE - a Hatari profile of one cutscene
#
# Plays SCENE as tools/cutbench/run.sh does (every frame drawn, no
# music unless CFG says otherwise), with the profiler on from the
# scene's start line in the log to the end of its first part, and saves
# the profile to OUT: each instruction run with its cost, and who called
# what, which tools/cutbench/prof.py OUT reads. It profiles
# dist/FLASHBAK.TOS, with the symbols built with it: build first.
#
#   CFG   extra RS.CFG lines, ;-separated
#   MEM   Hatari --memsize, as tools/bench/replay.sh takes it
set -u
OUT=$(cd "$(dirname "$1")" && pwd)/$(basename "$1"); M=$2; S=$3
REPO="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$REPO"
. tools/bench/machine.sh
bench_machine "$M" "${MEM:-4}"
D=tmp/cutbench/runs/prof_${M}_$S
PROG=dist/FLASHBAK.TOS bench_dir "$D" "frame_skip=false;music=false;cutscene=$S"
bench_profile "cbprof_${M}_$S" "$D" "$OUT" bench.done Cutscene__stStatsEnd Cutscene "CUT.[0-9A-F]*.f0:"
wait
grep -h "CUTSUM" "$D"/RS.LOG | head -1
