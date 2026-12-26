#include "block_fifo.h"

#include <string.h>

#include "hardware/sync.h"
#include "pico/critical_section.h"

#include "wipe.h"

static uint8_t blocks[BLOCK_FIFO_LENGTH][BLOCK_FIFO_BLOCK_SIZE] __aligned(4);
static size_t head;
static size_t level;
static critical_section_t lock;

void block_fifo_init(void) {
    critical_section_init(&lock);
}

bool block_fifo_push(const uint8_t block[BLOCK_FIFO_BLOCK_SIZE]) {
    critical_section_enter_blocking(&lock);
    bool ok = level < BLOCK_FIFO_LENGTH;
    if (ok) {
        memcpy(blocks[(head + level) % BLOCK_FIFO_LENGTH], block, BLOCK_FIFO_BLOCK_SIZE);
        level++;
    }
    critical_section_exit(&lock);
    __sev();
    return ok;
}

bool block_fifo_pop(uint8_t block[BLOCK_FIFO_BLOCK_SIZE]) {
    critical_section_enter_blocking(&lock);
    bool ok = level > 0;
    if (ok) {
        memcpy(block, blocks[head], BLOCK_FIFO_BLOCK_SIZE);
        wipe(blocks[head], BLOCK_FIFO_BLOCK_SIZE);
        head = (head + 1) % BLOCK_FIFO_LENGTH;
        level--;
    }
    critical_section_exit(&lock);
    return ok;
}

void block_fifo_clear(void) {
    critical_section_enter_blocking(&lock);
    wipe(blocks, sizeof(blocks));
    level = 0;
    critical_section_exit(&lock);
}

size_t block_fifo_level(void) {
    critical_section_enter_blocking(&lock);
    size_t n = level;
    critical_section_exit(&lock);
    return n;
}
