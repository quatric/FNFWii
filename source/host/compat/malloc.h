/* <malloc.h> for the macOS test build. */
#ifndef FNF_HOST_MALLOC_H
#define FNF_HOST_MALLOC_H

#include <stdlib.h>

static inline void *memalign(size_t align, size_t n)
{
    void *p = NULL;
    return posix_memalign(&p, align < sizeof(void *) ? sizeof(void *) : align, n) ? NULL : p;
}

#endif
