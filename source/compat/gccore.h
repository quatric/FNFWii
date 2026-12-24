/* The parts of libogc's <gccore.h> that the shared code uses, for the ports
 * without libogc: threads, mutexes and the "interrupts off" section that
 * guards the audio voices (the mixer lock here). Each port's os.c implements
 * them. */
#ifndef COMPAT_GCCORE_H
#define COMPAT_GCCORE_H

#include <malloc.h>
#include <stdlib.h>
#include <string.h>

#include "gctypes.h"
#include "ogc/lwp_watchdog.h"

typedef u32 lwp_t;
typedef u32 mutex_t;
#define LWP_THREAD_NULL 0
#define LWP_MUTEX_NULL  0

s32 LWP_CreateThread(lwp_t *thread, void *(*entry)(void *), void *arg, void *stackbase, u32 stack_size, u8 prio);
s32 LWP_JoinThread(lwp_t thread, void **value);
s32 LWP_MutexInit(mutex_t *mutex, bool recursive);
s32 LWP_MutexLock(mutex_t mutex);
s32 LWP_MutexUnlock(mutex_t mutex);

u32 IRQ_Disable(void); /* takes the mixer lock (recursive) */
void IRQ_Restore(u32 level);

#ifdef __WIIU__
#include <coreinit/cache.h> /* DCFlushRange */
#else
static inline void DCFlushRange(void *p, u32 n)
{
    (void)p;
    (void)n;
}
#endif

#endif
