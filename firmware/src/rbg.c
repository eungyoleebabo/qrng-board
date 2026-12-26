#include "rbg.h"

#include <string.h>

#include "pico/unique_id.h"

#include "wipe.h"

_Static_assert(CONDITIONER_BLOCK_SIZE == DRBG_ENTROPY_SIZE, "a block reseeds the DRBG");
_Static_assert(DRBG_INSTANTIATE_SIZE % CONDITIONER_BLOCK_SIZE == 0, "whole blocks seed the DRBG");

void rbg_start(struct rbg *rbg) {
    *rbg = (struct rbg){0};
    trng_start();
}

void rbg_stop(struct rbg *rbg) {
    trng_stop();
    wipe(rbg, sizeof(*rbg));
}

bool rbg_refresh(struct rbg *rbg) {
    rbg->reseed_due = true;
    return trng_read(rbg->additional);
}

static void instantiate(struct rbg *rbg, const uint8_t *entropy) {
    struct {
        char product[8];
        pico_unique_board_id_t device;
        uint32_t trng[TRNG_WORDS];
    } personalization = {.product = "QRNG"};

    memcpy(rbg->seed + rbg->seed_size, entropy, CONDITIONER_BLOCK_SIZE);
    rbg->seed_size += CONDITIONER_BLOCK_SIZE;
    if (rbg->seed_size < sizeof(rbg->seed)) {
        return;
    }

    pico_get_unique_board_id(&personalization.device);
    memcpy(personalization.trng, rbg->additional, sizeof(personalization.trng));
    drbg_instantiate(&rbg->drbg, rbg->seed, &personalization, sizeof(personalization));
    wipe(rbg->seed, sizeof(rbg->seed));
    wipe(&personalization, sizeof(personalization));
    wipe(rbg->additional, sizeof(rbg->additional));
    rbg->instantiated = true;
    rbg->reseed_due = false;
}

static void reseed(struct rbg *rbg, const uint8_t *entropy) {
    drbg_reseed(&rbg->drbg, entropy, rbg->additional,
                rbg->reseed_due ? sizeof(rbg->additional) : 0);
    wipe(rbg->additional, sizeof(rbg->additional));
    rbg->reseed_due = false;
}

size_t rbg_process(struct rbg *rbg, enum rbg_construction construction,
                   const uint8_t entropy[CONDITIONER_BLOCK_SIZE],
                   uint8_t output[RBG_EXPANSION][RBG_BLOCK_SIZE]) {
    if (!rbg->instantiated) {
        instantiate(rbg, entropy);
        return 0;
    }

    if (construction == RBG2_P) {
        reseed(rbg, entropy);
        drbg_generate(&rbg->drbg, output, RBG_EXPANSION);
        return RBG_EXPANSION;
    }

    if (rbg->reseed_due) {
        reseed(rbg, entropy);
        return 0;
    }
    drbg_generate(&rbg->drbg, output, 1);
    for (size_t i = 0; i < RBG_BLOCK_SIZE; i++) {
        output[0][i] ^= entropy[i];
    }
    return 1;
}
