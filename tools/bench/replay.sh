#!/bin/bash
# replay.sh TAG MACHINE SCENARIO... - play recorded sessions back in Hatari
#
# A scenario is a directory holding a save (RS<level>_<slot>.SAV) and
# the recording made from it (REC01.DEM, written by record=1 in RS.CFG
# after a title Load). replay=1 plays it back with no pacing, so the
# log says what every frame cost on the emulated machine, and checks
# that the game ended where the recording did. Each run gets its own
# copy of the game as Hatari's C: drive, so scenarios run side by side;
# the log lands in tmp/bench/runs/TAG_MACHINE_SCENARIO/RS.LOG.
# tools/bench/machine.sh has the machines: st ste megaste tt falcon
# falconrgb.
#
#   PROG  the binary to run (default dist/FLASHBAK.TOS)
#   CFG   extra RS.CFG lines, ;-separated, e.g. "ab=16;replay_hash=true"
#   MEM   Hatari --memsize: 4 (default), 2560 for a 2.5MB machine, or on
#         a TT 2+4 for 2MB of ST-RAM and 4MB of TT-RAM
#   SCEN  where the scenarios live (default tmp/bench/scenarios)
#   UNP   the UNPACKED folder to give the game (default dist/UNPACKED),
#         or none
#
# Always cycle-exact. Compare two runs with tools/bench/compare.py. A
# Mega STE moves with code layout, so compare it inside one binary (ab=
# switches the optimisations off). On a TT or a Falcon a frame's time has
# Flip's wait for the blank in it, which the "Flip" figure is: compare
# the work, a frame's time less that.
set -u
TAG=$1; M=$2; shift 2
REPO="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$REPO"
PROG=${PROG:-dist/FLASHBAK.TOS}
SCEN=${SCEN:-tmp/bench/scenarios}
UNP=${UNP:-dist/UNPACKED}
RUNS=tmp/bench/runs
mkdir -p "$RUNS"
. tools/bench/machine.sh
bench_machine "$M" "${MEM:-4}"
for S in "$@"; do
	D="$RUNS/${TAG}_${M}_$S"
	rm -rf "$D"; mkdir -p "$D"
	cp -R dist/DATA dist/MUSIC "$D"/
	[ "$UNP" != none ] && [ -d "$UNP" ] && cp -R "$UNP" "$D"/UNPACKED
	[ -d dist/PALETTE ] && cp -R dist/PALETTE "$D"/
	cp "$SCEN/$S"/*.SAV "$SCEN/$S"/REC01.DEM "$D"/
	cp "$PROG" "$D"/FLASHBAK.TOS
	printf 'skip_intro=true\nlogging=true\nreplay=1\nmusic=false\n' > "$D"/RS.CFG
	[ -n "${CFG:-}" ] && echo "$CFG" | tr ';' '\n' >> "$D"/RS.CFG
	bench_start "rp_${TAG}_${M}_$S" "$D" REPLAY.done
done
wait
for S in "$@"; do
	L="$RUNS/${TAG}_${M}_$S/RS.LOG"
	printf "%-8s %-8s %s\n" "$S" "$M" "$(grep 'REPLAY push' "$L" | sed 's/REPLAY push: \(.*\)/\1 | /')$(grep 'REPLAY done' "$L" | sed 's/REPLAY done: //')"
done
