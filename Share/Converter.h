#ifndef CONVERTER_H
#define CONVERTER_H

#include "CharacterMap.h"
#include <cstdint>
#include <string>

// 字符集枚举
enum class CharSet {
	CS_GBK,        // GBK字符集
	CS_UNICODE,    // Unicode字符集
	CS_COUNT       // 字符集数量
};

constexpr uint16_t INVALID_CODE = 0xFFFD; // Unicode无效字符码点
constexpr wchar_t REPLACE_CHAR = INVALID_CODE;    // 无效字符替换符
constexpr int HEX_PREFIX_LEN = 2;         // "0x"前缀长度
extern uint16_t gbk_unicode_mapping[GBK_MAPPING_SIZE];
extern uint16_t gb2312_unicode_mapping[GB2312_MAPPING_SIZE];
//大小端转置
uint16_t Reverse(uint16_t code);
size_t UTF8ToUnicode(const unsigned char * utf8Buf, uint32_t * unicodeBuf, size_t bufSize);
size_t UnicodeToGB2312(uint32_t unicodeChar, uint16_t & gb2312Char);
size_t GB2312ToUnicode(uint16_t gbkCode, uint32_t & unicodeChar);
size_t UnicodeToGBK(uint32_t unicodeChar, uint16_t & gbkChar);
size_t GBKToUnicode(uint16_t gbkCode, uint32_t & unicodeChar);
bool GBKCodePointToChars(uint16_t gbk_code, uint8_t* gbk_buf);

bool IsValidUniCodePoint(uint32_t uni_code);
bool UniCodePointToChars(uint32_t uni_code, wchar_t * uni_buf);
uint32_t CharsToUniCodePoint(const uint16_t * uni_buf, bool* ok = nullptr);

bool IsHexChar(wchar_t c);
void HexStrToChar(const std::wstring& input, wchar_t* output);
uint32_t StrToHex(const std::wstring& hexStr);
#endif
