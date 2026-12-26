#include "ir_led.h"

#include "hardware/gpio.h"
#include "pico/time.h"

struct ir_leg {
    uint8_t pin;
    uint16_t settle_ms;
    uint32_t current_na;
};

static const struct ir_leg legs[IR_LEVEL_COUNT] = {
    [IR_LEVEL_1UA] = {QRNG_IR_LED_2M2_PIN,  5000, 1100 },
    [IR_LEVEL_10UA] = {QRNG_IR_LED_220K_PIN, 1000, 10000},
    [IR_LEVEL_70UA] = {QRNG_IR_LED_22K_PIN,  300,  70000},
};

static enum ir_level current = IR_LEVEL_OFF;
static absolute_time_t settled_at;

static void leg_release(uint pin) {
    gpio_init(pin);
    gpio_disable_pulls(pin);
    gpio_set_input_enabled(pin, false);
}

void ir_led_set(enum ir_level level) {
    if (level == current && level != IR_LEVEL_OFF) {
        return;
    }

    for (int i = 0; i < IR_LEVEL_COUNT; i++) {
        leg_release(legs[i].pin);
    }
    if (level != IR_LEVEL_OFF) {
        gpio_put(legs[level].pin, true);
        gpio_set_dir(legs[level].pin, GPIO_OUT);
        settled_at = make_timeout_time_ms(legs[level].settle_ms);
    }
    current = level;
}

absolute_time_t ir_led_settled_at(void) {
    return settled_at;
}

uint32_t ir_led_current_na(enum ir_level level) {
    return level < IR_LEVEL_COUNT ? legs[level].current_na : 0;
}
