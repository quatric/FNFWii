/* SDL2: the converter's GX texture data is decoded into an SDL texture. */
#ifndef GFX_TEX_H
#define GFX_TEX_H

#include <SDL.h>
#include <stdbool.h>

#define GFX_DUMP_EXT "bmp"

typedef struct {
    SDL_Texture *sdl;
    int w, h; /* texture size in pixels */
    bool loaded;
} texture;

#endif
