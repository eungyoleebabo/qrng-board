#include "conditioner.h"

#include <string.h>

#include "wipe.h"

size_t conditioner_absorb(struct conditioner *conditioner, const uint32_t *words, size_t count) {
    const size_t taken = MIN(count, CONDITIONER_INPUT_WORDS - conditioner->words);

    if (conditioner->words == 0) {
        pico_sha256_start_blocking(&conditioner->sha, SHA256_BIG_ENDIAN, false);
    }
    pico_sha256_update_blocking(&conditioner->sha, (const uint8_t *)words,
                                taken * sizeof(words[0]));
    conditioner->words += taken;
    return taken;
}

bool conditioner_finish(struct conditioner *conditioner, uint8_t block[CONDITIONER_BLOCK_SIZE]) {
    sha256_result_t digest;

    if (conditioner->words < CONDITIONER_INPUT_WORDS) {
        return false;
    }
    pico_sha256_finish(&conditioner->sha, &digest);
    conditioner->words = 0;
    memcpy(block, digest.bytes, CONDITIONER_BLOCK_SIZE);
    wipe(&digest, sizeof(digest));
    return true;
}

void conditioner_abort(struct conditioner *conditioner) {
    if (conditioner->words > 0) {
        pico_sha256_finish(&conditioner->sha, NULL);
        conditioner->words = 0;
    }
}
