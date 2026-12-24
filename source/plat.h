/* What the shared game needs from the console it runs on. Each port implements
 * this, gfx.h, input.h and the ASND voice API in its own folder under source/. */
#ifndef PLAT_H
#define PLAT_H

#include <gctypes.h>
#include <stdbool.h>

/* The update notice, drawn over any scene. */
typedef struct {
    const char *title, *text, *detail, *hint; /* detail and hint may be NULL or "" */
    int progress;                             /* 0-100 while updating, else -1 */
} plat_popup;

enum { PLAT_POPUP_CLOSED, PLAT_POPUP_OPEN, PLAT_POPUP_EXIT };

void plat_init(void); /* after gfx_init and in_init: storage, power buttons */
/* Starts the update check and the crash reporter (neither during an autotest). */
void plat_updates_start(const char *argv0, bool check, bool autotest);
int plat_popup_update(u32 raw_down, plat_popup *out);
bool plat_quit_requested(void);  /* power, reset or the system asked the app to close */
void plat_exit(void);            /* end of main, after audio_shutdown */
bool plat_widescreen_auto(void); /* the console's TV aspect setting */
unsigned plat_free_memory_kb(void);

/* Folders that may hold the data/ folder, the first one that does wins. */
extern const char *const plat_data_dirs[];
/* The missing-data screen: where the data folder goes. */
extern const char plat_data_hint[];

#endif
