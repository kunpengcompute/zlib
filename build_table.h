/*
 * Copyright (C) 2025. Huawei Technologies Co., Ltd.
 * the data structure for new tables in this file is borrowed from:
 * https://github.com/ebiggers/libdeflate (MIT license)
 *
 * Original Copyright Notice:
 *
 * Copyright 2016 Eric Biggers
 *
 * Permission is hereby granted, free of charge, to any person
 * obtaining a copy of this software and associated documentation
 * files (the "Software"), to deal in the Software without
 * restriction, including without limitation the rights to use,
 * copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the
 * Software is furnished to do so, subject to the following
 * conditions:
 *
 * The above copyright notice and this permission notice shall be
 * included in all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
 * EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES
 * OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
 * NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT
 * HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY,
 * WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
 * FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR
 * OTHER DEALINGS IN THE SOFTWARE.
 *
 */
#ifndef BUILDTABLE_H
#define BUILDTABLE_H

#include <string.h>
#include "zconf.h"
#include "zutil.h"
#include "inftrees.h"
#include "inflate.h"
#include "inflate_fast_huff_header.h"

#define WORDBYTES 8
#define SUBTABLE_RESERVED_BYTES 16
#define DEFLATE_NUM_OFFSET_SYMS 32
#define DEFLATE_LEN_OFFSET_SYMS 5
#define DEFLATE_NUM_LITLEN_SYMS 288
#define DEFLATE_NUM_LIT_SYMS 256
#define FREQUENT_LITERAL_NUM 144
#define LESS_FREQUENT_LITERAL_NUM 112
#define FREQUENT_LITERAL_LEN 8
#define LESS_FREQUENT_LITERAL_LEN 9
#define BASE_LENGTH_NUM 24
#define BASE_LENGTH_LEN 7
#define EXTENDED_LENGTH_NUM 8
#define EXTENDED_LENGTH_LEN 8
#define DEFLATE_MAX_PRE_CODEWORD_TABLEBITS 7
#define DEFLATE_MAX_LENGTH_CODEWORD_TABLEBITS 9
#define DEFLATE_MAX_OFFSET_TABLEBITS 6
#define BSR_BASE_BITS 31

/*
 * 基础的待填充的预编码解码表，总共20bits
 * 高4位标识offset的基本值
 * 其余位是在建表时动态填充的码字长度信息
*/
local const uInt precode_decode_results[] = {
#define ENTRY(presym)	((uInt)(presym) << 16)
    ENTRY(0)   , ENTRY(1)   , ENTRY(2)   , ENTRY(3)   ,
    ENTRY(4)   , ENTRY(5)   , ENTRY(6)   , ENTRY(7)   ,
    ENTRY(8)   , ENTRY(9)   , ENTRY(10)  , ENTRY(11)  ,
    ENTRY(12)  , ENTRY(13)  , ENTRY(14)  , ENTRY(15)  ,
    ENTRY(16)  , ENTRY(17)  , ENTRY(18)  ,
#undef ENTRY
};

/*
 * 基础的待填充的偏移量offset解码表，结构与特性设计说明书中介绍的相对应
 * 高16位标识offset的基本值
 * 低4位标识解码时需要读取的extra bits数量
 * 其余位是在建表时动态填充的码字长度信息
*/
local const uInt offset_decode_results[] = {
#define ENTRY(offset_base, num_extra_bits)	\
    (((uInt)(offset_base) << 16) | (num_extra_bits))
    ENTRY(1     , 0)  , ENTRY(2     , 0)  , ENTRY(3     , 0)  , ENTRY(4     , 0)  ,
    ENTRY(5     , 1)  , ENTRY(7     , 1)  , ENTRY(9     , 2)  , ENTRY(13    , 2) ,
    ENTRY(17    , 3)  , ENTRY(25    , 3)  , ENTRY(33    , 4)  , ENTRY(49    , 4)  ,
    ENTRY(65    , 5)  , ENTRY(97    , 5)  , ENTRY(129   , 6)  , ENTRY(193   , 6)  ,
    ENTRY(257   , 7)  , ENTRY(385   , 7)  , ENTRY(513   , 8)  , ENTRY(769   , 8)  ,
    ENTRY(1025  , 9)  , ENTRY(1537  , 9)  , ENTRY(2049  , 10) , ENTRY(3073  , 10) ,
    ENTRY(4097  , 11) , ENTRY(6145  , 11) , ENTRY(8193  , 12) , ENTRY(12289 , 12) ,
    ENTRY(16385 , 13) , ENTRY(24577 , 13) , ENTRY(24577 , 13) , ENTRY(24577 , 13) ,
#undef ENTRY
};

