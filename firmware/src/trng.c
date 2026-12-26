#include "trng.h"

#include "hardware/structs/trng.h"
#include "pico/time.h"

#define SAMPLE_CYCLES 200
#define TIMEOUT_MS    20

#define TRNG_ERRORS                                                                                \
    (TRNG_RNG_ISR_VN_ERR_BITS | TRNG_RNG_ISR_CRNGT_ERR_BITS | TRNG_RNG_ISR_AUTOCORR_ERR_BITS)

static void collect(void) {
    trng_hw->rnd_source_enable = 0;
    trng_hw->rng_icr = TRNG_RNG_ICR_BITS;
    trng_hw->rnd_source_enable = TRNG_RND_SOURCE_ENABLE_BITS;
}

void trng_start(void) {
    trng_hw->trng_sw_reset = TRNG_TRNG_SW_RESET_BITS;
    do {
        trng_hw->sample_cnt1 = SAMPLE_CYCLES;
    } while (trng_hw->sample_cnt1 != SAMPLE_CYCLES);
    trng_hw->trng_debug_control = 0;
    collect();
}

void trng_stop(void) {
    trng_hw->rnd_source_enable = 0;
}

bool trng_read(uint32_t words[TRNG_WORDS]) {
    const absolute_time_t deadline = make_timeout_time_ms(TIMEOUT_MS);

    while (!time_reached(deadline)) {
        const uint32_t status = trng_hw->rng_isr;
        if (status & TRNG_ERRORS) {
            trng_start();
        } else if (status & TRNG_RNG_ISR_EHR_VALID_BITS) {
            for (unsigned i = 0; i < TRNG_WORDS; i++) {
                words[i] = trng_hw->ehr_data[i];
            }
            collect();
            return true;
        }
        tight_loop_contents();
    }
    return false;
}
