/*
 * Copyright (C) 2023-2024. Huawei Technologies Co., Ltd.
 */

#ifndef SLIDE_HASH_NEON_H
#define SLIDE_HASH_NEON_H
#include <arm_neon.h>
#include "deflate.h"
#define EXPAND_SIZE 8
#define UINT16_VEC_SIZE 8
#define SINGLE_SLIDE_HASH(addr, bias, v_wsize) do \
{ \
    uint16_t *bias_addr = ((uint16_t*)(addr)) + ((bias) * UINT16_VEC_SIZE); \
    vst1q_u16(bias_addr, vqsubq_u16(vld1q_u16(bias_addr), v_wsize)); \
} while (0)

#define SLIDE_HASH_FOUR(addr, bias, v) do { \
    SINGLE_SLIDE_HASH(addr, bias, v); \
    SINGLE_SLIDE_HASH(addr, (bias) + 1, v); \
    SINGLE_SLIDE_HASH(addr, (bias) + 2, v); \
    SINGLE_SLIDE_HASH(addr, (bias) + 3, v); \
} while (0)

#define SINGLE_LOOP_SLIDE_HASH(addr, bias, v) do { \
    SLIDE_HASH_FOUR(addr, bias, v); \
    SLIDE_HASH_FOUR(addr, (bias) + 4, v); \
    bias += EXPAND_SIZE; \
} while (0)

#define DO_SLIDE(addr, size, v_wsize) do { \
    int bias = 0; \
    int loop_num = (size) / (sizeof(uint16x8_t) * EXPAND_SIZE); \
    do { \
        SINGLE_LOOP_SLIDE_HASH(addr, bias, v_wsize); \
    } while (--loop_num); \
} while (0)

local void slide_hash(s)
    deflate_state *s;
{
    uint16x8_t v = vdupq_n_u16(s->w_size);
    DO_SLIDE(s->head, s->hash_size * sizeof(s->head[0]), v);
#ifndef FASTEST
    DO_SLIDE(s->prev, s->w_size * sizeof(s->prev[0]), v);
#endif
}
#endif
