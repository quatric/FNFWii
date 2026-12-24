/* The 3DS side of plat.h. */
#include "plat.h"

#include <3ds.h>
#include <3dsupdate.h>
#include <malloc.h>

#include "util.h"

#define CRASH_DSN "https://67aa35007061749c6c8d1d2e4cdba3bf@o107347.ingest.us.sentry.io/4512624613654528"

const char *const plat_data_dirs[] = {"sdmc:/3ds/" APP_NAME, "sdmc:/" APP_NAME, NULL};
const char plat_data_hint[] = "and copy the data folder to\nsd:/3ds/FNFWii/data.";

void gfx_shutdown(void);

void plat_init(void)
{
    osSetSpeedupEnable(true); /* 804 MHz on the New 3DS */
}

void plat_updates_start(const char *argv0, bool check, bool autotest)
{
    CTRUPDATE_SetAppPath(argv0);
    if (autotest) return;
    if (check) CTRUPDATE_Start("quatric", APP_NAME, APP_VERSION);
    CTRUPDATE_CrashInit(APP_NAME, APP_VERSION, CRASH_DSN, NULL);
}

int plat_popup_update(u32 raw_down, plat_popup *out)
{
    static ctrupdate_popup pop;
    u32 native = 0;
    if (raw_down & 0x0008) native |= KEY_A; /* the Wii's A and B bits (input.c) */
    if (raw_down & 0x0004) native |= KEY_B;
    int st = CTRUPDATE_Popup(native, &pop);
    if (st != CTRUPDATE_POPUP_OPEN) return st == CTRUPDATE_POPUP_EXIT ? PLAT_POPUP_EXIT : PLAT_POPUP_CLOSED;
    out->title = pop.title;
    out->text = pop.text;
    out->detail = pop.detail;
    out->hint = pop.hint;
    out->progress = pop.progress;
    return PLAT_POPUP_OPEN;
}

bool plat_quit_requested(void)
{
    return !aptMainLoop();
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
    struct mallinfo mi = mallinfo();
    return (unsigned)(envGetHeapSize() / 1024) - (unsigned)(mi.uordblks / 1024) + (unsigned)(linearSpaceFree() / 1024);
}
