#ifndef WIPE_H
#define WIPE_H

#include <stddef.h>
#include <string.h>

static inline void wipe(void *data, size_t size) {
    memset(data, 0, size);
    __asm volatile("" : : "r"(data) : "memory");
}

#endif
