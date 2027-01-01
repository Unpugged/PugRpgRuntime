# Changelog

What changed in PugRpgRuntime, newest first. Every change gets a line here when it is committed.

## Unreleased

- Step 2: start-up and closing (`start`), `log`, `heapcheck`, `worker` and the build and emulator scripts moved here.
  An engine now only provides `engine_run()`. `run_cia.ps1` replaces three scripts and runs both engines' games
  (`-Engine RpgMV3DS`).
- Step 1: the bottom screen (`controls`, `ctlpanel`), loading screen (`loadscreen`, `bootpug`), `screenshot`, `savepath`,
  `heap` and `pagealloc` moved here unchanged from VxAce3DS `3080dba` and RpgMV3DS `eb8762e`, where they were copies of
  each other.
- The plan: what the VX Ace and MV engines will share, and in which order it moves here. No code yet.
