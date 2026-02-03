/*
 * Copyright (C) 2024. Huawei Technologies Co., Ltd.
 */

#ifndef ADLER32_NEON_H
#define ADLER32_NEON_H

#include <arm_neon.h>
#include "zconf.h"
#define VEC_MAX_BYTES 16
#define USH_BITS 16
#define BLOCK_SIZE 32
#define BLOCK_SIZE_SHIFT 5
#ifndef BASE
#define BASE 65521U
#endif
#ifndef NMAX
#define NMAX 5552
#endif
#define ADLER32_LOOP_ALIGN(buf, len, adler_lower, adler_higher) while ((uintptr_t)(buf) & 0xf) { \
    (adler_lower) += *(buf); \
    (adler_higher) += (adler_lower); \
    (len)--; \
    (buf)++; \
}

#define ADLER32_ALIGN(buf, len, adler_lower, adler_higher) do { \
    if (((uintptr_t)(buf) & 0xf)) { \
        ADLER32_LOOP_ALIGN(buf, len, adler_lower, adler_higher); \
        if ((adler_lower) >= BASE) (adler_lower) -= BASE; \
        (adler_higher) %= BASE; \
    } \
} while (0)

// handle tail of buf (less than 32 bytes) for adler32
static uLong handle_tail(uint32_t p_adler_lower, uint32_t p_adler_higher, const Bytef *buf, z_size_t p_len)
{
    uint32_t adler_lower = p_adler_lower;
    uint32_t adler_higher = p_adler_higher;
    z_size_t len = p_len;
    if (!len) {
        return adler_lower | (((uLong)adler_higher) << USH_BITS);
    }
    while (len--) {
        adler_lower += *buf;
        adler_higher += adler_lower;
        buf++;
    }

    if (adler_lower >= BASE) {
        adler_lower -= BASE;
    }
    adler_higher %= BASE;
    return adler_lower | (((uLong)adler_higher) << USH_BITS);
}

static const uint8_t mults[BLOCK_SIZE] = {
    32, 31, 30, 29, 28, 27, 26, 25, 24, 23, 22, 21, 20, 19, 18, 17,
    16, 15, 14, 13, 12, 11, 10,  9,  8,  7,  6,  5,  4,  3,  2,  1,
};

static uLong adler32_neon(uLong adler, const Bytef *buf, z_size_t p_len)
{
    uint32_t adler_lower = adler & 0xffff;
    uint32_t adler_higher = adler >> USH_BITS;
    z_size_t len = p_len;
    ADLER32_ALIGN(buf, len, adler_lower, adler_higher);
    z_size_t blocks = len >> BLOCK_SIZE_SHIFT;
    len -= blocks * BLOCK_SIZE;
    const uint8x16_t ones = vdupq_n_u8(1);

    // multiply parameters for first 0-15 bytes data in 32-bytes chunk.
    const uint8x16_t mults_1 = vld1q_u8(mults);

    // multiply parameters for 16-31 bytes data in 32-bytes chunk.
    const uint8x16_t mults_2 = vld1q_u8(mults + sizeof(uint8x16_t));
    while (blocks > 0) {
        unsigned n = NMAX / BLOCK_SIZE;
        if (n > blocks) {
            n = (unsigned) blocks;
        }
        blocks -= n;
        adler_higher += adler_lower * n * BLOCK_SIZE;

        // Sum higier adler32 value from lower.
        uint32x4_t v_adler_higher1 = vdupq_n_u32(0);
        uint32x4_t v_adler_higher2 = vdupq_n_u32(0);

        // Sum lower adler32 value from 0-15 bytes data in 32-bytes chunk.
        uint32x4_t v_col_sum_low1 = vdupq_n_u32(0);

        // Sum higher adler32 value from 0-15 bytes data in 32-bytes chunk.
        uint32x4_t v_col_sum_high1 = vdupq_n_u32(0);

        // Sum lower adler32 value from 16-31 bytes data in 32-bytes chunk.
        uint32x4_t v_col_sum_low2 = vdupq_n_u32(0);

        // Sum higher adler32 value from 16-31 bytes data in 32-bytes chunk.
        uint32x4_t v_col_sum_high2 = vdupq_n_u32(0);
        do {
            const uint8x16_t buf_data_1 = vld1q_u8((uint8_t*)(buf));
            const uint8x16_t buf_data_2 = vld1q_u8((uint8_t*)(buf + VEC_MAX_BYTES));
            v_adler_higher1 = vaddq_u32(v_adler_higher1, v_col_sum_low1);
            v_col_sum_low1 = vdotq_u32(v_col_sum_low1, buf_data_1, ones);
            v_col_sum_high1 = vdotq_u32(v_col_sum_high1, buf_data_1, mults_1);
            v_adler_higher2 = vaddq_u32(v_adler_higher2, v_col_sum_low2);
            v_col_sum_low2 = vdotq_u32(v_col_sum_low2, buf_data_2, ones);
            v_col_sum_high2 = vdotq_u32(v_col_sum_high2, buf_data_2, mults_2);
            buf += BLOCK_SIZE;
        } while (--n);
        adler_lower += vaddvq_u32(vaddq_u32(v_col_sum_low1, v_col_sum_low2));
        adler_higher += vaddvq_u32(vaddq_u32(vaddq_u32(v_col_sum_high1, v_col_sum_high2),
            vqshlq_n_u32(vaddq_u32(v_adler_higher1, v_adler_higher2), BLOCK_SIZE_SHIFT)));
        adler_lower %= BASE;
        adler_higher %= BASE;
    }
    return handle_tail(adler_lower, adler_higher, buf, len);
}
#endif
