/* The Wii U side of plat.h (wut; SDL2 runs ProcUI). */
#include "plat.h"

#include <input_wiiu.h>
#include <malloc.h>
#include <stdio.h>
#include <vpad/input.h>
#include <whb/proc.h>
#include <whb/sdcard.h>
#include <wiiuupdate.h>

#include "sdlport.h"
#include "util.h"

#define CRASH_DSN "https://67aa35007061749c6c8d1d2e4cdba3bf@o107347.ingest.us.sentry.io/4512624613654528"

const char *const plat_data_dirs[] = {"fs:/vol/external01/wiiu/apps/" APP_NAME, "fs:/vol/external01/" APP_NAME, NULL};
const char plat_data_hint[] = "and copy the data folder to\nsd:/wiiu/apps/FNFWii/data.";

static int quit_check(void)
{
    return gfx_quit_requested();
}

void plat_init(void)
{
    WHBMountSdCard();
}

void plat_updates_start(const char *argv0, bool check, bool autotest)
{
    WIIUUPDATE_SetAppPath(argv0);
    WIIUUPDATE_SetQuitCheck(quit_check);
    if (autotest) return;
    if (check) WIIUUPDATE_Start("quatric", APP_NAME, APP_VERSION);
    WIIUUPDATE_CrashInit(APP_NAME, APP_VERSION, CRASH_DSN, NULL);
}

int plat_popup_update(u32 raw_down, plat_popup *out)
{
    static wiiuupdate_popup pop;
    u32 native = 0;
    if (raw_down & WPAD_BUTTON_A) native |= VPAD_BUTTON_A;
    if (raw_down & WPAD_BUTTON_B) native |= VPAD_BUTTON_B;
    int st = WIIUUPDATE_Popup(native, &pop);
    if (st != WIIUUPDATE_POPUP_OPEN) return st == WIIUUPDATE_POPUP_EXIT ? PLAT_POPUP_EXIT : PLAT_POPUP_CLOSED;
    out->title = pop.title;
    out->text = pop.text;
    out->detail = pop.detail;
    out->hint = pop.hint;
    out->progress = pop.progress;
    return PLAT_POPUP_OPEN;
}

bool plat_quit_requested(void)
{
    return gfx_quit_requested();
}

void plat_exit(void)
{
    WIIUUPDATE_Shutdown();
    INPUT_Shutdown();
    WHBUnmountSdCard();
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
