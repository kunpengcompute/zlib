/* inffast_chunk.c -- fast decoding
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
 *    claim that you wrote the original software. If you use this software
 *    in a product, an acknowledgment in the product documentation would be
 *    appreciated but is not required.
 * 2. Altered source versions must be plainly marked as such, and must not be
 *    misrepresented as being the original software.
 * 3. This notice may not be removed or altered from any source distribution.
 *
 * Jean-loup Gailly        Mark Adler
 * jloup@gzip.org          madler@alumni.caltech.edu
 *
 * Copyright (C) 1995-2017 Mark Adler
 * For conditions of distribution and use, see copyright notice in zlib.h
 */

#include <stdint.h>
#include "zutil.h"
#include "inftrees.h"
#include "inflate.h"
#include "chunkcopy.h"
#include "inffast_chunk.h"

#ifdef ASMINF
#pragma message("Assembler code may have bugs -- use at your own risk")
#else

#define TYPE_COPY(len, bytes, out, rfrom)      \
    do {                                       \
        if ((len) & (bytes)) {                 \
            Z_MEMCPY((out), (rfrom), (bytes)); \
            (out) += (bytes);                  \
            (rfrom) += (bytes);                \
        }                                      \
    } while (0);

/*
 * The chunk-copy code above deals with writing the decoded DEFLATE data to
 * the output with SIMD methods to increase decode speed. Reading the input
 * to the DEFLATE decoder with a wide, SIMD method can also increase decode
 * speed. This option is supported on little endian machines, and reads the
 * input data in 64-bit (8 byte) chunks.
 */
#ifdef INFLATE_CHUNK_READ_64LE
/*
 * Ask the compiler to perform a wide, unaligned load of a uint64_t using a
 * machine instruction appropriate for the uint64_t type.
 */
local inline uint64_t read64le(const unsigned char FAR *in)
{
    uint64_t input;
    Z_MEMCPY(&input, in, sizeof(input));
    return input;
}
#endif /* INFLATE_CHUNK_READ_64LE */

local inline void fill_bits_buffer(z_const unsigned char FAR **in, unsigned long *bits_buffer, unsigned *bits,
    const unsigned *extra_bits)
{
#ifdef INFLATE_CHUNK_READ_64LE
    uint64_t in_byte = read64le(*in);
    uint64_t read_byte = in_byte << *bits;
    *bits_buffer |= read_byte;
    *in += 6;
    *bits += 48;
#else
    unsigned in_byte = (unsigned long)(*(*in));
    unsigned read_byte = in_byte << *bits;
    *bits_buffer += read_byte;
    (*in)++;
    *bits += 8;
    if (!extra_bits || *bits < *extra_bits) {
        in_byte = (unsigned long)(*(*in));
        read_byte = in_byte << *bits;
        *bits_buffer += read_byte;
        (*in)++;
        *bits += 8;
    }
#endif /* INFLATE_CHUNK_READ_64LE */
}

local inline unsigned get_len(unsigned len_base, unsigned len_val, unsigned long *bits_buffer, unsigned *bits,
    z_const unsigned char FAR **in)
{
    unsigned len;
    unsigned len_extra_bits;
    len = len_val;
    len_extra_bits = len_base & LEN_EXTRA_BITS_FIX_MASK;
    if (len_extra_bits) {
        if (*bits < len_extra_bits) {
            fill_bits_buffer(in, bits_buffer, bits, &len_extra_bits);
        }
        len += (unsigned)*bits_buffer & ((1U << len_extra_bits) - 1);
        *bits_buffer >>= len_extra_bits;
        *bits -= len_extra_bits;
    }
    return len;
}

local inline unsigned get_dist(unsigned dist_base, unsigned dist_val, unsigned long *bits_buffer, unsigned *bits,
    z_const unsigned char FAR **in)
{
    unsigned dist;
    unsigned dist_extra_bits;
    dist = dist_val;
    dist_extra_bits = dist_base & DIST_EXTRA_BITS_FIX_MASK;
    if (*bits < dist_extra_bits) {
        fill_bits_buffer(in, bits_buffer, bits, &dist_extra_bits);
    }
    dist += (unsigned)*bits_buffer & ((1U << dist_extra_bits) - 1);
    *bits_buffer >>= dist_extra_bits;
    *bits -= dist_extra_bits;
    return dist;
}

