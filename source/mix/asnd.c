/* libogc's ASND in software, for the ports without it (see compat/asndlib.h).
 * The mixing runs in asnd_render, which the port calls from its audio thread,
 * so the voice callbacks run there too with the mixer lock held. As with
 * libogc, a voice with a callback gets it whenever nothing is queued behind the
 * buffer it is playing. Based on GodModeU's ASND. */
#include <asndlib.h>
#include <string.h>

#define CHUNK 256

typedef struct {
    int state; /* SND_UNUSED / SND_WORKING */
    bool paused, starved;
    int format;
    uint32_t step; /* source frames per output frame, 16.16 */
    uint64_t pos;  /* in the current buffer, 16.16 frames */
    const int16_t *buf;
    uint32_t frames;
    const int16_t *next;
    uint32_t next_frames;
    int vol_l, vol_r; /* 0 .. 256 */
    ASNDVoiceCallback cb;
} voice_t;

static voice_t v[MAX_SND_VOICES];
static bool inited, paused_all;
static int32_t mixbuf[CHUNK * 2];

static int frame_bytes(int fmt)
{
    return fmt == VOICE_MONO_16BIT ? 2 : 4;
}

void ASND_Init(void)
{
    if (inited) return;
    memset(v, 0, sizeof(v));
    inited = mix_output_open();
}

void ASND_End(void)
{
    if (!inited) return;
    mix_lock();
    for (int n = 0; n < MAX_SND_VOICES; n++)
        v[n].state = SND_UNUSED;
    mix_unlock();
    mix_output_close();
    inited = false;
}

void ASND_Pause(int32_t paused)
{
    mix_lock();
    paused_all = paused != 0;
    mix_unlock();
}

/* The current buffer ran out: move to the queued one, wait for the callback to queue one, or stop. */
static void advance(voice_t *vc)
{
    vc->pos = 0;
    if (vc->next) {
        vc->buf = vc->next;
        vc->frames = vc->next_frames;
        vc->next = NULL;
    } else if (vc->cb) {
        vc->starved = true; /* silent until the callback queues more */
        vc->buf = NULL;
    } else {
        vc->state = SND_UNUSED;
        vc->buf = NULL;
    }
}

static void mix_chunk(int16_t *out, int count)
{
    memset(mixbuf, 0, count * 2 * sizeof(int32_t));
    for (int n = 0; !paused_all && n < MAX_SND_VOICES; n++) {
        voice_t *vc = &v[n];
        if (vc->state != SND_WORKING || vc->paused) continue;
        if (vc->cb && !vc->next) vc->cb(n);
        bool stereo = vc->format == VOICE_STEREO_16BIT;
        for (int i = 0; i < count && vc->state == SND_WORKING && vc->buf; i++) {
            uint32_t f = (uint32_t)(vc->pos >> 16);
            if (f >= vc->frames) {
                advance(vc);
                if (vc->cb && !vc->next && vc->state == SND_WORKING) vc->cb(n);
                if (vc->state != SND_WORKING || !vc->buf) break;
                f = 0;
            }
            /* linear interpolation towards the next frame of this buffer */
            uint32_t g = f + 1 < vc->frames ? f + 1 : f;
            int k = (int)(vc->pos & 0xffff) >> 1; /* 0..32767 */
            int l = stereo ? vc->buf[f * 2] : vc->buf[f];
            int r = stereo ? vc->buf[f * 2 + 1] : l;
            if (k) {
                int l1 = stereo ? vc->buf[g * 2] : vc->buf[g];
                int r1 = stereo ? vc->buf[g * 2 + 1] : l1;
                l += (l1 - l) * k >> 15;
                r += (r1 - r) * k >> 15;
            }
            mixbuf[i * 2] += l * vc->vol_l >> 8;
            mixbuf[i * 2 + 1] += r * vc->vol_r >> 8;
            vc->pos += vc->step;
        }
    }
    for (int i = 0; i < count * 2; i++) {
        int32_t s = mixbuf[i];
        out[i] = s > 32767 ? 32767 : s < -32768 ? -32768 : (int16_t)s;
    }
}

void asnd_render(int16_t *out, int frames)
{
    mix_lock();
    while (frames > 0) {
        int n = frames < CHUNK ? frames : CHUNK;
        mix_chunk(out, n);
        out += n * 2;
        frames -= n;
    }
    mix_unlock();
}

static int volume_scale(int vol)
{
    return vol < 0 ? 0 : vol >= 255 ? 256 : vol;
}

int32_t ASND_SetVoice(int32_t n, int32_t format, int32_t pitch, int32_t delay, void *snd, int32_t size, int32_t vl,
                      int32_t vr, ASNDVoiceCallback cb)
{
    (void)delay;
    if (!inited || n < 0 || n >= MAX_SND_VOICES || !snd || size <= 0) return SND_INVALID;
    mix_lock();
    voice_t *vc = &v[n];
    memset(vc, 0, sizeof(*vc));
    vc->format = format;
    vc->step = (uint32_t)(((uint64_t)(pitch > 0 ? pitch : MIX_RATE) << 16) / MIX_RATE);
    vc->buf = snd;
    vc->frames = size / frame_bytes(format);
    vc->vol_l = volume_scale(vl);
    vc->vol_r = volume_scale(vr);
    vc->cb = cb;
    vc->state = SND_WORKING;
    mix_unlock();
    return SND_OK;
}

int32_t ASND_AddVoice(int32_t n, void *snd, int32_t size)
{
    if (!inited || n < 0 || n >= MAX_SND_VOICES || !snd || size <= 0) return SND_INVALID;
    mix_lock();
    voice_t *vc = &v[n];
    int32_t r = SND_OK;
    uint32_t frames = size / frame_bytes(vc->format);
    if (vc->state != SND_WORKING) {
        r = SND_INVALID;
    } else if (vc->starved) {
        vc->buf = snd;
        vc->frames = frames;
        vc->pos = 0;
        vc->starved = false;
    } else if (vc->next) {
        r = SND_BUSY;
    } else {
        vc->next = snd;
        vc->next_frames = frames;
    }
    mix_unlock();
    return r;
}

int32_t ASND_StopVoice(int32_t n)
{
    if (n < 0 || n >= MAX_SND_VOICES) return SND_INVALID;
    mix_lock();
    v[n].state = SND_UNUSED;
    v[n].buf = v[n].next = NULL;
    mix_unlock();
    return SND_OK;
}

int32_t ASND_PauseVoice(int32_t n, int32_t pause)
{
    if (n < 0 || n >= MAX_SND_VOICES) return SND_INVALID;
    mix_lock();
    v[n].paused = pause != 0;
    mix_unlock();
    return SND_OK;
}

int32_t ASND_StatusVoice(int32_t n)
{
    if (n < 0 || n >= MAX_SND_VOICES) return SND_INVALID;
    if (v[n].state != SND_WORKING) return SND_UNUSED;
    return v[n].paused || v[n].starved ? SND_WAITING : SND_WORKING;
}

int32_t ASND_ChangeVolumeVoice(int32_t n, int32_t vl, int32_t vr)
{
    if (n < 0 || n >= MAX_SND_VOICES) return SND_INVALID;
    v[n].vol_l = volume_scale(vl);
    v[n].vol_r = volume_scale(vr);
    return SND_OK;
}

int32_t ASND_TestPointer(int32_t n, void *p)
{
    if (n < 0 || n >= MAX_SND_VOICES) return SND_INVALID;
    return v[n].buf == p ? 1 : v[n].next == p ? 2 : 0;
}
