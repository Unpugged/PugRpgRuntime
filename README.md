# PugRpgRuntime

The shared 3DS runtime for RPG Maker games: everything a game needs on the console that doesn't depend on which RPG Maker
made it. Each feature is written once here instead of once per engine.

| Repo | What it is |
|---|---|
| **PugRpgRuntime** (this one) | What the engines share: the 3DS side |
| [VxAce3DS](https://github.com/Unpugged/VxAce3DS) | The VX Ace engine: RGSS3 on mruby |
| [RpgMV3DS](https://github.com/Unpugged/RpgMV3DS) | The MV engine: a small browser on QuickJS |
| [RpgPug](https://github.com/Unpugged/RpgPug) | The packager: turns a game folder into a CIA |

**Status: steps 1 and 2 of 5 are here.** Both engines build their start-up, log, bottom screen, save folder, memory
allocators and test tools from this repo.

## What goes here

An engine keeps only what its games' scripts see. The rest belongs here.

| Step | What moves | State |
|---|---|---|
| 1 | Bottom screen and controls, loading screen, screenshots, save folder, memory allocators | **Here** (were identical copies in both engines) |
| 2 | Start-up and closing, log, build and test scripts, the free-memory check, the worker thread | **Here** |
| 3 | Finding saves: the SD card first, then the CIA | The same rules written twice, in C and in JavaScript |
| 4 | Sound: mixer, streaming, MP3 and Ogg | Only in VxAce3DS. MV games are silent until they get it |
| 5 | Pictures, text, drawing to the screens, movies, map zoom | Different code in each engine, to be split step by step |

What stays in the engines: mruby, the JIT, Marshal and the RGSS classes (VxAce3DS); QuickJS, the browser layer and the
canvas functions games call (RpgMV3DS). The profilers stay too: VxAce3DS's walks Ruby's call stack to explain slow
loading, RpgMV3DS's samples JavaScript on request, and they have almost no code in common.

## How an engine uses it

There is no library to build. Each engine's Makefile compiles `source/*.c` and links `data/*` from here along with its own
files, with its own compiler settings. It expects this repo next to it, as RpgPug's submodules are laid out
(`RpgPug/PugRpgRuntime`, `RpgPug/VxAce3DS`, `RpgPug/RpgMV3DS`); `make PUG_DIR=...` points it somewhere else.

The engine provides:

| File | What for |
|---|---|
| `host.h` | The engine's name, SD folder and graphics memory; buttons and touch, pausing the game, the top screen's size and picture, the panel's font. The two engines' own versions show what it must have |
| `engine_run()` | Runs the game, between start-up and closing (`start.h`) |
| `stb_truetype.h` | On the include path |

| Here | What it does |
|---|---|
| `start` | `main()`: start-up, the first lines of the log, closing |
| `log` | The log on the bottom screen and the SD card |
| `controls`, `ctlpanel` | The button mapping, and the panels on the bottom screen |
| `loadscreen`, `bootpug` | The loading bar, and the pug on the top screen |
| `screenshot` | Saves the top screen as a picture on the SD card |
| `savepath` | The save folder, and reading RpgPug's `rpgcia.ini` |
| `heap`, `pagealloc` | Memory: a heap that grows, and big blocks with their own pages |
| `worker` | A helper thread on the New 3DS's third core. RpgMV3DS doesn't use it yet |
| `heapcheck` | Test builds only (`make HEAPCHECK=1`): looks for whoever damages freed memory |
| `perf` | Test builds only: the Record button, which records where the time goes |
| `data/padart.bin` | The controller picture, drawn by `tools/make_pad_art.py` |

| `tools/` | What it does |
|---|---|
| `build.sh` | The common part of each engine's `runtime/build.sh` |
| `run_cia.ps1` | Runs a CIA in the Azahar emulator with its window hidden, and prints the log |
| `perf_viewer.html` | Open it in a browser: shows a recording from the 3DS as a flame graph |
| `perf_dump.js` | The same as text, with Node |
| `pc_sample.py` | Samples where the CPU is, through Azahar |
| `heapcheck_test.c` | Tries the free-memory check on a PC |

## Rules

- No mruby and no QuickJS in new code here. An engine connects through a small header of its own (`host.h` today).
- Moving code must not change how a game runs. Each step is tested with a VX Ace game and an MV game before the next one.
- Speed first: a shared version may not be slower than the one it replaces.
- Everything is general. Nothing here is made for one game.
