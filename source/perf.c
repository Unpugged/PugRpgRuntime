/* Performance recorder (see perf.h).
 *
 * The stream is a ring of 32-bit words in chunks, so that the oldest part can be dropped:
 *   every chunk starts with  TAG_TIME, time
 *   a sample:                node << 16 | duration          (node < 0xFFFF; long ones take several words)
 *   a frame:                 TAG_FRAME, time, script, draw, wait, helper<<16|gpu, free memory (KB)
 *   the rest of a chunk:     TAG_PAD
 * Times are in units of 16 microseconds since the recording started. Samples follow each other without gaps.
 * A node is a place and the node that called it, so a whole call stack is one number. */
#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "heap.h"
#include "host.h"
#include "log.h"
#include "perf.h"

#define UNIT_TICKS  (SYSCLOCK_ARM11 / 62500)
#define CHUNK       1024                     /* words */
#define CHUNKS      40                       /* 160 KB */
#define MAX_NODES   16384
#define NODE_HASH   32768
#define MAX_PLACES  4096
#define PLACE_HASH  8192
#define NAME_BYTES  (96 * 1024)
#define MAX_DEPTH   96
#define MAX_FRAMES  64                       /* waiting for the thread to write them */

#define TAG_PAD   0xFFFFFFFFu
#define TAG_TIME  0xFFFF0002u
#define TAG_FRAME 0xFFFF0001u

typedef struct { u16 parent, place; } Node;
typedef struct { u32 end, script, draw, wait, side, free_kb; } FrameRec;

typedef struct
{
	u32 stream[CHUNKS * CHUNK];
	Node nodes[MAX_NODES];
	u16 node_hash[NODE_HASH];
	PerfPlace places[MAX_PLACES];
	u16 place_hash[PLACE_HASH];
	u32 name_at[MAX_PLACES];
	char names[NAME_BYTES];
	FrameRec frames[MAX_FRAMES];
	PerfPlace stack[MAX_DEPTH];
} Recorder;

const char* volatile perf_where;
bool perf_available;

static Recorder* rec;
static Thread thread;
static volatile bool running;
static u64 t_start, t_last;
static u32 chunk, at;                        /* chunks begun so far - 1, words used in the current one */
static u32 node_count, place_count, named, name_used;
static volatile u32 frames_in, frames_out;
static u32 samples, cost_ticks, longest, full;

static u32 units(u64 ticks) { return (u32)((ticks - t_start) / UNIT_TICKS); }

/* ---------------------------------------------------------------- on the recorder's thread */

static void put(const u32* words, u32 n)
{
	u32* c = rec->stream + (chunk % CHUNKS) * CHUNK;
	if (at + n > CHUNK)
	{
		while (at < CHUNK) c[at++] = TAG_PAD;
		c = rec->stream + (++chunk % CHUNKS) * CHUNK;
		c[0] = TAG_TIME;
		c[1] = units(t_last);
		at = 2;
	}
	memcpy(c + at, words, n * 4);
	at += n;
}

static u32 place_of(const PerfPlace* p)
{
	u32 h = (p->a * 2654435761u) ^ (p->b * 40503u) ^ p->kind;
	h ^= h >> 15;
	for (;; h++)
	{
		u16* slot = &rec->place_hash[h % PLACE_HASH];
		if (!*slot)
		{
			if (place_count >= MAX_PLACES) { full |= 1; return 0; }
			rec->places[place_count] = *p;
			__sync_synchronize();
			*slot = (u16)place_count;
			return place_count++;
		}
		const PerfPlace* q = &rec->places[*slot];
		if (q->a == p->a && q->b == p->b && q->kind == p->kind) return *slot;
	}
}

static u32 node_of(u32 parent, u32 place)
{
	u32 key = parent << 16 | place, h = key * 2654435761u;
	for (h >>= 16;; h++)
	{
		u16* slot = &rec->node_hash[h % NODE_HASH];
		if (!*slot)
		{
			if (node_count >= MAX_NODES) { full |= 2; return parent; }
			rec->nodes[node_count] = (Node){ (u16)parent, (u16)place };
			*slot = (u16)node_count;
			return node_count++;
		}
		if (rec->nodes[*slot].parent == parent && rec->nodes[*slot].place == place) return *slot;
	}
}

