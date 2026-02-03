/*
 * Copyright (C) 2024. Huawei Technologies Co., Ltd.
 */

#ifndef __DEFLATE_LONGEST_MATCH_H__
#define __DEFLATE_LONGEST_MATCH_H__
#include "deflate.h"
#include "deflate_update_hash_func.h"
#include "deflate_get_max_len.h"

local int get_furthest_hash(const deflate_state *s, const uch *scan_start, IPos *cur_match)
{
    uInt hash_index = 0;
    uInt distance = 0;
    IPos pos;
    uInt best_len = s->prev_length;
    IPos cur_match_s = *cur_match;
    uInt hash_limit = (best_len - MIN_MATCH_OPT) + 1;
#ifndef __aarch64__
    /* due to the min len of match is 4,we need to call update_hash_common 3 times.
     * so we can get the hash of the following four bytes by call update_hash
     * just one time
     */
    uch *hash_start = (uch *)scan_start;
    update_hash_common(s, &hash_index, ++hash_start);
    update_hash_common(s, &hash_index, ++hash_start);
    update_hash_common(s, &hash_index, ++hash_start);
#endif
    for (uInt i = 1; i <= hash_limit; i++) {
        update_hash(s, &hash_index, (scan_start + i));
        pos = s->head[hash_index];
        if (pos < cur_match_s) {
            distance = i;
            cur_match_s = pos;
        }
    }
    *cur_match = cur_match_s;

    return distance;
}

typedef struct longest_match_var_wrap {
    uch *match_base;
    uch *scan_start;
    uch *scan_end;
    uch *match_begin;
    uch *match_end;
    int distance;
    IPos curr_match;
    uInt best_len;
    IPos limit;
    uInt chain_length;
} st_longest_match_var_wrap;

#define BEST_MATCH_SUB 3
#define SCAN_END_SUB 2
#define HASH_IDX_SUB 2
#define CHAIN_LEN_SHIFT 2
#define INVALID_RES (MAX_MATCH + 1)
#define FAST_MODE_THRESHOLD 64
#define HASH_BITS_MIN 8

local uInt get_entry_in_chain(deflate_state *s, st_longest_match_var_wrap *pst_wrap)
{
    Posf *prev = s->prev;
    uInt wmask = s->w_mask;

    for (;;) {
        if (unlikely(
            *((uInt *)(void *)(pst_wrap->match_end)) == *((uInt *)(void *)(pst_wrap->scan_end - SCAN_END_SUB))) &&
            (*((uInt *)(void *)(pst_wrap->match_begin)) == *((uInt *)(void *)(pst_wrap->scan_start)))) {
            break;
        }

        if ((pst_wrap->curr_match = prev[(pst_wrap->curr_match) & wmask]) > (pst_wrap->limit)) {
            if (--pst_wrap->chain_length != 0) {
                pst_wrap->match_begin = pst_wrap->match_base + pst_wrap->curr_match;
                pst_wrap->match_end = pst_wrap->match_begin + pst_wrap->best_len - BEST_MATCH_SUB;
                continue;
            }
        }

        return (pst_wrap->best_len <= s->lookahead) ? pst_wrap->best_len : s->lookahead;
    }

    return INVALID_RES;
}

local uInt try_jump_next_chain(deflate_state *s, st_longest_match_var_wrap *pst_wrap, uInt curr_match_len)
{
    IPos pos, next_pos;
    uInt i;
    uInt hash = 0;
    Posf *prev = s->prev;
    uInt wmask = s->w_mask;
    // now, we return to the original hash chain
    pst_wrap->curr_match -= (IPos)(pst_wrap->distance);
    pst_wrap->limit -= (IPos)(pst_wrap->distance);
    pst_wrap->distance = 0;
    next_pos = pst_wrap->curr_match;
    for (i = 0; i <= curr_match_len - MIN_MATCH_OPT; i++) {
        pos = (IPos)(prev[(pst_wrap->curr_match + i) & wmask]);
        if (pos < next_pos) {
            if (pos <= (IPos)(pst_wrap->limit + i))
                return pst_wrap->best_len;
            next_pos = pos;
            pst_wrap->distance = (int)i;
        }
    }

    pst_wrap->curr_match = next_pos;
#ifndef __aarch64__
    update_hash_common(s, &hash, pst_wrap->scan_end - HASH_IDX_SUB);
    update_hash_common(s, &hash, pst_wrap->scan_end - 1);
    update_hash_common(s, &hash, pst_wrap->scan_end);
#endif

    update_hash(s, &hash, (pst_wrap->scan_end - HASH_IDX_SUB));
    pos = s->head[hash];
    if (pos < pst_wrap->curr_match) {
        pst_wrap->distance = ((int)(pst_wrap->best_len) - MIN_MATCH_OPT) + 1;
        if (pos <= pst_wrap->limit + (IPos)(pst_wrap->distance))
            return pst_wrap->best_len;
        pst_wrap->curr_match = pos;
    }
    pst_wrap->limit += (IPos)(pst_wrap->distance);
    pst_wrap->match_base = s->window - pst_wrap->distance;

    return INVALID_RES;
}

