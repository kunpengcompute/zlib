/*
 * Copyright (C) 2024. Huawei Technologies Co., Ltd.
 */

#ifndef ADLER32_SVE_H
#define ADLER32_SVE_H
#include <arm_sve.h>
#include "zconf.h"
#define USH_BITS 16
#define BLOCK_SIZE_SHIFT 5
#ifndef BASE
#define BASE 65521U
#endif
#ifndef NMAX
#define NMAX 5552
#endif
#define ADLER32_LOOP_ALIGN_SVE(buf, len, adler_lower, adler_higher) while ((uintptr_t)(buf) & 0xf) { \
    (adler_lower) += *(buf); \
    (adler_higher) += (adler_lower); \
    (len)--; \
    (buf)++; \
}

#define ADLER32_ALIGN_SVE(buf, len, adler_lower, adler_higher) do { \
    if (((uintptr_t)(buf) & 0xf)) { \
        ADLER32_LOOP_ALIGN_SVE(buf, len, adler_lower, adler_higher); \
        if ((adler_lower) >= BASE) (adler_lower) -= BASE; \
        (adler_higher) %= BASE; \
    } \
} while (0)
#define UNROLL_SIZE 4
#define MAX_SVE_SIZE 256
static uint32_t g_multiply[MAX_SVE_SIZE] = {256, 255, 254, 253, 252, 251, 250, 249, 248, 247, 246, 245, 244, 243, 242,
    241, 240, 239, 238, 237, 236, 235, 234, 233, 232, 231, 230, 229, 228, 227, 226, 225, 224, 223, 222, 221, 220, 219,
    218, 217, 216, 215, 214, 213, 212, 211, 210, 209, 208, 207, 206, 205, 204, 203, 202, 201, 200, 199, 198, 197, 196,
    195, 194, 193, 192, 191, 190, 189, 188, 187, 186, 185, 184, 183, 182, 181, 180, 179, 178, 177, 176, 175, 174, 173,
    172, 171, 170, 169, 168, 167, 166, 165, 164, 163, 162, 161, 160, 159, 158, 157, 156, 155, 154, 153, 152, 151, 150,
    149, 148, 147, 146, 145, 144, 143, 142, 141, 140, 139, 138, 137, 136, 135, 134, 133, 132, 131, 130, 129, 128, 127,
    126, 125, 124, 123, 122, 121, 120, 119, 118, 117, 116, 115, 114, 113, 112, 111, 110, 109, 108, 107, 106, 105, 104,
    103, 102, 101, 100, 99, 98, 97, 96, 95, 94, 93, 92, 91, 90, 89, 88, 87, 86, 85, 84, 83, 82, 81, 80, 79, 78, 77, 76,
    75, 74, 73, 72, 71, 70, 69, 68, 67, 66, 65, 64, 63, 62, 61, 60, 59, 58, 57, 56, 55, 54, 53, 52, 51, 50, 49, 48, 47,
    46, 45, 44, 43, 42, 41, 40, 39, 38, 37, 36, 35, 34, 33, 32, 31, 30, 29, 28, 27, 26, 25, 24, 23, 22, 21, 20, 19, 18,
    17, 16, 15, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1};

// handle tail of buf (less than 32 bytes) for adler32
static uLong handle_tail_sve(uint32_t p_adler_lower, uint32_t p_adler_higher, const Bytef *buf, z_size_t p_len)
{
    z_size_t len = p_len;
    uint32_t adler_lower = p_adler_lower;
    uint32_t adler_higher = p_adler_higher;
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


static uLong adler32_sve(uLong adler, const Bytef *buf, z_size_t p_len)
{
    z_size_t len = p_len;
    svbool_t pg = svptrue_b8();
    uint32_t block_size = svcntb();
    svuint32_t mul_lower1 = svld1_u32(pg, g_multiply + MAX_SVE_SIZE - block_size);
    svuint32_t mul_lower2 = svld1_u32(pg, g_multiply + MAX_SVE_SIZE - block_size * (UNROLL_SIZE - 1) / UNROLL_SIZE);
    svuint32_t mul_higher1 = svld1_u32(pg, g_multiply + MAX_SVE_SIZE - (block_size >> 1));
    svuint32_t mul_higher2 = svld1_u32(pg, g_multiply + MAX_SVE_SIZE - (block_size >> 2));
    uint64_t adler_lower = adler & 0xffff;
    uint64_t adler_higher = adler >> USH_BITS;
    ADLER32_ALIGN_SVE(buf, len, adler_lower, adler_higher);
    z_size_t blocks = len / block_size;
    len -= blocks * block_size;
    while (blocks > 0) {
        unsigned n = NMAX / block_size;
        if (n > blocks) {
            n = (unsigned)blocks;
        }
        blocks -= n;
        uint64_t tmp_adler_higher = adler_lower * n;
        uint64_t tmp_adler_lower = 0;
        svuint16_t lower_data = svdup_n_u16(0);
        svuint16_t higher_data = svdup_n_u16(0);
        do {
            const svuint8_t buf_data = svld1_u8(pg, (uint8_t*)(buf));
            tmp_adler_higher += tmp_adler_lower;
            tmp_adler_lower += svaddv_u8(pg, buf_data);
            lower_data = svadd_u16_x(pg, lower_data, svunpklo_u16(buf_data));
            higher_data = svadd_u16_x(pg, higher_data, svunpkhi_u16(buf_data));
            buf += block_size;
        } while (--n);
        tmp_adler_higher *= block_size;
        tmp_adler_higher += svaddv_u32(pg, svmul_u32_x(pg, svunpklo_u32(lower_data), mul_lower1))
                          + svaddv_u32(pg, svmul_u32_x(pg, svunpkhi_u32(lower_data), mul_lower2))
                          + svaddv_u32(pg, svmul_u32_x(pg, svunpklo_u32(higher_data), mul_higher1))
                          + svaddv_u32(pg, svmul_u32_x(pg, svunpkhi_u32(higher_data), mul_higher2));
        adler_lower += tmp_adler_lower;
        adler_higher += tmp_adler_higher;
        adler_lower %= BASE;
        adler_higher %= BASE;
    }
    return handle_tail_sve(adler_lower, adler_higher, buf, len);
}
#endif