/*
 * 基础的待填充的字符与长度解码表，结构与特性设计说明书中介绍的相对应
 * 最高位HUFFDEC_LITERAL标识类型，
 * 接下来16位是字面符号lit或长度len的编码，
 * 最后16位是在建表时动态填充的码字长度信息
*/
local const uInt litlen_decode_results[] = {

    /* 前256位对应字符Literals */
#define ENTRY(literal)	(HUFFDEC_LITERAL | ((uInt)(literal) << 16))
    ENTRY(0)   , ENTRY(1)   , ENTRY(2)   , ENTRY(3)   ,
    ENTRY(4)   , ENTRY(5)   , ENTRY(6)   , ENTRY(7)   ,
    ENTRY(8)   , ENTRY(9)   , ENTRY(10)  , ENTRY(11)  ,
    ENTRY(12)  , ENTRY(13)  , ENTRY(14)  , ENTRY(15)  ,
    ENTRY(16)  , ENTRY(17)  , ENTRY(18)  , ENTRY(19)  ,
    ENTRY(20)  , ENTRY(21)  , ENTRY(22)  , ENTRY(23)  ,
    ENTRY(24)  , ENTRY(25)  , ENTRY(26)  , ENTRY(27)  ,
    ENTRY(28)  , ENTRY(29)  , ENTRY(30)  , ENTRY(31)  ,
    ENTRY(32)  , ENTRY(33)  , ENTRY(34)  , ENTRY(35)  ,
    ENTRY(36)  , ENTRY(37)  , ENTRY(38)  , ENTRY(39)  ,
    ENTRY(40)  , ENTRY(41)  , ENTRY(42)  , ENTRY(43)  ,
    ENTRY(44)  , ENTRY(45)  , ENTRY(46)  , ENTRY(47)  ,
    ENTRY(48)  , ENTRY(49)  , ENTRY(50)  , ENTRY(51)  ,
    ENTRY(52)  , ENTRY(53)  , ENTRY(54)  , ENTRY(55)  ,
    ENTRY(56)  , ENTRY(57)  , ENTRY(58)  , ENTRY(59)  ,
    ENTRY(60)  , ENTRY(61)  , ENTRY(62)  , ENTRY(63)  ,
    ENTRY(64)  , ENTRY(65)  , ENTRY(66)  , ENTRY(67)  ,
    ENTRY(68)  , ENTRY(69)  , ENTRY(70)  , ENTRY(71)  ,
    ENTRY(72)  , ENTRY(73)  , ENTRY(74)  , ENTRY(75)  ,
    ENTRY(76)  , ENTRY(77)  , ENTRY(78)  , ENTRY(79)  ,
    ENTRY(80)  , ENTRY(81)  , ENTRY(82)  , ENTRY(83)  ,
    ENTRY(84)  , ENTRY(85)  , ENTRY(86)  , ENTRY(87)  ,
    ENTRY(88)  , ENTRY(89)  , ENTRY(90)  , ENTRY(91)  ,
    ENTRY(92)  , ENTRY(93)  , ENTRY(94)  , ENTRY(95)  ,
    ENTRY(96)  , ENTRY(97)  , ENTRY(98)  , ENTRY(99)  ,
    ENTRY(100) , ENTRY(101) , ENTRY(102) , ENTRY(103) ,
    ENTRY(104) , ENTRY(105) , ENTRY(106) , ENTRY(107) ,
    ENTRY(108) , ENTRY(109) , ENTRY(110) , ENTRY(111) ,
    ENTRY(112) , ENTRY(113) , ENTRY(114) , ENTRY(115) ,
    ENTRY(116) , ENTRY(117) , ENTRY(118) , ENTRY(119) ,
    ENTRY(120) , ENTRY(121) , ENTRY(122) , ENTRY(123) ,
    ENTRY(124) , ENTRY(125) , ENTRY(126) , ENTRY(127) ,
    ENTRY(128) , ENTRY(129) , ENTRY(130) , ENTRY(131) ,
    ENTRY(132) , ENTRY(133) , ENTRY(134) , ENTRY(135) ,
    ENTRY(136) , ENTRY(137) , ENTRY(138) , ENTRY(139) ,
    ENTRY(140) , ENTRY(141) , ENTRY(142) , ENTRY(143) ,
    ENTRY(144) , ENTRY(145) , ENTRY(146) , ENTRY(147) ,
    ENTRY(148) , ENTRY(149) , ENTRY(150) , ENTRY(151) ,
    ENTRY(152) , ENTRY(153) , ENTRY(154) , ENTRY(155) ,
    ENTRY(156) , ENTRY(157) , ENTRY(158) , ENTRY(159) ,
    ENTRY(160) , ENTRY(161) , ENTRY(162) , ENTRY(163) ,
    ENTRY(164) , ENTRY(165) , ENTRY(166) , ENTRY(167) ,
    ENTRY(168) , ENTRY(169) , ENTRY(170) , ENTRY(171) ,
    ENTRY(172) , ENTRY(173) , ENTRY(174) , ENTRY(175) ,
    ENTRY(176) , ENTRY(177) , ENTRY(178) , ENTRY(179) ,
    ENTRY(180) , ENTRY(181) , ENTRY(182) , ENTRY(183) ,
    ENTRY(184) , ENTRY(185) , ENTRY(186) , ENTRY(187) ,
    ENTRY(188) , ENTRY(189) , ENTRY(190) , ENTRY(191) ,
    ENTRY(192) , ENTRY(193) , ENTRY(194) , ENTRY(195) ,
    ENTRY(196) , ENTRY(197) , ENTRY(198) , ENTRY(199) ,
    ENTRY(200) , ENTRY(201) , ENTRY(202) , ENTRY(203) ,
    ENTRY(204) , ENTRY(205) , ENTRY(206) , ENTRY(207) ,
    ENTRY(208) , ENTRY(209) , ENTRY(210) , ENTRY(211) ,
    ENTRY(212) , ENTRY(213) , ENTRY(214) , ENTRY(215) ,
    ENTRY(216) , ENTRY(217) , ENTRY(218) , ENTRY(219) ,
    ENTRY(220) , ENTRY(221) , ENTRY(222) , ENTRY(223) ,
    ENTRY(224) , ENTRY(225) , ENTRY(226) , ENTRY(227) ,
    ENTRY(228) , ENTRY(229) , ENTRY(230) , ENTRY(231) ,
    ENTRY(232) , ENTRY(233) , ENTRY(234) , ENTRY(235) ,
    ENTRY(236) , ENTRY(237) , ENTRY(238) , ENTRY(239) ,
    ENTRY(240) , ENTRY(241) , ENTRY(242) , ENTRY(243) ,
    ENTRY(244) , ENTRY(245) , ENTRY(246) , ENTRY(247) ,
    ENTRY(248) , ENTRY(249) , ENTRY(250) , ENTRY(251) ,
    ENTRY(252) , ENTRY(253) , ENTRY(254) , ENTRY(255) ,
#undef ENTRY

    /* 第257位特殊标识End of block */
    HUFFDEC_EXCEPTIONAL | HUFFDEC_END_OF_BLOCK,

    /* 剩下的位数对应长度Lengths */
#define ENTRY(length_base, num_extra_bits)	\
    (((uInt)(length_base) << 16) | (num_extra_bits))
    ENTRY(3  , 0) , ENTRY(4  , 0) , ENTRY(5  , 0) , ENTRY(6  , 0),
    ENTRY(7  , 0) , ENTRY(8  , 0) , ENTRY(9  , 0) , ENTRY(10 , 0),
    ENTRY(11 , 1) , ENTRY(13 , 1) , ENTRY(15 , 1) , ENTRY(17 , 1),
    ENTRY(19 , 2) , ENTRY(23 , 2) , ENTRY(27 , 2) , ENTRY(31 , 2),
    ENTRY(35 , 3) , ENTRY(43 , 3) , ENTRY(51 , 3) , ENTRY(59 , 3),
    ENTRY(67 , 4) , ENTRY(83 , 4) , ENTRY(99 , 4) , ENTRY(115, 4),
    ENTRY(131, 5) , ENTRY(163, 5) , ENTRY(195, 5) , ENTRY(227, 5),
    ENTRY(258, 0) , ENTRY(258, 0) , ENTRY(258, 0) ,
#undef ENTRY
};
 
