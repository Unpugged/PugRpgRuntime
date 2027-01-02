/* main(): see start.h. host.h says what the engine is called and how much graphics memory it needs. */
#include <3ds.h>
#include <stdio.h>

#include "bootpug.h"
#include "controls.h"
#include "heap.h"
#include "heapcheck.h"
#include "host.h"
#include "log.h"
#include "perf.h"
#include "savepath.h"
#include "start.h"

/* libctru gives the linear (GPU) heap 32 MB by default and the rest to malloc. An engine needs far less of it than of the
 * main heap: the first number is for the 64 MB memory mode, the second for 124 MB (heap.c). heap.c halves it if even
 * this can't be had. */
u32 __ctru_linear_heap_size = HOST_LINEAR;
const u32 heap_big_linear = HOST_LINEAR_BIG;

/* The malloc heap is mapped on demand (heap.c); this is only its initial value. */
u32 __ctru_heap_size = 0;

/* libctru's default main-thread stack is 32 KB. Script engines recurse in C for nested calls and deep data (mruby's
 * Marshal, QuickJS's JSON and parser), so give them room. RpgMV3DS's js.c caps scripts below this. */
u32 __stacksize__ = 1024 * 1024;

char save_dir[256];
char perf_build[64];   /* perf.c writes these two into recordings */
const char perf_git[] = RUNTIME_GIT;

void wait_for_button(void)
{
	if (HEAPCHECK_PRACTICE) return;
	log_printf("\nPress any button to exit.\n");
	log_flush();
	while (aptMainLoop())
	{
		hidScanInput();
		if (hidKeysDown()) break;
		gspWaitForVBlank();
	}
}

/* The bottom console only shows once buffers are swapped, and a stall before the first game frame would otherwise
 * hide the step. */
void boot_step(const char* what)
{
	log_printf("%s\n", what);
	log_flush();
	gfxFlushBuffers();
	gfxSwapBuffers();
}

int main(int argc, char** argv)
{
	osSetSpeedupEnable(true);   /* 804 MHz + L2 cache on New 3DS */
	gfxInitDefault();
	bootpug_draw();   /* main() is running */
	consoleInit(GFX_BOTTOM, NULL);
	boot_step(HOST_NAME " starting...");

	/* RomFS first: the build label (RpgPug writes Build= into rpgcia.ini) names the log's folder and is on line 1. */
	Result rc = romfsInit();
	char build[128] = "", packaged[32] = "?", elf_md5[40] = "?";
	manifest_get("Build", build, sizeof(build));
	manifest_get("Packaged", packaged, sizeof(packaged));
	manifest_get("RuntimeMd5", elf_md5, sizeof(elf_md5));
	bool logging = log_init(build);
	char test[8];
	perf_available = manifest_get("TestBuild", test, sizeof(test)) && test[0] == '1';
	snprintf(perf_build, sizeof(perf_build), "%.63s", build);
	log_printf("BUILD: %s | packaged %s | runtime git " RUNTIME_GIT ", md5 %.8s\n", build[0] ? build : "(no label)", packaged, elf_md5);
	log_printf(HOST_NAME " runtime (built " __DATE__ " " __TIME__ ")\n");
	if (!logging) boot_step("Warning: can't write the log in sdmc:/rpgcia/logs");
	if (__ctru_linear_heap_size < heap_linear_wanted)
		log_printf("Warning: only %lu KB of linear memory (wanted %lu KB)\n",
			__ctru_linear_heap_size / 1024, heap_linear_wanted / 1024);

	bool is_new = false;
	APT_CheckNew3DS(&is_new);
	if (!is_new) log_printf("Warning: this is not a New 3DS. " HOST_GAMES " games will run very slowly.\n");

	if (heap_raise.tried)
		log_printf("Memory raise: result 0x%08lX, commit limit %lu -> %lu KB, region %lu -> %lu KB\n",
			heap_raise.rc, (unsigned long)(heap_raise.old_limit / 1024), (unsigned long)(heap_raise.new_limit / 1024),
			(unsigned long)(heap_raise.region_before / 1024), (unsigned long)(heap_raise.region_after / 1024));

	log_printf("Memory: heap %lu KB mapped (grows on demand), linear %lu KB, %lu KB free\n",
		(unsigned long)(heap_mapped() / 1024), __ctru_linear_heap_size / 1024,
		(unsigned long)(osGetMemRegionFree(MEMREGION_APPLICATION) / 1024));
	/* libctru: memory types 0-5 are Old 3DS layouts, 6-8 New 3DS ones. Mode 6 has been measured
	 * at a 64 MB application region on hardware, while Azahar gives 124 MB; the region size is what counts. */
	log_printf("Memory mode %lu: application region %lu KB (system %lu KB, base %lu KB)\n",
		(unsigned long)osGetApplicationMemType(),
		(unsigned long)(osGetMemRegionSize(MEMREGION_APPLICATION) / 1024),
		(unsigned long)(osGetMemRegionSize(MEMREGION_SYSTEM) / 1024),
		(unsigned long)(osGetMemRegionSize(MEMREGION_BASE) / 1024));
	if (is_new && osGetMemRegionSize(MEMREGION_APPLICATION) < 100u * 1024 * 1024)
		log_printf("Warning: New 3DS but only the original 64 MB memory mode; big games may run out\n");

	heapcheck_init();

	boot_step("Opening game data...");
	if (R_FAILED(rc)) log_printf("No RomFS (0x%08lX): no packaged game.\n", rc);

	if (savepath_resolve(save_dir, sizeof(save_dir))) log_printf("Saves: %s\n", save_dir);
	else log_printf("Warning: couldn't create save folder %s\n", save_dir);

	controls_init();

	engine_run(is_new);
	perf_exit();

	log_closing("game files");
	if (R_SUCCEEDED(rc)) romfsExit();
	log_closing("all done but the screens and giving back the memory");
	log_exit();
	gfxExit();
	return 0;
}
