/* Threads, mutexes, time and audio output on SDL2 (Wii U, Switch and the
 * desktop test build). */
#include <SDL.h>
#include <asndlib.h>
#include <gccore.h>

#define MAX_THREADS 8
#define MAX_MUTEXES 8

typedef struct {
    void *(*entry)(void *);
    void *arg;
} start_t;

static SDL_Thread *threads[MAX_THREADS];
static start_t starts[MAX_THREADS];
static SDL_mutex *mutexes[MAX_MUTEXES];
static SDL_mutex *mix_mutex;
static SDL_AudioDeviceID device;

static int thread_main(void *p)
{
    start_t *s = p;
    s->entry(s->arg);
    return 0;
}

s32 LWP_CreateThread(lwp_t *thread, void *(*entry)(void *), void *arg, void *stackbase, u32 stack_size, u8 prio)
{
    (void)stackbase;
    (void)prio;
    for (int i = 0; i < MAX_THREADS; i++) {
        if (threads[i]) continue;
        starts[i].entry = entry;
        starts[i].arg = arg;
        threads[i] = SDL_CreateThreadWithStackSize(thread_main, "audio decode", stack_size, &starts[i]);
        if (!threads[i]) return -1;
        *thread = i + 1;
        return 0;
    }
    return -1;
}

s32 LWP_JoinThread(lwp_t thread, void **value)
{
    (void)value;
    if (thread == LWP_THREAD_NULL || thread > MAX_THREADS || !threads[thread - 1]) return -1;
    SDL_WaitThread(threads[thread - 1], NULL);
    threads[thread - 1] = NULL;
    return 0;
}

s32 LWP_MutexInit(mutex_t *mutex, bool recursive)
{
    (void)recursive; /* SDL mutexes are recursive */
    for (int i = 0; i < MAX_MUTEXES; i++) {
        if (mutexes[i]) continue;
        mutexes[i] = SDL_CreateMutex();
        if (!mutexes[i]) return -1;
        *mutex = i + 1;
        return 0;
    }
    return -1;
}

s32 LWP_MutexLock(mutex_t m)
{
    return m && mutexes[m - 1] ? SDL_LockMutex(mutexes[m - 1]) : -1;
}

s32 LWP_MutexUnlock(mutex_t m)
{
    return m && mutexes[m - 1] ? SDL_UnlockMutex(mutexes[m - 1]) : -1;
}

u64 gettime(void)
{
    return SDL_GetPerformanceCounter();
}

u64 ticks_to_microsecs(u64 ticks)
{
    u64 freq = SDL_GetPerformanceFrequency();
    return ticks / freq * 1000000 + ticks % freq * 1000000 / freq;
}

/* --- audio --- */

void mix_lock(void)
{
    if (mix_mutex) SDL_LockMutex(mix_mutex);
}

void mix_unlock(void)
{
    if (mix_mutex) SDL_UnlockMutex(mix_mutex);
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

static void audio_callback(void *user, Uint8 *stream, int len)
{
    (void)user;
    asnd_render((int16_t *)stream, len / 4);
#ifdef FNF_HOST
    if (SDL_getenv("FNF_MUTE")) SDL_memset(stream, 0, len);
#endif
}

bool mix_output_open(void)
{
    if (!mix_mutex) mix_mutex = SDL_CreateMutex();
    if (!mix_mutex || SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) return false;
    SDL_AudioSpec want = {0};
    want.freq = MIX_RATE;
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    want.samples = 1024;
    want.callback = audio_callback;
    device = SDL_OpenAudioDevice(NULL, 0, &want, NULL, 0);
    if (!device) return false;
    SDL_PauseAudioDevice(device, 0);
    return true;
}

void mix_output_close(void)
{
    if (device) SDL_CloseAudioDevice(device);
    device = 0;
}
