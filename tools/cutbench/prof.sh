#!/bin/bash
# prof.sh OUT MACHINE SCENE - a Hatari profile of one cutscene
#
# Plays SCENE as tools/cutbench/run.sh does (every frame drawn, no
# music unless CFG says otherwise), with the profiler on from the
# scene's start line in the log to the end of its first part, and saves
# the profile to OUT: each instruction run with its cost, and who called
# what, which tools/cutbench/prof.py OUT reads. Symbols come from
# build/flashbak.elf, so it profiles dist/FLASHBAK.TOS, the binary
# built with them: build first.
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
rm -rf "$D"; mkdir -p "$D"
SYM=$REPO/$D/SYM.txt
python3 tools/cutbench/syms.py build/flashbak.elf "$SYM"
cp -R dist/DATA "$D"/
[ -d dist/MUSIC ] && cp -R dist/MUSIC "$D"/
[ -d dist/UNPACKED ] && cp -R dist/UNPACKED "$D"/
cp dist/FLASHBAK.TOS "$D"/FLASHBAK.TOS
printf 'skip_intro=true\nlogging=true\nframe_skip=false\nmusic=false\ncutscene=%s\n' "$S" > "$D"/RS.CFG
[ -n "${CFG:-}" ] && echo "$CFG" | tr ';' '\n' >> "$D"/RS.CFG
# Symbols load at the program's first log line (they take a while). The
# profile is saved from a breakpoint, as Hatari has instructions to list
# only once its debugger has stopped the machine. At real speed: under
# fast-forward a short scene is over before the fifo has been read.
echo "profile save $OUT" > "$D"/save.ini
W="waitfile CUT.[0-9A-F]*.f0: $D/RS.LOG"
FF=off bench_start "cbprof_${M}_$S" "$D" bench.done \
	"waitfile REminiscence $D/RS.LOG; fifo hatari-debug symbols $SYM $B_TEXT $B_TEXT $B_TEXT; fifo hatari-debug b pc = Cutscene__stStatsEnd :once :trace :file $REPO/$D/save.ini; waitfile Cutscene $D/RS.LOG; fifo hatari-debug profile on; $W; $W; $W; sleep 3"
wait
grep -h "CUTSUM" "$D"/RS.LOG | head -1
