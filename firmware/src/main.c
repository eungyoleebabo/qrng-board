#include "boot/picoboot_constants.h"
#include "hardware/clocks.h"
#include "hardware/gpio.h"
#include "hardware/structs/usb_dpram.h"
#include "hardware/sync.h"
#include "hardware/watchdog.h"
#include "pico/bootrom.h"
#include "pico/multicore.h"
#include "pico/time.h"
#include "tusb.h"

#include "console.h"
#include "data_port.h"
#include "noise_source.h"
#include "wipe.h"

#define WATCHDOG_MS     2000
#define IDLE_MS         10
#define SUSPEND_IDLE_MS 100
#define FAULT_BLINK_MS  250

extern uint8_t __bss_start__[], __bss_end__[];
extern uint8_t __StackOneBottom[], __StackOneTop[];

static void led_task(enum source_state state) {
    bool on = state == SOURCE_READY || state == SOURCE_STANDBY;
    if (state == SOURCE_FAULT) {
        on = to_ms_since_boot(get_absolute_time()) / FAULT_BLINK_MS % 2;
    }
    gpio_put(QRNG_STATUS_LED_PIN, on);
}

static void watchdog_task(void) {
    static uint32_t last;
    const uint32_t now = source_heartbeat();
    if (now != last) {
        last = now;
        watchdog_update();
    }
}

static void sleep_until_resume(void) {
    set_sys_clock_48mhz();
    while (tud_suspended()) {
        best_effort_wfe_or_timeout(make_timeout_time_ms(SUSPEND_IDLE_MS));
        tud_task();
        watchdog_task();
    }
    set_sys_clock_khz(SYS_CLK_KHZ, true);
}

static void __attribute__((noreturn)) enter_bootloader(void) {
    tud_disconnect();
    multicore_reset_core1();
    (void)save_and_disable_interrupts();
    wipe(__StackOneBottom, (size_t)(__StackOneTop - __StackOneBottom));
    wipe(__bss_start__, (size_t)(__bss_end__ - __bss_start__));
    wipe(usb_dpram, USB_DPRAM_SIZE);
    rom_reset_usb_boot(0, BOOTSEL_FLAG_DISABLE_PICOBOOT_INTERFACE);
}

int main(void) {
    gpio_init(QRNG_STATUS_LED_PIN);
    gpio_set_dir(QRNG_STATUS_LED_PIN, GPIO_OUT);

    source_init();
    tusb_init();
    watchdog_enable(WATCHDOG_MS, true);

    for (;;) {
        tud_task();
        source_enable(tud_mounted() && !tud_suspended() && !console_bootloader_requested());
        console_task();
        data_port_task();

        const enum source_state state = source_get_state();
        led_task(state);
        watchdog_task();

        if (state == SOURCE_OFF && console_bootloader_requested()) {
            enter_bootloader();
        }
        if (state == SOURCE_OFF && tud_suspended()) {
            sleep_until_resume();
        }
        best_effort_wfe_or_timeout(make_timeout_time_ms(IDLE_MS));
    }
}
