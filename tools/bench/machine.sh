# machine.sh - sourced by tools/bench and tools/cutbench: the machines
# they know, and how a run is started in Hatari
#
# bench_machine NAME [MEM] chooses the machine:
#   st, ste, megaste   TOS 2.06
#   tt                 TOS 3.06, 4MB of ST-RAM and no TT-RAM
#   falcon, falconrgb  TOS 4.04 on a VGA monitor, or on RGB as a PAL
#                      desktop had it
# MEM is Hatari's --memsize: 4 (the default), or 2560 for a 2.5MB
# machine. On a TT 2+4 is 2MB of ST-RAM and 4MB of TT-RAM.
#
# It leaves B_TEXT, where TOS puts the program's code, for a profile's
# symbols.
#
# bench_dir DIR LINES makes DIR a run's own copy of the game, Hatari's C:
# drive: the data, PROG (default dist/FLASHBAK.TOS), and an RS.CFG of
# LINES and then CFG's, both ;-separated. UNP is the UNPACKED folder to
# give it (default dist/UNPACKED), or none.
#
# bench_profile NAME DIR OUT DONE BREAK FROM UNTIL is bench_start with
# Hatari's profiler on from the log line FROM until the program reaches
# the function BREAK, where the profile is saved to OUT (UNTIL is the log
# line it writes there). At real speed: under fast-forward a short event
# is over before the fifo has been read. Symbols come from
# build/flashbak.elf, and load at the program's first log line, as they
# take a while. It is saved from a breakpoint because Hatari has
# instructions to list only once its debugger has stopped the machine.
#
# bench_start NAME DIR DONE [SCRIPT] boots DIR/FLASHBAK.TOS in the
# background and ends it once DONE is in DIR/RS.LOG. SCRIPT, run.sh
# commands, replaces the wait for DONE where a run needs more. At most
# MAXH (6) emulators run on this computer at once, everybody's counted:
# the rest wait their turn. Dozens side by side made it unusable, and
# emulated time does not move with the host's load. No window opens
# (SDL_VIDEODRIVER=dummy), where a key typed on the desktop could reach
# the game.
#
# Always cycle-exact.

export SDL_VIDEODRIVER=${SDL_VIDEODRIVER-dummy}
BENCH_LOCK=/tmp/hatari-bench.lock

bench_machine() {
	local mem=${2:-4}
	B_NAME=$1
	B_MACHINE=$1
	B_LATE=
	B_HOME=
	B_EXTRA="--cpu-exact on --compatible on"
	case $1 in
	st|ste|megaste)
		B_TOS="tmp/tos/TOS 2.06 - UK - Original.IMG"
		B_TEXT=0x149f2
		B_EXTRA="$B_EXTRA --memsize $mem" ;;
	tt)
		B_TOS="tmp/tos/TOS 3.06 - UK.rom"
		B_TEXT=TEXT
		B_HOME=1
		B_EXTRA="$B_EXTRA --data-cache on --mmu off --fpu 68882"
		case $mem in
		*+*) B_LATE="--memsize ${mem%+*} --ttram ${mem#*+} --addr24 off" ;;
		*) B_EXTRA="$B_EXTRA --memsize $mem --ttram 0" ;;
		esac ;;
	falcon|falconrgb)
		B_MACHINE=falcon
		B_TOS="tmp/tos/TOS 4.04 - UK.img"
		B_TEXT=0x1efe4
		B_HOME=1
		B_EXTRA="$B_EXTRA --data-cache on --fpu none --memsize $mem --monitor $([ "$1" = falcon ] && echo vga || echo rgb)" ;;
	*)
		echo "machine.sh: no machine $1 (st ste megaste tt falcon falconrgb)" >&2
		exit 2 ;;
	esac
}

