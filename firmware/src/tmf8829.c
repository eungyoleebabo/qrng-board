#include "tmf8829.h"

#include <string.h>

#include "hardware/dma.h"
#include "hardware/gpio.h"
#include "hardware/irq.h"
#include "hardware/spi.h"
#include "pico/sem.h"
#include "pico/time.h"

#include "tmf8829_image.h"
#include "tmf8829_regs.h"

#define SPI_FAST_HZ      (20 * 1000 * 1000)
#define SPI_SAFE_HZ      (10 * 1000 * 1000)
#define SPI_WRITE        0x02
#define SPI_READ         0x03

#define DMA_TIMEOUT_MS   50

#define LINK_CHECK_SIZE  64
#define LINK_CHECK_READS 32

#define PREHEADER_SIZE 5
#define PAYLOAD_OFFSET  4

#define VCSEL_PERIOD_PS 50709

static uint dma_tx;
static uint dma_rx;
static semaphore_t dma_done;
static semaphore_t frame_ready;
static bool link_degraded;

static uint16_t get_le16(const uint8_t *p) {
    return (uint16_t)(p[0] | p[1] << 8);
}

static void bus_select(uint8_t op, uint8_t reg) {
    const uint8_t header[2] = {op, reg};
    gpio_put(QRNG_TOF_CS_PIN, false);
    spi_write_blocking(QRNG_TOF_SPI, header, sizeof(header));
}

static void bus_release(void) {
    gpio_put(QRNG_TOF_CS_PIN, true);
}

static void write_regs(uint8_t reg, const uint8_t *data, size_t len) {
    bus_select(SPI_WRITE, reg);
    spi_write_blocking(QRNG_TOF_SPI, data, len);
    bus_release();
}

static void read_regs(uint8_t reg, uint8_t *data, size_t len) {
    uint8_t dummy;
    bus_select(SPI_READ, reg);
    spi_read_blocking(QRNG_TOF_SPI, 0, &dummy, 1);
    spi_read_blocking(QRNG_TOF_SPI, 0, data, len);
    bus_release();
}

static void dma_isr(void) {
    dma_irqn_acknowledge_channel(0, dma_rx);
    sem_release(&dma_done);
}

static void start_fifo_dma(uint8_t *data, size_t len) {
    static const uint8_t zero;
    uint8_t dummy;

    dma_channel_config tx = dma_channel_get_default_config(dma_tx);
    channel_config_set_transfer_data_size(&tx, DMA_SIZE_8);
    channel_config_set_read_increment(&tx, false);
    channel_config_set_dreq(&tx, spi_get_dreq(QRNG_TOF_SPI, true));

    dma_channel_config rx = dma_channel_get_default_config(dma_rx);
    channel_config_set_transfer_data_size(&rx, DMA_SIZE_8);
    channel_config_set_read_increment(&rx, false);
    channel_config_set_write_increment(&rx, true);
    channel_config_set_dreq(&rx, spi_get_dreq(QRNG_TOF_SPI, false));

    bus_select(SPI_READ, REG_FIFO);
    spi_read_blocking(QRNG_TOF_SPI, 0, &dummy, 1);

    sem_reset(&dma_done, 0);
    dma_channel_configure(dma_rx, &rx, data, &spi_get_hw(QRNG_TOF_SPI)->dr, len, false);
    dma_channel_configure(dma_tx, &tx, &spi_get_hw(QRNG_TOF_SPI)->dr, &zero, len, false);
    dma_start_channel_mask(1u << dma_rx | 1u << dma_tx);
}

static bool finish_fifo_dma(void) {
    const bool ok = sem_acquire_timeout_ms(&dma_done, DMA_TIMEOUT_MS);
    if (!ok) {
        dma_channel_abort(dma_tx);
        dma_channel_abort(dma_rx);
    }
    bus_release();
    return ok;
}

static void int_isr(void) {
    if (gpio_get_irq_event_mask(QRNG_TOF_INT_PIN) & GPIO_IRQ_EDGE_FALL) {
        gpio_acknowledge_irq(QRNG_TOF_INT_PIN, GPIO_IRQ_EDGE_FALL);
        sem_release(&frame_ready);
    }
}

