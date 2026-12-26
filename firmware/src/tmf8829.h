#ifndef TMF8829_H
#define TMF8829_H

#include <stdbool.h>
#include <stdint.h>

// histogram 8x8
#define TMF8829_ZONES_PER_FRAME 32
#define TMF8829_BINS_PER_ZONE   256
#define TMF8829_BIN_SIZE        3
#define TMF8829_HEADER_SIZE     16
#define TMF8829_FOOTER_SIZE     12
#define TMF8829_REF_SIZE        (4 * 64 * TMF8829_BIN_SIZE)
#define TMF8829_ZONE_SIZE       (TMF8829_BINS_PER_ZONE * TMF8829_BIN_SIZE)
#define TMF8829_HIST_FRAME_SIZE                                                                    \
    (TMF8829_HEADER_SIZE + TMF8829_REF_SIZE + TMF8829_ZONES_PER_FRAME * TMF8829_ZONE_SIZE +        \
     TMF8829_FOOTER_SIZE)

#define TMF8829_ACTIVE_BINS 218

enum tmf8829_status {
    TMF8829_OK = 0,
    TMF8829_NO_FRAME = 1,
    TMF8829_ERR_TIMEOUT = -1,
    TMF8829_ERR_BOOT = -2,
    TMF8829_ERR_COMMAND = -3,
    TMF8829_ERR_CONFIG = -4,
    TMF8829_ERR_FRAME = -5,
    TMF8829_ERR_RESET = -6,
};

struct tmf8829_config {
    uint16_t period_ms;
    uint16_t kilo_iterations;
};

void tmf8829_init(void);
int tmf8829_power_on(void);
void tmf8829_power_off(void);
uint32_t tmf8829_spi_hz(void);

int tmf8829_configure(const struct tmf8829_config *config);
int tmf8829_start(void);
int tmf8829_stop(void);

void tmf8829_wait(uint32_t timeout_ms);

int tmf8829_begin_histogram(uint8_t frame[TMF8829_HIST_FRAME_SIZE]);
int tmf8829_end_histogram(const uint8_t frame[TMF8829_HIST_FRAME_SIZE]);

uint32_t tmf8829_integration_us(uint16_t kilo_iterations);

static inline uint8_t tmf8829_frame_half(const uint8_t *frame) {
    return frame[1];
}

static inline int8_t tmf8829_frame_temperature(const uint8_t *frame) {
    int8_t max = (int8_t)frame[8];
    for (int i = 9; i <= 10; i++) {
        if ((int8_t)frame[i] > max) {
            max = (int8_t)frame[i];
        }
    }
    return max;
}

static inline const uint8_t *tmf8829_frame_zone(const uint8_t *frame, unsigned zone) {
    return frame + TMF8829_HEADER_SIZE + TMF8829_REF_SIZE + zone * TMF8829_ZONE_SIZE;
}

#endif
