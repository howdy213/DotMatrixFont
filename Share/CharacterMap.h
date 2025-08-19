#pragma once
#include <cstdint>
#define GBK_ENCODING_START 0x8181    // GBK可显示字符的起始编码
#define GBK_ENCODING_END   0xFEFD    // GBK可显示字符的结束编码
#define GB2312_ENCODING_START 0xB0A1  
#define GB2312_ENCODING_END   0xBF4C

const int GBK_MAPPING_SIZE = GBK_ENCODING_END - GBK_ENCODING_START;
const int GB2312_MAPPING_SIZE = GB2312_ENCODING_END - GB2312_ENCODING_START;

extern uint16_t gbk_unicode_mapping[GBK_MAPPING_SIZE];
extern uint16_t gb2312_unicode_mapping[GB2312_MAPPING_SIZE];