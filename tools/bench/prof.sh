#!/bin/bash
# prof.sh OUT MACHINE SCENARIO - a Hatari profile of one recorded session
#
# Plays SCENARIO as replay.sh does, at real speed, with the profiler on
# from its level's load to its end, and saves the profile to OUT, as
# tools/cutbench/prof.sh does for a scene; tools/cutbench/prof.py OUT
# reads it. Symbols come from
# build/flashbak.elf, so it profiles dist/FLASHBAK.TOS, the binary built
# with them: build first. The machines are machine.sh's.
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
rm -rf "$D"; mkdir -p "$D"
python3 tools/cutbench/syms.py build/flashbak.elf "$PWD/$D/SYM.txt"
cp -R dist/DATA dist/MUSIC "$D"/
[ -d dist/UNPACKED ] && cp -R dist/UNPACKED "$D"/
cp tmp/bench/scenarios/"$S"/*.SAV tmp/bench/scenarios/"$S"/REC01.DEM "$D"/
cp dist/FLASHBAK.TOS "$D"/
printf 'skip_intro=true\nlogging=true\nreplay=1\nmusic=false\n' > "$D"/RS.CFG
[ -n "${CFG:-}" ] && echo "$CFG" | tr ';' '\n' >> "$D"/RS.CFG
echo "profile save $OUT" > "$D"/save.ini
W="waitfile REPLAY.done $D/RS.LOG"
FF=off bench_start "prof_${M}_$S" "$D" REPLAY.done \
	"waitfile REminiscence $D/RS.LOG; fifo hatari-debug symbols $PWD/$D/SYM.txt $B_TEXT $B_TEXT $B_TEXT; fifo hatari-debug b pc = Game__ST_replayDone :once :trace :file $PWD/$D/save.ini; waitfile level.loaded $D/RS.LOG; fifo hatari-debug profile on; $W; $W; $W; sleep 3"
wait
grep -h 'REPLAY done' "$D"/RS.LOG
