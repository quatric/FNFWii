/* The renderer on SDL2 (Wii U, Switch and the desktop test build). The canvas
 * is 1280x720, which these consoles' screens show as is (scaled to 1080p when
 * the Switch is docked). */
#include "gfx.h"

#include <SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sdlport.h"

static SDL_Window *window;
static SDL_Renderer *renderer;
static SDL_BlendMode blend_normal, blend_add, blend;
static bool widescreen = true, quit;
static u32 frames;
static texture white_tex;
/* camera: x' = a x + c y + tx, y' = b x + d y + ty */
static float cam_a = 1, cam_b, cam_c, cam_d = 1, cam_tx, cam_ty;
static char dump_path[256];

bool gfx_widescreen(void)
{
    return widescreen;
}
void gfx_set_widescreen(bool on)
{
    widescreen = on;
}
u32 gfx_frame(void)
{
    return frames;
}
float gfx_refresh_rate(void)
{
    return 60.0f;
}

texture *tex_white(void)
{
    return &white_tex;
}

static bool tex_from_rgba(texture *t, const void *rgba, int w, int h, bool nearest)
{
    t->sdl = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, w, h);
    if (!t->sdl) return false;
    SDL_UpdateTexture(t->sdl, NULL, rgba, w * 4);
    t->w = w;
    t->h = h;
    t->loaded = true;
    tex_set_nearest(t, nearest);
    return true;
}

void gfx_init(void)
{
    SDL_Init(SDL_INIT_VIDEO);
    Uint32 flags = SDL_WINDOW_SHOWN;
#ifdef FNF_HOST
    if (SDL_getenv("FNF_HEADLESS")) flags = SDL_WINDOW_HIDDEN;
#endif
    window = SDL_CreateWindow("FNFWii", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, GAME_W, GAME_H, flags);
    renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!renderer) renderer = SDL_CreateRenderer(window, -1, 0);
    SDL_RenderSetLogicalSize(renderer, GAME_W, GAME_H);
    /* textures and vertex colours are premultiplied (tools/convert.py) */
    blend_normal =
        SDL_ComposeCustomBlendMode(SDL_BLENDFACTOR_ONE, SDL_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, SDL_BLENDOPERATION_ADD,
                                   SDL_BLENDFACTOR_ONE, SDL_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, SDL_BLENDOPERATION_ADD);
    blend_add = SDL_ComposeCustomBlendMode(SDL_BLENDFACTOR_ONE, SDL_BLENDFACTOR_ONE, SDL_BLENDOPERATION_ADD,
                                           SDL_BLENDFACTOR_ONE, SDL_BLENDFACTOR_ONE, SDL_BLENDOPERATION_ADD);
    blend = blend_normal;
    u8 white[4 * 4 * 4];
    memset(white, 0xff, sizeof(white));
    tex_from_rgba(&white_tex, white, 4, 4, true);
}

void gfx_shutdown(void)
{
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
}

bool gfx_quit_requested(void)
{
    return quit;
}

void gfx_begin(void)
{
    gfx_set_camera(NULL);
    gfx_set_additive(false);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
}

static void write_bmp(const char *path)
{
    int w, h;
    SDL_GetRendererOutputSize(renderer, &w, &h);
    u8 *px = malloc((size_t)w * h * 4);
    if (!px) return;
    /* BGR24 is B, G, R in memory on any endianness, as BMP wants */
    SDL_Rect r = {0, 0, w, h};
    if (SDL_RenderReadPixels(renderer, &r, SDL_PIXELFORMAT_BGR24, px, w * 3) != 0) {
        free(px);
        return;
    }
    FILE *f = fopen(path, "wb");
    if (f) {
        int row = (w * 3 + 3) & ~3;
        u32 size = 54 + (u32)row * h;
        u8 hdr[54] = {'B', 'M'};
        u32 fields[][2] = {{2, size}, {10, 54}, {14, 40}, {18, (u32)w}, {22, (u32)h}, {34, (u32)row * h}};
        for (unsigned i = 0; i < sizeof(fields) / sizeof(fields[0]); i++)
            for (int b = 0; b < 4; b++)
                hdr[fields[i][0] + b] = (fields[i][1] >> (8 * b)) & 0xff;
        hdr[26] = 1;
        hdr[28] = 24;
        fwrite(hdr, 1, 54, f);
        u8 pad[3] = {0};
        for (int y = h - 1; y >= 0; y--) {
            fwrite(px + (size_t)y * w * 3, 1, (size_t)w * 3, f);
            fwrite(pad, 1, row - w * 3, f);
        }
        fclose(f);
    }
    free(px);
}

