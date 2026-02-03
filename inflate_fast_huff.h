/*
 * Copyright (C) 2025. Huawei Technologies Co., Ltd.
 */
#ifndef __INFLATE_FAST_HUFF_H__
#define __INFLATE_FAST_HUFF_H__
#include "inflate_fast_huff_header.h"
#include "build_table.h"

#define ENTRY_VAL_BITS 16
#define ENTRY_BIT_BITS 8
#define SINGLE_COPY_GROUP 3

#define CHECK_IF_RETURN_BACK_BYTES()   \
    do {                               \
        if (bits > 7) {                \
            next -= (Byte)(bits >> 3); \
            have += (Byte)(bits >> 3); \
            bits &= 0x7;               \
            hold &= BITMASK(bits);     \
        }                              \
    } while (0)

local inline size_t load_size_t_unaligned(const void *p)
{
    size_t v;
    __builtin_memcpy(&v, p, sizeof(v));
    return v;
}

local inline void store_size_t_unaligned(size_t v, void *p)
{
    __builtin_memcpy(p, &v, sizeof(v));
}

#define REFILL_BITS_IN_FASTLOOP()                                 \
    do {                                                          \
        hold |= load_size_t_unaligned(in) << bits;                \
        int read_size = sizeof(size_t) - 1 - ((bits >> 3) & 0x7); \
        in += read_size;                                          \
        have -= read_size;                                        \
        bits |= MAX_BITSLEFT & ~7;                                \
    } while (0)

local void copy_safe(uInt offset, const Byte *src, Byte *dst, Byte *dst_end)
{
    if (offset >= WORDBYTES) {
        store_size_t_unaligned(load_size_t_unaligned(src), dst);
        src += WORDBYTES;
        dst += WORDBYTES;
        store_size_t_unaligned(load_size_t_unaligned(src), dst);
        src += WORDBYTES;
        dst += WORDBYTES;
        store_size_t_unaligned(load_size_t_unaligned(src), dst);
        src += WORDBYTES;
        dst += WORDBYTES;
        store_size_t_unaligned(load_size_t_unaligned(src), dst);
        src += WORDBYTES;
        dst += WORDBYTES;
        while (dst < dst_end) {
            store_size_t_unaligned(load_size_t_unaligned(src), dst);
            src += WORDBYTES;
            dst += WORDBYTES;
            store_size_t_unaligned(load_size_t_unaligned(src), dst);
            src += WORDBYTES;
            dst += WORDBYTES;
            store_size_t_unaligned(load_size_t_unaligned(src), dst);
            src += WORDBYTES;
            dst += WORDBYTES;
            store_size_t_unaligned(load_size_t_unaligned(src), dst);
            src += WORDBYTES;
            dst += WORDBYTES;
        }
    } else if (offset == 1) {
        size_t v;
        v = (size_t)0x0101010101010101 * src[0];
        store_size_t_unaligned(v, dst);
        dst += WORDBYTES;
        store_size_t_unaligned(v, dst);
        dst += WORDBYTES;
        store_size_t_unaligned(v, dst);
        dst += WORDBYTES;
        store_size_t_unaligned(v, dst);
        dst += WORDBYTES;
        while (dst < dst_end) {
            store_size_t_unaligned(v, dst);
            dst += WORDBYTES;
            store_size_t_unaligned(v, dst);
            dst += WORDBYTES;
            store_size_t_unaligned(v, dst);
            dst += WORDBYTES;
            store_size_t_unaligned(v, dst);
            dst += WORDBYTES;
        }
    } else {
        store_size_t_unaligned(load_size_t_unaligned(src), dst);
        src += offset;
        dst += offset;
        store_size_t_unaligned(load_size_t_unaligned(src), dst);
        src += offset;
        dst += offset;
        do {
            store_size_t_unaligned(load_size_t_unaligned(src), dst);
            src += offset;
            dst += offset;
            store_size_t_unaligned(load_size_t_unaligned(src), dst);
            src += offset;
            dst += offset;
        } while (dst < dst_end);
    }
}

#define FAST_LOAD()             \
    do {                        \
        out = strm->next_out;   \
        left = strm->avail_out; \
        in = strm->next_in;     \
        have = strm->avail_in;  \
        hold = state->hold;     \
        bits = state->bits;     \
    } while (0)

#define FAST_RESTORE()          \
    do {                        \
        strm->next_out = out;   \
        strm->avail_out = left; \
        strm->next_in = in;     \
        strm->avail_in = have;  \
        state->hold = hold;     \
        state->bits = bits;     \
    } while (0)

#define IS_INIT_FAST_TABLE(state) ((state)->use_fast_huffman != 0)

local inline int is_safe_area(unsigned have, unsigned left, int use_fast_huffman)
{
    if (use_fast_huffman) {
        return (have > FASTLOOP_MAX_BYTES_READ && left > FASTLOOP_MAX_BYTES_WRITTEN);
    }
    return (have >= INFLATE_FAST_MIN_INPUT && left >= INFLATE_FAST_MIN_OUTPUT);
}

