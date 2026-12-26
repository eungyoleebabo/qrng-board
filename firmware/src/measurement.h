#ifndef MEASUREMENT_H
#define MEASUREMENT_H

#include <stdbool.h>
#include <stdint.h>

#include "tmf8829.h"
#include "zone.h"

#define MEASUREMENT_FRAMES    2
#define MEASUREMENT_ZONES     (MEASUREMENT_FRAMES * TMF8829_ZONES_PER_FRAME)
#define MEASUREMENT_MIN_ZONES (MEASUREMENT_ZONES / 2)

struct measurement {
    uint32_t samples[2][MEASUREMENT_ZONES][ZONE_WORDS];
    unsigned bank;
    struct zone_stats zones[MEASUREMENT_ZONES];
    bool usable[MEASUREMENT_ZONES];
    unsigned lit_count;
    unsigned usable_count;
    float median;
    float dispersion;
    int8_t temperature;
};

bool measurement_add_frame(struct measurement *measurement, const uint8_t *frame);

static inline const uint32_t *measurement_samples(const struct measurement *measurement,
                                                  unsigned zone) {
    return measurement->samples[measurement->bank][zone];
}

#endif