/*
 * Perform a memcpy-like operation, assuming that length is non-zero and that
 * it's OK to overwrite at least CHUNKCOPY_CHUNK_SIZE bytes of output even if
 * the length is shorter than this.
 *
 * It also guarantees that it will properly unroll the data if the distance
 * between `out` and `from` is at least CHUNKCOPY_CHUNK_SIZE, which we rely on
 * in chunkcopy_relaxed().
 *
 * Aside from better memory bus utilisation, this means that short copies
 * (CHUNKCOPY_CHUNK_SIZE bytes or fewer) will fall straight through the loop
 * without iteration, which will hopefully make the branch prediction more
 * reliable.
 */
local inline unsigned char FAR *chunkcopy_core(unsigned char FAR *out, const unsigned char FAR *from, unsigned p_len)
{
    unsigned len = p_len;
    const int bump = (--len % CHUNKCOPY_CHUNK_SIZE) + 1;
    store_chunk(out, load_chunk(from));
    out += bump;
    from += bump;
    len /= CHUNKCOPY_CHUNK_SIZE;
    while (len-- > 0) {
        store_chunk(out, load_chunk(from));
        out += CHUNKCOPY_CHUNK_SIZE;
        from += CHUNKCOPY_CHUNK_SIZE;
    }
    return out;
}

/*
 * Like chunkcopy_core(), but avoid writing beyond of legal output.
 *
 * Accepts an additional pointer to the end of safe output.  A generic safe
 * copy would use (out + len), but it's normally the case that the end of the
 * output buffer is beyond the end of the current copy, and this can still be
 * exploited.
 */
local inline unsigned char FAR *chunkcopy_core_safe(unsigned char FAR *out, const unsigned char FAR *from, unsigned len,
    unsigned char FAR *limit)
{
    Assert(out + len <= limit, "chunk copy exceeds safety limit");
    if ((limit - out) < (ptrdiff_t)CHUNKCOPY_CHUNK_SIZE) {
        const unsigned char FAR *Z_RESTRICT rfrom = from;
        unsigned bytes;
        bytes = (unsigned)(CHUNKCOPY_CHUNK_SIZE >> 1);
        while (bytes > sizeof(ulg)) {
            TYPE_COPY(len, bytes, out, rfrom)
            bytes >>= 1;
        }
        bytes = sizeof(ulg);
        TYPE_COPY(len, bytes, out, rfrom)
        bytes = sizeof(uInt);
        TYPE_COPY(len, bytes, out, rfrom)
        bytes = sizeof(ush);
        TYPE_COPY(len, bytes, out, rfrom)
        if (len & sizeof(uch)) {
            *out++ = *rfrom++;
        }
        return out;
    }
    return chunkcopy_core(out, from, len);
}

/*
 * Perform short copies until distance can be rewritten as being at least
 * CHUNKCOPY_CHUNK_SIZE.
 *
 * Assumes it's OK to overwrite at least the first 2*CHUNKCOPY_CHUNK_SIZE
 * bytes of output even if the copy is shorter than this.  This assumption
 * holds within zlib inflate_fast(), which starts every iteration with at
 * least 258 bytes of output space available (258 being the maximum length
 * output from a single token; see inffast.c).
 */
local inline unsigned char FAR *chunkunroll_relaxed(unsigned char FAR *out, unsigned FAR *dist, unsigned FAR *len)
{
    const unsigned char FAR *from = out - *dist;
    while (*dist < *len && *dist < CHUNKCOPY_CHUNK_SIZE) {
        store_chunk(out, load_chunk(from));
        out += *dist;
        *len -= *dist;
        *dist += *dist;
    }
    return out;
}

/*
 * Like chunkcopy_relaxed(), but avoid writing beyond of legal output.
 *
 * Unlike chunkcopy_core_safe() above, no guarantee is made regarding the
 * behaviour of overlapping buffers, regardless of the distance between the
 * pointers.  This is reflected in the `restrict`-qualified pointers, allowing
 * the compiler to re-order loads and stores.
 *
 * Accepts an additional pointer to the end of safe output.  A generic safe
 * copy would use (out + len), but it's normally the case that the end of the
 * output buffer is beyond the end of the current copy, and this can still be
 * exploited.
 */

inline unsigned char FAR *chunkcopy_safe(unsigned char FAR *out, const unsigned char FAR *Z_RESTRICT from, unsigned len,
    unsigned char FAR *limit)
{
    Assert(out + len <= limit, "chunk copy exceeds safety limit");
    return chunkcopy_core_safe(out, from, len, limit);
}

/*
 * Perform an overlapping copy which behaves as a memset() operation, but
 * supporting periods other than one, and assume that length is non-zero and
 * that it's OK to overwrite at least CHUNKCOPY_CHUNK_SIZE*3 bytes of output
 * even if the length is shorter than this.
 */

