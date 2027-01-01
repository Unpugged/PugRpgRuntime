#pragma once
/* Starting and closing the program, the same for every engine: start.c has main(). */
#include <stdbool.h>

/* The engine's part: load the game and run it until it ends, then give back what the engine took. By now the log, the
 * RomFS, the save folder and the controls are ready, and the bottom screen shows the log. */
void engine_run(bool is_new3ds);

extern char save_dir[256];   /* where saves go (sdmc:/...) */

/* Logs a start-up step and shows it at once. */
void boot_step(const char* what);
/* Leaves errors readable on the bottom screen until the player presses a button. */
void wait_for_button(void);
