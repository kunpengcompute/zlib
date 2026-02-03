/* chunkcopy.h -- fast chunk copy and set operations
 *
 * (C) 1995-2013 Jean-loup Gailly and Mark Adler
 *
 * This software is provided 'as-is', without any express or implied
 * warranty.  In no event will the authors be held liable for any damages
 * arising from the use of this software.
 *
 * Permission is granted to anyone to use this software for any purpose,
 * including commercial applications, and to alter it and redistribute it
 * freely, subject to the following restrictions:
 *
 * 1. The origin of this software must not be misrepresented; you must not
 * claim that you wrote the original software. If you use this software
 * in a product, an acknowledgment in the product documentation would be
 * appreciated but is not required.
 * 2. Altered source versions must be plainly marked as such, and must not be
 * misrepresented as being the original software.
 * 3. This notice may not be removed or altered from any source distribution.
 *
 * Jean-loup Gailly        Mark Adler
 * jloup@gzip.org          madler@alumni.caltech.edu
 *
 * Copyright (C) 2017 ARM, Inc.
 * Copyright 2017 The Chromium Authors. All rights reserved.
 * Use of this source code is governed by a BSD-style license that can be
 * found in the Chromium source repository LICENSE file.
 */

#ifndef __CHUNKCOPY_H__
#define __CHUNKCOPY_H__
#include <stdint.h>
#include "zutil.h"

#if defined(__clang__) || defined(__GNUC__) || defined(__llvm__)
#define Z_MEMCPY __builtin_memcpy
#else
#define Z_MEMCPY zmemcpy
#endif

#define CHUNK_SET_BATCH(out, len, v, CHUNKCOPY_CHUNK_SIZE) \
    {                                                      \
        do {                                               \
            v_store_simd(out, v);                          \
            out += CHUNKCOPY_CHUNK_SIZE;                   \
            (len) -= CHUNKCOPY_CHUNK_SIZE;                 \
        } while ((len) > 0);                               \
    }

#if defined(INFLATE_CHUNK_SIMD_SVE)
#include <arm_sve.h>
typedef svuint8_t z_vec_int_t;

/*
 * Ask the compiler to perform a wide, unaligned load with a machine
 * instruction appropriate for the z_vec_int_t type.
 */
inline z_vec_int_t load_chunk(const unsigned char FAR *s)
{
    z_vec_int_t v;
    v = svld1_u8(svptrue_b8(), s);
    return v;
}

/*
 * Ask the compiler to perform a wide, unaligned store with a machine
 * instruction appropriate for the z_vec_int_t type.
 */
inline void store_chunk(unsigned char FAR *d, const z_vec_int_t v)
{
    svst1_u8(svptrue_b8(), d, v);
}

/*
 * v_load64_dup(): load *src as an unaligned 64-bit int and duplicate it in
 * every 64-bit component of the 128-bit multiples result (64-bit int splat).
 */
inline z_vec_int_t v_load64_dup(const void *src)
{
    uint64_t i64;
    Z_MEMCPY(&i64, src, sizeof(i64));
    return svreinterpret_u8_u64(svdup_u64(i64));
}

/*
 * v_load32_dup(): load *src as an unaligned 32-bit int and duplicate it in
 * every 32-bit component of the 128-bit multiples result (32-bit int splat).
 */
inline z_vec_int_t v_load32_dup(const void *src)
{
    uint32_t i32;
    Z_MEMCPY(&i32, src, sizeof(i32));
    return svreinterpret_u8_u32(svdup_u32(i32));
}

/*
 * v_load16_dup(): load *src as an unaligned 16-bit int and duplicate it in
 * every 16-bit component of the 128-bit multiples result (16-bit int splat).
 */
inline z_vec_int_t v_load16_dup(const void *src)
{
    uint16_t i16;
    Z_MEMCPY(&i16, src, sizeof(i16));
    return svreinterpret_u8_u16(svdup_u16(i16));
}

/*
 * v_load8_dup(): load the 8-bit int *src and duplicate it in every 8-bit
 * component of the 128-bit multiples result (8-bit int splat).
 */
inline z_vec_int_t v_load8_dup(const void *src)
{
    uint8_t i8;
    Z_MEMCPY(&i8, src, sizeof(i8));
    return svreinterpret_u8(svdup_u8(i8));
}

/*
 * v_store_simd(): store the 128-bit multiples vec in a memory destination (that might
 * not be 16-byte aligned) void* out.
 */
inline void v_store_simd(void *out, const z_vec_int_t vec)
{
    svst1_u8(svptrue_b8(), (uint8_t *)out, vec);
}

#else
#include <arm_neon.h>
typedef uint8x16_t z_vec_int_t;


/*
 * Ask the compiler to perform a wide, unaligned load with a machine
 * instruction appropriate for the z_vec_int_t type.
 */
inline z_vec_int_t load_chunk(const unsigned char FAR *s)
{
    z_vec_int_t v;
    Z_MEMCPY(&v, s, sizeof(v));
    return v;
}

/*
 * Ask the compiler to perform a wide, unaligned store with a machine
 * instruction appropriate for the z_vec_int_t type.
 */
inline void store_chunk(unsigned char FAR *d, const z_vec_int_t v)
{
    Z_MEMCPY(d, &v, sizeof(v));
}

/*
 * v_load64_dup(): load *src as an unaligned 64-bit int and duplicate it in
 * every 64-bit component of the 128-bit result (64-bit int splat).
 */
inline z_vec_int_t v_load64_dup(const void *src)
{
    return vcombine_u8(vld1_u8((const uint8_t *)src), vld1_u8((const uint8_t *)src));
}

/*
 * v_load32_dup(): load *src as an unaligned 32-bit int and duplicate it in
 * every 32-bit component of the 128-bit result (32-bit int splat).
 */
inline z_vec_int_t v_load32_dup(const void *src)
{
    uint32_t i32;
    Z_MEMCPY(&i32, src, sizeof(i32));
    return vreinterpretq_u8_u32(vdupq_n_u32(i32));
}

/*
 * v_load16_dup(): load *src as an unaligned 16-bit int and duplicate it in
 * every 16-bit component of the 128-bit result (16-bit int splat).
 */
inline z_vec_int_t v_load16_dup(const void *src)
{
    uint16_t i16;
    Z_MEMCPY(&i16, src, sizeof(i16));
    return vreinterpretq_u8_u16(vdupq_n_u16(i16));
}

/*
 * v_load8_dup(): load the 8-bit int *src and duplicate it in every 8-bit
 * component of the 128-bit result (8-bit int splat).
 */
inline z_vec_int_t v_load8_dup(const void *src)
{
    return vld1q_dup_u8((const uint8_t *)src);
}

/*
 * v_store_simd(): store the 128-bit vec in a memory destination (that might
 * not be 16-byte aligned) void* out.
 */
inline void v_store_simd(void *out, const z_vec_int_t vec)
{
    vst1q_u8((uint8_t *)out, vec);
}
#endif /* INFLATE_CHUNK_SIMD_SVE */
#endif