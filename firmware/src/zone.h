#ifndef ZONE_H
#define ZONE_H

#include <stdbool.h>
#include <stdint.h>

#define ZONE_SAMPLES 200
#define ZONE_WORDS   (ZONE_SAMPLES / 4)

struct zone_stats {
    uint32_t sum;
    uint32_t sum_sq;
    uint32_t repeats;
    bool overflow;
};

struct zone_stats zone_extract(uint32_t samples[ZONE_WORDS], const uint32_t previous[ZONE_WORDS],
                               const uint8_t *histogram);

float zone_mean(const struct zone_stats *stats);
float zone_dispersion(const struct zone_stats *stats);
bool zone_is_lit(const struct zone_stats *stats);
bool zone_is_random(const struct zone_stats *stats);

#endif
