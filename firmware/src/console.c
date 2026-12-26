#include "console.h"

#include <stdio.h>
#include <string.h>

#include "hardware/watchdog.h"
#include "tusb.h"

#include "noise_source.h"
#include "tmf8829.h"
#include "usb_ports.h"

static const char *const state_names[] = {
    [SOURCE_OFF] = "off",         [SOURCE_STARTING] = "starting", [SOURCE_READY] = "ready",
    [SOURCE_STANDBY] = "standby", [SOURCE_FAULT] = "fault",
};

static const char *const error_names[] = {
    [SOURCE_ERR_NONE] = "none",
    [SOURCE_ERR_SENSOR] = "sensor",
    [SOURCE_ERR_LIGHT] = "light",
    [SOURCE_ERR_HEALTH] = "health",
    [SOURCE_ERR_TEMPERATURE] = "temperature",
    [SOURCE_ERR_TRNG] = "trng",
    [SOURCE_ERR_SELF_TEST] = "self-test",
};

static const char *const mode_names[] = {
    [SOURCE_MODE_EXPANDED] = "expanded",
    [SOURCE_MODE_FULL_ENTROPY] = "full",
    [SOURCE_MODE_RAW] = "raw",
};

static const uint8_t *raw_frame;
static size_t raw_sent;
static enum source_mode mode_after_raw;
static bool bootloader_requested;

static void print_status(void) {
    struct source_status status;
    char text[640];

    source_get_status(&status);
    snprintf(text, sizeof(text),
             "version        %s\r\n"
             "reset          %s\r\n"
             "mode           %s\r\n"
             "state          %s\r\n"
             "errors         %lu, last %s (%d)\r\n"
             "measurements   %lu\r\n"
             "entropy blocks %lu\r\n"
             "sample entropy %u.%02u bit\r\n"
             "usable zones   %u\r\n"
             "mean           %.2f\r\n"
             "dispersion     %.3f\r\n"
             "ir current     %lu nA\r\n"
             "iterations     %u k\r\n"
             "temperature    %d C\r\n"
             "spi clock      %lu kHz\r\n"
             "period         %lu us\r\n"
             "analysis       %lu us\r\n",
             QRNG_VERSION_STRING, watchdog_enable_caused_reboot() ? "watchdog" : "power",
             mode_names[source_get_mode()], state_names[source_get_state()],
             (unsigned long)status.error_count, error_names[status.last_error], status.sensor_code,
             (unsigned long)status.measurement_count, (unsigned long)status.entropy_blocks,
             QRNG_SAMPLE_ENTROPY / 100, QRNG_SAMPLE_ENTROPY % 100, status.usable_zones,
             (double)status.mean, (double)status.dispersion, (unsigned long)status.ir_current_na,
             status.kilo_iterations, status.temperature, (unsigned long)status.spi_hz / 1000,
             (unsigned long)status.period_us, (unsigned long)status.analysis_us);
    tud_cdc_n_write_str(PORT_CONSOLE, text);
}

static bool in_raw_mode(void) {
    return source_get_mode() == SOURCE_MODE_RAW;
}

static void set_mode(enum source_mode mode) {
    if (in_raw_mode()) {
        raw_frame = NULL;
        tud_cdc_n_write_clear(PORT_CONSOLE);
    } else {
        mode_after_raw = source_get_mode();
    }
    source_set_mode(mode);
}

static void send_raw(void) {
    while (tud_cdc_n_write_available(PORT_CONSOLE) > 0) {
        if (raw_frame == NULL) {
            raw_frame = source_raw_frame();
            raw_sent = 0;
            if (raw_frame == NULL) {
                break;
            }
        }
        raw_sent +=
            tud_cdc_n_write(PORT_CONSOLE, raw_frame + raw_sent, TMF8829_HIST_FRAME_SIZE - raw_sent);
        if (raw_sent == TMF8829_HIST_FRAME_SIZE) {
            raw_frame = NULL;
            source_raw_release();
        }
    }
}

static bool select_mode(const char *name) {
    for (unsigned mode = 0; mode < TU_ARRAY_SIZE(mode_names); mode++) {
        if (strcmp(name, mode_names[mode]) == 0) {
            if (mode != source_get_mode()) {
                set_mode((enum source_mode)mode);
            }
            return true;
        }
    }
    return false;
}

static void execute(const char *line) {
    static const char mode_command[] = "mode ";

    if (strncmp(line, mode_command, strlen(mode_command)) == 0 &&
        select_mode(line + strlen(mode_command))) {
        return;
    }
    if (in_raw_mode()) {
        return;
    }
    if (strcmp(line, "status") == 0) {
        print_status();
    } else if (QRNG_BOOTSEL_COMMAND && strcmp(line, "bootsel") == 0) {
        bootloader_requested = true;
    } else if (line[0] != '\0') {
        tud_cdc_n_write_str(PORT_CONSOLE,
                            "commands: status, mode expanded, mode full, mode raw\r\n");
    }
}

static void read_commands(void) {
    static char line[16];
    static size_t length;

    while (tud_cdc_n_available(PORT_CONSOLE)) {
        const char c = (char)tud_cdc_n_read_char(PORT_CONSOLE);
        if (c != '\r' && c != '\n') {
            if (length < sizeof(line)) {
                line[length++] = c;
            }
            continue;
        }
        if (length < sizeof(line)) {
            line[length] = '\0';
            execute(line);
        }
        length = 0;
    }
}

void console_task(void) {
    read_commands();

    if (in_raw_mode() && (!tud_cdc_n_connected(PORT_CONSOLE) || bootloader_requested)) {
        set_mode(mode_after_raw);
    }
    if (in_raw_mode()) {
        send_raw();
    } else {
        source_raw_release();
    }
    tud_cdc_n_write_flush(PORT_CONSOLE);
}

bool console_bootloader_requested(void) {
    return bootloader_requested;
}
