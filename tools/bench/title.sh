#!/bin/bash
# title.sh TAG MACHINE - what the replays and cutbench never show
#
# From a cold start: the splash, the title as it opens and once it is
# up, Options, back, Start's list and level 1 from it, with a picture of
# each in tmp/bench/runs/TAG_MACHINE_title/shots/. With replay_hash=true
# the game checks each page against its layer as well (RS.LOG).
#
#   PROG  the binary (default dist/FLASHBAK.TOS)
#   CFG   extra RS.CFG lines, ;-separated
#   MEM   as replay.sh takes it
set -u
TAG=$1; M=$2
REPO="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$REPO"
. tools/bench/machine.sh
bench_machine "$M" "${MEM:-4}"
NAME=title_${TAG}_$M
D=tmp/bench/runs/${TAG}_${M}_title
SHOTS=stdl/tests/hatari/out/shots_$NAME
rm -rf "$D" "$SHOTS"; mkdir -p "$D"
cp -R dist/DATA "$D"/
[ -d dist/MUSIC ] && cp -R dist/MUSIC "$D"/
[ -d dist/UNPACKED ] && cp -R dist/UNPACKED "$D"/
cp "${PROG:-dist/FLASHBAK.TOS}" "$D"/FLASHBAK.TOS
printf 'skip_intro=true\nlogging=true\nmusic=false\n' > "$D"/RS.CFG
[ -n "${CFG:-}" ] && echo "$CFG" | tr ';' '\n' >> "$D"/RS.CFG
# scancodes: 0x50 down, 0x48 up, 0x1C return, 0x01 escape
KEYS="key 0x50; sleep 1; key 0x50; sleep 1; key 0x1C; sleep 2; shot; key 0x01; sleep 1"
KEYS="$KEYS; key 0x48; sleep 1; key 0x48; sleep 1; key 0x1C; sleep 1; shot; key 0x1C"
FF=off bench_start "$NAME" "$D" level.loaded \
	"waitfile Machine: $D/RS.LOG; sleep 1; shot; waitfile Title.screen $D/RS.LOG; sleep 0.3; shot; sleep 0.4; shot; sleep 4; shot; $KEYS; waitfile level.loaded $D/RS.LOG; sleep 6; shot; sleep 1"
wait
mv "$SHOTS" "$D"/shots
ls "$D"/shots