local inline unsigned bsr32(uInt v)
{
    return BSR_BASE_BITS - __builtin_clz(v);
}

/*
 * 建表时，动态地根据长度信息填充低16位
 * 以标识码字长度的信息
 */
local inline uInt make_decode_table_entry(const uInt decode_results[], uInt sym, uInt len)
{
    return decode_results[sym] + (len << WORDBYTES) + len;
}

/*
 * 建表时的初始化过程，统计最长码字长度，各个码字长度的出现频率等
*/
local void codeword_count(const Byte lens[], 
                          int num_syms,
                          unsigned *max_codeword_len_ptr,
                          unsigned len_counts[])
{
    unsigned len;
    int sym;
    const unsigned max_codeword_len = *max_codeword_len_ptr;

    for (len = 0; len <= max_codeword_len; len++) {
        len_counts[len] = 0;
    }

    for (sym = 0; sym < num_syms; sym++) {
        len_counts[lens[sym]]++;
    }

    unsigned actual_max_len = max_codeword_len;
    while (actual_max_len > 1 && len_counts[actual_max_len] == 0) {
        actual_max_len--;
    }
    *max_codeword_len_ptr = actual_max_len;
}

/*
 * 对码字按照先长度后字典序的顺序排序
 * 与huffman编码过程中的排序方式一致
 * 后续将按照该顺序进行建表过程，以保证解码与编码过程的对应
*/
local uInt sort_syms(unsigned offsets[],
                const Byte lens[],
                int num_syms,
                unsigned max_codeword_len, 
                unsigned len_counts[],
                ush sorted_syms[])
{
    offsets[0] = 0;
    offsets[1] = len_counts[0];
    uInt codespace_used = 0;
    unsigned len;
    int sym;
    for (len = 1; len < max_codeword_len; len++) {
        offsets[len + 1] = offsets[len] + len_counts[len];
        unsigned inter_codespace_used = codespace_used;
        inter_codespace_used = (inter_codespace_used << 1) + len_counts[len];
        codespace_used = inter_codespace_used;
    }
    unsigned inter_codespace_used = codespace_used;
    inter_codespace_used = (inter_codespace_used << 1) + len_counts[len];
    codespace_used = inter_codespace_used;

    for (sym = 0; sym < num_syms; sym++) {
        sorted_syms[offsets[lens[sym]]++] = sym;
    }
    return codespace_used;
}