static void write_reg(uint8_t reg, uint8_t value) {
    write_regs(reg, &value, 1);
}

static uint8_t read_reg(uint8_t reg) {
    uint8_t value;
    read_regs(reg, &value, 1);
    return value;
}

static int wait_reg(uint8_t reg, uint8_t mask, uint8_t expected, uint32_t timeout_ms) {
    absolute_time_t deadline = make_timeout_time_ms(timeout_ms);
    for (;;) {
        bool expired = time_reached(deadline);
        if ((read_reg(reg) & mask) == expected) {
            return TMF8829_OK;
        }
        if (expired) {
            return TMF8829_ERR_TIMEOUT;
        }
        sleep_us(100);
    }
}

static int command(uint8_t cmd, uint8_t expected, uint32_t timeout_ms) {
    absolute_time_t deadline = make_timeout_time_ms(timeout_ms);
    write_reg(REG_CMD_STAT, cmd);
    for (;;) {
        bool expired = time_reached(deadline);
        uint8_t status = read_reg(REG_CMD_STAT);
        if (status == expected) {
            return TMF8829_OK;
        }
        if (status > STAT_ACCEPTED && status <= STAT_ERR_LAST) {
            return TMF8829_ERR_COMMAND;
        }
        if (expired) {
            return TMF8829_ERR_TIMEOUT;
        }
        sleep_us(100);
    }
}

static int load_application(void) {
    const uint32_t words = TMF8829_IMAGE_SIZE / 4;
    const uint8_t setup[] = {
        BL_CMD_W_FIFO_BOTH,
        6,
        (uint8_t)TMF8829_IMAGE_ADDR,
        (uint8_t)(TMF8829_IMAGE_ADDR >> 8),
        (uint8_t)(TMF8829_IMAGE_ADDR >> 16),
        (uint8_t)(TMF8829_IMAGE_ADDR >> 24),
        (uint8_t)words,
        (uint8_t)(words >> 8),
    };

    write_regs(REG_CMD_STAT, setup, sizeof(setup));
    if (wait_reg(REG_CMD_STAT, 0xff, STAT_OK, 5) != TMF8829_OK) {
        return TMF8829_ERR_BOOT;
    }
    write_regs(REG_FIFO, tmf8829_image, TMF8829_IMAGE_SIZE);

    write_reg(REG_CMD_STAT, BL_CMD_START_RAM_APP);
    if (wait_reg(REG_APP_ID, 0xff, APP_ID_APPLICATION, 10) != TMF8829_OK) {
        return TMF8829_ERR_BOOT;
    }

    uint8_t enable = read_reg(REG_ENABLE);
    write_reg(REG_ENABLE, (uint8_t)((enable & ~ENABLE_POWERUP_MASK) | ENABLE_POWERUP_RAM));
    return TMF8829_OK;
}

static int select_clock(void) {
    uint8_t expected[LINK_CHECK_SIZE];
    uint8_t actual[LINK_CHECK_SIZE];

    if (link_degraded) {
        return TMF8829_OK;
    }
    const int err = command(CMD_LOAD_CFG_8X8_HIGH_ACCURACY, STAT_OK, 20);
    if (err != TMF8829_OK) {
        return err;
    }

    read_regs(REG_CID_RID, expected, sizeof(expected));
    spi_set_baudrate(QRNG_TOF_SPI, SPI_FAST_HZ);
    for (unsigned i = 0; i < LINK_CHECK_READS; i++) {
        read_regs(REG_CID_RID, actual, sizeof(actual));
        if (memcmp(actual, expected, sizeof(actual)) != 0) {
            link_degraded = true;
            spi_set_baudrate(QRNG_TOF_SPI, SPI_SAFE_HZ);
            break;
        }
    }
    return TMF8829_OK;
}

