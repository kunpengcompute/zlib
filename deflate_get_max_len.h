/*
 * Copyright (C) 2024. Huawei Technologies Co., Ltd.
 */

#ifndef __DEFLATE_GET_MAX_LEN_H__
#define __DEFLATE_GET_MAX_LEN_H__
#include "zutil.h"
local uInt get_max_len(const uch *match, const uch *scan, const uch *scan_end)
{
    const uch *curr_scan_end = scan + MAX_MATCH < scan_end ? scan + MAX_MATCH : scan_end;
    const uch *last_scan_dword = scan + ((ulg)(curr_scan_end - scan) & (-1L * sizeof(ulg)));
    uch *curr_scan = (uch *)scan;
    uch *curr_match = (uch *)match;
    ulg xor = 0;
    while (curr_scan < last_scan_dword) {
        xor = (*((ulg *)(void *)curr_match)) ^ (*((ulg *)(void *)curr_scan));
        if (xor) {
            break;
        }
        curr_scan += sizeof(ulg);
        curr_match += sizeof(ulg);
    }
    if (xor) {
        uch ctzl_xor = (uch)__builtin_ctzl(xor);
        uInt match_byte = (uInt)(ctzl_xor >> 3);
        return (uInt)(curr_scan - scan) + match_byte;
    }
    while (curr_scan < curr_scan_end) {
        if (*curr_scan != *curr_match) {
            break;
        }
        curr_scan++;
        curr_match++;
    }
    return (uInt)(curr_scan - scan);
}
#endif