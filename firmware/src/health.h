#ifndef HEALTH_H
#define HEALTH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct health { // NIST SP 800-90B RCT/APT state
    uint32_t apt_pattern;
    unsigned apt_count;
    unsigned apt_words;
    unsigned run;
    uint8_t last;
};

void health_reset(struct health *health);
bool health_check(struct health *health, const uint32_t *words, size_t count);

#endif
