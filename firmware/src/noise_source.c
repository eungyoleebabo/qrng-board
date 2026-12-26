#include "noise_source.h"

#include <stdatomic.h>

#include "hardware/sync.h"
#include "pico/multicore.h"
#include "pico/mutex.h"
#include "pico/time.h"

#include "block_fifo.h"
#include "conditioner.h"
#include "drbg.h"
#include "exposure.h"
#include "health.h"
#include "measurement.h"
#include "rbg.h"
#include "tmf8829.h"
#include "wipe.h"

#define TEMPERATURE_MAX       95

#define MAX_DARK_MEASUREMENTS 20
#define MAX_FAILURES          5
#define FAILURE_CLEAR_COUNT   100

#define POLL_MS               10
#define RETRY_DELAY_MS        500
#define STANDBY_DELAY_MS      10000
#define FRAME_TIMEOUT_MS      500

struct session {
    enum source_mode mode;
    struct exposure exposure;
    struct measurement measurement;
    struct health health;
    struct conditioner conditioner;
    struct rbg rbg;
    int sensor_code;
    unsigned dark_count;
    uint32_t good_count;
    uint32_t entropy_blocks;
    uint32_t analysis_us;
    uint32_t finished_at_us;
    bool idle;
};

static uint8_t frames[MEASUREMENT_FRAMES][TMF8829_HIST_FRAME_SIZE] __aligned(4);

static mutex_t status_lock;
static struct source_status shared_status;

static atomic_bool enabled;
static atomic_uint heartbeat;
static _Atomic(enum source_mode) selected_mode;
static _Atomic(enum source_mode) active_mode;
static _Atomic(enum source_state) state;
static _Atomic(const uint8_t *) raw_frame;

static void beat(void) {
    atomic_fetch_add_explicit(&heartbeat, 1, memory_order_relaxed);
}

static void nap(void) {
    beat();
    best_effort_wfe_or_timeout(make_timeout_time_ms(POLL_MS));
}

static bool may_run(void) {
    return atomic_load(&enabled) && source_mode_settled();
}

static bool wait_until(absolute_time_t deadline) {
    while (may_run() && !time_reached(deadline)) {
        beat();
        sleep_until(absolute_time_min(deadline, make_timeout_time_ms(POLL_MS)));
    }
    return may_run();
}

static bool sensor_ok(struct session *session, int code) {
    session->sensor_code = code;
    return code == TMF8829_OK;
}

static bool start_measuring(struct session *session) {
    ir_led_set(session->exposure.level);
    if (!wait_until(ir_led_settled_at())) {
        return true;
    }

    const struct tmf8829_config config = exposure_config(&session->exposure);
    return sensor_ok(session, tmf8829_configure(&config)) && sensor_ok(session, tmf8829_start());
}

static int begin_frame(const struct session *session, uint8_t *frame) {
    const uint32_t period_ms = exposure_config(&session->exposure).period_ms;
    const absolute_time_t deadline = make_timeout_time_ms(2 * period_ms + FRAME_TIMEOUT_MS);

    while (may_run()) {
        beat();
        const bool expired = time_reached(deadline);
        const int code = tmf8829_begin_histogram(frame);
        if (code != TMF8829_NO_FRAME) {
            return code;
        }
        if (expired) {
            return TMF8829_ERR_TIMEOUT;
        }
        tmf8829_wait(POLL_MS);
    }
    return TMF8829_NO_FRAME;
}

static bool push_block(struct session *session, const uint8_t *block) {
    const absolute_time_t deadline = make_timeout_time_ms(STANDBY_DELAY_MS);

    while (!block_fifo_push(block)) {
        if (!may_run()) {
            return false;
        }
        if (time_reached(deadline)) {
            session->idle = true;
            return false;
        }
        nap();
    }
    return true;
}

static bool generate(struct session *session, const uint8_t *entropy) {
    static uint8_t output[RBG_EXPANSION][RBG_BLOCK_SIZE] __aligned(4);
    const enum rbg_construction construction =
        session->mode == SOURCE_MODE_FULL_ENTROPY ? RBG3_XOR : RBG2_P;
    const size_t count = rbg_process(&session->rbg, construction, entropy, output);
    bool ok = true;

    for (size_t i = 0; i < count && ok; i++) {
        ok = push_block(session, output[i]);
    }
    wipe(output, sizeof(output));
    return ok;
}

