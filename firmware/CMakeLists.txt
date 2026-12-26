cmake_minimum_required(VERSION 3.13)

set(PICO_BOARD qrng CACHE STRING "Board type")
list(APPEND PICO_BOARD_HEADER_DIRS ${CMAKE_CURRENT_LIST_DIR}/boards)

include(pico_sdk_import.cmake)

project(qrng VERSION 0.0.1 LANGUAGES C CXX ASM)
set(CMAKE_C_STANDARD 11)

pico_sdk_init()

set(QRNG_USB_VID 0x1209 CACHE STRING "USB vendor ID")
set(QRNG_USB_PID 0x0001 CACHE STRING "USB product ID")
set(QRNG_SAMPLE_ENTROPY 150 CACHE STRING "Assumed entropy per sample in hundredths of a bit")
set(QRNG_SIGNING_KEY "" CACHE FILEPATH "secp256k1 private key (PEM) for a signed image")
option(QRNG_BOOTSEL_COMMAND "Let the host reboot into the USB bootloader")

set(QRNG_SOURCES
    src/block_fifo.c
    src/conditioner.c
    src/console.c
    src/data_port.c
    src/drbg.c
    src/exposure.c
    src/health.c
    src/ir_led.c
    src/main.c
    src/measurement.c
    src/noise_source.c
    src/rbg.c
    src/tmf8829.c
    src/trng.c
    src/usb_descriptors.c
    src/zone.c
)
set_source_files_properties(${QRNG_SOURCES} PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra;-Wshadow;-Wconversion;-Wdouble-promotion")

add_executable(qrng ${QRNG_SOURCES} third_party/ams-osram/tmf8829_image.c)

target_include_directories(qrng PRIVATE src third_party/ams-osram)

target_compile_definitions(qrng PRIVATE
    QRNG_USB_VID=${QRNG_USB_VID}
    QRNG_USB_PID=${QRNG_USB_PID}
    QRNG_SAMPLE_ENTROPY=${QRNG_SAMPLE_ENTROPY}
    QRNG_BOOTSEL_COMMAND=$<BOOL:${QRNG_BOOTSEL_COMMAND}>
    QRNG_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}
    QRNG_VERSION_MINOR=${PROJECT_VERSION_MINOR}
    QRNG_VERSION_STRING="${PROJECT_VERSION}"
    PICO_STACK_SIZE=0x1000
    PICO_CORE1_STACK_SIZE=0x1000
    PICO_USE_STACK_GUARDS=1
    PICO_CLOCK_ADJUST_PERI_CLOCK_WITH_SYS_CLOCK=1
)

target_link_libraries(qrng
    boot_picoboot_headers
    hardware_clocks
    hardware_dma
    hardware_gpio
    hardware_spi
    hardware_watchdog
    pico_bootrom
    pico_multicore
    pico_sha256
    pico_stdlib
    pico_sync
    pico_unique_id
    tinyusb_device
)

pico_enable_stdio_uart(qrng 0)
pico_enable_stdio_usb(qrng 0)

pico_set_program_name(qrng "QRNG")
pico_set_program_version(qrng ${PROJECT_VERSION})
if (QRNG_SIGNING_KEY)
    pico_sign_binary(qrng ${QRNG_SIGNING_KEY})
endif()
pico_add_extra_outputs(qrng)
