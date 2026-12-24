/* The 3DS renderer (citro3d). The 1280x720 canvas is scaled onto the top
 * screen (400x225 between two thin bars); the bottom screen holds a text
 * console. */
#include "gfx.h"

#include <3ds.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "shader_shbin.h"

#define SCREEN_W  400
#define SCREEN_H  240
#define SCALE     ((float)SCREEN_W / GAME_W)
#define OFFSET_Y  ((SCREEN_H - GAME_H * SCALE) / 2)
#define MAX_VERTS (6 * 4096)

#define DISPLAY_FLAGS                                                                                                  \
    (GX_TRANSFER_FLIP_VERT(0) | GX_TRANSFER_OUT_TILED(0) | GX_TRANSFER_RAW_COPY(0) |                                   \
     GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8) |                     \
     GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO))

typedef struct {
    float x, y, u, v;
    u32 color; /* bytes R, G, B, A */
} vtx;

static C3D_RenderTarget *target;
static DVLB_s *dvlb;
static shaderProgram_s program;
static C3D_Mtx projection;
static int proj_loc;
static vtx *vbo;
static int used, batch_start;
static C3D_Tex *bound;
static bool additive, widescreen = true;
static u32 frames;
static texture white_tex;
static float cam_a = 1, cam_b, cam_c, cam_d = 1, cam_tx, cam_ty;
static char dump_path[256];
/* textures freed during a frame may still be in its command list */
static C3D_Tex dead[64];
static int ndead;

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
    return 59.83f;
}
texture *tex_white(void)
{
    return &white_tex;
}

static void apply_blend(void)
{
    if (additive)
        C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_ONE, GPU_ONE, GPU_ONE, GPU_ONE);
    else
        C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_ONE, GPU_ONE_MINUS_SRC_ALPHA, GPU_ONE,
                       GPU_ONE_MINUS_SRC_ALPHA);
}

static void flush_batch(void)
{
    if (used > batch_start) C3D_DrawArrays(GPU_TRIANGLES, batch_start, used - batch_start);
    batch_start = used;
}

static bool tex_alloc(texture *t, int w, int h, GPU_TEXCOLOR fmt, bool nearest)
{
    int tw = 8, th = 8;
    while (tw < w)
        tw *= 2;
    while (th < h)
        th *= 2;
    if (tw > 1024 || th > 1024 || !C3D_TexInit(&t->tex, tw, th, fmt)) return false;
    C3D_TexSetWrap(&t->tex, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
    t->w = tw;
    t->h = th;
    t->loaded = true;
    tex_set_nearest(t, nearest);
    return true;
}

void gfx_init(void)
{
    gfxInitDefault();
    consoleInit(GFX_BOTTOM, NULL);
    gfxSetDoubleBuffering(GFX_BOTTOM, false);
    printf("\n FNFWii " APP_VERSION "\n\n"
           " Notes: D-pad, Circle Pad or Y B X A\n"
           " Pause: START    Restart: SELECT\n");
    C3D_Init(C3D_DEFAULT_CMDBUF_SIZE * 2);
    target = C3D_RenderTargetCreate(SCREEN_H, SCREEN_W, GPU_RB_RGBA8, GPU_RB_DEPTH24_STENCIL8);
    C3D_RenderTargetSetOutput(target, GFX_TOP, GFX_LEFT, DISPLAY_FLAGS);

    dvlb = DVLB_ParseFile((u32 *)shader_shbin, shader_shbin_size);
    shaderProgramInit(&program);
    shaderProgramSetVsh(&program, &dvlb->DVLE[0]);
    C3D_BindProgram(&program);
    proj_loc = shaderInstanceGetUniformLocation(program.vertexShader, "projection");

    C3D_AttrInfo *attr = C3D_GetAttrInfo();
    AttrInfo_Init(attr);
    AttrInfo_AddLoader(attr, 0, GPU_FLOAT, 2);
    AttrInfo_AddLoader(attr, 1, GPU_FLOAT, 2);
    AttrInfo_AddLoader(attr, 2, GPU_UNSIGNED_BYTE, 4);
    vbo = linearAlloc(MAX_VERTS * sizeof(vtx));
    C3D_BufInfo *buf = C3D_GetBufInfo();
    BufInfo_Init(buf);
    BufInfo_Add(buf, vbo, sizeof(vtx), 3, 0x210);

    C3D_TexEnv *env = C3D_GetTexEnv(0);
    C3D_TexEnvInit(env);
    C3D_TexEnvSrc(env, C3D_Both, GPU_TEXTURE0, GPU_PRIMARY_COLOR, 0);
    C3D_TexEnvFunc(env, C3D_Both, GPU_MODULATE);
    C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
    C3D_CullFace(GPU_CULL_NONE);
    Mtx_OrthoTilt(&projection, 0, SCREEN_W, SCREEN_H, 0, 0, 1, true);

    if (tex_alloc(&white_tex, 8, 8, GPU_RGBA8, true)) {
        memset(white_tex.tex.data, 0xff, 8 * 8 * 4);
        C3D_TexFlush(&white_tex.tex);
    }
}

void gfx_shutdown(void)
{
    linearFree(vbo);
    shaderProgramFree(&program);
    DVLB_Free(dvlb);
    C3D_Fini();
    gfxExit();
}

void gfx_begin(void)
{
    C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
    for (int i = 0; i < ndead; i++)
        C3D_TexDelete(&dead[i]);
    ndead = 0;
    C3D_RenderTargetClear(target, C3D_CLEAR_ALL, 0x000000FF, 0);
    C3D_FrameDrawOn(target);
    /* keep art outside the canvas out of the bars (framebuffer x is screen y) */
    C3D_SetScissor(GPU_SCISSOR_NORMAL, (u32)OFFSET_Y, 0, SCREEN_H - (u32)OFFSET_Y, SCREEN_W);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, proj_loc, &projection);
    used = batch_start = 0;
    bound = NULL;
    additive = false;
    apply_blend();
    gfx_set_camera(NULL);
}