/*
 * 处理incomplete code的特殊情形，若只有一个码字，
 * 按特殊情形接受，建表成功返回0，否则返回1，建表失败
*/
local int handle_incomplete_code(uInt codespace_used, 
                            unsigned max_codeword_len, 
                            ush sorted_syms[],
                            unsigned len_counts[],
                            const uInt decode_results[],
                            unsigned table_bits,
                            uInt decode_table[])
{
    uInt entry;
    unsigned i, sym;

    if (codespace_used == 0) {
        sym = 0;
    } else {
        if (codespace_used != (1U << (max_codeword_len - 1)) ||
            len_counts[1] != 1)
            return 1;
        sym = sorted_syms[0];
    }
    entry = make_decode_table_entry(decode_results, sym, 1);
    for (i = 0; i < (1U << table_bits); i++) {
        decode_table[i] = entry;
    }
    return 0;
}

/*
 * 填充解码表主表，建表成功返回0，若码字不符合规则，返回1，建表失败
 */
local int fill_main_table(uInt decode_table[], 
                    const uInt decode_results[], 
                    ush **sorted_syms, 
                    unsigned *len, 
                    unsigned *count, 
                    unsigned *codeword, 
                    unsigned *cur_table_end, 
                    unsigned table_bits,
                    unsigned len_counts[])
{
    while (*len <= table_bits) {
        do {
            unsigned bit;
            decode_table[*codeword] =
                make_decode_table_entry(decode_results, **sorted_syms, *len);

            (*sorted_syms)++;

            if (*codeword == *(cur_table_end) - 1) {
                for (; *len < table_bits; (*len)++) {
                    memcpy(&decode_table[*cur_table_end], decode_table, *(cur_table_end) * sizeof(decode_table[0]));
                    (*cur_table_end) <<= 1;
                }
                return 1;
            }
            // 完成当前码字编码后，按规则更新到下一码字
            bit = 1U << bsr32((*codeword) ^ ((*cur_table_end) - 1));
            (*codeword) &= bit - 1;
            (*codeword) |= bit;
        } while (--(*count));

        do {
            if (++(*len) <= table_bits) {
                memcpy(&decode_table[*cur_table_end], decode_table, (*cur_table_end) * sizeof(decode_table[0]));
                (*cur_table_end) <<= 1;
            }
        } while (((*count) = len_counts[*len]) == 0);
    }
    return 0;
}

