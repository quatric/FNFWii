/* The Wii side of plat.h. */
#include "plat.h"

#include <fat.h>
#include <gccore.h>
#include <input_wii.h>
#include <malloc.h>
#include <string.h>
#include <unistd.h>
#include <wiiupdate.h>
#include <wiiuse/wpad.h>

#include "util.h"

#define CRASH_DSN "https://67aa35007061749c6c8d1d2e4cdba3bf@o107347.ingest.us.sentry.io/4512624613654528"

const char *const plat_data_dirs[] = {"sd:/apps/" APP_NAME, "usb:/apps/" APP_NAME, "sd:/" APP_NAME, "usb:/" APP_NAME,
                                      NULL};
const char plat_data_hint[] = "and copy the data folder next to boot.dol\n(sd:/apps/FNFWii/data).";

static volatile bool power_off, reset_pressed;

static void on_power(void)
{
    power_off = true;
}
static void on_reset(void)
{
    reset_pressed = true;
}
static void on_wpad_power(s32 chan)
{
    (void)chan;
    power_off = true;
}

void plat_init(void)
{
    fatInitDefault();
    SYS_SetPowerCallback(on_power);
    SYS_SetResetCallback(on_reset);
    WPAD_SetPowerButtonCallback(on_wpad_power);
}

void plat_updates_start(const char *argv0, bool check, bool autotest)
{
    WIIUPDATE_SetAppPath(argv0);
    static const char *const update_files[] = {"boot.dol", "meta.xml", "icon.png", NULL};
    WIIUPDATE_SetUpdateFiles(update_files);
    WIIUPDATE_SetAssetName("FNFWii.zip"); /* releases also carry zips for other consoles */
    if (autotest) return;
    if (check) WIIUPDATE_Start("quatric", APP_NAME, APP_VERSION);
    /* after a crash, the update popup asks first; nothing is sent unless A is pressed */
    WIIUPDATE_CrashInit(APP_NAME, APP_VERSION, CRASH_DSN, NULL);
}

int plat_popup_update(u32 raw_down, plat_popup *out)
{
    static wiiupdate_popup pop;
    int st = WIIUPDATE_Popup(raw_down, &pop);
    if (st != WIIUPDATE_POPUP_OPEN) return st == WIIUPDATE_POPUP_EXIT ? PLAT_POPUP_EXIT : PLAT_POPUP_CLOSED;
    out->title = pop.title;
    out->text = pop.text;
    out->detail = pop.detail;
    out->hint = pop.hint;
    out->progress = pop.progress;
    return PLAT_POPUP_OPEN;
}

bool plat_quit_requested(void)
{
    return power_off || reset_pressed;
}

void plat_exit(void)
{
    /* WPAD_Shutdown frees the Wii Remote state while the Bluetooth stack can
     * still deliver events for it, which crashes in libogc's __wpad_eventCB.
     * Disconnect the remotes first and let their events drain. */
    for (int ch = 0; ch < WPAD_MAX_WIIMOTES; ch++)
        WPAD_Disconnect(ch);
    usleep(300000);
    INPUT_Shutdown();
    if (power_off) SYS_ResetSystem(SYS_POWEROFF, 0, 0);
}

bool plat_widescreen_auto(void)
{
    return CONF_GetAspectRatio() == CONF_ASPECT_16_9;
}

unsigned plat_free_memory_kb(void)
{
    struct mallinfo mi = mallinfo();
    u32 a1 = (u32)SYS_GetArena1Hi() - (u32)SYS_GetArena1Lo();
    u32 a2 = (u32)SYS_GetArena2Hi() - (u32)SYS_GetArena2Lo();
    return (unsigned)((mi.fordblks + a1 + a2) / 1024);
}
