/* input.h on the 3DS: the D-pad, the Circle Pad and the face diamond (Y B X A)
 * play the notes; L and R also play left and right. */
#include "input.h"

#include <3ds.h>

#include "util.h"

/* the Wii's A and B bits, which plat_popup_update reads */
#define RAW_A 0x0008
#define RAW_B 0x0004

static u32 held, pressed, prev_held;
static u8 lanes, lanes_prev;
static u32 raw_down;
static u32 nav_out, nav_dir;
static double nav_next;

void in_init(void)
{
}

void in_update(void)
{
    hidScanInput();
    u32 k = hidKeysHeld(), d = hidKeysDown();
    raw_down = ((d & KEY_A) ? RAW_A : 0) | ((d & KEY_B) ? RAW_B : 0);
    u32 h = 0;
    u8 l = 0;
    if (k & KEY_LEFT) h |= ACT_LEFT, l |= 1; /* D-pad or Circle Pad */
    if (k & KEY_DOWN) h |= ACT_DOWN, l |= 2;
    if (k & KEY_UP) h |= ACT_UP, l |= 4;
    if (k & KEY_RIGHT) h |= ACT_RIGHT, l |= 8;
    if (k & (KEY_Y | KEY_L)) l |= 1;
    if (k & KEY_B) l |= 2;
    if (k & KEY_X) l |= 4;
    if (k & (KEY_A | KEY_R)) l |= 8;
    if (k & KEY_A) h |= ACT_ACCEPT;
    if (k & KEY_B) h |= ACT_BACK;
    if (k & KEY_START) h |= ACT_PAUSE;
    if (k & KEY_SELECT) h |= ACT_RESET;

    prev_held = held;
    held = h;
    pressed = held & ~prev_held;
    lanes_prev = lanes;
    lanes = l;

    /* key repeat for menus: first after 0.4 s, then every 0.08 s */
    u32 dirs = held & (ACT_LEFT | ACT_DOWN | ACT_UP | ACT_RIGHT);
    double now = now_ms();
    nav_out = pressed & dirs;
    if (dirs != nav_dir) {
        nav_dir = dirs;
        nav_next = now + 400;
    } else if (dirs && now >= nav_next) {
        nav_out = dirs;
        nav_next = now + 80;
    }
}

/* autotest: actions pressed for this one frame */
void in_inject(u32 a)
{
    pressed |= a & ~held;
    held |= a;
    if (a & ACT_ACCEPT) raw_down |= RAW_A;
    if (a & ACT_BACK) raw_down |= RAW_B;
    nav_out |= a & (ACT_LEFT | ACT_DOWN | ACT_UP | ACT_RIGHT);
}

u32 in_held(void)
{
    return held;
}
u32 in_pressed(void)
{
    return pressed;
}
u32 in_nav(void)
{
    return nav_out;
}
u8 in_lanes_held(void)
{
    return lanes;
}
u8 in_lanes_pressed(void)
{
    return lanes & ~lanes_prev;
}
u8 in_lanes_released(void)
{
    return lanes_prev & ~lanes;
}
u32 in_raw_down(void)
{
    return raw_down;
}
const char *in_layout_hint(void)
{
    return "3DS";
}
