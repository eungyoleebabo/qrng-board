#include "exposure.h"

#include <math.h>

#include "pico.h"

#define TARGET         20.0f
#define MEAN_LOW       14.0f
#define MEAN_HIGH      28.0f

#define ITERATIONS_MIN 8
#define ITERATIONS_MAX 1024

#define DUTY_DIVIDER  2
#define PERIOD_MIN_MS 17

const struct exposure exposure_default = {IR_LEVEL_10UA, 96};

bool exposure_adjust(struct exposure *exposure, float mean) {
    if (mean >= MEAN_LOW && mean <= MEAN_HIGH) {
        return false;
    }

    struct exposure next = *exposure;
    float iterations = exposure->kilo_iterations * TARGET / fmaxf(mean, 1.0f);

    if (iterations > ITERATIONS_MAX && next.level < IR_LEVEL_70UA) {
        next.level++;
    } else if (iterations < ITERATIONS_MIN && next.level > IR_LEVEL_1UA) {
        next.level--;
    }
    iterations *= (float)ir_led_current_na(exposure->level) / (float)ir_led_current_na(next.level);
    next.kilo_iterations = (uint16_t)fminf(fmaxf(iterations, ITERATIONS_MIN), ITERATIONS_MAX);

    const bool changed =
        next.level != exposure->level || next.kilo_iterations != exposure->kilo_iterations;
    *exposure = next;
    return changed;
}

struct tmf8829_config exposure_config(const struct exposure *exposure) {
    const uint32_t busy_ms = tmf8829_integration_us(exposure->kilo_iterations) / 1000 + 1;
    return (struct tmf8829_config){
        .period_ms = (uint16_t)MAX(DUTY_DIVIDER * busy_ms, PERIOD_MIN_MS),
        .kilo_iterations = exposure->kilo_iterations,
    };
}
