#ifndef CLAW_COMMON_H
#define CLAW_COMMON_H

#include <assert.h>
#include <stdlib.h>
#include <string.h>

#include "claw-type.h"

#define da_append(da, item) do { \
    if ((da)->count >= (da)->capacity) { \
        (da)->capacity = (da)->capacity == 0 ? 1 : (da)->capacity * 2; \
        (da)->items = realloc((da)->items, (da)->capacity * sizeof(*(da)->items)); \
        assert((da)->items != NULL && "Memory allocation failed"); \
    } \
    (da)->items[(da)->count++] = (item); \
} while(0)

static inline long long hash64(const char* str) {
    long long hash = 5381;
    int c;

    while ((c = *str++)) {
        hash = ((hash << 5) + hash) + c; // hash * 33 + c
    }

    return hash;
}

#endif
