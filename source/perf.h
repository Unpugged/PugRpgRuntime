#pragma once
/* Performance recorder: where each frame's time goes, for flame graphs on the PC (tools/perf_viewer.html).
 *
 * A thread wakes about 100 times a second on the game's own CPU core, just above the game's priority. While it runs, the
 * game stands still, so it can read the script engine's call stack directly: the game does nothing for it, and nothing
 * at all while no recording runs. Everything stays in memory (about 500 KB) until the recording stops, then goes to
 * recording-<time>.perf in this build's log folder. When the memory is full, the oldest part is dropped.
 *
 * No functions with a body in this header: they would shift the numbering that VxAce3DS's pgo/ files go by. */
#include <3ds/types.h>
#include <stdbool.h>
#include <stddef.h>

/* ---- for the engine */

/* What the engine is busy with besides scripts ("waiting for the GPU"), or NULL. Shown on top of the scripts' stack.
 * Only text that stays (literals). Set it back before anything that can jump out (a Ruby exception). */
extern const char* volatile perf_where;

/* One frame is done. Times in system ticks (svcGetSystemTick), gpu_ms in ms; 0 for what the engine doesn't know. */
typedef struct { u64 script, draw, wait, helper; float gpu_ms; } PerfFrame;
void perf_frame(const PerfFrame* f);

/* ---- from the engine (host_perf.c, or wherever it likes) */

typedef enum { PERF_CODE = 1, PERF_NATIVE, PERF_LINE, PERF_TEXT } PerfKind;
/* One place in the program. The same a, b and kind is the same place. check: kept to see if `a` still is what it was. */
typedef struct { u32 a, b, check, kind; } PerfPlace;

/* The call stack, innermost first; returns how many places (at most max). Runs on the recorder's thread with the game stopped
 * ANYWHERE, even inside malloc: only read, check every pointer with perf_readable, take no locks, call nothing. */
int host_perf_stack(PerfPlace* out, int max);
/* Name of a place, as "function\tfile\tline". Runs on the game's thread between two frames. */
void host_perf_name(const PerfPlace* p, char* out, size_t size);
/* The recording is over, every place has a name: the engine may look up better ones. The text of name(i) stays. */
void host_perf_finish(u32 count, const char* (*name)(u32 i), void (*rename)(u32 i, const char* name));
/* Whether size bytes at p are surely there: in the small-block heap, the program itself or the main stack, and aligned. */
bool perf_readable(const void* p, size_t size);

/* ---- for the bottom screen and start.c */

extern bool perf_available;      /* a test build: shows the Record button */
bool perf_recording(void);
u32 perf_seconds(void);          /* how long the recording runs */
bool perf_start(void);
bool perf_stop(char* name, size_t size);   /* saves it; the file's name without the folder */
void perf_exit(void);            /* the game closes: saves a recording that still runs */