void tmf8829_init(void) {
    gpio_init(QRNG_TOF_PWR_PIN);
    gpio_set_dir(QRNG_TOF_PWR_PIN, GPIO_OUT);

    gpio_init(QRNG_TOF_EN_PIN);
    gpio_set_dir(QRNG_TOF_EN_PIN, GPIO_OUT);

    gpio_init(QRNG_TOF_CS_PIN);
    gpio_put(QRNG_TOF_CS_PIN, true);
    gpio_set_dir(QRNG_TOF_CS_PIN, GPIO_OUT);

    gpio_init(QRNG_TOF_INT_PIN);
    gpio_disable_pulls(QRNG_TOF_INT_PIN);

    gpio_set_function(QRNG_TOF_SCK_PIN, GPIO_FUNC_SPI);
    gpio_set_function(QRNG_TOF_MOSI_PIN, GPIO_FUNC_SPI);
    gpio_set_function(QRNG_TOF_MISO_PIN, GPIO_FUNC_SPI);

    sem_init(&dma_done, 0, 1);
    sem_init(&frame_ready, 0, 1);

    dma_tx = (uint)dma_claim_unused_channel(true);
    dma_rx = (uint)dma_claim_unused_channel(true);
    dma_channel_set_irq0_enabled(dma_rx, true);
    irq_set_exclusive_handler(DMA_IRQ_0, dma_isr);
    irq_set_enabled(DMA_IRQ_0, true);

    gpio_add_raw_irq_handler(QRNG_TOF_INT_PIN, int_isr);
    gpio_set_irq_enabled(QRNG_TOF_INT_PIN, GPIO_IRQ_EDGE_FALL, true);
    irq_set_enabled(IO_IRQ_BANK0, true);
}

int tmf8829_power_on(void) {
    spi_init(QRNG_TOF_SPI, SPI_SAFE_HZ);

    gpio_put(QRNG_TOF_PWR_PIN, true);
    sleep_ms(1);
    gpio_put(QRNG_TOF_EN_PIN, true);
    sleep_ms(3);

    write_reg(REG_ENABLE, ENABLE_PON);
    if (wait_reg(REG_ENABLE, ENABLE_CPU_READY, ENABLE_CPU_READY, 10) != TMF8829_OK ||
        wait_reg(REG_APP_ID, 0xff, APP_ID_BOOTLOADER, 5) != TMF8829_OK) {
        return TMF8829_ERR_BOOT;
    }
    if (command(BL_CMD_I2C_OFF, STAT_OK, 5) != TMF8829_OK) {
        return TMF8829_ERR_BOOT;
    }
    const int err = load_application();
    return err == TMF8829_OK ? select_clock() : err;
}

uint32_t tmf8829_spi_hz(void) {
    return spi_get_baudrate(QRNG_TOF_SPI);
}

void tmf8829_power_off(void) {
    gpio_put(QRNG_TOF_EN_PIN, false);
    sleep_ms(1);
    gpio_put(QRNG_TOF_PWR_PIN, false);
    sleep_ms(5);
}

int tmf8829_configure(const struct tmf8829_config *config) {
    int err = command(CMD_LOAD_CFG_8X8_HIGH_ACCURACY, STAT_OK, 20);
    if (err != TMF8829_OK) {
        return err;
    }

    uint8_t bins[3];
    read_regs(REG_HISTOGRAM_BINS, bins, sizeof(bins));
    if (read_reg(REG_CID_RID) != CMD_LOAD_CONFIG_PAGE || get_le16(bins) != TMF8829_ACTIVE_BINS ||
        bins[2] != 0) {
        return TMF8829_ERR_CONFIG;
    }

    const uint8_t timing[4] = {
        (uint8_t)config->period_ms,
        (uint8_t)(config->period_ms >> 8),
        (uint8_t)config->kilo_iterations,
        (uint8_t)(config->kilo_iterations >> 8),
    };
    write_regs(REG_CFG_PERIOD_MS, timing, sizeof(timing));
    write_reg(REG_CFG_DUMP_HISTOGRAMS, 1);
    write_reg(REG_CFG_VCSEL_ON, 0);

    err = command(CMD_WRITE_PAGE, STAT_OK, 10);
    if (err != TMF8829_OK) {
        return err;
    }
    err = command(CMD_LOAD_CONFIG_PAGE, STAT_OK, 10);
    if (err != TMF8829_OK) {
        return err;
    }

    uint8_t readback[sizeof(timing)];
    read_regs(REG_CFG_PERIOD_MS, readback, sizeof(readback));
    if (memcmp(readback, timing, sizeof(timing)) != 0 || read_reg(REG_CFG_DUMP_HISTOGRAMS) != 1 ||
        read_reg(REG_CFG_VCSEL_ON) != 0) {
        return TMF8829_ERR_CONFIG;
    }
    return TMF8829_OK;
}

