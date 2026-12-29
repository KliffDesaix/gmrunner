# gmrunner

[![CI](https://github.com/KliffDesaix/gmrunner/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/KliffDesaix/gmrunner/actions/workflows/ci.yml)
[![Latest release](https://img.shields.io/github/v/release/KliffDesaix/gmrunner?include_prereleases)](https://github.com/KliffDesaix/gmrunner/releases)

An open-source runner for GameMaker games compiled to bytecode (`data.win`), aimed at
running them as native Nintendo Switch homebrew, on Android and iOS, and on Linux handhelds
through PortMaster, with a desktop build (macOS/Linux/Windows) for development and testing.

It contains no YoYo Games code: it reads the game's `data.win` and runs its bytecode with
its own VM and runtime. You supply the game files you own.

**Target:** GameMaker Studio 1.4 games (bytecode 15/16) and GameMaker Studio 2 / 2.3+ games
(bytecode 17). Complete GMS 1.4 games play from boot to their end screens, and GameMaker
2022+ games play through their menus, cutscenes and core gameplay.

## Status

| Part | State |
|---|---|
| `data.win` loader + disassembler | GMS 1.4 and GMS2 up to 2026 (PNG, QOI and bzip2+QOI textures, room layers and layer effects, tilesets, audio groups, animation curves, asset tags) |
| Bytecode VM | all GMS 1.4 opcodes, `with`, scripts, arrays (copied on write as each version does, following the copy-on-write option), 2D arrays; GMS 2.3+ functions, methods, structs, constructors and statics, `callv`, global scripts, the 2023 `dup` swap form and variable hashes |
| Runtime | rooms, persistent rooms/instances, object inheritance, all event types, alarms, timelines, paths, views, tiles, backgrounds, activation; GMS2 layers (scripts, shaders), cameras, tile maps, asset layers, sequences, Clean Up events, time sources, async events, particle systems and emitters; flex panels and UI layers; `game_save` / `game_load` |
| Collision | bounding boxes (scale/rotation), precise per-pixel masks, ellipse and diamond masks, tile maps |
| Physics | GameMaker's physics worlds, fixtures, joints and particles, on LiquidFun (Box2D), the library GameMaker uses |
| Networking | TCP and UDP sockets with GameMaker's own packet format, web sockets (`ws://`; no encrypted `wss://`), servers and clients. HTTP requests fail as if offline; no online services (achievements, GX.games' rollback multiplayer) |
| Graphics | OpenGL 2.1 / GLES 2, batched sprites/text/primitives, TrueType fonts (`font_add`, and Liberation fonts standing in for the default font: Mono with GameMaker 2's metrics, Sans for 1.4's Arial), surfaces, application surface, blend modes, fog, alpha test, the game's own GLSL ES shaders; surface formats the graphics driver has; vertex buffers, matrices, depth, culling and lighting for 3D; run-time sprites, layer filters (with the filter shaders the game ships) |
| Audio | software mixer: embedded WAV, streamed OGG, gain fades, pitch, positions, looping and loop points; emitters, listener and falloff models, audio group gain, sync groups, buses (effects not processed); keeps time without an audio device |
| Video | `video_*`, picture and sound in sync: FFmpeg on desktop (when installed), Switch and PortMaster, the system's decoders on Android (MediaCodec) and iOS (AVFoundation) |
| Input | keyboard (with `keyboard_set_map`), gamepads, mouse, touch (`device_mouse_*` 0-4); on Switch a stick-driven pointer for mouse games; controller and on-screen buttons mapped per game to keys and gamepad buttons (chosen from the game's code, changed in an in-game menu) |
| Extensions | native (DLL) functions return 0 or ""; FMODGMS (FMOD) is emulated on the runner's audio |
| Files | ini, text and binary files, per-game save directory |
| Built-ins | ~2500 GML functions (incl. aliases and platform stubs) and ~200 built-in variables; with those only GameMaker: Studio 1 had: `d3d_*` (3D mode, models, transformations), `background_*` as images, `sound_*`, `joystick_*` and the drag-and-drop actions |
| Switch | `switch/Makefile` builds `gmrunner.nro` (SDL2 + GLES2); same GLES path verified on Mesa, not yet run on hardware. See [docs/SWITCH.md](docs/SWITCH.md) |
| Android, iOS | `android/` (Gradle) and `tools/ios/build.sh` (Xcode): a game list in each platform's own design (Material 3 Expressive, SwiftUI with Liquid Glass), on-screen controls, games copied into the app's folder. See [docs/MOBILE.md](docs/MOBILE.md) |
| Linux handhelds | `tools/portmaster/build.sh` builds an arm64 PortMaster runner (SDL2 + GLES2, fullscreen); `tools/portmaster/make-port.sh` makes a port per game. See [docs/PORTMASTER.md](docs/PORTMASTER.md) |

## Building (desktop)

Needs CMake and SDL2 (`brew install sdl2 cmake`). FFmpeg (`brew install ffmpeg`) is optional and enables video playback. libbz2 (part of macOS, `libbz2-dev` on Linux) is used when found, as a second decoder for bzip2 texture pages.

```bash
cmake -S . -B build
cmake --build build -j
```

## Running

```bash
./build/gmrunner "/path/to/game folder"
```

Keyboard: arrows, Z/X/C, Enter, Escape as on Windows. Alt+Enter toggles fullscreen.
Saves go to `~/Library/Application Support/gmrunner/<game>/` on macOS.

Useful options:

```
--scale N            initial window scale
--linear             smooth scaling instead of nearest-neighbour
--rotate 90          rotate the picture (vertical/TATE play)
--mute               no audio
--stats              print step time / draw calls every second
```

Per-game settings can also go in a `gmrunner.ini` next to `data.win` (see
[docs/SWITCH.md](docs/SWITCH.md#per-game-settings)). The options for testing and debugging are in
[docs/DEVELOPMENT.md](docs/DEVELOPMENT.md).

## Trying other games

Any game made with GameMaker Studio 1.4 or GameMaker Studio 2 / GameMaker (bytecode 17,
including the 2023 to 2026 releases) that ships a `data.win` is a candidate. Point the
runner at the folder that contains `data.win` (plus the game's other files):

```bash
./build/gmrunner "/path/to/game folder" --check   # compatibility report, doesn't start the game
./build/gmrunner "/path/to/game folder"            # play it
./build/gmrunner "/path/to/game folder" --trace    # play it and log runtime problems
```

`--check` reports the GameMaker version, whether the game can run at all (YYC builds,
which have no bytecode, can't), engine functions the runner doesn't implement yet, and
missing audio files. While playing, anything the runner can't handle is printed once as a
`[gml]` line in the terminal; that output is what's needed to fix a game.

## Documentation

| | |
|---|---|
| [docs/SWITCH.md](docs/SWITCH.md) | Nintendo Switch: building, the SD card, controls, `gmrunner.ini` settings for every platform |
| [docs/MOBILE.md](docs/MOBILE.md) | Android and iOS |
| [docs/PORTMASTER.md](docs/PORTMASTER.md) | Linux handhelds with PortMaster |
| [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md) | Working on the runner: folders, testing and debugging options, `gmdump`, releases |
| [docs/ROADMAP.md](docs/ROADMAP.md) | Implementation notes and what's next |

## Contributing

Bug reports, compatibility reports and pull requests are welcome: see
[CONTRIBUTING.md](CONTRIBUTING.md) for the ground rules (no game files, no GameMaker internals),
building and the feature tests (`tools/gmtest.sh --prebuilt`). Report security problems privately
([SECURITY.md](.github/SECURITY.md)).

## License

gmRunner is free software: you can redistribute it and/or modify it under the terms of the GNU
General Public License as published by the Free Software Foundation, either version 3 of the
License, or (at your option) any later version. See [LICENSE](LICENSE).

## Third-party software

The builds include open-source libraries (SDL2, stb, and per platform AndroidX/Compose, libnx,
Mesa, FFmpeg, Borealis and others); [licenses/](licenses/README.md) lists which app contains
what, with the license texts each app also shows.

## Your games

gmRunner is for playing games you own on the devices you have: copy in the files of a game you
bought or that its developer gives away. It doesn't unlock, convert or share games, and it can't
be used to make ready-to-play copies of them. Please respect each game's licence; some developers
ask that their games only be played on the platforms they release them for.

## Trademarks

gmRunner is an independent project. It is not affiliated with, endorsed by or supported by
YoYo Games or Opera. GameMaker is a trademark of YoYo Games Ltd. and Nintendo Switch of Nintendo;
they are used here only to say what gmRunner works with. gmRunner contains no games and no part
of GameMaker.
