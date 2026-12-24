/* The desktop test build: SDL2 in a window, data in the working folder. */
#include "plat.h"

#include "sdlport.h"

const char *const plat_data_dirs[] = {".", "fnfroot", NULL};
const char plat_data_hint[] = "and put it next to the program.";

void plat_init(void) {}

void plat_updates_start(const char *argv0, bool check, bool autotest)
{
    (void)argv0;
    (void)check;
    (void)autotest;
}

int plat_popup_update(u32 raw_down, plat_popup *out)
{
    (void)raw_down;
    (void)out;
    return PLAT_POPUP_CLOSED;
}

bool plat_quit_requested(void)
{
    return gfx_quit_requested();
}

void plat_exit(void)
{
    gfx_shutdown();
}

bool plat_widescreen_auto(void)
{
    return true;
}

unsigned plat_free_memory_kb(void)
{
    return 0;
}