local void fast_huff_inflate_fast(z_streamp strm, unsigned start)
{
    struct inflate_state FAR *state;
    z_const unsigned char FAR *in; /* local strm->next_in */
    unsigned char FAR *out;        /* local strm->next_out */
    unsigned char FAR *beg;        /* inflate()'s initial strm->next_out */
#ifdef INFLATE_STRICT
    unsigned dmax; /* maximum distance from zlib header */
#endif
    unsigned wsize;            /* window size or zero if not using window */
    unsigned whave;            /* valid bytes in the window */
    unsigned wnext;            /* window write index */
    unsigned char FAR *window; /* allocated sliding window, if wsize != 0 */
    unsigned long hold;        /* local strm->hold */
    Byte bits;                 /* local strm->bits */
    unsigned op;               /* code bits, operation, extra bits, or */
                               /*  window position, window bytes to copy */
    unsigned len;              /* match length, unused bytes */
    unsigned dist;             /* match distance */
    unsigned char FAR *from;   /* where to copy match from */
    unsigned have, left;       /* available input and output */

    /* copy state to local variables */
    state = (struct inflate_state FAR *)strm->state;
    fast_huff_table *fast_table = &(state->fast_table);
    FAST_LOAD();
    beg = out - (start - strm->avail_out);
#ifdef INFLATE_STRICT
    dmax = state->dmax;
#endif
    wsize = state->wsize;
    whave = state->whave;
    wnext = state->wnext;
    window = state->window;
    REFILL_BITS_IN_FASTLOOP();
    int litlen_tablemask = BITMASK(fast_table->litlen_tablebits);
    uInt entry = fast_table->u.litlen_decode_table[hold & litlen_tablemask];
    do {
        size_t saved_buf = hold;
        hold >>= (Byte)entry;
        bits -= entry;
        Byte lit;
        if (entry & HUFFDEC_LITERAL) {
            /* 1st fast literal , three fast literal in a loop can increase performance. */
            lit = entry >> ENTRY_VAL_BITS;
            entry = fast_table->u.litlen_decode_table[hold & litlen_tablemask];
            saved_buf = hold;
            hold >>= (Byte)entry;
            bits -= entry;
            *out++ = lit;
            left--;
            if (entry & HUFFDEC_LITERAL) {
                /* 2nd extra fast literal */
                lit = entry >> ENTRY_VAL_BITS;
                entry = fast_table->u.litlen_decode_table[hold & litlen_tablemask];
                saved_buf = hold;
                hold >>= (Byte)entry;
                bits -= entry;
                *out++ = lit;
                left--;
                if (entry & HUFFDEC_LITERAL) {
                    /*
                     * Another fast literal, but
                     * this one is in lieu of the
                     * primary item, so it doesn't
                     * count as one of the extras.
                     */
                    lit = entry >> ENTRY_VAL_BITS;
                    entry = fast_table->u.litlen_decode_table[hold & litlen_tablemask];
                    REFILL_BITS_IN_FASTLOOP();
                    *out++ = lit;
                    left--;
                    continue;
                }
            }
        }

        /*
         * It's not a literal entry, so it can be a length entry, a
         * subtable pointer entry, or an end-of-block entry.  Detect the
         * two unlikely cases by testing the HUFFDEC_EXCEPTIONAL flag.
         */
        if (unlikely(entry & HUFFDEC_EXCEPTIONAL)) {
            /* Subtable pointer or end-of-block entry */

            if (unlikely(entry & HUFFDEC_END_OF_BLOCK)) {
                state->mode = TYPE;
                break;
            }

            /*
             * A subtable is required.  Load and consume the
             * subtable entry.  The subtable entry can be of any
             * type: literal, length, or end-of-block.
             */
            entry =
                fast_table->u.litlen_decode_table[(entry >> ENTRY_VAL_BITS) + BITS((entry >> ENTRY_BIT_BITS) & 0x3F)];
            saved_buf = hold;
            hold >>= (Byte)entry;
            bits -= entry;
            if (entry & HUFFDEC_LITERAL) {
                /* Decode a literal that required a subtable. */
                lit = entry >> ENTRY_VAL_BITS;
                entry = fast_table->u.litlen_decode_table[hold & litlen_tablemask];
                REFILL_BITS_IN_FASTLOOP();
                *out++ = lit;
                left--;
                continue;
            }
            if (unlikely(entry & HUFFDEC_END_OF_BLOCK)) {
                state->mode = TYPE;
                break;
            }
            /* Else, it's a length that required a subtable. */
        }
        len = entry >> ENTRY_VAL_BITS;
        len += EXTRACT_VARBITS8(saved_buf, entry) >> (Byte)(entry >> ENTRY_BIT_BITS);

        /*
         * Decode the match offset.  There are enough "preloadable" bits
         * remaining to preload the offset decode table entry, but a
         * refill might be needed before consuming it.
         */
        entry = fast_table->offset_decode_table[BITS(OFFSET_TABLEBITS)];
        if (unlikely(entry & HUFFDEC_EXCEPTIONAL)) {
            /* Offset codeword requires a subtable */
            if (unlikely(bits < OFFSET_MAXBITS + LITLEN_TABLEBITS - PRELOAD_SLACK)) {
                REFILL_BITS_IN_FASTLOOP();
            }
            hold >>= OFFSET_TABLEBITS;
            bits -= OFFSET_TABLEBITS;
            entry = fast_table->offset_decode_table[(entry >> ENTRY_VAL_BITS) + BITS((entry >> ENTRY_BIT_BITS) & 0x3F)];
        } else if (unlikely(bits < OFFSET_MAXFASTBITS + LITLEN_TABLEBITS - PRELOAD_SLACK)) {
            REFILL_BITS_IN_FASTLOOP();
        }
        saved_buf = hold;
        hold >>= (Byte)entry;
        bits -= entry; /* optimization: subtract full entry */
        dist = entry >> ENTRY_VAL_BITS;
        dist += EXTRACT_VARBITS8(saved_buf, entry) >> (Byte)(entry >> ENTRY_BIT_BITS);
#ifdef INFLATE_STRICT
        if (dist > dmax) {
            strm->msg = (char *)"4 invalid distance too far back";
            state->mode = BAD;
            break;
        }
#endif
        entry = fast_table->u.litlen_decode_table[hold & litlen_tablemask];
        REFILL_BITS_IN_FASTLOOP();
        Tracevv((stderr, "inflate:         distance %u\n", dist));
        /* Where to start the copy:
           1. from the window if the distance is less than the window size
           2. from the start of the output buffer if the distance is larger than the window size
           3. from the start of the output buffer if the window is not used
           4. from the start of the output buffer if the window is used but
              the distance is larger than the remaining output buffer
        */
        op = (unsigned)(out - beg); /* max distance in output */
        if (dist > op) {            /* see if copy from window */
            op = dist - op;         /* distance back in window */
            if (op > whave) {
                if (state->sane) {
                    strm->msg = (char *)"5 invalid distance too far back";
                    state->mode = BAD;
                    break;
                }
#ifdef INFLATE_ALLOW_INVALID_DISTANCE_TOOFAR_ARRR
                if (len <= op - whave) {
                    do {
                        *out++ = 0;
                        left--;
                    } while (--len);
                    continue;
                }
                len -= op - whave;
                do {
                    *out++ = 0;
                    left--;
                } while (--op > whave);
                if (op == 0) {
                    from = out - dist;
                    do {
                        *out++ = *from++;
                        left--;
                    } while (--len);
                    continue;
                }
#endif
            }
            from = window;
            if (wnext == 0) { /* very common case */
                from += wsize - op;
                if (op < len) { /* some from window */
                    len -= op;
                    do {
                        *out++ = *from++;
                        left--;
                    } while (--op);
                    from = out - dist; /* rest from output */
                }
            } else if (wnext < op) { /* wrap around window */
                from += wsize + wnext - op;
                op -= wnext;
                if (op < len) { /* some from end of window */
                    len -= op;
                    do {
                        *out++ = *from++;
                        left--;
                    } while (--op);
                    from = window;
                    if (wnext < len) { /* some from start of window */
                        op = wnext;
                        len -= op;
                        do {
                            *out++ = *from++;
                            left--;
                        } while (--op);
                        from = out - dist; /* rest from output */
                    }
                }
            } else { /* contiguous in window */
                from += wnext - op;
                if (op < len) { /* some from window */
                    len -= op;
                    do {
                        *out++ = *from++;
                        left--;
                    } while (--op);
                    from = out - dist; /* rest from output */
                }
            }
            while (len > (SINGLE_COPY_GROUP - 1)) {
                *out++ = *from++;
                *out++ = *from++;
                *out++ = *from++;
                len -= SINGLE_COPY_GROUP;
                left -= SINGLE_COPY_GROUP;
            }
            if (len) {
                *out++ = *from++;
                left--;
                if (len > 1) {
                    *out++ = *from++;
                    left--;
                }
            }
        } else {
            from = out - dist; /* copy direct from output */
            Byte *dst = out;
            out += len;
            left -= len;
            copy_safe(dist, from, dst, out);
        }
    } while (have > FASTLOOP_MAX_BYTES_READ && left > FASTLOOP_MAX_BYTES_WRITTEN);
    if (state->mode == TYPE) {
        Byte num_bytes_in_bitbuf = bits >> 3;
        in -= num_bytes_in_bitbuf;
        have += num_bytes_in_bitbuf;
        bits &= 0x7;
    }
    hold &= BITMASK(bits);
    FAST_RESTORE();
}

#endif
