#ifndef NOISE_SOURCE_H
#define NOISE_SOURCE_H

#include <stdbool.h>
#include <stdint.h>

enum source_mode {
    SOURCE_MODE_EXPANDED,
    SOURCE_MODE_FULL_ENTROPY,
    SOURCE_MODE_RAW,
};

enum source_state {
    SOURCE_OFF,
    SOURCE_STARTING,
    SOURCE_READY,
    SOURCE_STANDBY,
    SOURCE_FAULT,
};

enum source_error {
    SOURCE_ERR_NONE,
    SOURCE_ERR_SENSOR,
    SOURCE_ERR_LIGHT,
    SOURCE_ERR_HEALTH,
    SOURCE_ERR_TEMPERATURE,
    SOURCE_ERR_TRNG,
    SOURCE_ERR_SELF_TEST,
};

struct source_status {
    enum source_error last_error;
    int sensor_code;
    uint32_t error_count;
    uint32_t measurement_count;
    uint32_t entropy_blocks;
    float mean;
    float dispersion;
    uint8_t usable_zones;
    int8_t temperature;
    uint32_t ir_current_na;
    uint16_t kilo_iterations;
    uint32_t spi_hz;
    uint32_t period_us;
    uint32_t analysis_us;
};

void source_init(void); // runs on core 1
void source_enable(bool enable);
enum source_state source_get_state(void);
void source_get_status(struct source_status *status);

void source_set_mode(enum source_mode mode);
enum source_mode source_get_mode(void);
bool source_mode_settled(void);

uint32_t source_heartbeat(void);

const uint8_t *source_raw_frame(void);
void source_raw_release(void);

#endif
