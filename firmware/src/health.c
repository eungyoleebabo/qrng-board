#include "health.h"

#include "simd.h"

_Static_assert(QRNG_SAMPLE_ENTROPY >= 50 && QRNG_SAMPLE_ENTROPY <= 300 &&
                   QRNG_SAMPLE_ENTROPY % 25 == 0,
               "no cutoff for this entropy");

#define RCT_CUTOFF       (1 + (20 * 100 + QRNG_SAMPLE_ENTROPY - 1) / QRNG_SAMPLE_ENTROPY)
#define APT_WINDOW_WORDS (512 / 4)
#define APT_CUTOFF       apt_cutoffs[(QRNG_SAMPLE_ENTROPY - 50) / 25]

static const uint16_t apt_cutoffs[] = {410, 357, 311, 270, 234, 204, 177, 154, 135, 118, 103};

void health_reset(struct health *health) {
    *health = (struct health){0};
}

bool health_check(struct health *health, const uint32_t *words, size_t count) {
    bool ok = true;

    for (size_t i = 0; i < count; i++) {
        const uint32_t x = words[i];
        const uint32_t before = x << 8 | health->last;

        if (simd_equal_bytes(x, before) == 0) {
            health->run = 1;
        } else {
            const uint32_t change = x ^ before;
            for (unsigned shift = 0; shift < 32; shift += 8) {
                health->run = (change >> shift & 0xff) ? 1 : health->run + 1;
                ok &= health->run < RCT_CUTOFF;
            }
        }
        health->last = (uint8_t)(x >> 24);

        if (health->apt_words == 0) {
            health->apt_pattern = (x & 0xff) * 0x01010101u;
            health->apt_count = 0;
        }
        health->apt_count += simd_equal_bytes(x, health->apt_pattern);
        ok &= health->apt_count < APT_CUTOFF;
        health->apt_words = (health->apt_words + 1) % APT_WINDOW_WORDS;
    }
    return ok;
}