bench_dir() {
	local d=$1 x unp=${UNP:-dist/UNPACKED}
	rm -rf "$d"; mkdir -p "$d"
	for x in DATA MUSIC PALETTE; do
		[ -d dist/$x ] && cp -R dist/$x "$d"/
	done
	[ "$unp" != none ] && [ -d "$unp" ] && cp -R "$unp" "$d"/UNPACKED
	cp "${PROG:-dist/FLASHBAK.TOS}" "$d"/FLASHBAK.TOS
	echo "skip_intro=true;logging=true;$2;${CFG:-}" | tr ';' '\n' > "$d"/RS.CFG
}

bench_profile() {
	local d=$PWD/$2 w="waitfile $7 $2/RS.LOG"
	python3 tools/cutbench/syms.py build/flashbak.elf "$d/SYM.txt"
	echo "profile save $3" > "$d/save.ini"
	FF=off bench_start "$1" "$2" "$4" \
		"waitfile REminiscence $2/RS.LOG; fifo hatari-debug symbols $d/SYM.txt $B_TEXT $B_TEXT $B_TEXT; fifo hatari-debug b pc = $5 :once :trace :file $d/save.ini; waitfile $6 $2/RS.LOG; fifo hatari-debug profile on; $w; $w; $w; sleep 3"
}

bench_emulators() {
	ps -axo command | grep -c 'MacOS/[Hh]atari --'
}

# this run's emulator, by the fifo run.sh names after it
bench_pid() {
	ps -axo pid,command | grep 'MacOS/[Hh]atari --' | grep "/fifo_$1 " | awk '{print $1}'
}

bench_start() {
	local name=$1 d=$2 done=$3 script=${4:-} home=$HOME i
	if [ -z "$script" ]; then
		# waitfile gives up after two minutes of the host's time
		for i in 1 2 3 4 5 6 7 8 9 10 11 12; do script="$script waitfile $done $d/RS.LOG;"; done
		script="$script sleep 1"
	fi
	if [ -n "$B_HOME" ]; then
		# a configuration of its own: a Falcon's desktop is in its NVRAM
		home=$PWD/$d/home
		mkdir -p "$home/Library/Application Support/Hatari"
		[ $B_MACHINE = falcon ] && python3 -I - "$home/Library/Application Support/Hatari/hatari.nvram" <<'PY'
import sys
n = [0] * 8 + [17, 46, 32, 1, 255, 0, 1, 42, 135] + [0] * 31
s = sum(n) & 0xFF
open(sys.argv[1], 'wb').write(bytes(n + [~s & 0xFF, s]))
PY
	fi
	# one at a time from the count to the emulator's start, or two
	# scripts that see five would both start a sixth
	until mkdir $BENCH_LOCK 2>/dev/null; do
		i=$(cat $BENCH_LOCK/pid 2>/dev/null)
		[ -n "$i" ] && ! kill -0 "$i" 2>/dev/null && rm -rf $BENCH_LOCK
		sleep 0.5
	done
	echo $$ > $BENCH_LOCK/pid
	while [ "$(bench_emulators)" -ge "${MAXH:-6}" ]; do sleep 1; done
	(
		HOME="$home" TOS="$B_TOS" EXTRA="$B_EXTRA" LATE="$B_LATE" MACHINE=$B_MACHINE \
			stdl/tests/hatari/run.sh "$name" "$d/FLASHBAK.TOS" 8 "$script" > "$d/run.txt" 2>&1 &
		run=$!
		# an emulator that has gone without finishing: say so, rather
		# than wait out the script
		sleep 10
		gone=0
		while kill -0 $run 2>/dev/null; do
			if [ -z "$(bench_pid "$name")" ] && ! grep -q "$done" "$d/RS.LOG" 2>/dev/null; then
				gone=$((gone + 1))
				if [ $gone -ge 5 ]; then
					echo "$name: the emulator ended before the run did" >&2
					pkill -P $run
					kill $run
					break
				fi
			else
				gone=0
			fi
			sleep 1
		done
	) &
	for i in $(seq 40); do
		[ -n "$(bench_pid "$name")" ] && break
		sleep 0.25
	done
	rm -rf $BENCH_LOCK
}
