/*
 * Copyright (C) 2024. Huawei Technologies Co., Ltd.
 */

#ifndef __DEFLATE_MEDIUM_H__
#define __DEFLATE_MEDIUM_H__

#if defined(__aarch64__)
#include <arm_acle.h>
#endif
#include "deflate.h"
#include "deflate_insert_string_macro.h"
#include "deflate_update_hash_func.h"

#define HASH_IDX_SUB_IN 2

local Pos quick_insert_string(deflate_state *const s, uInt str)
{
    Pos head;
    INSERT_STRING(s, str, head);
    return head;
}

local void insert_string(deflate_state *const s, uInt str, uInt count)
{
    uInt strend = str + count - 1;
    for (Pos idx = (Pos)str; idx <= strend; idx++) {
        (void)quick_insert_string(s, (uInt)idx);
    }
}

struct match {
    ush match_start;
    ush match_length;
    ush strstart;
    ush orgstart;
};

local int emit_match(deflate_state *s, struct match match_struct)
{
    int bflush = 0;
    int tr_tally_tmp;
    if (match_struct.match_length < MIN_MATCH) {
        while (match_struct.match_length) {
            _tr_tally_lit(s, s->window[match_struct.strstart], tr_tally_tmp);
            bflush += tr_tally_tmp;
            s->lookahead--;
            match_struct.strstart++;
            match_struct.match_length--;
        }
        return bflush;
    }

    _tr_tally_dist(
        s, match_struct.strstart - match_struct.match_start, match_struct.match_length - MIN_MATCH, tr_tally_tmp);
    bflush += tr_tally_tmp;

    s->lookahead -= match_struct.match_length;
    return bflush;
}

#define MAX_INSERT_EXPAND 16
#define HASH_FIX_BIAS 2
#define CHECK_INSERT_STRING(s, match)                                                              \
    do {                                                                                           \
        if (likely((match).strstart + (match).match_length - 1 >= (match).orgstart)) {             \
            insert_string(s, (match).strstart, (match).match_length);                              \
        } else {                                                                                   \
            insert_string(s, (match).strstart, (uInt)(((match).orgstart - (match).strstart) + 1)); \
        }                                                                                          \
    } while (0)

local void insert_match(deflate_state *s, struct match match_struct)
{
    if (unlikely(s->lookahead <= (unsigned int)(match_struct.match_length + MIN_MATCH_OPT)))
        return;

    if (likely(match_struct.match_length < MIN_MATCH_OPT)) {
        match_struct.strstart++;
        match_struct.match_length--;
        if (unlikely(match_struct.match_length > 0)) {
            if (match_struct.strstart >= match_struct.orgstart) {
                CHECK_INSERT_STRING(s, match_struct);
                match_struct.strstart += match_struct.match_length;
                match_struct.match_length = 0;
            }
        }
        return;
    }

    if (match_struct.match_length <= MAX_INSERT_EXPAND * s->max_insert_length && s->lookahead >= MIN_MATCH_OPT) {
        match_struct.match_length--; /* string at strstart already in table */
        match_struct.strstart++;

        if (likely(match_struct.strstart >= match_struct.orgstart)) {
            CHECK_INSERT_STRING(s, match_struct);
        } else if (match_struct.orgstart < match_struct.strstart + match_struct.match_length) {
            insert_string(s,
                (uInt)match_struct.orgstart,
                (uInt)(match_struct.strstart + match_struct.match_length - match_struct.orgstart));
        }
        match_struct.strstart += match_struct.match_length;
        match_struct.match_length = 0;
    } else {
        match_struct.strstart += match_struct.match_length;
        match_struct.match_length = 0;
        if (match_struct.strstart >= (MIN_MATCH_OPT - HASH_IDX_SUB_IN))
#if MIN_MATCH != 3
            insert_string(
                s, (match_struct.strstart + HASH_IDX_SUB_IN) - MIN_MATCH_OPT, MIN_MATCH_OPT - HASH_IDX_SUB_IN);
#else
            (void)quick_insert_string(s, (uInt)((match_struct.strstart + HASH_FIX_BIAS) - MIN_MATCH_OPT));
#endif
    }
}

local void fizzle_matches(deflate_state *s, struct match *current, struct match *next)
{
    if (current->match_length <= 1 || unlikely(current->match_length > 1 + next->match_start) ||
        unlikely(current->match_length > 1 + next->strstart)) {
        return;
    }

    uch *match_str = ((s->window - current->match_length) + 1) + next->match_start;
    uch *orig = ((s->window - current->match_length) + 1) + next->strstart;

    if (likely(*match_str != *orig)) {
        return;
    }

    struct match c = *current;
    struct match n = *next;

    ush max_dist = (ush)MAX_DIST(s);
    Pos limit = next->strstart > max_dist ? next->strstart - max_dist : 0;
    match_str = s->window + n.match_start - 1;
    orig = s->window + n.strstart - 1;

    int changed = 0;
    while (*match_str == *orig) {
        if (unlikely(c.match_length < 1) || unlikely(n.strstart <= limit) ||
            unlikely(n.match_length >= MAX_MATCH - HASH_IDX_SUB_IN) || unlikely(n.match_start <= 1)) {
            break;
        }

        n.strstart--;
        n.match_start--;
        n.match_length++;
        c.match_length--;
        match_str--;
        orig--;
        changed++;
    }

    if (!changed) {
        return;
    }

    if (c.match_length <= 1 && n.match_length != HASH_IDX_SUB_IN) {
        n.orgstart++;
        *current = c;
        *next = n;
    }
}

#define CHECK_CURR_MATCH(current_match) do {                                     \
        if (unlikely((current_match).match_length < MIN_MATCH_OPT))              \
            (current_match).match_length = 1;                                    \
        if (unlikely((current_match).match_start >= (current_match).strstart)) { \
            (current_match).match_length = 1;                                    \
        }                                                                        \
    } while (0)

#define CHECK_NEXT_MATCH(s, current_match, next_match) do {                \
        if (unlikely((next_match).match_start >= (next_match).strstart)) { \
            (next_match).match_length = 1;                                 \
        }                                                                  \
        if ((next_match).match_length < MIN_MATCH_OPT) {                   \
            (next_match).match_length = 1;                                 \
        } else {                                                           \
            fizzle_matches(s, &(current_match), &(next_match));            \
        }                                                                  \
    } while (0)

#define DIST_SELECTION(s, match, hash_head, dist, check_match_proc) do { \
        if ((dist) <= MAX_DIST(s) && (dist) > 0 && (hash_head) != 0) {   \
            (match).match_length = (ush)longest_match(s, hash_head);     \
            (match).match_start = (ush)(s)->match_start;                 \
            check_match_proc;                                            \
        } else {                                                         \
            (match).match_start = 0;                                     \
            (match).match_length = 1;                                    \
        }                                                                \
    } while (0)

#define CHECK_LONGEST_MATCH(s, match, hash_head, check_match_proc) do {  \
        (match).strstart = (ush)(s)->strstart;                           \
        (match).orgstart = (match).strstart;                             \
        long dist = (long)(s)->strstart - (hash_head);                   \
        DIST_SELECTION(s, match, hash_head, dist, check_match_proc);     \
    } while (0)

local inline void init_match(struct match *init_match)
{
    init_match->match_start = 0;
    init_match->match_length = 0;
    init_match->strstart = 0;
    init_match->orgstart = 0;
}

#endif