static void sample(void)
{
	u64 now = svcGetSystemTick();
	const char* where = perf_where;
	int n = host_perf_stack(rec->stack, MAX_DEPTH);
	u32 node = 0;
	while (n-- > 0) node = node_of(node, place_of(&rec->stack[n]));
	if (where) node = node_of(node, place_of(&(PerfPlace){ (u32)where, 0, 0, PERF_TEXT }));

	for (; frames_out != frames_in; frames_out++)
	{
		const FrameRec* f = &rec->frames[frames_out % MAX_FRAMES];
		put((u32[]){ TAG_FRAME, f->end, f->script, f->draw, f->wait, f->side, f->free_kb }, 7);
	}
	u32 from = units(t_last), dur = units(now) - from;
	while (dur)
	{
		u32 part = dur > 0xFFFF ? 0xFFFF : dur;
		u32 word = node << 16 | part;
		put(&word, 1);
		dur -= part;
		t_last += (u64)part * UNIT_TICKS;   /* whole units, so that nothing gets lost in rounding */
	}
	samples++;
	u32 took = (u32)(svcGetSystemTick() - now);
	cost_ticks += took;
	if (took > longest) longest = took;
}

static void thread_main(void* arg)
{
	(void)arg;
	u32 rnd = (u32)t_start | 1;
	while (running)
	{
		/* 7 to 13 ms: a fixed step could keep hitting the same moment of every frame. */
		rnd = rnd * 1664525u + 1013904223u;
		svcSleepThread(7000000LL + (rnd >> 16) * 92);
		if (running) sample();
	}
}

/* ---------------------------------------------------------------- on the game's thread */

bool perf_readable(const void* p, size_t size)
{
	extern char __end__[];
	extern u32 __stacksize__;
	u32 a = (u32)p;
	if (a & 3) return false;
	if (a >= 0x10000000 - __stacksize__ && a + size <= 0x10000000) return true;
	return (a >= OS_HEAP_AREA_BEGIN && a + size <= heap_top()) || (a >= 0x00100000 && a + size <= (u32)__end__);
}

static void name_places(void)
{
	char buf[192];
	for (; named < place_count; named++)
	{
		const PerfPlace* p = &rec->places[named];
		buf[0] = 0;
		if (p->kind == PERF_TEXT) snprintf(buf, sizeof(buf), "%s\t\t", (const char*)p->a);
		else if (p->kind) host_perf_name(p, buf, sizeof(buf));
		u32 len = strlen(buf) + 1;
		if (name_used + len > NAME_BYTES) { full |= 4; rec->name_at[named] = 0; continue; }
		rec->name_at[named] = name_used;
		memcpy(rec->names + name_used, buf, len);
		name_used += len;
	}
}

static const char* name_of(u32 i) { return rec->names + rec->name_at[i]; }

static void rename_place(u32 i, const char* name)
{
	u32 len = strlen(name) + 1;
	if (name_used + len > NAME_BYTES) { full |= 4; return; }
	rec->name_at[i] = name_used;
	memcpy(rec->names + name_used, name, len);
	name_used += len;
}

static u32 small(u64 ticks) { u64 u = ticks / UNIT_TICKS; return u > 0xFFFF ? 0xFFFF : (u32)u; }

void perf_frame(const PerfFrame* f)
{
	if (!running) return;
	name_places();
	if (frames_in - frames_out >= MAX_FRAMES) return;
	FrameRec* r = &rec->frames[frames_in % MAX_FRAMES];
	r->end = units(svcGetSystemTick());
	r->script = (u32)(f->script / UNIT_TICKS);   /* a frame that loads a map takes many seconds */
	r->draw = (u32)(f->draw / UNIT_TICKS);
	r->wait = (u32)(f->wait / UNIT_TICKS);
	r->side = small(f->helper) << 16 | small((u64)(f->gpu_ms * (SYSCLOCK_ARM11 / 1000.0f)));
	r->free_kb = osGetMemRegionFree(MEMREGION_APPLICATION) >> 10;
	__sync_synchronize();
	frames_in++;
}

bool perf_recording(void) { return running; }
u32 perf_seconds(void) { return running ? (u32)((svcGetSystemTick() - t_start) / SYSCLOCK_ARM11) : 0; }