/* The top screen as drawn, 24-bit BMP. */
static void write_bmp(const char *path)
{
    u8 *lin = linearAlloc(SCREEN_W * SCREEN_H * 3);
    if (!lin) return;
    C3D_FrameBegin(C3D_FRAME_SYNCDRAW); /* waits for the frame just ended */
    C3D_SyncDisplayTransfer((u32 *)target->frameBuf.colorBuf, GX_BUFFER_DIM(SCREEN_H, SCREEN_W), (u32 *)lin,
                            GX_BUFFER_DIM(SCREEN_H, SCREEN_W), DISPLAY_FLAGS);
    C3D_FrameEnd(0);
    GSPGPU_InvalidateDataCache(lin, SCREEN_W * SCREEN_H * 3);
    FILE *f = fopen(path, "wb");
    if (f) {
        u32 row = SCREEN_W * 3, size = 54 + row * SCREEN_H;
        u8 hdr[54] = {'B', 'M'};
        u32 fields[][2] = {{2, size}, {10, 54}, {14, 40}, {18, SCREEN_W}, {22, SCREEN_H}, {34, row * SCREEN_H}};
        for (unsigned i = 0; i < sizeof(fields) / sizeof(fields[0]); i++)
            for (int b = 0; b < 4; b++)
                hdr[fields[i][0] + b] = (fields[i][1] >> (8 * b)) & 0xff;
        hdr[26] = 1;
        hdr[28] = 24;
        fwrite(hdr, 1, 54, f);
        /* the framebuffer is rotated: column x bottom to top is one row of lin */
        static u8 line[SCREEN_W * 3];
        for (int y = SCREEN_H - 1; y >= 0; y--) {
            for (int x = 0; x < SCREEN_W; x++)
                memcpy(line + x * 3, lin + (x * SCREEN_H + (SCREEN_H - 1 - y)) * 3, 3);
            fwrite(line, 1, row, f);
        }
        fclose(f);
    }
    linearFree(lin);
}

void gfx_end(void)
{
    flush_batch();
    GSPGPU_FlushDataCache(vbo, used * sizeof(vtx));
    C3D_FrameEnd(0);
    if (dump_path[0]) {
        write_bmp(dump_path);
        dump_path[0] = 0;
    }
    frames++;
}

void gfx_request_dump(const char *path)
{
    strncpy(dump_path, path, sizeof(dump_path) - 1);
}

bool gfx_screenshot(const char *path)
{
    gfx_request_dump(path);
    return true;
}

int gfx_fb_width(void)
{
    return SCREEN_W;
}
int gfx_fb_height(void)
{
    return SCREEN_H;
}

