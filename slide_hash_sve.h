/*
 * Copyright (C) 2023-2024. Huawei Technologies Co., Ltd.
 */

#ifndef SLIDE_HASH_SVE_H
#define SLIDE_HASH_SVE_H
#include <stddef.h>
#include <arm_sve.h>
#include "deflate.h"

#define SLIDE_WSIZE(pg, p, v, size, cnt)                                                   \
    do {                                                                                   \
        /* Process 2 bytes at a time, and unroll 4 layers */                               \
        unsigned n = ((size) / svcnth()) >> 3;                                             \
        int cnt_batch = (cnt) << 2;                                                        \
        do {                                                                               \
            svst1_u16(pg, &(p)[0], svqsub_u16(svld1_u16(pg, &(p)[0]), v));                 \
            svst1_u16(pg, &(p)[cnt], svqsub_u16(svld1_u16(pg, &(p)[cnt]), v));             \
            svst1_u16(pg, &(p)[2 * (cnt)], svqsub_u16(svld1_u16(pg, &(p)[2 * (cnt)]), v)); \
            svst1_u16(pg, &(p)[3 * (cnt)], svqsub_u16(svld1_u16(pg, &(p)[3 * (cnt)]), v)); \
            p += cnt_batch;                                                                \
        } while (--n);                                                                     \
    } while (0)

local void slide_hash(deflate_state *s)
{
    unsigned short wsize = s->w_size;
    svuint16_t v;
    uint16_t *p;
    size_t size;

    size = s->hash_size * sizeof(s->head[0]);
    Assert((size % svcnth() == 0), "hash table size err");

    /* slide s->head */
    v = svdup_n_u16(wsize);
    svbool_t pg = svptrue_b16();
    int cnt = svcnth();

    p = (uint16_t *)(s->head);
    SLIDE_WSIZE(pg, p, v, size, cnt);
#ifndef FASTEST
    /* slide s->prev */
    size = wsize * sizeof(s->prev[0]);

    Assert((size % svcnth() == 0), "hash table size err");

    p = (uint16_t *)(s->prev);
    SLIDE_WSIZE(pg, p, v, size, cnt);
#endif
}
#endif
