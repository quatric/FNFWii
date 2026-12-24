/* Threads, mutexes, time and audio output on the 3DS. The software mixer
 * (mix/asnd.c) feeds one ndsp channel; without the DSP firmware
 * (sdmc:/3ds/dspfirm.cdc) a thread runs it at real time and nothing is heard,
 * so songs still keep time. */
#include <3ds.h>
#include <asndlib.h>
#include <gccore.h>
#include <malloc.h>

#define MAX_THREADS 4
#define MAX_MUTEXES 4
#define WAVE_FRAMES 512
#define NWAVES      3

typedef struct {
    void *(*entry)(void *);
    void *arg;
} start_t;

static Thread threads[MAX_THREADS];
static start_t starts[MAX_THREADS];
static RecursiveLock mutexes[MAX_MUTEXES];
static bool mutex_used[MAX_MUTEXES];
static RecursiveLock mix_mutex;
static bool mix_ready;
static ndspWaveBuf waves[NWAVES];
static s16 *wave_data;
static bool have_dsp;
static Thread silent_thread;
static volatile bool silent_quit;

static void thread_main(void *p)
{
    start_t *s = p;
    s->entry(s->arg);
}

static int main_priority(void)
{
    s32 prio = 0x30;
    svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
    return prio;
}

s32 LWP_CreateThread(lwp_t *thread, void *(*entry)(void *), void *arg, void *stackbase, u32 stack_size, u8 prio)
{
    (void)stackbase;
    (void)prio;
    for (int i = 0; i < MAX_THREADS; i++) {
        if (threads[i]) continue;
        starts[i].entry = entry;
        starts[i].arg = arg;
        /* just above the game, which sleeps each frame anyway */
        threads[i] = threadCreate(thread_main, &starts[i], stack_size, main_priority() - 1, -2, false);
        if (!threads[i]) return -1;
        *thread = i + 1;
        return 0;
    }
    return -1;
}

s32 LWP_JoinThread(lwp_t thread, void **value)
{
    (void)value;
    if (!thread || thread > MAX_THREADS || !threads[thread - 1]) return -1;
    threadJoin(threads[thread - 1], U64_MAX);
    threadFree(threads[thread - 1]);
    threads[thread - 1] = NULL;
    return 0;
}

s32 LWP_MutexInit(mutex_t *mutex, bool recursive)
{
    (void)recursive;
    for (int i = 0; i < MAX_MUTEXES; i++) {
        if (mutex_used[i]) continue;
        mutex_used[i] = true;
        RecursiveLock_Init(&mutexes[i]);
        *mutex = i + 1;
        return 0;
    }
    return -1;
}

s32 LWP_MutexLock(mutex_t m)
{
    if (!m) return -1;
    RecursiveLock_Lock(&mutexes[m - 1]);
    return 0;
}

s32 LWP_MutexUnlock(mutex_t m)
{
    if (!m) return -1;
    RecursiveLock_Unlock(&mutexes[m - 1]);
    return 0;
}

u64 gettime(void)
{
    return svcGetSystemTick();
}

u64 ticks_to_microsecs(u64 ticks)
{
    return ticks / SYSCLOCK_ARM11 * 1000000 + ticks % SYSCLOCK_ARM11 * 1000000 / SYSCLOCK_ARM11;
}

void mix_lock(void)
{
    if (mix_ready) RecursiveLock_Lock(&mix_mutex);
}

void mix_unlock(void)
{
    if (mix_ready) RecursiveLock_Unlock(&mix_mutex);
}

u32 IRQ_Disable(void)
{
    mix_lock();
    return 0;
}

void IRQ_Restore(u32 level)
{
    (void)level;
    mix_unlock();
}

static void queue_wave(ndspWaveBuf *w)
{
    asnd_render(w->data_pcm16, WAVE_FRAMES);
    DSP_FlushDataCache(w->data_pcm16, WAVE_FRAMES * 4);
    ndspChnWaveBufAdd(0, w);
}

static void on_dsp_frame(void *arg)
{
    (void)arg;
    for (int i = 0; i < NWAVES; i++)
        if (waves[i].status == NDSP_WBUF_DONE) queue_wave(&waves[i]);
}

static void silent_main(void *arg)
{
    (void)arg;
    static s16 buf[WAVE_FRAMES * 2];
    u64 next = gettime();
    while (!silent_quit) {
        asnd_render(buf, WAVE_FRAMES);
        next += (u64)WAVE_FRAMES * SYSCLOCK_ARM11 / MIX_RATE;
        s64 wait = (s64)(next - gettime());
        if (wait > 0) svcSleepThread((u64)wait * 1000000000ULL / SYSCLOCK_ARM11);
    }
}

bool mix_output_open(void)
{
    RecursiveLock_Init(&mix_mutex);
    mix_ready = true;
    have_dsp = R_SUCCEEDED(ndspInit());
    if (!have_dsp) {
        silent_quit = false;
        silent_thread = threadCreate(silent_main, NULL, 0x4000, main_priority() - 1, -2, false);
        return silent_thread != NULL;
    }
    ndspSetOutputMode(NDSP_OUTPUT_STEREO);
    ndspChnReset(0);
    ndspChnSetInterp(0, NDSP_INTERP_LINEAR);
    ndspChnSetRate(0, MIX_RATE);
    ndspChnSetFormat(0, NDSP_FORMAT_STEREO_PCM16);
    float mix[12] = {1.0f, 1.0f};
    ndspChnSetMix(0, mix);
    wave_data = linearAlloc(WAVE_FRAMES * 4 * NWAVES);
    if (!wave_data) return false;
    for (int i = 0; i < NWAVES; i++) {
        waves[i] = (ndspWaveBuf){0};
        waves[i].data_pcm16 = wave_data + i * WAVE_FRAMES * 2;
        waves[i].nsamples = WAVE_FRAMES;
        queue_wave(&waves[i]);
    }
    ndspSetCallback(on_dsp_frame, NULL);
    return true;
}

void mix_output_close(void)
{
    if (have_dsp) {
        ndspSetCallback(NULL, NULL);
        ndspChnWaveBufClear(0);
        ndspExit();
        linearFree(wave_data);
    } else if (silent_thread) {
        silent_quit = true;
        threadJoin(silent_thread, U64_MAX);
        threadFree(silent_thread);
        silent_thread = NULL;
    }
}