local inline unsigned char FAR *chunkset_core(unsigned char FAR *out, unsigned period, unsigned p_len)
{
    z_vec_int_t v;
    unsigned len = p_len;
    const int bump = ((len - 1) % CHUNKCOPY_CHUNK_SIZE) + 1;
    switch (period) {
        case sizeof(uint8_t):
            v = v_load8_dup(out - sizeof(uint8_t));
            v_store_simd(out, v);
            out += bump;
            len -= bump;
            while (len > 0) {
                v_store_simd(out, v);
                out += CHUNKCOPY_CHUNK_SIZE;
                len -= CHUNKCOPY_CHUNK_SIZE;
            }
            return out;
        case sizeof(uint16_t):
            v = v_load16_dup(out - sizeof(uint16_t));
            v_store_simd(out, v);
            out += bump;
            len -= bump;
            if (len > 0) {
                v = v_load16_dup(out - sizeof(uint16_t));
                CHUNK_SET_BATCH(out, len, v, CHUNKCOPY_CHUNK_SIZE);
            }
            return out;
        case sizeof(uint32_t):
            v = v_load32_dup(out - sizeof(uint32_t));
            v_store_simd(out, v);
            out += bump;
            len -= bump;
            if (len > 0) {
                v = v_load32_dup(out - sizeof(uint32_t));
                CHUNK_SET_BATCH(out, len, v, CHUNKCOPY_CHUNK_SIZE);
            }
            return out;
        case sizeof(uint64_t):
            v = v_load64_dup(out - sizeof(uint64_t));
            v_store_simd(out, v);
            out += bump;
            len -= bump;
            if (len > 0) {
                v = v_load64_dup(out - sizeof(uint64_t));
                CHUNK_SET_BATCH(out, len, v, CHUNKCOPY_CHUNK_SIZE);
            }
            return out;
        default:
            out = chunkunroll_relaxed(out, &period, &len);
    }
    return chunkcopy_core(out, out - period, len);
}

/*
 * Perform chunky copy within the same buffer, where the source and destination
 * may potentially overlap.
 *
 * Assumes that len > 0 on entry, and that it's safe to write at least
 * CHUNKCOPY_CHUNK_SIZE*3 bytes to the output.
 */

local inline unsigned char FAR *chunkcopy_lapped_relaxed(unsigned char FAR *out, unsigned dist, unsigned len)
{
    if (dist < len && dist < CHUNKCOPY_CHUNK_SIZE) {
        return chunkset_core(out, dist, len);
    }
    return chunkcopy_core(out, out - dist, len);
}

/*
 * Behave like chunkcopy_lapped_relaxed(), but avoid writing beyond of legal
 * output.
 *
 * Accepts an additional pointer to the end of safe output.  A generic safe
 * copy would use (out + len), but it's normally the case that the end of the
 * output buffer is beyond the end of the current copy, and this can still be
 * exploited.
 */

inline unsigned char FAR *chunkcopy_lapped_safe(unsigned char FAR *out, unsigned dist, unsigned p_len,
    unsigned char FAR *limit)
{
    unsigned len = p_len;
    Assert(out + len <= limit, "chunk copy exceeds safety limit");
    if ((limit - out) < (ptrdiff_t)(3 * CHUNKCOPY_CHUNK_SIZE)) {
        while (len-- > 0) {
            *out = *(out - dist);
            out++;
        }
        return out;
    }
    return chunkcopy_lapped_relaxed(out, dist, len);
}

local inline unsigned char FAR *chunkcopy_safe_ugly(unsigned char FAR *out, unsigned dist, unsigned len,
    unsigned char FAR *limit)
{
#if (defined(__GNUC__) && !defined(__clang__)) || (defined(__clang__) && !defined(__aarch64__))
    /* Speed is the same as using chunkcopy_safe
       w/ GCC on ARM (tested gcc 6.3 and 7.5) and avoids
       undefined behavior.
       Seems to perform better on 32bit (i.e. Android). */
    return chunkcopy_core_safe(out, out - dist, len, limit);
#else
    /* Seems to perform better on 64-bit. */
    return chunkcopy_lapped_safe(out, dist, len, limit);
#endif
}