void gfx_set_additive(bool on)
{
    if (on == additive) return;
    flush_batch();
    additive = on;
    apply_blend();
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

/* PICA textures are 8x8 tiles, the texels inside in Morton order. */
static inline u32 morton(int x, int y, int tw)
{
    u32 m = (x & 1) | (y & 1) << 1 | (x & 2) << 1 | (y & 2) << 2 | (x & 4) << 2 | (y & 4) << 3;
    return ((u32)(y >> 3) * (tw >> 3) + (x >> 3)) * 64 + m;
}

static void retile(texture *t, const u8 *src, u32 size, int w, int h, int fmt)
{
    const u8 *end = src + size;
    u16 *d16 = t->tex.data;
    u32 *d32 = t->tex.data;
    int tile_bytes = fmt == TF_RGBA8 ? 64 : 32;
    memset(t->tex.data, 0, t->tex.size);
    for (int ty = 0; ty < h; ty += 4)
        for (int tx = 0; tx < w; tx += 4, src += tile_bytes) {
            if (src + tile_bytes > end) return;
            for (int i = 0; i < 16; i++) {
                int x = tx + (i & 3), y = ty + (i >> 2);
                if (x >= w || y >= h) continue;
                u32 o = morton(x, y, t->w);
                if (fmt == TF_RGBA8) {
                    d32[o] = (u32)src[i * 2 + 1] << 24 | (u32)src[32 + i * 2] << 16 | (u32)src[32 + i * 2 + 1] << 8 |
                             src[i * 2];
                } else {
                    u16 v = (u16)(src[i * 2] << 8 | src[i * 2 + 1]);
                    u32 r, g, b, a;
                    if (v & 0x8000) {
                        r = (v >> 11) & 15;
                        g = (v >> 6) & 15;
                        b = (v >> 1) & 15;
                        a = 15;
                    } else {
                        r = (v >> 8) & 15;
                        g = (v >> 4) & 15;
                        b = v & 15;
                        a = ((v >> 12) & 7) * 15 / 7;
                    }
                    d16[o] = (u16)(r << 12 | g << 8 | b << 4 | a);
                }
            }
        }
}

bool tex_load_mem(texture *t, const void *buf, int size, bool nearest)
{
    memset(t, 0, sizeof(*t));
    const u8 *p = buf;
    if (size < TEX_HEADER || memcmp(p, "FTX1", 4) != 0) return false;
    int w = p[4] << 8 | p[5], h = p[6] << 8 | p[7], fmt = p[8];
    u32 len = be32(p + 12);
    if (len + TEX_HEADER > (u32)size || (fmt != TF_RGB5A3 && fmt != TF_RGBA8)) return false;
    if (!tex_alloc(t, w, h, fmt == TF_RGBA8 ? GPU_RGBA8 : GPU_RGBA4, nearest)) return false;
    retile(t, p + TEX_HEADER, len, w, h, fmt);
    C3D_TexFlush(&t->tex);
    return true;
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
    if (!t || !t->loaded) return;
    GPU_TEXTURE_FILTER_PARAM f = nearest ? GPU_NEAREST : GPU_LINEAR;
    C3D_TexSetFilter(&t->tex, f, f);
}

void tex_free(texture *t)
{
    if (!t || !t->loaded) return;
    if (bound == &t->tex) {
        flush_batch();
        bound = NULL;
    }
    if (ndead < (int)(sizeof(dead) / sizeof(dead[0])))
        dead[ndead++] = t->tex;
    else
        C3D_TexDelete(&t->tex);
    memset(t, 0, sizeof(*t));
}

/* --- drawing --- */

static inline u32 premul(u32 c)
{
    u32 a = c & 0xff, r = c >> 24, g = (c >> 16) & 0xff, b = (c >> 8) & 0xff;
    if (a != 0xff) {
        r = (r * a + 127) / 255;
        g = (g * a + 127) / 255;
        b = (b * a + 127) / 255;
    }
    return r | g << 8 | b << 16 | a << 24; /* bytes R, G, B, A */
}

static void draw_quad(texture *t, const float x[4], const float y[4], const float u[4], const float v[4], u32 color)
{
    if (used + 6 > MAX_VERTS) return;
    if (bound != &t->tex) {
        flush_batch();
        bound = &t->tex;
        C3D_TexBind(0, &t->tex);
    }
    u32 c = premul(color);
    float sx[4], sy[4];
    for (int i = 0; i < 4; i++) {
        sx[i] = (cam_a * x[i] + cam_c * y[i] + cam_tx) * SCALE;
        sy[i] = (cam_b * x[i] + cam_d * y[i] + cam_ty) * SCALE + OFFSET_Y;
    }
    static const u8 order[6] = {0, 1, 2, 0, 2, 3};
    vtx *o = vbo + used;
    for (int k = 0; k < 6; k++) {
        int i = order[k];
        /* PICA textures count v from the last row, the converter from the first */
        o[k] = (vtx){sx[i], sy[i], u[i], 1.0f - v[i], c};
    }
    used += 6;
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
