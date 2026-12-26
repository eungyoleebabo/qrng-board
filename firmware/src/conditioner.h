#ifndef CONDITIONER_H
#define CONDITIONER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "pico/sha256.h"

#define CONDITIONER_BLOCK_SIZE SHA256_RESULT_BYTES

#define CONDITIONER_INPUT_ENTROPY (256 + 64)
#define CONDITIONER_INPUT_WORDS                                                                    \
    ((CONDITIONER_INPUT_ENTROPY * 100 + 4 * QRNG_SAMPLE_ENTROPY - 1) / (4 * QRNG_SAMPLE_ENTROPY))

struct conditioner {
    pico_sha256_state_t sha;
    size_t words;
};

size_t conditioner_absorb(struct conditioner *conditioner, const uint32_t *words, size_t count);

bool conditioner_finish(struct conditioner *conditioner, uint8_t block[CONDITIONER_BLOCK_SIZE]);
void conditioner_abort(struct conditioner *conditioner);

#endif
