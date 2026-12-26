#ifndef _BOARDS_QRNG_H
#define _BOARDS_QRNG_H

pico_board_cmake_set(PICO_PLATFORM, rp2350)

#define PICO_RP2350A 1

#define QRNG_STATUS_LED_PIN 1

#define QRNG_IR_LED_22K_PIN 12
#define QRNG_IR_LED_220K_PIN 13
#define QRNG_IR_LED_2M2_PIN 14

#define QRNG_TOF_SPI spi0
#define QRNG_TOF_PWR_PIN 15
#define QRNG_TOF_CS_PIN 17
#define QRNG_TOF_SCK_PIN 18
#define QRNG_TOF_MOSI_PIN 19
#define QRNG_TOF_MISO_PIN 20
#define QRNG_TOF_INT_PIN 21
#define QRNG_TOF_EN_PIN 22

#define PICO_BOOT_STAGE2_CHOOSE_W25Q080 1
#ifndef PICO_FLASH_SPI_CLKDIV
#define PICO_FLASH_SPI_CLKDIV 2
#endif

pico_board_cmake_set_default(PICO_FLASH_SIZE_BYTES, (2 * 1024 * 1024))
#ifndef PICO_FLASH_SIZE_BYTES
#define PICO_FLASH_SIZE_BYTES (2 * 1024 * 1024)
#endif

pico_board_cmake_set_default(PICO_RP2350_A2_SUPPORTED, 1)
#ifndef PICO_RP2350_A2_SUPPORTED
#define PICO_RP2350_A2_SUPPORTED 1
#endif

#endif
