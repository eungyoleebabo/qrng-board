#include "zone.h"

#include "simd.h"
#include "tmf8829.h"

#define FIRST_BIN 8

_Static_assert(FIRST_BIN % 4 == 0, "bins must start on a word");
_Static_assert(FIRST_BIN + ZONE_SAMPLES <= TMF8829_ACTIVE_BINS, "too many samples per zone");

#define MEAN_MIN 10
#define MEAN_MAX 100

#define DISPERSION_MIN 0.5f
#define DISPERSION_MAX 1.7f

#define MAX_REPEATS (ZONE_SAMPLES / 4)

struct zone_stats zone_extract(uint32_t samples[ZONE_WORDS], const uint32_t previous[ZONE_WORDS],
                               const uint8_t *histogram) {
    const uint32_t *bins =
        (const uint32_t *)(const void *)(histogram + FIRST_BIN * TMF8829_BIN_SIZE);
    struct zone_stats stats = {0};
    uint32_t high = 0;

    for (unsigned i = 0; i < ZONE_WORDS; i++, bins += 3) {
        const uint32_t a = bins[0], b = bins[1], c = bins[2];
        const uint32_t x =
            (a & 0xff) | (a >> 16 & 0xff00) | (b & 0xff0000) | (c << 16 & 0xff000000);

        high |= (a & 0x00ffff00) | (b & 0xff00ffff) | (c & 0xffff00ff);
        stats.sum = simd_add_bytes(stats.sum, x);
        stats.sum_sq = simd_add_squares(stats.sum_sq, x);
        stats.repeats += simd_equal_bytes(x, previous[i]);
        samples[i] = x;
    }
    stats.overflow = high != 0;
    return stats;
}

float zone_mean(const struct zone_stats *stats) {
    return stats->overflow ? 256.0f : (float)stats->sum / ZONE_SAMPLES;
}

float zone_dispersion(const struct zone_stats *stats) {
    if (stats->sum == 0) {
        return 0;
    }
    const uint64_t sum = stats->sum;
    const uint64_t spread = (uint64_t)ZONE_SAMPLES * stats->sum_sq - sum * sum;
    return (float)spread / (float)((ZONE_SAMPLES - 1) * sum);
}

bool zone_is_lit(const struct zone_stats *stats) {
    return !stats->overflow && stats->sum >= MEAN_MIN * ZONE_SAMPLES &&
           stats->sum <= MEAN_MAX * ZONE_SAMPLES;
}

bool zone_is_random(const struct zone_stats *stats) {
    const float dispersion = zone_dispersion(stats);
    return dispersion >= DISPERSION_MIN && dispersion <= DISPERSION_MAX &&
           stats->repeats <= MAX_REPEATS;
}
