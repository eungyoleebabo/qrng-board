#ifndef EXPOSURE_H
#define EXPOSURE_H

#include <stdbool.h>
#include <stdint.h>

#include "ir_led.h"
#include "tmf8829.h"

struct exposure {
    enum ir_level level;
    uint16_t kilo_iterations;
};

extern const struct exposure exposure_default;

bool exposure_adjust(struct exposure *exposure, float mean);
struct tmf8829_config exposure_config(const struct exposure *exposure);

#endif