/*
 * 填充解码表子表sub_table，建表成功返回0，若码字不符合规则，返回1，建表失败
 */
local int fill_sub_table(uInt decode_table[], 
                    const uInt decode_results[], 
                    ush **sorted_syms, 
                    unsigned *len, 
                    unsigned *count, 
                    unsigned *codeword, 
                    unsigned *cur_table_end, 
                    unsigned table_bits,
                    unsigned len_counts[],
                    uInt *codespace_used)
{
    *cur_table_end = 1U << table_bits;
    unsigned subtable_bits;
    unsigned subtable_prefix = -1;
    unsigned subtable_start = 0;
    for (;;) {
        uInt entry;
        unsigned i;
        unsigned stride;
        unsigned bit;

        if ((*(codeword) & ((1U << table_bits) - 1)) != subtable_prefix) {
            subtable_prefix = (*(codeword) & ((1U << table_bits) - 1));
            subtable_start = *cur_table_end;
            subtable_bits = *(len) - table_bits;
            *codespace_used = *count;
            while (*codespace_used < (1U << subtable_bits)) {
                subtable_bits++;
                *codespace_used = (*(codespace_used) << 1) +
                    len_counts[table_bits + subtable_bits];
            }
            *cur_table_end = subtable_start + (1U << subtable_bits);

            decode_table[subtable_prefix] =
                ((uInt)subtable_start << SUBTABLE_RESERVED_BYTES) |
                HUFFDEC_EXCEPTIONAL |
                HUFFDEC_SUBTABLE_POINTER |
                (subtable_bits << WORDBYTES) | table_bits;
        }

        entry = make_decode_table_entry(decode_results, **sorted_syms, *(len) - table_bits);
        (*sorted_syms)++;
        i = subtable_start + (*(codeword) >> table_bits);
        stride = 1U << (*len - table_bits);
        do {
            decode_table[i] = entry;
            i += stride;
        } while (i < *cur_table_end);

        if (*codeword == (1U << *len) - 1) {
            return 1;
        }
        bit = 1U << bsr32(*(codeword) ^ ((1U << *len) - 1));
        *(codeword) &= bit - 1;
        *(codeword) |= bit;
        *(count) = *(count) - 1;
        while (*count == 0) {
            *count = len_counts[++(*len)];
        }
    }
    return 0;
}

/*
 * 实际建立解码表时调用的函数，与特性设计说明书对应，若建表成功返回0，否则返回1
 */
