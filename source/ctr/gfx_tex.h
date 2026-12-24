/* 3DS: the converter's GX texture data is re-tiled into a PICA200 texture. */
#ifndef GFX_TEX_H
#define GFX_TEX_H

#include <citro3d.h>
#include <stdbool.h>

#define GFX_DUMP_EXT "bmp"

typedef struct {
    C3D_Tex tex;
    int w, h; /* texture size in pixels (powers of two) */
    bool loaded;
} texture;

#endif
