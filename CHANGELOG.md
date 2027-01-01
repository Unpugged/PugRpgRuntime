# Changelog

What changed in PugRpgRuntime, newest first. Every change gets a line here when it is committed.

## Unreleased

- Performance recorder (`perf`): a Record button on the bottom screen of test builds (`TestBuild=1` in `rpgcia.ini`). It notes
  the scripts' call stack about 100 times a second and saves `recording-<time>.perf` in the build's log folder. Needs about
  500 KB while it records. Cost in Azahar: 0.2% of the time; not measured on hardware yet.
- `tools/perf_viewer.html` shows a recording: the time of every frame, a flame graph of the part you select, and the most
  expensive methods. `tools/perf_dump.js` prints one as text.
- Step 2: start-up and closing (`start`), `log`, `heapcheck`, `worker` and the build and emulator scripts moved here.
  An engine now only provides `engine_run()`. `run_cia.ps1` replaces three scripts and runs both engines' games
  (`-Engine RpgMV3DS`).
- Step 1: the bottom screen (`controls`, `ctlpanel`), loading screen (`loadscreen`, `bootpug`), `screenshot`, `savepath`,
  `heap` and `pagealloc` moved here unchanged from VxAce3DS `3080dba` and RpgMV3DS `eb8762e`, where they were copies of
  each other.
- The plan: what the VX Ace and MV engines will share, and in which order it moves here. No code yet.
