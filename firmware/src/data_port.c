#include "data_port.h"

#include "tusb.h"

#include "block_fifo.h"
#include "noise_source.h"
#include "usb_ports.h"
#include "wipe.h"

static uint8_t block[BLOCK_FIFO_BLOCK_SIZE];
static size_t sent = sizeof(block);

void data_port_task(void) {
    tud_cdc_n_read_flush(PORT_DATA);

    if (!tud_cdc_n_connected(PORT_DATA) || !source_mode_settled()) {
        wipe(block, sizeof(block));
        sent = sizeof(block);
        tud_cdc_n_write_clear(PORT_DATA);
        return;
    }

    while (tud_cdc_n_write_available(PORT_DATA) > 0) {
        if (sent == sizeof(block)) {
            if (!block_fifo_pop(block)) {
                break;
            }
            sent = 0;
        }
        sent += tud_cdc_n_write(PORT_DATA, block + sent, sizeof(block) - sent);
        if (sent == sizeof(block)) {
            wipe(block, sizeof(block));
        }
    }
    tud_cdc_n_write_flush(PORT_DATA);
}
