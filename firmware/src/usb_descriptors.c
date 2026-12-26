#include <string.h>

#include "pico/unique_id.h"
#include "tusb.h"

#define USB_MAX_POWER_MA 250

enum {
    ITF_DATA,
    ITF_DATA_DATA,
    ITF_CONSOLE,
    ITF_CONSOLE_DATA,
    ITF_COUNT,
};

enum {
    EP_DATA_NOTIFY = 0x81,
    EP_DATA_OUT = 0x02,
    EP_DATA_IN = 0x82,
    EP_CONSOLE_NOTIFY = 0x83,
    EP_CONSOLE_OUT = 0x04,
    EP_CONSOLE_IN = 0x84,
};

enum {
    STR_LANGUAGE,
    STR_MANUFACTURER,
    STR_PRODUCT,
    STR_SERIAL,
    STR_DATA,
    STR_CONSOLE,
};

#define CONFIG_LENGTH (TUD_CONFIG_DESC_LEN + CFG_TUD_CDC * TUD_CDC_DESC_LEN)

static const tusb_desc_device_t device_descriptor = {
    .bLength = sizeof(tusb_desc_device_t),
    .bDescriptorType = TUSB_DESC_DEVICE,
    .bcdUSB = 0x0200,
    .bDeviceClass = TUSB_CLASS_MISC,
    .bDeviceSubClass = MISC_SUBCLASS_COMMON,
    .bDeviceProtocol = MISC_PROTOCOL_IAD,
    .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE,
    .idVendor = QRNG_USB_VID,
    .idProduct = QRNG_USB_PID,
    .bcdDevice = QRNG_VERSION_MAJOR << 8 | QRNG_VERSION_MINOR << 4,
    .iManufacturer = STR_MANUFACTURER,
    .iProduct = STR_PRODUCT,
    .iSerialNumber = STR_SERIAL,
    .bNumConfigurations = 1,
};

static const uint8_t configuration_descriptor[] = {
    TUD_CONFIG_DESCRIPTOR(1, ITF_COUNT, 0, CONFIG_LENGTH, 0, USB_MAX_POWER_MA),
    TUD_CDC_DESCRIPTOR(ITF_DATA, STR_DATA, EP_DATA_NOTIFY, 8, EP_DATA_OUT, EP_DATA_IN, 64),
    TUD_CDC_DESCRIPTOR(ITF_CONSOLE, STR_CONSOLE, EP_CONSOLE_NOTIFY, 8, EP_CONSOLE_OUT,
                       EP_CONSOLE_IN, 64),
};

static const char *const strings[] = {
    [STR_MANUFACTURER] = "QRNG",
    [STR_PRODUCT] = "QRNG",
    [STR_DATA] = "QRNG Data",
    [STR_CONSOLE] = "QRNG Console",
};

const uint8_t *tud_descriptor_device_cb(void) {
    return (const uint8_t *)&device_descriptor;
}

const uint8_t *tud_descriptor_configuration_cb(uint8_t index) {
    (void)index;
    return configuration_descriptor;
}

const uint16_t *tud_descriptor_string_cb(uint8_t index, uint16_t langid) {
    static uint16_t descriptor[32];
    char serial[2 * PICO_UNIQUE_BOARD_ID_SIZE_BYTES + 1];
    const char *string;
    size_t length;

    (void)langid;

    switch (index) {
    case STR_LANGUAGE:
        descriptor[0] = TUSB_DESC_STRING << 8 | 4;
        descriptor[1] = 0x0409;
        return descriptor;

    case STR_SERIAL:
        pico_get_unique_board_id_string(serial, sizeof(serial));
        string = serial;
        break;

    default:
        if (index >= TU_ARRAY_SIZE(strings)) {
            return NULL;
        }
        string = strings[index];
        break;
    }

    length = MIN(strlen(string), TU_ARRAY_SIZE(descriptor) - 1);
    for (size_t i = 0; i < length; i++) {
        descriptor[1 + i] = string[i];
    }
    descriptor[0] = (uint16_t)(TUSB_DESC_STRING << 8 | (2 * length + 2));
    return descriptor;
}
