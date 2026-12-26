#ifndef IR_LED_H
#define IR_LED_H

#include <stdint.h>

#include "pico/types.h"

enum ir_level {
    IR_LEVEL_1UA,
    IR_LEVEL_10UA,
    IR_LEVEL_70UA,
    IR_LEVEL_COUNT,
    IR_LEVEL_OFF = IR_LEVEL_COUNT,
};

void ir_led_set(enum ir_level level);
absolute_time_t ir_led_settled_at(void);
uint32_t ir_led_current_na(enum ir_level level);

#endif
