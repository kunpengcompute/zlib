/*
 * Copyright (C) 2024. Huawei Technologies Co., Ltd.
 */

#ifndef __DEFLATE_INSERT_STRING_MACRO_H__
#define __DEFLATE_INSERT_STRING_MACRO_H__
/* ===========================================================================
 * Insert string str in the dictionary and set match_head to the previous head
 * of the hash chain (the most recent string with same hash key). Return
 * the previous length of the hash chain.
 * If this file is compiled with -DFASTEST, the compression level is forced
 * to 1, and no hash chains are maintained.
 * IN  assertion: all calls to INSERT_STRING are made with consecutive input
 * characters and the first MIN_MATCH_OPT bytes of str are valid (except for
 * the last MIN_MATCH_OPT-1 bytes of the input file).
 */
#ifdef FASTEST
#define INSERT_STRING(s, str, match_head) do {                  \
        update_hash((s), &((s)->ins_h), &((s)->window[(str)])); \
        (match_head) = (s)->head[(s)->ins_h];                   \
        (s)->head[(s)->ins_h] = (Pos)(str);                     \
    } while (0)
#else
#define INSERT_STRING(s, str, match_head) do {                  \
        update_hash((s), &((s)->ins_h), &((s)->window[(str)])); \
        (match_head) = (s)->head[(s)->ins_h];                   \
        (s)->prev[(str) & (s)->w_mask] = (s)->head[(s)->ins_h]; \
        (s)->head[(s)->ins_h] = (Pos)(str);                     \
    } while (0)
#endif
#endif