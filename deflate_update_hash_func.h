/*
 * Copyright (C) 2024. Huawei Technologies Co., Ltd.
 */

#ifndef __DEFLATE_UPDATE_HASH_FUNC_H__
#define __DEFLATE_UPDATE_HASH_FUNC_H__

#if defined(__aarch64__)
#include <arm_acle.h>
#endif

/* ===========================================================================
 * Update a hash value with the given input byte
 * IN  assertion: all calls to update_hash are made with consecutive input
 * characters, so that a running hash key can be computed from the previous
 * key instead of complete recalculation each time.
 */
local inline void update_hash_common(const deflate_state *s, uInt *hash, const uch *val)
{
    *hash = ((*hash << s->hash_shift) ^ (*val)) & (s->hash_mask);
}

local inline void update_hash(const deflate_state *s, uInt *hash, const uch *val)
{
#if defined(__aarch64__)
    *hash = __crc32w(0, *(uInt *)val) & (s->hash_mask);
#else
    update_hash_common(s, hash, val + MIN_MATCH_OPT - 1);
#endif
}

#endif