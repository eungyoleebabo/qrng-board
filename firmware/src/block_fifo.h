#ifndef BLOCK_FIFO_H
#define BLOCK_FIFO_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "rbg.h"

#define BLOCK_FIFO_LENGTH     2048
#define BLOCK_FIFO_BLOCK_SIZE RBG_BLOCK_SIZE

void block_fifo_init(void);
bool block_fifo_push(const uint8_t block[BLOCK_FIFO_BLOCK_SIZE]);
bool block_fifo_pop(uint8_t block[BLOCK_FIFO_BLOCK_SIZE]);
void block_fifo_clear(void);
size_t block_fifo_level(void);

#endif
