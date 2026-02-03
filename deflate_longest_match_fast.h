/*
 * Copyright (C) 2024. Huawei Technologies Co., Ltd.
 */

#ifndef __DEFLATE_LONGEST_MATCH_FAST_H__
#define __DEFLATE_LONGEST_MATCH_FAST_H__

#include "deflate_get_max_len.h"

/* ===========================================================================
 * longest_match_fast() to improve performance (in terms of execution time)
 * of deflate_fast() (levels <= 3) based on pristine longest_match() function.
 * This is no significant performance improvement on levels > 3.
 *
 * ----------------------------------------------------------------------
 * The change include
 *
 * 1) It examines 8-byte-match instead of 2-byte-match at a time, and improve the
 * match speed. This is done by a new inline function get_max_len().
 *
 * 2) It eliminates the those unnecessary check loops in pristine
 * longest_match's do..while loop.
 */
local inline uInt longest_match_fast(deflate_state *s, IPos cur_match)
{
    IPos cur_pos = cur_match;                /* current match pos */
    uInt chain_length = s->max_chain_length; /* max hash chain length */
    int nice_match = s->nice_match;          /* stop if match long enough */
    uInt best_len = s->prev_length;          /* best match length so far */

    Byte *scan = s->window + s->strstart; /* current string */
    Byte *match;                          /* matched string */

    if (nice_match > (int)s->lookahead) {
        nice_match = (int)s->lookahead;
    }

    Assert((ulg)s->strstart <= s->window_size - MIN_LOOKAHEAD, "Need lookahead");

    uInt cur_match_len; /* length of current match */
    Posf *prev = s->prev;
    uInt wmask = s->w_mask;
    IPos limit = s->strstart > (IPos)MAX_DIST(s) ? s->strstart - (IPos)MAX_DIST(s) : NIL;

    /* Stop when cur_pos becomes <= limit. To simplify the code,
     * we prevent matches with the string of window index 0.
     */
    do {
        Assert(cur_pos < s->strstart, "No future");

        /* cur_pos is the relative pos, match is the actual pos to be matched */
        match = s->window + cur_pos;

        /* scan <= window + strstart + 257 */
        Assert(scan <= s->window + (uInt)(s->window_size - 1), "Wild scan");

        cur_match_len = get_max_len(match, scan, s->window + s->window_size);
        if (cur_match_len > best_len) {
            s->match_start = cur_pos;
            best_len = cur_match_len;
            if ((int)cur_match_len >= nice_match) {
                break;
            }
        }
        /* move to prev pos in this hash chain */
        cur_pos = prev[cur_pos & wmask];
    } while (cur_pos > limit && --chain_length != 0);

    return (best_len <= s->lookahead) ? best_len : s->lookahead;
}
#endif