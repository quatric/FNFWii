/* The Switch side of plat.h (libnx). HOME belongs to the system here; a stick
 * click leaves the game (libswitchinput maps it to HOME). */
#include "plat.h"

#include <input_switch.h>
#include <malloc.h>
#include <nxupdate.h>
#include <switch.h>

#include "sdlport.h"
#include "util.h"

const char *const plat_data_dirs[] = {"sdmc:/switch/" APP_NAME, "sdmc:/" APP_NAME, NULL};
const char plat_data_hint[] = "and copy the data folder to\nsd:/switch/FNFWii/data.";

void plat_init(void) {}

void plat_updates_start(const char *argv0, bool check, bool autotest)
{
    NXUPDATE_SetAppPath(argv0);
    if (!autotest && check) NXUPDATE_Start("quatric", APP_NAME, APP_VERSION);
}

int plat_popup_update(u32 raw_down, plat_popup *out)
{
    static nxupdate_popup pop;
    u32 native = 0;
    if (raw_down & WPAD_BUTTON_A) native |= (u32)HidNpadButton_A;
    if (raw_down & WPAD_BUTTON_B) native |= (u32)HidNpadButton_B;
    int st = NXUPDATE_Popup(native, &pop);
    if (st != NXUPDATE_POPUP_OPEN) return st == NXUPDATE_POPUP_EXIT ? PLAT_POPUP_EXIT : PLAT_POPUP_CLOSED;
    out->title = pop.title;
    out->text = pop.text;
    out->detail = pop.detail;
    out->hint = pop.hint;
    out->progress = pop.progress;
    return PLAT_POPUP_OPEN;
}

bool plat_quit_requested(void)
{
    return gfx_quit_requested() || !appletMainLoop();
}

void plat_exit(void)
{
    INPUT_Shutdown();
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