typedef struct {
    struct inflate_state FAR *state;
    z_const unsigned char FAR *in;      /* local strm->next_in */
    z_const unsigned char FAR *last;    /* have enough input while in < last */
    unsigned char FAR *out;     /* local strm->next_out */
    unsigned char FAR *beg;     /* inflate()'s initial strm->next_out */
    unsigned char FAR *end;     /* while out < end, enough space available */
    unsigned char FAR *limit;   /* safety limit for chunky copies */
    unsigned wsize;             /* window size or zero if not using window */
    unsigned whave;             /* valid bytes in the window */
    unsigned wnext;             /* window write index */
    unsigned char FAR *window;  /* allocated sliding window, if wsize != 0 */
#ifdef INFLATE_CHUNK_READ_64LE
    uint64_t bits_buffer;              /* local strm->hold */
#else
    unsigned long bits_buffer;         /* local strm->hold */
#endif
    unsigned bits;              /* local strm->bits */
    code const FAR *lcode;      /* local strm->lencode */
    code const FAR *dcode;      /* local strm->distcode */
    unsigned lmask;             /* mask for first level of length codes */
    unsigned dmask;             /* mask for first level of distance codes */
    code here;                  /* retrieved table entry */
    unsigned op;                /* code bits, operation, extra bits, or */
                                /*  window position, window bytes to copy */
    unsigned in_bits;           /* bits in this part of the code */
    unsigned len;               /* match length, unused bytes */
    unsigned dist;              /* match distance */
    unsigned char FAR *from;    /* where to copy match from */
    unsigned back_dist;
} inner_inflate_fast_chunk_struct;

#define FILL_BUFFER_LIMIT 15

local inline void check_and_fill_buffer(inner_inflate_fast_chunk_struct *inner)
{
    if (inner->bits < FILL_BUFFER_LIMIT) {
        fill_bits_buffer(&(inner->in), &(inner->bits_buffer), &(inner->bits), Z_NULL);
    }
}

local inline void do_wrap_around_window(inner_inflate_fast_chunk_struct *inner)
{
    inner->len -= inner->back_dist;
    inner->out = chunkcopy_safe(inner->out, inner->from, inner->back_dist, inner->limit);
    inner->from = inner->window;
    inner->back_dist = inner->wnext;
}

local inline void wrap_around_window(inner_inflate_fast_chunk_struct *inner)
{
    inner->back_dist -= inner->wnext;
    inner->from += inner->wsize - inner->back_dist;
    if (inner->back_dist < inner->len) {
        do_wrap_around_window(inner);
    }
}

local inline void copy_part_from_window(inner_inflate_fast_chunk_struct *inner)
{
    inner->from = inner->window;
    if (inner->wnext >= inner->back_dist) {
        inner->from += inner->wnext - inner->back_dist;
    } else {
        wrap_around_window(inner);
    }
}

local inline void copy_part_output_exceed_dist(inner_inflate_fast_chunk_struct *inner)
{
    inner->out = chunkcopy_safe(inner->out, inner->from, inner->back_dist, inner->limit);
    inner->len -= inner->back_dist;
    inner->out = chunkunroll_relaxed(inner->out, &(inner->dist), &(inner->len));
    inner->out = chunkcopy_safe_ugly(inner->out, inner->dist, inner->len, inner->limit);
}

local inline void copy_part_from_output(inner_inflate_fast_chunk_struct *inner)
{
    if (inner->back_dist < inner->len) {
        copy_part_output_exceed_dist(inner);
    } else {
        inner->out = chunkcopy_safe(inner->out, inner->from, inner->len, inner->limit);
    }
}