void gfx_end(void)
{
    if (dump_path[0]) {
        write_bmp(dump_path);
        dump_path[0] = 0;
    }
    SDL_RenderPresent(renderer);
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_QUIT) quit = true;
#ifdef FNF_HOST
        host_input_event(&e);
#endif
    }
    frames++;
}

void gfx_request_dump(const char *path)
{
    strncpy(dump_path, path, sizeof(dump_path) - 1);
}

bool gfx_screenshot(const char *path)
{
    write_bmp(path);
    return true;
}

int gfx_fb_width(void)
{
    return GAME_W;
}
int gfx_fb_height(void)
{
    return GAME_H;
}

void gfx_set_additive(bool on)
{
    blend = on ? blend_add : blend_normal;
}

void gfx_set_camera(const camera *cam)
{
    cam_a = cam_d = 1;
    cam_b = cam_c = cam_tx = cam_ty = 0;
    if (!cam) return;
    /* zoom and rotate around the centre of the canvas, like FlxCamera */
    float z = cam->zoom, co = 1, si = 0;
    if (cam->angle != 0) {
        float r = cam->angle * (float)M_PI / 180.0f;
        co = cosf(r);
        si = sinf(r);
    }
    cam_a = co * z;
    cam_b = si * z;
    cam_c = -si * z;
    cam_d = co * z;
    float px = -GAME_W / 2.0f + cam->shake_x, py = -GAME_H / 2.0f + cam->shake_y;
    cam_tx = cam_a * px + cam_c * py + GAME_W / 2.0f;
    cam_ty = cam_b * px + cam_d * py + GAME_H / 2.0f;
}

/* --- textures (the FTX1 files hold GX tiled RGB5A3 or RGBA8, big endian) --- */

#define TEX_HEADER 32
#define TF_RGB5A3  5
#define TF_RGBA8   6

static inline u32 be32(const u8 *p)
{
    return (u32)p[0] << 24 | (u32)p[1] << 16 | (u32)p[2] << 8 | p[3];
}

static u8 *decode_gx(const u8 *src, u32 size, int w, int h, int fmt)
{
    u8 *out = malloc((size_t)w * h * 4);
    if (!out) return NULL;
    const u8 *end = src + size;
    int tile_bytes = fmt == TF_RGBA8 ? 64 : 32;
    for (int ty = 0; ty < h; ty += 4)
        for (int tx = 0; tx < w; tx += 4, src += tile_bytes) {
            if (src + tile_bytes > end) return out;
            for (int i = 0; i < 16; i++) {
                int x = tx + (i & 3), y = ty + (i >> 2);
                if (x >= w || y >= h) continue;
                u8 *d = out + ((size_t)y * w + x) * 4;
                if (fmt == TF_RGBA8) {
                    d[3] = src[i * 2];
                    d[0] = src[i * 2 + 1];
                    d[1] = src[32 + i * 2];
                    d[2] = src[32 + i * 2 + 1];
                } else {
                    u16 v = (u16)(src[i * 2] << 8 | src[i * 2 + 1]);
                    if (v & 0x8000) {
                        d[0] = ((v >> 10) & 31) * 255 / 31;
                        d[1] = ((v >> 5) & 31) * 255 / 31;
                        d[2] = (v & 31) * 255 / 31;
                        d[3] = 255;
                    } else {
                        d[0] = ((v >> 8) & 15) * 17;
                        d[1] = ((v >> 4) & 15) * 17;
                        d[2] = (v & 15) * 17;
                        d[3] = ((v >> 12) & 7) * 255 / 7;
                    }
                }
            }
        }
    return out;
}

bool tex_load_mem(texture *t, const void *buf, int size, bool nearest)
{
    memset(t, 0, sizeof(*t));
    const u8 *p = buf;
    if (size < TEX_HEADER || memcmp(p, "FTX1", 4) != 0) return false;
    int w = p[4] << 8 | p[5], h = p[6] << 8 | p[7], fmt = p[8];
    u32 len = be32(p + 12);
    if (len + TEX_HEADER > (u32)size || (fmt != TF_RGB5A3 && fmt != TF_RGBA8)) return false;
    u8 *rgba_px = decode_gx(p + TEX_HEADER, len, w, h, fmt);
    if (!rgba_px) return false;
    bool ok = tex_from_rgba(t, rgba_px, w, h, nearest);
    free(rgba_px);
    return ok;
}

