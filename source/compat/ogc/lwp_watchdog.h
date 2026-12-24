/* libogc's time base: a monotonic tick counter. Each port's os.c implements it. */
#ifndef COMPAT_OGC_LWP_WATCHDOG_H
#define COMPAT_OGC_LWP_WATCHDOG_H

#include "../gctypes.h"

u64 gettime(void);
u64 ticks_to_microsecs(u64 ticks);

#endif
