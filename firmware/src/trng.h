#ifndef TRNG_H
#define TRNG_H

#include <stdbool.h>
#include <stdint.h>

#define TRNG_WORDS 6

void trng_start(void);
void trng_stop(void);

bool trng_read(uint32_t words[TRNG_WORDS]);

#endif
