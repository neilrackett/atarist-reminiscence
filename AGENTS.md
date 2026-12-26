# Working on Flashback for the Atari ST

This repository is REminiscence (Gregory Montoir's Flashback engine,
0.5.6) ported to the Atari ST, STE and Mega STE through STDL
(`stdl/`, a submodule with its own `AGENTS.md`). This file is for
anyone changing the port: how to build it, the rules the machine sets,
how a change is shown to be right, and what is known about where the
time goes. For playing it, see `README.md`; for the tools, `tools/README.md`.
`web/` is RExtract, the page that turns a player's Amiga disks into
`DATA\`, `MUSIC\` and `UNPACKED\` (TypeScript and Vite, GPL-3.0-or-later,
its own `web/README.md`), published as this repository's GitHub Pages
site, `labs.neilrackett.com/atarist-reminiscence/`. It was the
`web-rextract` repository until November 2026, whose address redirects
there.

## Finding your way

Most of `src/` is upstream's engine, changed in place under
`#ifdef ATARIST` where the Atari needs something else. One program runs
on every machine: on a TT or a Falcon it draws the same planar picture
with two planes more and shows it on a screen of its own (`g_deep`, "A TT
or a Falcon" at the end). The port's own files:

| File | What it is |
|---|---|
| `entry_atari.cpp` | where the program starts, ahead of mintlib: clears the BSS |
| `main_atari.cpp` | `main`: reads `RS.CFG` into `g_options`, finds the data |
| `systemstub_atari.cpp`, `.h` | the platform layer every machine shares, on STDL: keys, joystick and pads, the clock, the logical palette, the machine set-up and its log lines, which of the two screens it gets (`SystemStub_Atari_create`), and what the game asks of either (`g_screen`) |
| `systemstub_stdl.cpp` | an ST's screen on top of it: screen modes and borders, the colours to the registers, the copy of the layer to the screen (`copyRectPlanar`) |
| `systemstub_deep.cpp` | a TT's or a Falcon's: STDL's responsive screen, 320x240 in 8 planes, its pages and what each owes, the 64 registers the picture uses |
| `deep_st.cpp`, `.h` | the two bank planes of a layer on those machines: a twin of each of the ST's drawing kernels, and the ones that draw all six planes in a pass. Compiled for the 68020 |
| `st_palette.cpp`, `.h` | the ST's 16 colours from the engine's 256: the quantiser, the map from logical colours to slots, the fade that rides on it, the cutscene lock, custom palettes' slots |
| `video_st.cpp`, `video_st.h` | the planar layer the engine draws into (4 planes plus a priority plane, 256x224), its drawing primitives, room tiles and SGD backgrounds, perf counters |
| `segcache_st.h` | the cutscene polygon cache's records, which `video_st.cpp`'s assembler and `deep_st.cpp` both draw from |
| `pagetrack.cpp`, `.h` | cutscene page tracking: the band of rows a scene draws in, and a box per page around what differs from the background, so copies and pushes move only that |
| `spritecache_st.cpp` | gameplay sprites baked to planar once and kept in a RAM-sized ring |
| `displaylist_st.cpp`, `.h` | a frame's draws written down, compared with the last frame's, only what changed redrawn |
| `nr_logo.c`, `.h` | the start-up logo, typing itself in while the global sprites load (`ST_splash`): drawn once, then colours alone, from TOS's vertical blank queue. Made to be copied into other games as it is, so nothing of this one, or of STDL, goes in it |
| `palette_st.cpp` | custom palettes (`PALETTE\`, `palette_custom=true`) |
| `ym_sfx_st.cpp` | sound effects on the YM for an ST with no DMA sound |
| `st_stubs.cpp` | empty stand-ins for the engine's other platforms, so their code is not linked |

Also changed for the ST, among others: `game.cpp` (the title menu with
Start and Options, the 30Hz deadline pacing in `updateTiming`, record and
replay, the save format), `cutscene.cpp` (the frame skipper, shapes as
sprites and their bakes, the per-frame stats and the `cutscene=` bench;
its polygons and ellipses come from the cache in `video_st.cpp`, kept
as each row's span (`polySpans`, upstream's own rows) and drawn by asm
span cores, `segWalk` walking a shape's primitives), `graphics.cpp` (shadow fills and the ellipse
spans the cache keeps), `resource.cpp` (`UNPACKED\`, the bank arena, resident monster
sprites), `video.cpp` (the room decode, the room cache, the block restore
and the frame begin and end), `mixer.cpp` and `mod_player.cpp` (ProTracker
modules on an STE's DMA sound through STDL's player, `STDL_Module`,
YM streams from
`MUSIC\*.STM` on a plain ST). `docs/configuration.md` lists the `RS.CFG`
options a player sees; the hidden ones (`record=`, `replay=`, `ab=`...)
are in `src/intern.h`.

## Setting up

- **Game data** comes from the player's own Amiga disks and never goes in
  git. `tools/extract-data.sh disks/*.ipf` (see `tools/README.md`) or
  RExtract (`web/`, `labs.neilrackett.com/atarist-reminiscence`) fill
  `dist/DATA\`;
  `tools/make-music.sh` makes `dist/MUSIC\` and
  `tools/make-unpacked.py` `dist/UNPACKED\`. Neil's ADFs are in
  `tools/adf/`.
- **Hatari** with cycle-exact emulation, and TOS images in `tmp/tos/`
  (not in git): the bench boots `TOS 2.06 - UK - Original.IMG`.
- **The bench scenarios** (`tmp/bench/scenarios/`) are recorded from
  Neil's data, so a fresh clone has none: record some
  (`tools/README.md`, "Recording"), then make the reference run before
  using `verify.sh`.

## Build

```
STCMD_NO_TTY=1 stcmd make        # non-interactive shells (agents, CI)
stcmd make                        # interactive terminal
```

m68k-atari-mint-gcc 4.6.4 in a container
([atarist-toolkit-docker](https://github.com/sidecartridge/atarist-toolkit-docker)),
C++98. It produces `dist/FLASHBAK.TOS` and `build/flashbak.elf` (with
symbols), for every machine: `deep_st.cpp` and `systemstub_deep.cpp` are
compiled for the 68020 and linked last, so that where both kinds of
object have a copy of an inline function an ST gets the 68000's. Check
the `.TOS`'s time after a build: a filtered log has hidden
a link error before, and the old binary was tested. The container only
sees this directory, so copy anything you want `m68k-atari-mint-objdump`
to read (an ELF from elsewhere) into `tmp/` first.

**STDL** is the `stdl/` submodule, a library with its own repository,
releases and `AGENTS.md`; the Makefile builds `stdl/libstdl.a` from it.
Never change it from here: a library change is made there and released,
and the port moves to it in a commit of its own ("STDL v1.15.3: ..."),
measured like any other change. A release is an annotated `v*` tag on
STDL's `main`: its workflow rebuilds the rolling `latest` release's
files, and the port pins the submodule to the tag and builds the
library itself. What its versions have meant here:
- v1.23.0 renamed the joystick calls (`STDL_JoystickKeyBind`,
  `STDL_PadRumble(0, ...)`: the stdl skill's "Moving to a newer STDL"),
  and its check for a blit onto its own memory ran for every sprite this
  game draws, from a borrowed view of the sprite cache onto a borrowed
  layer: play 1.6% slower on a plain ST until v1.23.2 asked first whether
  the two surfaces' bytes meet.
- v1.23.3 decides DMA sound from the `_SND` cookie alone, so an ST whose
  cookie says it has DMA sound (an emulator of it) gets the modules:
  `Mixer` asks `STDL_OpenVoices` and plays on the YM only when it fails.
- v1.30.0 writes a line at start-up saying whose library it is
  (`STDL_UseBanner`), before the game's splash.
- v1.42.2 has a mixer that passes over voices playing nothing (3.8% less
  work in an STE's cutscenes with music) and sets a Falcon on RGB to
  lines of 320 pixels, where they were 384. Its module player and its
  staged colours are the port's since then ("STDL's player, staged
  colours", below).
- v1.43.0 has what that player lacked for this game, a tempo set from
  the program, and lets a sound effect borrow a module's voice, which
  nothing here does.
- v1.44.0 has `STDL_RESPONSIVE_PIXELS`, a TT's and a Falcon's screen
  without the library's drawing for it: 21.6K less program on every
  machine.

`git -C stdl fetch --tags` exits
non-zero once `latest` has moved ("would clobber"); add `--force`. A
tag alone does not rebuild the library here, so the start-up line keeps
the old version until `stcmd make -C stdl libstdl.a` has run. To
measure a library change before its release, copy the changed files
into `stdl/` for one build and put them back with `git -C stdl
checkout --`. STDL's code, docs, commits and tags never name this game:
"one port".

The desktop SDL build shares most of the engine and CI does not build it,
so build it by hand after touching shared files: the sources in
`Makefile.sdl` with its flags minus `-DUSE_STB_VORBIS` (on a Mac, add
`-I/opt/homebrew/include` and `-L/opt/homebrew/lib` for libmodplug).

## Rules the machine sets

- **Atari-only code sits under `#ifdef ATARIST`**, and every other path
  keeps upstream's behaviour exactly; a fix to the shared engine that
  every build gets goes in `CHANGES.txt`. Options the ST adds default to
  0 on the desktop, so a check like `replay < 0` needs its own `#ifdef`.
- **What draws in a layer has a twin for a TT and a Falcon** (`g_deepDraw`,
  `deep_st.cpp`): a new kernel that writes the four planes without one
  leaves the pixel's bank as it was, right on an ST and in another
  palette's colour there. Run `MACHINE=tt tools/bench/verify.sh` too.
- **The ST reads the Amiga data only** (`DATA\`, plus the optional
  `MUSIC\`, `UNPACKED\` and `PALETTE\` beside it); `detectVersion` in
  `main_atari.cpp` accepts nothing else.
- **gcc 4.6 on a 68000**:
  - a 32-bit multiply, divide or `%` is a library call (`__mulsi3`): keep
    them out of anything run per sprite, per tile or per object. Two
    `uint8_t` fields multiplied as ints are one; `STDL_MulU16` from
    `stdl/stdl_math.h` is the 16-bit instruction;
  - a pointer difference over a struct whose size is not a power of two
    divides; the hot tables are parallel arrays for that reason;
  - shifts by more than 8 take a count in a register, twice the cycles
    (16 is a free `swap`);
  - `(d8,An,Xn)` has an 8-bit displacement, a.out alignment is 2 at
    most, and gcc does not unswitch loops or always keep a value whose
    address is taken in a register - measure what you restructure;
  - `-fno-strict-aliasing` is on.
  Check `m68k-atari-mint-objdump -dr build/<file>.o` for `jsr` to
  `__mulsi3`/`__divsi3` in hot code.
- **Assembly kernels have C twins** under `#ifdef __m68k__`
  (`video_st.cpp`, `spritecache_st.cpp`); a source-only change to one
  (a macro, a reordering) is checked by comparing the object's
  disassembly before and after.
- **The game clears its own BSS.** It starts in `__st_entry`
  (`entry_atari.cpp`, named by `-Wl,-e` in the Makefile), which zeroes
  the BSS and then runs mintlib's crt0. ACSI2STM's GemDrive loader stops
  clearing after 130,560 bytes (one 255-sector DMA run) of the 158K, so
  a second run from a GemDrive drive started on the first run's
  leftovers and bombed. `tools/gemdrive/run.sh` re-creates that in Hatari.
- **Low memory is supervisor-only.** `phystop` and friends are read once
  at start-up (`ATARIST_ramK()`); the `Resource` constructor runs before
  supervisor mode, so it asks GEMDOS (`ST_freeK()`).
- **RAM.** 2.5MB is the minimum; 4MB machines get more: a 384K bank arena
  (where 2MB is free at start-up), room data from `UNPACKED\` and a bigger
  room tile cache (`ATARIST_ramK() >= kSTResidentRamK`, 3.5MB). Big caches
  come from GEMDOS and go back at a level load (`ST_releaseRamCaches`), or
  at a cutscene's end (`cutAlloc`), so nothing long-lived sits between one
  level's data and the next. The C heap keeps what it has taken from TOS
  for good: a scene's caches came from there until December 2026, and a
  4MB ST went from the title into level 1 with 224K less. A small block
  allocated after a big one does the same harm, as the largest free block
  is all a cache can have; a cutscene's statistics are allocated before
  its caches for that. The sprite ring gives up the room cache's slots
  rather than go under 384K (160K on a TT or a Falcon, which bake no
  shifted copies): with 1,000K left by its drivers a Mega STE played the
  replays 1.4% faster with a 400K ring and three rooms than with 512K and
  fewer. Real
  hardware has less free than Hatari by whatever is resident: about 70K
  for a hard disk driver alone, but 550K on a 4MB Mega STE with a network
  stack, a pad driver and accessories loaded (October 2026), which cost
  the room cache its slots and a room revisit 245ms instead of 60.
- **Comments say why**, with the number that decided it.

## Testing

Everything runs in Hatari, always cycle-exact
(`EXTRA="--cpu-exact on --compatible on"`), through
`stdl/tests/hatari/run.sh` (its header documents the commands). A 2.5MB
machine is `--memsize 2560`: `2.5` there means 2MB. Neil tests on
hardware (a 4MB Mega STE, and a TT with 2MB of ST-RAM and 4MB of TT-RAM)
before anything is released.

**A change must draw exactly what the reference draws, and the game must
end every replay where its recording did.** The bench replays
(`tools/bench/`, documented in `tools/README.md`) are ten recorded
sessions in `tmp/bench/scenarios/` - fights, the inventory, every level's
start - made from Neil's game data, so not in git. One command checks a
build:

```
tools/bench/verify.sh TAG [PREV]
```

It hashes every frame against the reference run `refh` (no bakes and no
display list, `ab=24`), checks each replay's ending, checks after every
frame that the screen shows the layer ("REPLAY screen" in the log: a
hash of the layer cannot see a box the push left out), times the build
against run `PREV`, and lists the time each room took to enter. Quote the
total over all scenarios: code layout alone moves one scenario 1-3%. A
Mega STE's times move with layout through its cache, so compare features
inside one binary with `ab=` (the `kAb*` bits in `src/intern.h` switch
each optimisation off). Run a change that touches memory sizing on 2.5MB
as well (`MEM=2560`), and one that touches the restore or the display
list with `CFG="ab=16;replay_hash=true"` too.

**Cutscenes have their own bench, `tools/cutbench/`.** The hidden
`cutscene=N` option (hex as `0x34`) plays one scene and quits, and with
`logging=true` the log carries a `CUT` line per eight frames and a
`CUTSUM` line per scene part (`Cutscene::stStatsEnd`), giving:
- frames shown, and the longest run not shown;
- work p50/p95/max against the budget;
- the push and the restore;
- shapes drawn as sprites, and why the rest were refused.

The tools:
- `tools/cutbench/run.sh TAG MACHINE SCENE...` plays scenes side by side,
  with the player's defaults (music on, frame skipping on) unless `CFG`
  says otherwise. Use `CFG="frame_skip=false;music=false"` for the work a
  scene takes.
- `tools/cutbench/summarise.py TAG [TAG...]` tabulates the runs, and
  `worksum.py MACHINE TAG...` totals their work per scene: quote the
  total work for a code change. Frames shown is what a player sees, but
  it moves with timing alone, and idle bakes follow spare time.
- `tools/cutbench/verify.sh TAG [REF]` hashes every drawn frame
  (`CUTHASH.BIN`), and the colours it was shown in (`CUTPAL.BIN`), over
  the intro, every level opening, a mid-level scene and the credits. It
  compares them with run `REF`, by default `cref`, made in December 2026
  from the first build with upstream's edges ("Upstream's edges",
  below): a cutscene change must match frame for frame. The one before
  it, `cref42`, has r30's pixels, which every release to
  v0.5.6-atarist.42 drew. After every
  push the run also compares the screen with the page it came from, and
  its `CUTSCREEN` lines must say they agreed. The `cutscene=` option
  sets the text's colours as the game has them, before every scene but
  the logos and the intro (November 2026): until then the credits and
  captions were black, and the ST locked each scene's colours without
  the text's, so the seven others' references were made again then,
  from a build that matched r30 on the old start frame for frame (the
  old ones are `cref30`).
- `tools/cutbench/prof.sh OUT MACHINE SCENE` profiles one scene, and
  `prof.py` reads the profile.

The `kAbCut*` bits switch each cutscene cache and change off inside one
binary. A mixer change is measured on `ste` with
`CFG="frame_skip=false;music=true"`: the gameplay replays hardly play
music.

**Test a check before trusting it.** The cutscene frame hash used to
rotate five bits a long and XOR: a row is 32 longs, so every row folded
in alike, and a shape drawn a row too high over a plain background
hashed the same. It is h * 33 + each long now, and `cref` was made again
from r30 itself. The replays' layer hash was the same rotate until
December 2026; both are `ST_hashLongs` now, so the replays have a
reference of their own for it, `refh`, made from the code before that
change (`ref` is the old hash's). A character drawn a row low fails it.
A TT's and a Falcon's references were made again with the start-up logo:
a replay's first frame is hashed with the colours put up before it,
which were the old splash's. Break the code on purpose (draw a row low,
flip a bit of a copy) and see the check fail before relying on it. The
screen checks were tried that way: a push one row short, in cutscenes
and in play, left every frame hash the same and failed both (301 of the
intro's 353 pushes, 600 of l1r26's frames).

**Profiling.** Load symbols made from `build/flashbak.elf`
(`m68k-atari-mint-nm -n -C`, `::` turned into `__`, only `T`/`t`/`W`
lines kept) at TEXT `0x149f2` (TOS 2.06, as run.sh boots it), turn
`profile on` from the fifo, and print `profile cycles N` at a breakpoint
(`b pc = Game__ST_replayDone :once :file cmds.ini`). Bracket a short event
with fast-forward off (`FF=off`), or the emulator is past it before the
fifo is read. In the profile's listing, `== $address` is worked out from
the registers when it was printed, not when the instruction ran. Code
reached by a `jmp` counts towards the function that called, so the span
cores' rows show as `sp_go`; asm labels are symbols of their own, so a
variant table's time spreads over many small entries. A C function's
exclusive time is not what rewriting it saves: the C around a new
polygon's record came to 4.3K cycles by the profile, and doing that work
in one pass instead gained 0.1%.

**UNPACKED\\** is written by `tools/make-unpacked.py` and by RExtract
(`web/src/core/unpacked.ts`); the two must agree byte for byte, and a
change to one goes in the same commit as the other. RExtract's tests
compare them over the real disks with `REXTRACT_FIXTURES` (see
`web/README.md`; `tools/adf/` holds the disks under the names they
want). In `web/`, `pnpm run typecheck` and `pnpm test` are safe; do not
run `pnpm run build` there, or touch a dev server on port 5173: those
are Neil's.

**Traps that have each cost time:**

- In zsh an unquoted `$LIST` stays one word: run scenario lists through
  `bash -c`, or the scripts get one long scenario name.
- Hatari's `--memsize 2.5` means 2MB (whole MiB, or KiB): 2.5MB is
  `2560`. 2MB is not supported, so a failure there is not a bug.
- Never boot TOS 1.02 through run.sh.
- Two builds in the same minute show the same time on the `.TOS`: compare
  the files, not the listing. A `make` straight after an edit in the same
  second can skip the rebuild (STDL's host tests did): delete the
  target.
- `git checkout -- FILE` to undo an experiment also drops every other
  uncommitted change in that file: revert experiments by hand, or commit
  first.
- An ST rounds each instruction's cycles up to a multiple of four on the
  bus (a 14-cycle `move.b` costs 16): count asm that way.
- The data is too big for a floppy: the game always runs from a hard
  disk, so floppy timing never matters.

## Shipping

- Neil reviews before anything is committed or pushed; commits carry no
  `Co-Authored-By` trailer, and their messages say what changed and why,
  with the measurement.
- **Anything that lands on `main` is a release**: `release.yml` builds
  it, tags the next `v0.5.6-atarist.N`, moves the `latest` tag and
  replaces the files on the `latest` release (pushes touching only
  Markdown, `CHANGES.txt` or `web/` are skipped). So work happens on a
  branch, and reaches `main` only after Neil's hardware test. `pr.yml`
  only builds.
- **`web/` deploys on its own**: a push to `main` that touches it runs
  `web.yml`, which typechecks, tests and builds RExtract and deploys it
  to Pages, and tags nothing. A change to the page alone needs no
  hardware test, but goes through a branch and Neil's review like the
  rest; `web.yml` checks a pull request that touches `web/`, and
  `pr.yml` skips one that touches nothing else.
- `CHANGES.txt` lists the changes to the shared engine that every build
  gets; Atari-only work is not listed there.
- Some things are left out of the player's docs on purpose: the hidden
  `RS.CFG` options, and the overscan modes' RAM gate (`kOverscanMinK`,
  2.5MB).
- `gh` against these repositories needs `-R owner/repo`.

## Settled, parked and closed

Investigations that ended, so nobody starts them again without a reason:

- **The STE's audio click: closed.** Two STDL bugs fixed (v1.8.2); the
  rare click left is the hardware's own baseline. Do not hunt it again.
- **Overscan on hardware: parked.** The default screen is Fit (no border
  open); the border modes stay as options.
- **Double buffering: parked**, to be looked at with an STDL bump; measure
  the copy pass before starting.
- **Pacing**: the 30Hz deadline pacing shipped (about 30 game steps a
  second on every machine); locking a Mega STE to 60Hz is deferred.
- **A mono (SM124) build: parked**; neither prototype made a seamless
  mono picture at colour speed on every machine.
- **A TT and Falcon build of its own: replaced** (December 2026).
  `FBACK030.TOS`, upstream's chunky drawing in 256 colours through STDL's
  SDL2 add-on, was released from November 2026 to v0.5.6-atarist.41 and
  played well on Neil's TT; an experimental one drew the same on an ST.
  `git show v0.5.6-atarist.41:AGENTS.md` has their notes, and the last
  section here what took their place.
- **2MB machines: dropped** (2.5MB minimum since September 2026). Real
  hardware has less free than Hatari, by 70K or a lot more depending on
  what is resident (see "RAM" above).
- **Pre-rendered cutscenes: not wanted** (Neil, October 2026). Cutscenes
  get faster through the code, with 4MB-only caches and precomputed
  `UNPACKED\` data as boosters where code is not enough.
- **A retained draw list for cutscenes** (redraw only what changed): not
  built. 36-61% of a talky scene's shapes repeat, but in frames already
  on time; the frames that drop are rotating or zooming shapes and
  polygons seen for the first time.
- **An FPU (SFP-004) for cutscenes: no use.** The polygon path is
  integer, and the coprocessor's register protocol costs more than the
  `muls.w` it would replace.

## Where the time goes, and what is left

Measured over the bench replays in October 2026 (r29 plus the
busy-rooms round): they run at 23-55ms a frame on a plain ST and 15-38ms
on a Mega STE, over 40% faster than r29. Death Tower, by share of a
frame on a plain ST: game logic about 27%, the sprite path (bakes, the
display list, STDL's blits) about 32%, the copy to the screen about 5%,
restoring blocks about 5.5%.

**The December 2026 round** took another 10.4% off a plain ST
(321,840ms to 288,505 over the ten replays, 20-51ms a frame) and
9.6% (212,455ms to 192,135) off a Mega STE, every frame as before:
- What one build needs is decided when it is compiled:
  `Resource::_type` and `_bigEndianData` are constants under `ATARIST`,
  and what draws or loads the DOS, PC-98, Mega Drive and Mac data is
  `#ifndef ATARIST`. With the C++ runtime's unwinder and demangler left
  out (`operator new` and `delete` and `__cxa_pure_virtual` of our own,
  in `systemstub_atari.cpp`), `FLASHBAK.TOS` went from 580,735 bytes to
  503,397 and `FBACK030.TOS` from 498,674 to 427,569. Speed: 2.9%.
- `Game` and `Resource` keep their big arrays last, so that what play
  reads is within the 32K a `(d16,An)` reaches from `this`; `pge_process`
  is inlined into its loop, which walks the live objects by a bit each
  (`pge_processLive`); collision slots are found by a hash of their
  position (`_col_slotHead`); the ANI words are read as words, since an
  even address is checked at the load; the bakes' trim scans are written
  for 16 and 32 pixels, and a shifted copy is made two planes a long.
  Together 7.2%. gcc's own rotate by 16 is 40 cycles: `swap32` is the
  4-cycle `swap`.
- A sprite asks `ST_prioBlocks` whether any of its blocks can hold
  scenery in front of it before it looks at the priority plane, from a
  map of the room's made a band at a time as it is asked for; and a
  drawn sprite's display-list entry is made in 16-bit arithmetic. 0.4%.
  A build that also looked at the plane found no block the map had
  missed, over the ten replays.
- About 160K more is free at a level's load on a 4MB machine (1,611K to
  1,770K), and BSS is 12.7K less. The title's 70K buffer is taken only
  while a 320-wide picture is up.
- **gcc 13.3 -O2, tried:** 2.1% faster on a plain ST, no faster on the
  030 build, 57K more library code. Not adopted.

**STDL's player, staged colours** (December 2026, after that round; both
change what is heard and seen, not the pixels: every replay and every
bench cutscene drew what the references draw):
- **The modules play through `STDL_Module`**, upstream's sequencer left
  to the desktop build. Against libmodplug over the game's 21 modules,
  7.4% of the old one's ticks sounded clearly different and 1.3% of
  STDL's (it has the pattern delay, starts samples on the right rows,
  and its vibrato is ProTracker's); STDL's was the closer on 20 of the
  21. As loud as before. Cutscenes with music took 1.0-1.7% less work on
  an STE; 0x40, 1.5s of work, 3% more.
  - Six scenes have a tempo of their own, set with `STDL_TempoModule`
    as the module starts (STDL v1.43.0, written for this; until then it
    went into the module's first row as an `Fxx`).
  - No sound effect starts while a module plays, in this game; one still
    ringing as a scene opens is cut by the fourth channel's first note.
- **The credits' module plays to their end.** They ask for track 1009,
  a digital soundtrack the Amiga has not got, 40 seconds in, and on an
  STE that stopped the module: silence to the end, five minutes.
  `playMusic` now ignores a number that is no track. The credits never
  skip a frame, so with the music's mixing they last 381s on an STE,
  where they took 321.
- **The colours are staged** (`STDL_StagePalette`): written first thing
  in the next VBL's blanking, where they had gone in wherever the beam
  was. By Hatari's trace of the colour registers, over the frames of
  three cutscenes in which a colour changed, the change fell inside the
  picture in 153 of 249 on an ST and 187 of 227 on an STE, a split
  across it for that frame; none do now. A page with new colours
  stages them and waits for the VBL, border or not, so the two paths in
  `copyRectPlanar` are one. A recording of a level's start, frame by
  frame, had no picture in another's colours. It costs 0.1% (a VBL slot).

Each of these was measured and left for later:

1. **Game logic, about 17% of a Death Tower frame in two functions**:
   `pge_process` 12% (with `pge_execute`, `pge_setupAnim` and
   `pge_setupOtherPieges` inlined into it, its only caller: -3.5% of a
   frame) and `col_preparePiegeState` 5% (with `col_getGridPos` inlined:
   -1%), before the December round. What is left there is upstream's
   interpreter itself: each object rule's opcodes are called through
   member-function pointers, an `ObjectOpcodeArgs` on the stack each,
   and the opcode handlers cannot be inlined through that table. Turning
   the table into plain functions, or the commonest opcodes into a
   switch, is the next step and a bigger one. Single-caller helpers in
   hot loops are worth inlining first (`prepareAnimsHelper` and
   `drawAnimBuffer` have several callers, so inlining them copies them);
   the replays' end states catch any change in behaviour.
2. **A level's first room** takes 1.1-2.1s on a plain ST; a level's later
   rooms 0.4-0.95s, a room seen before about 65ms. In the first: the
   palette merge (`STPalette::quantiseClusters`) about 600ms
   (it remembers its last four merges, so only new palettes pay), and on
   level 1 placing the SGD background (`ST_amigaPlaceCov` and its
   packing) about 300ms.
3. **Bake set-up**: the scans that trim a decoded frame (an OR of its
   planes per row and per column) before `bakeUnitsAsm`, 1-2% of a fight
   frame; most of what is left in the sprite path is bakes, about one
   draw in five.
4. **The pre-shifted copy's lookup**: a sprite off a 16-pixel boundary
   looks its shifted copy up again on every draw. `findRec` is inline and
   cheap since October 2026 (the sprite lookup as a whole went 0.9%
   faster), so this is small now; a pointer from the base bake, checked
   against a per-segment flush count, would skip it.
5. **BSS every machine pays** (2.5MB machines feel it), 149K: the
   display list 10K (`kDlMax` 160), the glyph cache 16K (pixels and row
   masks), the palette merge memo 9K, the sprite pair tables 8K.
6. **Monster bakes keyed on the load, not the monster**
   (`_stMonsterEpoch`): on a 2.5MB machine, where monsters share one
   buffer, two kinds alternating lose each other's bakes at every load.
7. **Several keys for one fact.** Palette tokens (bakes), per-base pair
   table versions (room tiles, SGD cells) and the room cache's remap
   bytes all say what a colour bank maps to; a bank's address plus the
   arena epoch says which bank bytes these are, where a bank number and
   offset would survive the 28K arena's clears and remove the tile
   cache's copy table (`g_stTileOrig`) and its "stable" fallback.
8. **Level 2's half change** re-reads its packed room data and the whole
   unpacked copy (about 140K), and 4MB machines keep the packed room data
   and banks although only their tables are read once `UNPACKED\`
   covers them.
9. **A room change copies the layer three times** (about 10-15ms on a
   plain ST); skipping the last may not be safe.
10. **Mega STE**: locking the game to 60Hz, and double buffering, are
    parked (the copy pass would have to be measured first).

**Cutscenes**, after the 8MHz round (October 2026, branch
`cutscene-speed`; Hatari, the player's settings): frames shown over the
bench set ST 95%, STE 93%, Mega STE 96% (83/81/86% before it). The intro
shows 96% on an ST, 87% on an STE (97% with music off: the mixer is the
STE's whole gap), 97% on a Mega STE at 16MHz and 87% at 8MHz. Level 4's
second part (0x39) is the worst: ST 59%, STE 54%, Mega STE 71%. In the
intro on a plain ST the work is about a third the rows of cached polygons
(`sp_go`), 8% their per-polygon set-up (`sh_core`), 14% the restore and
the push (25% in level 1's opening; both are `movem` copies near the
bus's limit), and each polygon seen for the first time about 10.7K
cycles before its rows. On an STE with music the voice mixer is about
25% of the machine and the module tick 4%. Since December 2026 the
polygon cache has 1,024 buckets, a polygon's address its own hash, in the
first 4K of its arena: with 256, a look-up took a step down a chain on
average, more or fewer as a build's layout moved the addresses. With the
walk that makes a new polygon's spans inlined again (600 cycles each as
a call) the intro takes 2.1% less work on an ST.

**Upstream's edges** (December 2026). The port's polygon walker took each
edge where it crosses a row; upstream's converter covers what an edge
crosses from half a row above to half a row below, so two shapes that
share a shallow edge overlap. Without that they left a crack, a line of
the jungle's green across Conrad's jacket in level 1's opening, on every
machine and in every release since cutscenes had the walker. `polySpans`
(`video_st.cpp`, assembler) makes upstream's rows now, for the cache, the
shape sprites, the shapes that scale and rotate and a TT's or a Falcon's
planes alike, and the edge-stepping fill with its 64 variants is gone.
- Its rows are `Graphics::drawPolygonRef`'s, word for word, for all of
  the 18,146 polygons in 62 scenes, run on an emulated ST, TT and Falcon.
- On a TT, scenes 0x34 and 0x35 came out as upstream's desktop build
  draws them, all 298 frames, pixel for pixel in RGB. In the others an
  edge that starts above the picture can be a pixel off: upstream cuts
  it at the top and starts again from a rounded place, where the cache's
  rows are the whole shape's. Level 1's opening went from about 1,280
  pixels a frame unlike upstream's to one.
- It is less work, not more, over the bench's scenes and the credits: 2.1%
  on an ST, 4.0% on a TT, 3.3% on a Falcon. The program is 11.8K smaller.

Each of these was measured and left for later:

1. **Rotating and zooming shapes** (`op_drawShapeScaleRotate`) are what
   drops frames in 0x39, 0x41 and 0x00: about 12K cycles a primitive
   before its rows - the transform about 5K, already 16-bit `muls.w`,
   `ST_drawPolygonFast`'s C set-up about 3K, the walk about 3.4K (before
   `polySpans`, which took 2.9% off 0x39 and 9.5% off 0x41 on an ST).
   The set-up in asm, or a context a shape rather than a polygon, is
   what is left.
2. **A table-driven row header** in the span cores: about 25-30 of a
   row's ~364 cycles, about 2% of the intro.
3. **The module tick** was about 4% of an STE with upstream's
   sequencer; STDL's has not been profiled on its own.
4. **Booster:** every polygon's spans precomputed in `UNPACKED\`, for
   the first frames of each part (4MB machines only;
   `tools/make-unpacked.py` and RExtract must agree byte for byte).
5. **STDL's mixer** (written down in `stdl/src/voice.c`): the wrap
   inside its asm loop (about 250 cycles a wrap rather than 800),
   `voice_mix` in asm (about 1K of a voice's 1.9K cycles a block, ~2.4%
   of an STE), eight frames a pass (-2.3% of the mixer).
6. **Smaller:** shape sprites blitted with `movem` for long runs (1-2%
   in still scenes); the colour lock at each part's start (~65ms); the
   palette prescan before a scene (~1.1s before the intro on an ST - a
   wait, not choppiness).

Measured and rejected, so not worth trying again as they were:

- `READ_BE_UINT16`/`32` as word loads everywhere: no gain in play or
  cutscenes, 4.7K more code (only `Resource::readUint16` does it: -1.6%).
- No pre-shifted copies: 1% slower. UNDER blits split into bands: they
  are only 2-5% of a frame. The BLiTTER on or off in play: no difference.
- The two live-object walks (`stepLogic`, `pge_prepare`) as one shared
  iterator: 1.3% slower.
- Turning away objects with no collision data inline, before
  `col_preparePiegeState`'s eleven-register save: 0.1%, not worth a
  second definition in game.h.
- Unpacked banks in a block of their own rather than in the bank arena:
  the room cache lost its slots, and level 5's revisits went from 65ms to
  800ms.
- Cutscenes: baking a shape at its third sighting, or only in a frame's
  spare time: 3.9% slower, as still scenes need the early bakes; in a
  pan a bake (~29ms) only breaks even.
- Cutscenes: shape sprites pre-shifted from another phase (no gain: few
  were made, and clipped ones were wasted); a restore and push box per
  shape (shapes overlap, so the boxes add up to 103-170% of the one box);
  `drawShapeScaleRotate`'s state kept in locals (-0.3%); a new polygon's
  parse and record in one pass (-0.1%).
- STDL's mixer: two voices a pass (~1%).

## A TT or a Falcon: the Amiga's own colours

Since December 2026 `FLASHBAK.TOS` is the game on every machine. On a TT
or a Falcon it shows the Amiga's own colours, all 224 rows of the picture,
on a 320x240 screen: "deep" in the source. Until then those machines had
a program of their own ("Settled, parked and closed"). Neil has tested it
on a TT (December 2026) and has no Falcon to try it on. **Every number
below was measured in Hatari.**

**How it is put together:**
- **One planar layer, two planes more.** Everything the game draws takes
  its colours from one bank of sixteen: the background palette or the
  object one, the text's, the extra one level 2 has. So the ST's four
  planes carry on as they are, each colour in its own place in its bank,
  and two planes more say which bank a pixel is in. They follow the
  priority plane in a layer, a long a group (`kDeepLayerSize`, 50,176
  bytes against 35,840), and `ST_getRemap()` gives a colour as
  `bank << 4 | place`. Each drawing call of `video_st.cpp` and
  `spritecache_st.cpp` does its four planes and then, where `g_deepDraw`
  is set, calls its twin in `deep_st.cpp` for the two. The display list,
  the bakes, the room cache, the cutscene caches and the page tracking
  are the ST's, unchanged.
- **Where it pays, one pass draws all six:** a baked sprite (`deepBlit`,
  which shifts as it goes, so no copy shifted to a phase is made here), a
  cached polygon's rows (`deepRows`), a cutscene's shape sprite
  (`deepShape`), the push (`deepPush`).
- **The machine is asked once**, `_MCH` in `SystemStub_Atari_create`.
  `ab=0x2000000` keeps the ST's 16 colours and its screen on a TT or a
  Falcon, for comparing.
- **68020 code in a 68000 program.** Only `deep_st.cpp` and
  `systemstub_deep.cpp` are compiled for it, and nothing in them may run
  on an ST. No FPU is needed.
- **The screen** is STDL's responsive one (`stdl/docs/responsive.md`), 8
  interleaved planes, with `STDL_RESPONSIVE_PIXELS`, as nothing here calls
  the library's drawing on it. A layer's six planes are the screen's
  planes 0-5, and plane 6 is set under the picture and nowhere else: the
  picture's colours are registers 64-127, and register 0 stays black,
  which is the frame round the picture and a Falcon's border on RGB.
- **Three pages, each owing what was pushed since it was last drawn on**,
  as a mask of 16-pixel groups for each band of eight rows; before a page
  goes up it is caught up from the one on show. The engine pushes boxes as
  if to one screen that keeps them, and the title breaks anything that
  assumes its buffer holds what the screen shows: it decodes its picture
  into a buffer it has pushed black, and reveals it two rows a step. With
  two pages (`screen_pages=2`) Flip waits for the blank that shows its
  page.
- **On a TT both of a row's lines are written by the port**, and nothing
  is reported to STDL, whose present copies one box round everything
  reported.
- **Colours are staged**, so a page and its colours go up together, and a
  fade is colours alone. A cutscene's banks are its four slots in order,
  so that a shadow's OR on the logical colour is one on the bank.
- **`screen`, `refresh_rate`, `palette_custom` and `sound_quality` do
  nothing there**: Options leaves out the first two and the last, and
  sound is always mixed at 12517Hz.

**What it costs** (the ten replays' and the cutscenes' work, Flip's wait
for the blank taken out; a TT at 32MHz with TOS 3.06, a Falcon at 16MHz
on VGA with TOS 4.04, 4MB, no TT-RAM):

| | TT | Falcon on VGA |
|---|---|---|
| Play, ms a frame, `FBACK030.TOS` at v0.5.6-atarist.41 | 6.18 | 12.02 |
| Play, ms a frame, now | 5.68 | 10.61 |
| Entering a room, on average | 91ms | 184ms |
| Cutscene frames shown, the player's settings (1,157) | 99.9% | 99.2% |

- **Cutscenes gained most.** As first drawn this way four scenes took 42%
  less work than `FBACK030.TOS` on a TT and 39% less on a Falcon; the
  round after that took another 26% off both, and the one after 2.5% off
  a TT and 1.8% off a Falcon.
- **An ST pays 21K of RAM for it**, against v0.5.6-atarist.41: 6K for
  `deep_st.o`, 5K for `systemstub_deep.o`, 5K for STDL's responsive
  screen, the rest the calls. It was 43K until `STDL_RESPONSIVE_PIXELS`.
  Its play takes 0.1% longer and its cutscenes 0.2% less.
- **A 68030 lives in its instruction cache.** A Falcon runs its code from
  ST-RAM over a 16-bit bus, 8 cycles for every two words the 256-byte
  cache has not got. `deepRows` in C was over 400 bytes, so each row of
  each polygon fetched it all again: 26ms of the 52 a frame took in level
  4's second part (0x39), and 9 since it is 140 bytes of assembler, most
  of that now the screen memory's own speed. `tools/cutbench/prof.py` has
  a column for it. A copy or a fill loop is as fast as the bus lets it be
  (16 cycles a long moved): only moving less helps. A path that is only
  stepped over is fetched too: a baked sprite on a group's boundary has a
  function of its own for that (`blitAligned`), and one that hangs off
  the layer's side has its mask cut (`maskOff`) and goes through the
  assembler with the rest.
- **What is left** in a heavy scene on a Falcon: the push 6ms, the page
  copies 5.5, `deepRows` 9, and the transforms and the set-up of new
  polygons, each a millisecond or two of code that runs once a polygon and
  so is always fetched. In cutscenes with no text the second bank plane is
  0 everywhere: writing words for longs there would save a Falcon about
  3ms of 38, a guard at every primitive, and a TT nothing. Not built: the
  same idea gained 0.9% in `FBACK030.TOS`. `deepSegWalk` in assembler,
  falling into the row loop as the ST's does, might save 0.5-1ms of the
  same frames.
- **In play:** a sprite's box in the display list is the whole sprite's,
  where the pixels its bake keeps would do: Conrad's touch 82% of the
  blocks his box does. By that count restoring and pushing the smaller
  box would save 0.1-0.25ms of a Falcon's frame, and up to 1% on an ST.
- **Two pages rather than three on a TT with no TT-RAM** would give back
  150K; not tried.

**Correctness** was shown against `FBACK030.TOS`, which drew the Amiga's
pixels: twenty replays' pictures, 20,260 frames, pixel for pixel in RGB,
on a TT and on a Falcon on VGA and RGB. Cutscenes are the ST's pixels in
the Amiga's colours, and since "Upstream's edges" (above) upstream's
pixels too. The reference `refh` for a TT and a Falcon was made from that
build.

**Testing it:**
- `MACHINE=tt` and `MACHINE=falcon` go to `tools/bench/verify.sh` and
  `tools/cutbench/verify.sh`, and `falconrgb` to the runners.
  `tools/bench/machine.sh` has what each is in Hatari. A frame's hash there
  has the bank planes in it, and in play the 64 registers; `CUTPAL.BIN`
  has a cutscene's.
- After every flip the page put up is compared with the layer, with
  `replay_hash=true`, as on an ST ("REPLAY screen", "CUTSCREEN").
- **Run Hatari's TT with `--mmu off`.** With the MMU and the data cache
  both emulated the emulator falls to half real time, which looks like
  the game in slow motion.
- **TT-RAM needs `--addr24 off` too**, or TOS 3.06 never starts the
  program: `MEM=2+4` is Neil's TT, 2MB of ST-RAM and 4MB of TT-RAM. The
  program loads into TT-RAM and allocates from it, and only the pages and
  the sound ring are in ST-RAM.
- `tmp/tos/` has TOS 3.06 for the TT and TOS 4.04 for the Falcon; the
  EmuTOS image there is the ST one, which Hatari will not run as either.
- `tools/bench/title.sh TAG MACHINE` goes from a cold start through the
  splash, the title and its menus into level 1 with a picture of each: the
  replays and the cutscene bench never show the title.
- **Hatari's 68030 timing is approximate.** A real TT takes 2.3 times as
  long as Hatari's over the same code (STDL's CPUCHK), and 3 to 4 times
  over copies into ST-RAM. By that a frame of play is about 14ms on Neil's
  TT, inside the 33ms step.

**Considered and set aside:**
- The layers in 8 planes: every kernel hard-codes 4 planes and a 128-byte
  stride, and the banks need two.
- One bank a group in place of one a pixel: a character in front of
  scenery shares its groups with it.
- Upstream's chunky drawing in the ST build, through the add-on's
  conversion: it is what `FBACK030.TOS` was.