/* inflate()'s starting value for strm->avail_out */
void ZLIB_INTERNAL inflate_fast_chunk(z_streamp strm, unsigned start)
{
    inner_inflate_fast_chunk_struct inner;

    /* copy state to local variables */
    inner.state = (struct inflate_state FAR *)strm->state;
    inner.in = strm->next_in;
    inner.last = inner.in + (strm->avail_in - (INFLATE_FAST_MIN_INPUT - 1));
    inner.out = strm->next_out;
    inner.beg = inner.out - (start - strm->avail_out);
    inner.end = inner.out + (strm->avail_out - (INFLATE_FAST_MIN_OUTPUT - 1));
    inner.limit = inner.out + strm->avail_out;
    inner.wsize = inner.state->wsize;
    inner.whave = inner.state->whave;
    inner.wnext = (inner.state->wnext == 0 && inner.whave >= inner.wsize) ? inner.wsize : inner.state->wnext;
    inner.window = inner.state->window;
    inner.bits_buffer = inner.state->hold;
    inner.bits = inner.state->bits;
    inner.lcode = inner.state->lencode;
    inner.dcode = inner.state->distcode;
    inner.lmask = (1U << inner.state->lenbits) - 1;
    inner.dmask = (1U << inner.state->distbits) - 1;

    /* decode literals and length/distances until end-of-block or not enough
       input data or output space */
    do {
        check_and_fill_buffer(&inner);
        inner.here = inner.lcode[inner.bits_buffer & inner.lmask];
      dolen:
        inner.in_bits = (unsigned)(inner.here.bits);
        inner.bits_buffer >>= inner.in_bits;
        inner.bits -= inner.in_bits;
        inner.op = (unsigned)(inner.here.op);
        if (inner.op == 0) {                          /* literal */
            Tracevv((stderr, inner.here.val >= 0x20 && inner.here.val < 0x7f ?
                    "inflate:         literal '%c'\n" :
                    "inflate:         literal 0x%02x\n", inner.here.val));
            *inner.out++ = (unsigned char)(inner.here.val);
        }
        else if (inner.op & 16) {                     /* length base */
            unsigned len_base = inner.op;
            inner.len = get_len(len_base, inner.here.val, &(inner.bits_buffer), &(inner.bits), &(inner.in));
            Tracevv((stderr, "inflate:         length %u\n", inner.len));
            check_and_fill_buffer(&inner);
            inner.here = inner.dcode[inner.bits_buffer & inner.dmask];
          dodist:
            inner.in_bits = (unsigned)(inner.here.bits);
            inner.bits_buffer >>= inner.in_bits;
            inner.bits -= inner.in_bits;
            inner.op = (unsigned)(inner.here.op);
            if (inner.op & 16) {                      /* distance base */
                unsigned dist_base = inner.op;
                inner.dist = get_dist(dist_base, inner.here.val, &(inner.bits_buffer), &(inner.bits), &(inner.in));
                Tracevv((stderr, "inflate:         distance %u\n", inner.dist));
                unsigned max_dist = (unsigned)(inner.out - inner.beg);     /* max distance in output */
                if (inner.dist > max_dist) {                         /* see if copy from window */
                    inner.back_dist = inner.dist - max_dist;             /* distance back in window */
                    if (inner.back_dist > inner.whave) {
                        if (inner.state->sane) {
                            strm->msg =
                                (char *)"invalid distance too far back";
                            inner.state->mode = BAD;
                            break;
                        }
                    }
                    copy_part_from_window(&inner);
                    copy_part_from_output(&inner);
                }
                else {
                    inner.out = chunkcopy_lapped_relaxed(inner.out, inner.dist, inner.len);
                }
            }
            else if ((inner.op & 64) == 0) {          /* 2nd level distance code */
                inner.here = inner.dcode[inner.here.val + (inner.bits_buffer & ((1U << inner.op) - 1))];
                goto dodist;
            }
            else {
                strm->msg = (char *)"invalid distance code";
                inner.state->mode = BAD;
                break;
            }
        }
        else if ((inner.op & 64) == 0) {              /* 2nd level length code */
            inner.here = inner.lcode[inner.here.val + (inner.bits_buffer & ((1U << inner.op) - 1))];
            goto dolen;
        }
        else if (inner.op & 32) {                     /* end-of-block */
            Tracevv((stderr, "inflate:         end of block\n"));
            inner.state->mode = TYPE;
            break;
        }
        else {
            strm->msg = (char *)"invalid literal/length code";
            inner.state->mode = BAD;
            break;
        }
    } while (inner.in < inner.last && inner.out < inner.end);

    /* return unused bytes (on entry, bits < 8, so in won't go too far back) */
    inner.len = inner.bits >> 3;
    inner.in -= inner.len;
    inner.bits -= inner.len << 3;
    inner.bits_buffer &= ((1U << inner.bits) - 1);

    /* update state and return */
    strm->next_in = inner.in;
    strm->next_out = inner.out;
    strm->avail_in = (unsigned)(inner.in < inner.last ?
        (INFLATE_FAST_MIN_INPUT - 1) + (inner.last - inner.in) :
        (INFLATE_FAST_MIN_INPUT - 1) - (inner.in - inner.last));
    strm->avail_out = (unsigned)(inner.out < inner.end ?
        (INFLATE_FAST_MIN_OUTPUT - 1) + (inner.end - inner.out) :
        (INFLATE_FAST_MIN_OUTPUT - 1) - (inner.out - inner.end));
    inner.state->hold = inner.bits_buffer;
    inner.state->bits = inner.bits;

    Assert((inner.state->hold >> inner.state->bits) == 0, "invalid input data state");
    return;
}

#endif /* !ASMINF */
