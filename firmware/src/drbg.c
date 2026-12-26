#include "drbg.h"

#include <string.h>

#include "pico/sha256.h"

#include "wipe.h"

struct span {
    const void *data;
    size_t size;
};

static void hash(uint8_t digest[SHA256_RESULT_BYTES], const struct span *input, size_t count) {
    pico_sha256_state_t sha;
    sha256_result_t result;

    pico_sha256_start_blocking(&sha, SHA256_BIG_ENDIAN, false);
    for (size_t i = 0; i < count; i++) {
        pico_sha256_update_blocking(&sha, input[i].data, input[i].size);
    }
    pico_sha256_finish(&sha, &result);
    memcpy(digest, result.bytes, SHA256_RESULT_BYTES);
    wipe(&result, sizeof(result));
    wipe(&sha, sizeof(sha));
}

static void derive(uint8_t seed[DRBG_SEED_SIZE], struct span *input, size_t count) {
    uint8_t digests[2][SHA256_RESULT_BYTES];
    uint8_t prefix[] = {1, 0, 0, DRBG_SEED_SIZE * 8 >> 8, DRBG_SEED_SIZE * 8 & 0xff};

    input[0] = (struct span){prefix, sizeof(prefix)};
    hash(digests[0], input, count);
    prefix[0] = 2;
    hash(digests[1], input, count);
    memcpy(seed, digests, DRBG_SEED_SIZE);
    wipe(digests, sizeof(digests));
}

static void add(uint8_t v[DRBG_SEED_SIZE], const uint8_t *value, size_t size) {
    uint32_t carry = 0;
    for (size_t i = 1; i <= DRBG_SEED_SIZE; i++) {
        carry += v[DRBG_SEED_SIZE - i];
        if (i <= size) {
            carry += value[size - i];
        }
        v[DRBG_SEED_SIZE - i] = (uint8_t)carry;
        carry >>= 8;
    }
}

static void set_state(struct drbg *drbg, struct span *material, size_t count) {
    static const uint8_t constant_prefix = 0x00;
    uint8_t seed[DRBG_SEED_SIZE];

    derive(seed, material, count);
    memcpy(drbg->v, seed, sizeof(seed));
    wipe(seed, sizeof(seed));

    struct span constant[] = {
        {0},
        {&constant_prefix, sizeof(constant_prefix)},
        {drbg->v, sizeof(drbg->v)},
    };
    derive(drbg->c, constant, count_of(constant));
    drbg->reseed_counter = 1;
}

void drbg_instantiate(struct drbg *drbg, const uint8_t entropy[DRBG_INSTANTIATE_SIZE],
                      const void *personalization, size_t personalization_size) {
    struct span material[] = {
        {0},
        {entropy, DRBG_INSTANTIATE_SIZE},
        {personalization, personalization_size},
    };
    set_state(drbg, material, count_of(material));
}

void drbg_reseed(struct drbg *drbg, const uint8_t entropy[DRBG_ENTROPY_SIZE],
                 const void *additional, size_t additional_size) {
    static const uint8_t reseed_prefix = 0x01;
    struct span material[] = {
        {0},
        {&reseed_prefix, sizeof(reseed_prefix)},
        {drbg->v, sizeof(drbg->v)},
        {entropy, DRBG_ENTROPY_SIZE},
        {additional, additional_size},
    };
    set_state(drbg, material, count_of(material));
}

void drbg_generate(struct drbg *drbg, uint8_t (*blocks)[DRBG_BLOCK_SIZE], size_t count) {
    static const uint8_t one = 1;
    static const uint8_t update_prefix = 0x03;
    uint8_t data[DRBG_SEED_SIZE];
    uint8_t digest[SHA256_RESULT_BYTES];

    memcpy(data, drbg->v, sizeof(data));
    for (size_t i = 0; i < count; i++) {
        hash(blocks[i], &(struct span){data, sizeof(data)}, 1);
        add(data, &one, sizeof(one));
    }

    const struct span update[] = {
        {&update_prefix, sizeof(update_prefix)},
        {drbg->v,        sizeof(drbg->v)      },
    };
    const uint32_t counter = __builtin_bswap32(drbg->reseed_counter++);
    hash(digest, update, count_of(update));
    add(drbg->v, digest, sizeof(digest));
    add(drbg->v, drbg->c, sizeof(drbg->c));
    add(drbg->v, (const uint8_t *)&counter, sizeof(counter));

    wipe(data, sizeof(data));
    wipe(digest, sizeof(digest));
}

void drbg_uninstantiate(struct drbg *drbg) {
    wipe(drbg, sizeof(*drbg));
}

bool drbg_self_test(void) {
    static const uint8_t expected[2][DRBG_BLOCK_SIZE] = {
        {
            0x43, 0x51, 0x6e, 0x8f, 0x7e, 0xcd, 0xd0, 0xd0, 0x5b, 0xfa, 0x6b, 0xb2, 0xa7, 0x70, 0xfd, 0x79,
            0x58, 0x5f, 0x45, 0xd0, 0x24, 0xc1, 0x3c, 0x58, 0x25, 0xaa, 0x5d, 0xf2, 0xb9, 0x99, 0x1f, 0xa8,
        },
        {
            0xab, 0x7b, 0x5f, 0x7b, 0x54, 0x18, 0x20, 0xf9, 0xab, 0x55, 0xdb, 0x75, 0x13, 0x30, 0xc6, 0xe6,
            0xd1, 0x98, 0x68, 0x47, 0x8c, 0xcc, 0xf7, 0xcd, 0x74, 0x0e, 0x1b, 0xd0, 0x69, 0xc5, 0x14, 0x04,
        },
    };
    uint8_t input[96];
    uint8_t output[2][DRBG_BLOCK_SIZE];
    struct drbg drbg;

    for (size_t i = 0; i < sizeof(input); i++) {
        input[i] = (uint8_t)i;
    }
    drbg_instantiate(&drbg, input, input + DRBG_INSTANTIATE_SIZE, 32);
    drbg_generate(&drbg, output, count_of(output));
    drbg_reseed(&drbg, input, input + DRBG_ENTROPY_SIZE, 24);
    drbg_generate(&drbg, output, count_of(output));
    drbg_uninstantiate(&drbg);
    return drbg.reseed_counter == 0 && memcmp(output, expected, sizeof(expected)) == 0;
}
