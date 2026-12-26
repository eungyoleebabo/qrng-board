#ifndef SIMD_H
#define SIMD_H

#include <arm_acle.h>
#include <stdint.h>

static inline uint32_t simd_equal_bytes(uint32_t a, uint32_t b) {
    __usub8(a ^ b, 0x01010101);
    return __usad8(__sel(0, 0x01010101), 0);
}

static inline uint32_t simd_add_bytes(uint32_t acc, uint32_t x) {
    return __usada8(x, 0, acc);
}

static inline uint32_t simd_add_squares(uint32_t acc, uint32_t x) {
    const int16x2_t even = (int16x2_t)__uxtb16(x);
    const int16x2_t odd = (int16x2_t)__uxtb16(x >> 8);
    return (uint32_t)__smlad(odd, odd, __smlad(even, even, (int32_t)acc));
}

#endif