static bool condition_zone(struct session *session, const uint32_t *samples) {
    uint8_t entropy[CONDITIONER_BLOCK_SIZE];
    bool ok = true;

    for (size_t used = 0; used < ZONE_WORDS && ok;) {
        used += conditioner_absorb(&session->conditioner, samples + used, ZONE_WORDS - used);
        if (conditioner_finish(&session->conditioner, entropy)) {
            session->entropy_blocks++;
            ok = generate(session, entropy);
        }
    }
    wipe(entropy, sizeof(entropy));
    return ok;
}

static enum source_error condition_measurement(struct session *session) {
    const struct measurement *measurement = &session->measurement;

    if (!rbg_refresh(&session->rbg)) {
        return SOURCE_ERR_TRNG;
    }
    for (unsigned zone = 0; zone < MEASUREMENT_ZONES; zone++) {
        if (measurement->usable[zone] &&
            !condition_zone(session, measurement_samples(measurement, zone))) {
            break;
        }
    }
    return SOURCE_ERR_NONE;
}

static enum source_error check_measurement(struct session *session) {
    const struct measurement *measurement = &session->measurement;
    bool ok = measurement->usable_count >= MEASUREMENT_MIN_ZONES;

    for (unsigned zone = 0; zone < MEASUREMENT_ZONES; zone++) {
        if (measurement->usable[zone]) {
            ok &=
                health_check(&session->health, measurement_samples(measurement, zone), ZONE_WORDS);
        }
    }
    return ok ? SOURCE_ERR_NONE : SOURCE_ERR_HEALTH;
}

static void report_measurement(struct session *session) {
    const struct measurement *measurement = &session->measurement;
    const uint32_t now_us = time_us_32();

    mutex_enter_blocking(&status_lock);
    shared_status.measurement_count++;
    shared_status.entropy_blocks += session->entropy_blocks;
    shared_status.mean = measurement->median;
    shared_status.dispersion = measurement->dispersion;
    shared_status.usable_zones = (uint8_t)measurement->usable_count;
    shared_status.temperature = measurement->temperature;
    shared_status.ir_current_na = ir_led_current_na(session->exposure.level);
    shared_status.kilo_iterations = session->exposure.kilo_iterations;
    shared_status.spi_hz = tmf8829_spi_hz();
    shared_status.period_us = now_us - session->finished_at_us;
    shared_status.analysis_us = session->analysis_us;
    mutex_exit(&status_lock);

    session->finished_at_us = now_us;
    session->entropy_blocks = 0;
    session->analysis_us = 0;
}

static enum source_error finish_measurement(struct session *session) {
    const struct measurement *measurement = &session->measurement;

    if (measurement->temperature >= TEMPERATURE_MAX) {
        return SOURCE_ERR_TEMPERATURE;
    }
    if (session->mode == SOURCE_MODE_RAW) {
        atomic_store(&state, SOURCE_READY);
        return SOURCE_ERR_NONE;
    }
    if (measurement->lit_count < MEASUREMENT_MIN_ZONES) {
        return ++session->dark_count < MAX_DARK_MEASUREMENTS ? SOURCE_ERR_NONE : SOURCE_ERR_LIGHT;
    }
    session->dark_count = 0;

    enum source_error error = check_measurement(session);
    if (error == SOURCE_ERR_NONE) {
        session->good_count++;
        atomic_store(&state, SOURCE_READY);
        error = condition_measurement(session);
    }
    return error;
}

static void offer_raw_frame(const uint8_t *frame) {
    atomic_store(&raw_frame, frame);
    __sev();
    while (atomic_load(&raw_frame) != NULL) {
        nap();
    }
}

static enum source_error process_frame(struct session *session, const uint8_t *frame) {
    const uint32_t start_us = time_us_32();
    const bool complete = measurement_add_frame(&session->measurement, frame);
    enum source_error error = SOURCE_ERR_NONE;

    session->analysis_us += time_us_32() - start_us;
    if (complete) {
        error = finish_measurement(session);
        report_measurement(session);
    }
    if (session->mode == SOURCE_MODE_RAW) {
        offer_raw_frame(frame);
    }
    return error;
}

static enum source_error run_session(struct session *session) {
    const uint8_t *unprocessed = NULL;
    unsigned half = 0;

    if (!sensor_ok(session, tmf8829_power_on()) || !start_measuring(session)) {
        return SOURCE_ERR_SENSOR;
    }