local void longest_match_init(deflate_state *s, st_longest_match_var_wrap *pst_wrap, uInt *nice_match,
    const IPos *cur_match, int *fast_mode)
{
    pst_wrap->curr_match = *cur_match;
    pst_wrap->chain_length = s->max_chain_length;
    pst_wrap->best_len = s->prev_length;
    *fast_mode = pst_wrap->chain_length >= FAST_MODE_THRESHOLD; /* we only start fast_mode when we have a large
    chain_length, now we set the boundary to 256, which means if the chain_length less than the boundary, then we search
    in normal mode, else we search in fast mode to let the chain converge fast */
    pst_wrap->match_base = s->window;
    pst_wrap->scan_start = s->window + s->strstart;
    pst_wrap->scan_end = pst_wrap->scan_start + pst_wrap->best_len - 1;
    pst_wrap->limit = s->strstart > (IPos)MAX_DIST(s) ? s->strstart - (IPos)MAX_DIST(s) :
                                                       0; /* Stop when curr_match becomes <= limit. To simplify the
                                                           * code, we prevent matches with the string of window index 0.
                                                           */
    pst_wrap->distance = 0; /* distance means the offset from s->strstart to the dest hashchain */

    *nice_match = (uInt)s->nice_match;

    Assert(s->hash_bits >= HASH_BITS_MIN, "Code too clever");

    if (*nice_match > s->lookahead)
        *nice_match = s->lookahead;

    Assert((unsigned long)s->strstart <= s->window_size - MIN_LOOKAHEAD, "need lookahead");

    if (pst_wrap->best_len >= s->good_match) {
        pst_wrap->chain_length >>= CHAIN_LEN_SHIFT;
    }

    if (pst_wrap->best_len >= MIN_MATCH_OPT)
        pst_wrap->distance = get_furthest_hash(s, pst_wrap->scan_start, &(pst_wrap->curr_match));

    pst_wrap->limit += (IPos)(pst_wrap->distance);
}

local uInt longest_match(s, cur_match)
    deflate_state *s;
    IPos cur_match;                             /* current match */
{
    st_longest_match_var_wrap st_wrap;
    uInt nice_match;
    int fast_mode;
    longest_match_init(s, &st_wrap, &nice_match, &cur_match, &fast_mode);

    uInt curr_match_len;

    Posf *prev = s->prev;
    uInt wmask = s->w_mask;

    if (st_wrap.curr_match <= st_wrap.limit)
        return st_wrap.best_len;
    st_wrap.match_base -= st_wrap.distance;

    do {
        Assert((st_wrap.curr_match - st_wrap.distance) < s->strstart, "no future");

        st_wrap.match_begin = st_wrap.match_base + st_wrap.curr_match;
        st_wrap.match_end = st_wrap.match_begin + st_wrap.best_len - BEST_MATCH_SUB;

        if (st_wrap.best_len >= MIN_MATCH_OPT) {
            uInt res = get_entry_in_chain(s, &st_wrap);
            if (res != INVALID_RES) {
                return res;
            }
        }

        curr_match_len = get_max_len(st_wrap.match_begin, st_wrap.scan_start, s->window + s->window_size);
        if (curr_match_len > st_wrap.best_len) {
            s->match_start = (uInt)(st_wrap.curr_match - (Pos)(st_wrap.distance));
            st_wrap.best_len = curr_match_len;
            if (curr_match_len >= nice_match)
                break;
            st_wrap.scan_end = st_wrap.scan_start + st_wrap.best_len - 1;
            /* if branch may jump to another hash chain, but else branch will follow current hash chain */
            if (curr_match_len > (uInt)MIN_MATCH_OPT &&
                (st_wrap.curr_match - (uInt)st_wrap.distance) + curr_match_len < s->strstart && fast_mode) {
                uInt res = try_jump_next_chain(s, &st_wrap, curr_match_len);
                if (res != INVALID_RES) {
                    return res;
                }
                continue;
            }
        }
        st_wrap.curr_match = prev[st_wrap.curr_match & wmask];
    } while (st_wrap.curr_match > st_wrap.limit && --st_wrap.chain_length != 0);

    return (st_wrap.best_len <= s->lookahead) ? st_wrap.best_len : s->lookahead;
}
#endif