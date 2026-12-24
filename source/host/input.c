/* input.h from the SDL keyboard, for the desktop test build. */
#include "input.h"

#include <SDL.h>

#include "sdlport.h"
#include "util.h"

static u32 held, pressed, injected_nav;
static u8 lanes, lanes_prev;

void in_init(void) {}

void host_input_event(const SDL_Event *e)
{
    (void)e;
}

void in_update(void)
{
    const Uint8 *k = SDL_GetKeyboardState(NULL);
    u32 h = 0;
    u8 l = 0;
    if (k[SDL_SCANCODE_LEFT] || k[SDL_SCANCODE_A]) h |= ACT_LEFT, l |= 1;
    if (k[SDL_SCANCODE_DOWN] || k[SDL_SCANCODE_S]) h |= ACT_DOWN, l |= 2;
    if (k[SDL_SCANCODE_UP] || k[SDL_SCANCODE_W]) h |= ACT_UP, l |= 4;
    if (k[SDL_SCANCODE_RIGHT] || k[SDL_SCANCODE_D]) h |= ACT_RIGHT, l |= 8;
    if (k[SDL_SCANCODE_RETURN]) h |= ACT_ACCEPT | ACT_PAUSE;
    if (k[SDL_SCANCODE_ESCAPE]) h |= ACT_BACK | ACT_PAUSE;
    if (k[SDL_SCANCODE_R]) h |= ACT_RESET;
    pressed = h & ~held;
    held = h;
    lanes_prev = lanes;
    lanes = l;
    injected_nav = pressed & (ACT_LEFT | ACT_DOWN | ACT_UP | ACT_RIGHT);
}

void in_inject(u32 a)
{
    pressed |= a & ~held;
    held |= a;
    injected_nav |= a & (ACT_LEFT | ACT_DOWN | ACT_UP | ACT_RIGHT);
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
    return injected_nav;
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
    return 0;
}
const char *in_layout_hint(void)
{
    return "Keyboard";
}