    while (may_run() && !session->idle) {
        uint8_t *frame = frames[half];
        enum source_error error = SOURCE_ERR_NONE;

        int code = begin_frame(session, frame);
        if (code == TMF8829_NO_FRAME) {
            break;
        }
        if (code == TMF8829_OK) {
            if (unprocessed != NULL) {
                error = process_frame(session, unprocessed);
            }
            code = tmf8829_end_histogram(frame);
        }
        if (code == TMF8829_OK && tmf8829_frame_half(frame) != half) {
            code = TMF8829_ERR_FRAME;
        }
        if (!sensor_ok(session, code)) {
            return SOURCE_ERR_SENSOR;
        }
        if (error != SOURCE_ERR_NONE) {
            return error;
        }

        const bool measured = unprocessed != NULL && half == 0;
        if (measured && exposure_adjust(&session->exposure, session->measurement.median)) {
            if (!sensor_ok(session, tmf8829_stop()) || !start_measuring(session)) {
                return SOURCE_ERR_SENSOR;
            }
            unprocessed = NULL;
            continue;
        }
        unprocessed = frame;
        half ^= 1;
    }
    return SOURCE_ERR_NONE;
}

static void begin_session(struct session *session, const struct exposure *exposure) {
    wipe(session, sizeof(*session));
    session->mode = atomic_load(&active_mode);
    session->exposure = *exposure;
    session->finished_at_us = time_us_32();
    rbg_start(&session->rbg);
}

static void end_session(struct session *session) {
    tmf8829_power_off();
    conditioner_abort(&session->conditioner);
    rbg_stop(&session->rbg);
    wipe(&session->measurement, sizeof(session->measurement));
    wipe(frames, sizeof(frames));
}

static void report_error(enum source_error error, int sensor_code) {
    mutex_enter_blocking(&status_lock);
    shared_status.last_error = error;
    shared_status.sensor_code = sensor_code;
    shared_status.error_count++;
    mutex_exit(&status_lock);
}

static void hold(enum source_state new_state) {
    atomic_store(&state, new_state);
    nap();
}

static void source_task(void) {
    static struct session session;
    struct exposure exposure = exposure_default;
    unsigned failures = 0;
    bool standby = false;

    ir_led_set(IR_LEVEL_OFF);
    tmf8829_init();

    if (!drbg_self_test()) {
        report_error(SOURCE_ERR_SELF_TEST, TMF8829_OK);
        for (;;) {
            hold(atomic_load(&enabled) ? SOURCE_FAULT : SOURCE_OFF);
        }
    }

    for (;;) {
        if (!source_mode_settled()) {
            block_fifo_clear();
            standby = false;
            atomic_store(&active_mode, atomic_load(&selected_mode));
        }
        if (!atomic_load(&enabled)) {
            ir_led_set(IR_LEVEL_OFF);
            failures = 0;
            standby = false;
            hold(SOURCE_OFF);
            continue;
        }
        if (failures >= MAX_FAILURES) {
            hold(SOURCE_FAULT);
            continue;
        }
        if (standby && block_fifo_level() > BLOCK_FIFO_LENGTH / 2) {
            hold(SOURCE_STANDBY);
            continue;
        }

        if (!standby) {
            atomic_store(&state, SOURCE_STARTING);
        }
        begin_session(&session, &exposure);
        const enum source_error error = run_session(&session);
        end_session(&session);

        standby = session.idle;
        if (error == SOURCE_ERR_NONE) {
            exposure = session.exposure;
            continue;
        }

        ir_led_set(IR_LEVEL_OFF);
        block_fifo_clear();
        atomic_store(&state, SOURCE_STARTING);
        report_error(error, session.sensor_code);
        exposure = exposure_default;
        failures = session.good_count >= FAILURE_CLEAR_COUNT ? 1 : failures + 1;
        wait_until(make_timeout_time_ms(RETRY_DELAY_MS));
    }
}

void source_init(void) {
    mutex_init(&status_lock);
    block_fifo_init();
    multicore_launch_core1(source_task);
}

void source_enable(bool enable) {
    atomic_store(&enabled, enable);
}

enum source_state source_get_state(void) {
    return atomic_load(&state);
}

void source_get_status(struct source_status *status) {
    mutex_enter_blocking(&status_lock);
    *status = shared_status;
    mutex_exit(&status_lock);
}

void source_set_mode(enum source_mode mode) {
    atomic_store(&selected_mode, mode);
    __sev();
}

enum source_mode source_get_mode(void) {
    return atomic_load(&selected_mode);
}

bool source_mode_settled(void) {
    return atomic_load(&selected_mode) == atomic_load(&active_mode);
}

uint32_t source_heartbeat(void) {
    return atomic_load_explicit(&heartbeat, memory_order_relaxed);
}

const uint8_t *source_raw_frame(void) {
    return atomic_load(&raw_frame);
}

void source_raw_release(void) {
    if (atomic_exchange(&raw_frame, NULL) != NULL) {
        __sev();
    }
}
