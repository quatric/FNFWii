/* Shared by the SDL2 ports' own files. */
#ifndef SDL_PORT_H
#define SDL_PORT_H

#include <SDL.h>
#include <stdbool.h>

bool gfx_quit_requested(void);
void gfx_shutdown(void);
#ifdef FNF_HOST
void host_input_event(const SDL_Event *e);
#endif

#endif
