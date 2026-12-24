/* Wii: a GX texture object and its tiled data. */
#ifndef GFX_TEX_H
#define GFX_TEX_H

#include <gccore.h>
#include <stdbool.h>

#define GFX_DUMP_EXT "yuv"

typedef struct {
    GXTexObj obj;
    void *data;
    int w, h; /* texture size in pixels */
    bool loaded;
} texture;

#endif
