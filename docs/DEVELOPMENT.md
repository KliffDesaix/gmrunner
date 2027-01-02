# Working on gmRunner

Building the desktop version, which is the one to develop with, is in the
[README](../README.md#building-desktop); the ground rules, code style and feature tests are in
[CONTRIBUTING.md](../CONTRIBUTING.md); how GameMaker's formats and runtime behave, as far as it
isn't obvious from the code, is in [ROADMAP.md](ROADMAP.md).

## Folders

```
src/data          data.win parser
src/vm            values, bytecode decoder, interpreter
src/runtime       rooms, instances, events, graphics, audio, input, collision, physics
src/runtime/lib   GML's built-in functions, one file per area
src/render        GL loader and batched renderer
src/util          texture decoding (bzip2, QOI), PNG writer, built-in fonts, file helpers
src/platform/sdl  SDL2 host: Main.cpp (frame loop), Host.h (shared pieces), Target*.cpp (desktop,
                  Switch, Linux handheld, mobile: finding the game, saves, error screen,
                  controllers), TouchPad.cpp (on-screen controls), Buttons.cpp (what buttons
                  press), GameMenu.cpp (the in-game menu), Picker.cpp (a drawn game list),
                  DevTools.cpp (--check, --smoke, screenshots)
src/platform/video  video decoding on Android and iOS
android/          Android app: Compose launcher and in-game menu, SDL activity
ios/              iOS launcher and in-game menu (SwiftUI), Info.plist
switch/           Switch build (Makefile), icon, and the game list (launcher/, Borealis)
tools/            gmdump, gmtest.sh (feature tests), fetch-deps.sh (libraries built from source),
                  release.sh, and a folder per platform with its build and packaging scripts
tests/gmtest      the feature tests: a GameMaker project and GameMaker's own results
third_party/      stb (public domain), LiquidFun (physics, zlib), Yoga (flex panels, MIT)
                  and the Liberation fonts (OFL)
licenses/         license texts of everything the builds include
```

Builds go into `build/`: the desktop one straight into it, the others into a folder each
(`build/switch`, `build/switch-launcher`, `build/portmaster`, `build/ios`, `build/ios-sim`;
Android's stay in `android/`, where Gradle puts them). Finished packages go into `dist/`, along
with the SD card and PortMaster folders the scripts put games in. Git ignores both; `build/` can be
deleted at any time.

## Feature tests

`tests/gmtest` is a GameMaker project whose scripts write what they observe as `name = value` lines:
about 1,500 results for strings, numbers, data structures, files, instances, collisions, layers,
drawing (pixels read back), physics and networking. `reference.txt` holds the results of
GameMaker's own runner, `known.txt` the differences that are meant to be there, with their reasons.

```
tools/gmtest.sh --prebuilt        run the compiled tests in gmRunner and compare (2 seconds)
tools/gmtest.sh                   build them with GameMaker first, after changing them
tools/gmtest.sh --take-reference  take over the results of a run in GameMaker's IDE
```

Building them works on macOS and, with GameMaker for Windows, in WSL.

The functions only GameMaker: Studio 1 had (`gmt_studio1.gml`) are scripts in later versions, which
GameMaker adds to old projects it imports. `make_project.py` takes those from the GameMaker installed,
for the project the IDE opens; they aren't part of this repository. gmRunner runs its own functions
instead (`--builtins-first`), and the compiled tests kept here have empty scripts in their place.

`GMTEST_VERSION=2024` before these commands does the same with GameMaker 2024.14, `GMTEST_VERSION=2022`
with 2022 LTS: their projects are in `tests/gmtest/gmtest-<version>`, their results in
`reference-<version>.txt`. All versions run the same tests; functions one doesn't have yet are "missing"
in its results and not compared. gmRunner matches 2026 and 2024.14. It doesn't match 2022 LTS yet, so
GitHub doesn't run that one.

`GMTEST_VERSION=2022-windows` (only with `--prebuilt`) compares the same game with what 2022 LTS does on
Windows. Older versions draw most shapes a pixel further right and down there, and gmRunner follows that
in games whose file is a `data.win`.

Changed tests need a new run in each version of GameMaker: open `tests/gmtest/gmtest/gmtest.yyp`, press Run, wait
until the window closes. A test that crashes GameMaker ends the run; started again, it notes the
crash and goes on with the next test. The drawing tests need a GPU, so only Macs that have one compare them. On Linux, `GMTEST_SOFTWARE=1`
runs most of them with Mesa's software OpenGL instead (needs `xvfb`).

## Testing options

For developing the runner without playing by hand:

```
--headless           no window or GL: game logic only
--hidden             render in a hidden window (for screenshots)
--fast               don't limit the frame rate
--frames N           quit after N steps
--press 150:Z,700:Z  tap keys at given steps
--input 300:Z:down   hold/release keys at given steps
--goto ROOM@STEP     jump to a room (debugging)
--screenshot 100,200 --sheet out.png   capture steps into one contact sheet
--record-audio out.wav                  mix audio offline to a WAV file
--seed N             deterministic random numbers (repeatable runs)
--save-dir DIR       use a separate save folder (tests start from a fresh save)
--gles               use an OpenGL ES 2 context, the code path the Switch uses
--builtins-first     call the runner's own function where the game has a script of the same name (for
                     comparing the Studio 1 functions with the scripts GameMaker adds to old projects)
--capture-screen     screenshots show the final letterboxed/rotated screen
--trace              log room changes and their callers
```

Debugging environment variables:

```
GMR_TRACE_ID=<instance id>      log that instance's create/destroy/(de)activation
GMR_TRACE_GLOBAL=<name>         print a global after every room start
GMR_WATCH_GLOBAL=<name>         print a global whenever it changes, and each write with its code
GMR_TRACE_CALL=<fn>[,<fn>]       log every call to those built-ins with arguments, result and calling function
GMR_DUMP_OBJ=<obj>[,<obj>]      print every instance of those objects (all variables) ...
GMR_DUMP_EVERY=<N>              ... every N steps (default 30)
GMR_LIST_AT=<step>              list the live instances at that step
```

## Checking a whole game

```bash
./build/gmrunner "/path/to/game folder" --smoke   # boot it, visit every room headless, report problems
```

`--smoke` starts the game headless (fixed seed, throwaway save folder), runs its start-up,
then enters every room for a few seconds while tapping common keys, and prints the runtime
errors, unimplemented engine functions and warnings it hit, grouped and counted
(`--smoke-boot N` / `--smoke-frames N` change the step counts; `--smoke-part I/N` takes every Nth room only,
to share a long tour between N runs). `--smoke-shots DIR` also saves each room's
last frame (named after the room showing at the time), 4x4 contact sheets of them and an index,
for looking over a whole game at once.

With `--fast` (and so in `--smoke`), `current_time` and `get_timer` count game time (one frame
per step) instead of wall time, so the same inputs and `--seed` give the same frames every run.

## gmdump

`gmdump` inspects a `data.win` with the runner's own loader:

```bash
./build/gmdump game/data.win info
./build/gmdump game/data.win verify          # decode + validate every code entry
./build/gmdump game/data.win code <name>     # disassemble one script/event (shared blobs: see entry=)
./build/gmdump game/data.win locals <name>   # the FUNC chunk's local variable list for a code entry
./build/gmdump game/data.win builtins        # engine functions the game calls
./build/gmdump game/data.win sequences       # sequences: settings, track tree and keyframes
./build/gmdump game/data.win textures out/   # export texture pages as PNG
```

## Releases

GitHub builds them (`.github/workflows/packages.yml`):

1. Put the new version in `VERSION`, commit and push it. That already builds every package once,
   attached to the run under Actions (the Android app unsigned).
2. When it passed: `git tag v1.2.3 && git push origin v1.2.3`. This builds them again from the tag,
   signs the Android app and makes a draft release.
3. Write the notes in the draft and publish it.

The Android key is in the secrets of the repository's `release` environment, which only `v*` tags
can use, and only the job that signs reads it. Keep the original (`~/.gmrunner/`) backed up:
secrets can't be read back.

`tools/release.sh` does the same on one machine, into `dist/release/<version>/`, without publishing
anything; the top of the script lists what it needs and its options. Both check that nothing in the
packages carries the paths of the machine that built them.

Local modules in `private/` aren't on GitHub, so its builds never have them.