int tmf8829_start(void) {
    write_reg(REG_INT_STATUS, INT_ALL);
    write_reg(REG_INT_ENAB, INT_RESULT | INT_HISTOGRAM);
    return command(CMD_MEASURE, STAT_ACCEPTED, 10);
}

int tmf8829_stop(void) {
    return command(CMD_STOP, STAT_OK, 50);
}

static void drop_fifo(size_t len) {
    uint8_t chunk[64];
    while (len > 0) {
        size_t n = MIN(len, sizeof(chunk));
        read_regs(REG_FIFO, chunk, n);
        len -= n;
    }
}

void tmf8829_wait(uint32_t timeout_ms) {
    if (gpio_get(QRNG_TOF_INT_PIN)) {
        sem_acquire_timeout_ms(&frame_ready, timeout_ms);
    }
}

static int frame_error(void) {
    link_degraded = true;
    return TMF8829_ERR_FRAME;
}

static int no_frame(void) {
    return read_reg(REG_APP_ID) == APP_ID_APPLICATION ? TMF8829_NO_FRAME : TMF8829_ERR_RESET;
}

int tmf8829_begin_histogram(uint8_t frame[TMF8829_HIST_FRAME_SIZE]) {
    if (gpio_get(QRNG_TOF_INT_PIN)) {
        return no_frame();
    }
    const unsigned pending = read_reg(REG_INT_STATUS) & (INT_RESULT | INT_HISTOGRAM);
    if (pending == 0) {
        return no_frame();
    }
    write_reg(REG_INT_STATUS, (uint8_t)(pending & -pending));

    uint8_t header[PREHEADER_SIZE + TMF8829_HEADER_SIZE];
    read_regs(REG_FIFOSTATUS, header, sizeof(header));
    memcpy(frame, header + PREHEADER_SIZE, TMF8829_HEADER_SIZE);

    const size_t frame_size = get_le16(frame + 2) + PAYLOAD_OFFSET;
    switch (frame[0] & FRAME_ID_MASK) {
    case FRAME_ID_RESULT:
        if (frame_size < TMF8829_HEADER_SIZE || frame_size > FIFO_SIZE) {
            return frame_error();
        }
        drop_fifo(frame_size - TMF8829_HEADER_SIZE);
        return TMF8829_NO_FRAME;

    case FRAME_ID_HISTOGRAM:
        if (frame_size != TMF8829_HIST_FRAME_SIZE) {
            return frame_error();
        }
        start_fifo_dma(frame + TMF8829_HEADER_SIZE, TMF8829_HIST_FRAME_SIZE - TMF8829_HEADER_SIZE);
        return TMF8829_OK;

    default:
        return frame_error();
    }
}

int tmf8829_end_histogram(const uint8_t frame[TMF8829_HIST_FRAME_SIZE]) {
    if (!finish_fifo_dma()) {
        return TMF8829_ERR_TIMEOUT;
    }
    if (get_le16(frame + TMF8829_HIST_FRAME_SIZE - 2) != FRAME_EOF ||
        (frame[TMF8829_HIST_FRAME_SIZE - 4] & FRAME_STATUS_ABORTED) != 0) {
        return frame_error();
    }
    return TMF8829_OK;
}

uint32_t tmf8829_integration_us(uint16_t kilo_iterations) {
    return (uint32_t)(2ull * 1024 * kilo_iterations * VCSEL_PERIOD_PS / 1000000);
}