bool tex_load(texture *t, const char *path, bool nearest)
{
    memset(t, 0, sizeof(*t));
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    u8 *buf = n > 0 ? malloc(n) : NULL;
    bool ok = buf && fread(buf, 1, n, f) == (size_t)n && tex_load_mem(t, buf, (int)n, nearest);
    free(buf);
    fclose(f);
    return ok;
}

void tex_set_nearest(texture *t, bool nearest)
{
    if (t && t->sdl) SDL_SetTextureScaleMode(t->sdl, nearest ? SDL_ScaleModeNearest : SDL_ScaleModeLinear);
}

void tex_free(texture *t)
{
    if (!t) return;
    if (t->sdl) SDL_DestroyTexture(t->sdl);
    memset(t, 0, sizeof(*t));
}

/* --- drawing --- */

static inline SDL_Color premul(u32 c)
{
    u32 a = c & 0xff;
    SDL_Color o = {(c >> 24) & 0xff, (c >> 16) & 0xff, (c >> 8) & 0xff, (u8)a};
    if (a != 0xff) {
        o.r = (o.r * a + 127) / 255;
        o.g = (o.g * a + 127) / 255;
        o.b = (o.b * a + 127) / 255;
    }
    return o;
}

static void draw_quad(texture *t, const float x[4], const float y[4], const float u[4], const float v[4], u32 color)
{
    SDL_Vertex vert[4];
    SDL_Color c = premul(color);
    for (int i = 0; i < 4; i++) {
        vert[i].position.x = cam_a * x[i] + cam_c * y[i] + cam_tx;
        vert[i].position.y = cam_b * x[i] + cam_d * y[i] + cam_ty;
        vert[i].color = c;
        vert[i].tex_coord.x = u[i];
        vert[i].tex_coord.y = v[i];
    }
    static const int idx[6] = {0, 1, 2, 0, 2, 3};
    SDL_SetTextureBlendMode(t->sdl, blend);
    SDL_RenderGeometry(renderer, t->sdl, vert, 4, idx, 6);
}

void gfx_draw_pts(texture *t, const float pts[8], const float uv[8], u32 color)
{
    if (!t) t = &white_tex;
    if (!t->loaded || (color & 0xff) == 0) return;
    float x[4], y[4], u[4], v[4];
    for (int i = 0; i < 4; i++) {
        x[i] = pts[i * 2];
        y[i] = pts[i * 2 + 1];
        u[i] = uv[i * 2];
        v[i] = uv[i * 2 + 1];
    }
    draw_quad(t, x, y, u, v, color);
}

void gfx_draw(const gfx_quad *q)
{
    texture *t = q->tex ? q->tex : &white_tex;
    if (!t->loaded || (q->color & 0xff) == 0) return;
    float u0 = q->u / t->w, v0 = q->v / t->h;
    float u1 = (q->u + q->uw) / t->w, v1 = (q->v + q->vh) / t->h;
    if (!q->tex) {
        u0 = v0 = 0;
        u1 = v1 = 1;
    }
    if (q->flip_x) {
        float s = u0;
        u0 = u1;
        u1 = s;
    }
    if (q->flip_y) {
        float s = v0;
        v0 = v1;
        v1 = s;
    }
    float px[4] = {0, q->w, q->w, 0};
    float py[4] = {0, 0, q->h, q->h};
    float uu[4] = {u0, u1, u1, u0};
    float vv[4] = {v0, v0, v1, v1};
    if (q->angle != 0) {
        float r = q->angle * (float)M_PI / 180.0f;
        float c = cosf(r), s = sinf(r);
        for (int i = 0; i < 4; i++) {
            float dx = px[i] - q->ox, dy = py[i] - q->oy;
            px[i] = q->ox + dx * c - dy * s;
            py[i] = q->oy + dx * s + dy * c;
        }
    }
    for (int i = 0; i < 4; i++) {
        px[i] += q->x;
        py[i] += q->y;
    }
    draw_quad(t, px, py, uu, vv, q->color);
}

void gfx_rect(float x, float y, float w, float h, u32 color)
{
    gfx_quad q = {0};
    q.x = x;
    q.y = y;
    q.w = w;
    q.h = h;
    q.color = color;
    gfx_draw(&q);
}