local int
build_decode_table(uInt decode_table[],
           const Byte lens[],
           const unsigned num_syms,
           const uInt decode_results[],
           unsigned table_bits,
           unsigned max_codeword_len,
           ush sorted_syms[],
           unsigned *table_bits_ret)
{
    unsigned len_counts[DEFLATE_MAX_CODEWORD_LEN + 1];
    unsigned offsets[DEFLATE_MAX_CODEWORD_LEN + 1];
    unsigned codeword;
    unsigned len;
    unsigned count;	
    uInt codespace_used;
    unsigned cur_table_end; 

    codeword_count(lens, num_syms, &max_codeword_len, len_counts);

    if (table_bits_ret != NULL) {
        table_bits = MIN(table_bits, max_codeword_len);
        *table_bits_ret = table_bits;
    }

    codespace_used = sort_syms(offsets, lens, num_syms, max_codeword_len, len_counts, sorted_syms);

    sorted_syms += offsets[0]; 

    /* 处理overfull code */
    if (unlikely(codespace_used > (1U << max_codeword_len))) {
        return 1;
    }

    /* 处理incomplete code */
    if (unlikely(codespace_used < (1U << max_codeword_len))) {
        return handle_incomplete_code(codespace_used, max_codeword_len,sorted_syms,
        len_counts, decode_results, table_bits, decode_table);
    }
    codeword = 0;
    len = 1;
    while (len_counts[len] == 0) {
        len++;
    }
    count = len_counts[len];
    cur_table_end = 1U << len;
    if (fill_main_table(decode_table, decode_results, &sorted_syms, &len, 
    &count, &codeword, &cur_table_end, table_bits, len_counts)) {
        return 0;
    }

    if (fill_sub_table(decode_table, decode_results, &sorted_syms, &len, &count, 
    &codeword, &cur_table_end, table_bits, len_counts, &codespace_used)) {
        return 0;
    }
    return 1;
}

/*
 * 建立预编码解码表时调用的函数
 */
local int
build_precode_decode_table(fast_huff_table *d)
{
    return build_decode_table(d->u.l.precode_decode_table,
                  d->u.precode_lens,
                  DEFLATE_NUM_PRECODE_SYMS,
                  precode_decode_results,
                  PRECODE_TABLEBITS,
                  DEFLATE_MAX_PRE_CODEWORD_LEN,
                  d->sorted_syms,
                  NULL);
}

/*
 * 建立偏移量offset解码表时调用的函数
 */
local int
build_offset_decode_table(fast_huff_table *d,
              unsigned num_litlen_syms, unsigned num_offset_syms)
{
    return build_decode_table(d->offset_decode_table,
                  d->u.l.lens + num_litlen_syms,
                  num_offset_syms,
                  offset_decode_results,
                  OFFSET_TABLEBITS,
                  DEFLATE_MAX_OFFSET_CODEWORD_LEN,
                  d->sorted_syms,
                  NULL);
}

/*
 * 建立偏移量长度与字符对应解码表时调用的函数
 */
local int
build_litlen_decode_table(fast_huff_table *d, unsigned num_litlen_syms)
{
    return build_decode_table(d->u.litlen_decode_table,
                  d->u.l.lens,
                  num_litlen_syms,
                  litlen_decode_results,
                  LITLEN_TABLEBITS,
                  DEFLATE_MAX_LITLEN_CODEWORD_LEN,
                  d->sorted_syms,
                  &d->litlen_tablebits);
}


#define FAST_HUFF_MIN_INPUT (FASTLOOP_MAX_BYTES_READ * 2)
#define FAST_HUFF_MIN_OUTPUT (FASTLOOP_MAX_BYTES_WRITTEN * 2)

#ifndef DEFINE_FIXEDTABLE
#define DEFINE_FIXEDTABLE
void fixedtables (struct inflate_state FAR *state);
#endif

/*
 * 建立静态Huffman解码表是调用的函数，根据实际传入参数决定建立新表还是原生表
 */
