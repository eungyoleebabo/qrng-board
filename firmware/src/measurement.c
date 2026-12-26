#include "measurement.h"

#include <stdlib.h>

static int compare_float(const void *a, const void *b) {
    const float x = *(const float *)a;
    const float y = *(const float *)b;
    return (x > y) - (x < y);
}

static void summarize(struct measurement *measurement) {
    float means[MEASUREMENT_ZONES];
    float dispersion = 0;

    measurement->lit_count = 0;
    measurement->usable_count = 0;
    for (unsigned i = 0; i < MEASUREMENT_ZONES; i++) {
        const struct zone_stats *zone = &measurement->zones[i];
        const bool lit = zone_is_lit(zone);

        means[i] = zone_mean(zone);
        measurement->usable[i] = lit && zone_is_random(zone);
        measurement->lit_count += lit;
        measurement->usable_count += measurement->usable[i];
        dispersion += lit ? zone_dispersion(zone) : 0;
    }
    qsort(means, MEASUREMENT_ZONES, sizeof(means[0]), compare_float);
    measurement->median = means[MEASUREMENT_ZONES / 2];
    measurement->dispersion =
        measurement->lit_count > 0 ? dispersion / (float)measurement->lit_count : 0;
}

bool measurement_add_frame(struct measurement *measurement, const uint8_t *frame) {
    const unsigned half = tmf8829_frame_half(frame);

    if (half == 0) {
        measurement->bank ^= 1;
    }
    uint32_t(*samples)[ZONE_WORDS] = measurement->samples[measurement->bank];
    uint32_t(*previous)[ZONE_WORDS] = measurement->samples[measurement->bank ^ 1];

    for (unsigned i = 0; i < TMF8829_ZONES_PER_FRAME; i++) {
        const unsigned zone = half * TMF8829_ZONES_PER_FRAME + i;
        measurement->zones[zone] =
            zone_extract(samples[zone], previous[zone], tmf8829_frame_zone(frame, i));
    }
    measurement->temperature = tmf8829_frame_temperature(frame);

    if (half < MEASUREMENT_FRAMES - 1) {
        return false;
    }
    summarize(measurement);
    return true;
}
