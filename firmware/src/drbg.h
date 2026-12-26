#ifndef DRBG_H
#define DRBG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define DRBG_SEED_SIZE        55
#define DRBG_BLOCK_SIZE       32
#define DRBG_ENTROPY_SIZE     32
#define DRBG_INSTANTIATE_SIZE 64

struct drbg {
    uint8_t v[DRBG_SEED_SIZE];
    uint8_t c[DRBG_SEED_SIZE];
    uint32_t reseed_counter;
};

void drbg_instantiate(struct drbg *drbg, const uint8_t entropy[DRBG_INSTANTIATE_SIZE],
                      const void *personalization, size_t personalization_size);
void drbg_reseed(struct drbg *drbg, const uint8_t entropy[DRBG_ENTROPY_SIZE],
                 const void *additional, size_t additional_size);

void drbg_generate(struct drbg *drbg, uint8_t (*blocks)[DRBG_BLOCK_SIZE], size_t count);
void drbg_uninstantiate(struct drbg *drbg);

bool drbg_self_test(void);

#endif