local void create_static_table(struct inflate_state *state, unsigned have, unsigned left)
{
    state->use_fast_huffman = (have >= FAST_HUFF_MIN_INPUT && left >= FAST_HUFF_MIN_OUTPUT);
    if (!(state->use_fast_huffman)) {
        fixedtables(state);
        return;
    }
    fast_huff_table *d = &(state->fast_table);
    if (d->static_codes_loaded) return;
    d->static_codes_loaded = 1;
    Byte *current_len = d->u.l.lens;
    memset(&(current_len[0]), FREQUENT_LITERAL_LEN, FREQUENT_LITERAL_NUM);
    memset(&(current_len[FREQUENT_LITERAL_NUM]), LESS_FREQUENT_LITERAL_LEN, LESS_FREQUENT_LITERAL_NUM);
    memset(&(current_len[FREQUENT_LITERAL_NUM + LESS_FREQUENT_LITERAL_NUM]), BASE_LENGTH_LEN, BASE_LENGTH_NUM);
    memset(&(current_len[FREQUENT_LITERAL_NUM + LESS_FREQUENT_LITERAL_NUM + BASE_LENGTH_NUM]),
        EXTENDED_LENGTH_LEN, EXTENDED_LENGTH_NUM);
    memset(&(current_len[DEFLATE_NUM_LITLEN_SYMS]), DEFLATE_LEN_OFFSET_SYMS, DEFLATE_NUM_OFFSET_SYMS);
    build_offset_decode_table(d, DEFLATE_NUM_LITLEN_SYMS, DEFLATE_NUM_OFFSET_SYMS);
    build_litlen_decode_table(d, DEFLATE_NUM_LITLEN_SYMS);
}

local int build_code_len_set(struct inflate_state *state, unsigned have, unsigned left)
{
    state->use_fast_huffman = (have >= FAST_HUFF_MIN_INPUT && left >= FAST_HUFF_MIN_OUTPUT);
    if (state->use_fast_huffman) {
        for (int i = 0; i < DEFLATE_NUM_PRECODE_SYMS; i++) {
            state->fast_table.u.precode_lens[i] = (Byte)(state->lens[i]);
        }
        return build_precode_decode_table(&(state->fast_table));
    }
    state->next = state->codes;
    state->lencode = (const code FAR *)(state->next);
    state->lenbits = DEFLATE_MAX_PRE_CODEWORD_TABLEBITS;
    return inflate_table(CODES, state->lens, DEFLATE_NUM_PRECODE_SYMS, &(state->next),
                                &(state->lenbits), state->work);
}
/*
 * 建立动态Huffman解码表是调用的函数，根据实际传入参数决定建立新表还是原生表
 */
local int build_huffman_table(struct inflate_state *state)
{
    if (state->use_fast_huffman) {
        for (unsigned i = 0; i < state->have; i++) {
            state->fast_table.u.l.lens[i] = state->lens[i];
        }
        state->fast_table.u.l.lens[DEFLATE_NUM_LIT_SYMS] = state->lens[DEFLATE_NUM_LIT_SYMS];
        if (build_offset_decode_table(&(state->fast_table), state->nlen, state->ndist)) {
            state->strm->msg = (char *)"invalid distances set";
            return 1;
        }
        if (build_litlen_decode_table(&(state->fast_table), state->nlen)) {
            state->strm->msg = (char *)"invalid literal/lengths set";
            return 1;
        }
        state->fast_table.static_codes_loaded = 0;
        return 0;
    }
    state->next = state->codes;
    state->lencode = (const code FAR *)(state->next);
    state->lenbits = DEFLATE_MAX_LENGTH_CODEWORD_TABLEBITS;
    if (inflate_table(LENS, state->lens, state->nlen, &(state->next),
                        &(state->lenbits), state->work)) {
        state->strm->msg = (char *)"invalid literal/lengths set";
        return 1;
    }
    state->distcode = (const code FAR *)(state->next);
    state->distbits = DEFLATE_MAX_OFFSET_TABLEBITS;
    if (inflate_table(DISTS, state->lens + state->nlen, state->ndist,
                    &(state->next), &(state->distbits), state->work)) {
        state->strm->msg = (char *)"invalid distances set";
        return 1;
    }
    return 0;
}
#endif