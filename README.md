# PugRpgRuntime

The shared 3DS runtime for RPG Maker games: everything a game needs on the console that doesn't depend on which RPG Maker
made it. Each feature is written once here instead of once per engine.

| Repo | What it is |
|---|---|
| **PugRpgRuntime** (this one) | What the engines share: the 3DS side |
| [VxAce3DS](https://github.com/Unpugged/VxAce3DS) | The VX Ace engine: RGSS3 on mruby |
| [RpgMV3DS](https://github.com/Unpugged/RpgMV3DS) | The MV engine: a small browser on QuickJS |
| [RpgPug](https://github.com/Unpugged/RpgPug) | The packager: turns a game folder into a CIA |

**Status: planned.** No code has moved here yet. Today the two engines keep their own copies of the shared files.

## What goes here

An engine keeps only what its games' scripts see. The rest belongs here.

| Step | What moves | Today |
|---|---|---|
| 1 | Bottom screen and controls, loading screen, screenshots, save folder, memory allocators | 16 C files (about 2,600 lines), identical copies in both engines |
| 2 | Start-up, log, build and test scripts, the free-memory check, the profiler's sampler, the worker thread | Close copies, or only in VxAce3DS |
| 3 | Finding saves: the SD card first, then the CIA | The same rules written twice, in C and in JavaScript |
| 4 | Sound: mixer, streaming, MP3 and Ogg | Only in VxAce3DS. MV games are silent until they get it |
| 5 | Pictures, text, drawing to the screens, movies, map zoom | Different code in each engine, to be split step by step |

What stays in the engines: mruby, the JIT, Marshal and the RGSS classes (VxAce3DS); QuickJS, the browser layer and the
canvas functions games call (RpgMV3DS).

## Rules

- No mruby and no QuickJS in this repo. An engine connects through a small header of its own (`host.h` today).
- Moving code must not change how a game runs. Each step is tested with a VX Ace game and an MV game before the next one.
- Speed first: a shared version may not be slower than the one it replaces.
- Everything is general. Nothing here is made for one game.
