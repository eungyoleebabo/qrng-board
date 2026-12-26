#ifndef RBG_H
#define RBG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "conditioner.h"
#include "drbg.h"
#include "trng.h"

#define RBG_BLOCK_SIZE DRBG_BLOCK_SIZE

#define RBG_EXPANSION 16

enum rbg_construction { // SP 800-90C RBG2(P) and RBG3(XOR)
    RBG2_P,
    RBG3_XOR,
};

struct rbg {
    struct drbg drbg;
    uint8_t seed[DRBG_INSTANTIATE_SIZE];
    size_t seed_size;
    bool instantiated;
    bool reseed_due;
    uint32_t additional[TRNG_WORDS];
};

void rbg_start(struct rbg *rbg);
void rbg_stop(struct rbg *rbg);

bool rbg_refresh(struct rbg *rbg);

size_t rbg_process(struct rbg *rbg, enum rbg_construction construction,
                   const uint8_t entropy[CONDITIONER_BLOCK_SIZE],
                   uint8_t output[RBG_EXPANSION][RBG_BLOCK_SIZE]);

#endif