bool perf_start(void)
{
	if (running) return true;
	rec = calloc(1, sizeof(*rec));
	if (!rec) { log_printf("Recorder: not enough memory (%u KB)\n", (unsigned)(sizeof(*rec) / 1024)); return false; }
	t_start = t_last = svcGetSystemTick();
	chunk = samples = cost_ticks = longest = full = 0;
	frames_in = frames_out = 0;
	rec->stream[0] = TAG_TIME;
	at = 2;
	node_count = place_count = 1;            /* 0: the root, and "no slot" in the hashes */
	named = 0;
	name_used = 0;
	s32 prio = 0x30;
	svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
	running = true;
	/* On the same core, or the game would run on while its stack is read. */
	thread = threadCreate(thread_main, NULL, 4 * 1024, prio > 0x1A ? prio - 2 : prio - 1, -2, false);
	if (!thread) { running = false; free(rec); rec = NULL; log_printf("Recorder: no thread\n"); return false; }
	log_printf("Recorder: started\n");
	return true;
}

typedef struct
{
	char magic[8];
	u32 version, head_size, unit_us, chunk_words, chunks, last_chunk, last_used, nodes, places, name_bytes;
	u32 samples, cost_us, longest_us, full, duration;
	char engine[16], build[64], git[64], made[24];
} Head;

static bool save(const char* path)
{
	Head h = { "PUGPERF", 1, sizeof(Head), 16, CHUNK, chunk < CHUNKS ? chunk + 1 : CHUNKS, chunk, at, node_count, place_count, name_used,
	           samples, cost_ticks / (SYSCLOCK_ARM11 / 1000000), longest / (SYSCLOCK_ARM11 / 1000000), full, units(t_last), HOST_NAME };
	extern char perf_build[64];
	extern const char perf_git[];            /* start.c: compiled anew for every version */
	snprintf(h.build, sizeof(h.build), "%s", perf_build);
	snprintf(h.git, sizeof(h.git), "%s", perf_git);
	time_t now = time(NULL);
	struct tm* tm = gmtime(&now);            /* the 3DS clock is local time already */
	strftime(h.made, sizeof(h.made), "%Y-%m-%d %H:%M:%S", tm);

	FILE* f = fopen(path, "wb");
	if (!f) return false;
	setvbuf(f, NULL, _IONBF, 0);             /* a few big writes */
	bool ok = fwrite(&h, sizeof(h), 1, f) == 1
	       && fwrite(rec->nodes, sizeof(Node), node_count, f) == node_count
	       && fwrite(rec->name_at, 4, place_count, f) == place_count
	       && fwrite(rec->names, 1, name_used, f) == name_used;
	for (u32 i = 0; i < h.chunks && ok; i++)     /* oldest first */
	{
		u32 c = (chunk + 1 - h.chunks + i) % CHUNKS;
		ok = fwrite(rec->stream + c * CHUNK, 4, CHUNK, f) == CHUNK;
	}
	if (fclose(f) != 0) ok = false;
	return ok;
}

bool perf_stop(char* name, size_t size)
{
	if (!running) return false;
	running = false;
	threadJoin(thread, U64_MAX);
	threadFree(thread);
	thread = NULL;
	u64 t0 = svcGetSystemTick();
	name_places();
	host_perf_finish(place_count, name_of, rename_place);
	u32* last = rec->stream + (chunk % CHUNKS) * CHUNK;
	for (u32 i = at; i < CHUNK; i++) last[i] = TAG_PAD;

	time_t now = time(NULL);
	struct tm* tm = gmtime(&now);
	strftime(name, size, "recording-%Y%m%d-%H%M%S.perf", tm);
	char path[256];
	log_path(path, sizeof(path), name);
	bool ok = save(path);
	double ms = units(t_last) / 62.5;
	log_printf("Recorder: %s %s: %.1f s, %lu samples, %lu nodes, %lu places%s; it took %.2f%% of the time (at most %lu us at once); saved in %lu ms\n",
	           ok ? "saved" : "FAILED to save", path, ms / 1000, samples, node_count, place_count, full ? ", a table was full" : "",
	           ms > 0 ? cost_ticks * 100.0 / (SYSCLOCK_ARM11 / 1000.0) / ms : 0, longest / (SYSCLOCK_ARM11 / 1000000),
	           (u32)((svcGetSystemTick() - t0) / (SYSCLOCK_ARM11 / 1000)));
	free(rec);
	rec = NULL;
	return ok;
}

void perf_exit(void)
{
	char name[64];
	if (running) perf_stop(name, sizeof(name));
}
