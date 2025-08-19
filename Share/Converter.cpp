#include "CharacterMap.h"
#include "Converter.h"
#include <cstring>
#include <sstream>

uint16_t Reverse(uint16_t code)
{
	uint8_t high_byte = static_cast<uint8_t>(code >> 8);
	uint8_t low_byte = static_cast<uint8_t>(code & 0xFF);
	return (uint16_t(low_byte) << 8) + high_byte;
}

size_t UTF8ToUnicode(const unsigned char* utf8Buf, uint32_t* unicodeBuf, size_t bufSize) {
	if (!utf8Buf || !unicodeBuf || bufSize == 0)
		return 0;

	size_t i = 0;
	size_t unicode_len = 0;

	while (utf8Buf[i] != '\0' && unicode_len < bufSize) {
		uint32_t unicode_char = 0;

		if ((utf8Buf[i] & 0x80) == 0) {
			// 1字节ASCII字符
			unicode_char = utf8Buf[i];
			i++;
		}
		else if ((utf8Buf[i] & 0xE0) == 0xC0) {
			// 2字节字符
			unicode_char = (utf8Buf[i] & 0x1F) << 6;
			unicode_char |= (utf8Buf[i + 1] & 0x3F);
			i += 2;
		}
		else if ((utf8Buf[i] & 0xF0) == 0xE0) {
			// 3字节字符
			unicode_char = (utf8Buf[i] & 0x0F) << 12;
			unicode_char |= (utf8Buf[i + 1] & 0x3F) << 6;
			unicode_char |= (utf8Buf[i + 2] & 0x3F);
			i += 3;
		}
		else if ((utf8Buf[i] & 0xF8) == 0xF0) {
			// 4字节字符（超出BMP范围）
			unicode_char = (utf8Buf[i] & 0x07) << 18;
			unicode_char |= (utf8Buf[i + 1] & 0x3F) << 12;
			unicode_char |= (utf8Buf[i + 2] & 0x3F) << 6;
			unicode_char |= (utf8Buf[i + 3] & 0x3F);
			i += 4;
		}
		else {
			// 无效编码
			i++;
			continue;
		}

		unicodeBuf[unicode_len++] = unicode_char;
	}

	return unicode_len;
}

size_t UnicodeToGB2312(uint32_t unicodeChar, uint16_t& gb2312Char) {
	// ASCII字符直接返回
	if (unicodeChar <= 0x007F) {
		gb2312Char = static_cast<uint8_t>(unicodeChar);
		return 1;
	}

	// 查找GB2312映射表
	for (uint32_t index = 0; index < GB2312_MAPPING_SIZE; index++) {
		if (gb2312_unicode_mapping[index] == unicodeChar) {
			gb2312Char = GB2312_ENCODING_START + index;
			return 2;
		}
	}
	gb2312Char = INVALID_CODE;
	return 0;
}

size_t GB2312ToUnicode(uint16_t gbkCode, uint32_t& unicodeChar) {
	uint8_t high_byte = static_cast<uint8_t>(gbkCode >> 8);
	uint8_t low_byte = static_cast<uint8_t>(gbkCode & 0xFF);
	if (high_byte == 0x00) {
		unicodeChar = low_byte;
		return 1;
	}

	// 计算GB2312编码值
	uint16_t gb2312_code = (static_cast<uint16_t>(high_byte) << 8) | low_byte;

	// 检查是否在GB2312范围内
	if (gb2312_code < GB2312_ENCODING_START || gb2312_code > GB2312_ENCODING_END) {
		unicodeChar = INVALID_CODE; // 无效字符
		return 0;
	}

	// 计算映射表索引
	size_t index = gb2312_code - GB2312_ENCODING_START;
	if (index >= GB2312_MAPPING_SIZE) {
		unicodeChar = INVALID_CODE; // 索引越界
		return 0;
	}

	unicodeChar = gb2312_unicode_mapping[index];
	return 2;
}

size_t UnicodeToGBK(uint32_t unicodeChar, uint16_t & gbkChar) {

	// ASCII字符直接返回
	if (unicodeChar <= 0x007F) {
		gbkChar = static_cast<uint8_t>(unicodeChar);
		return 1;
	}

	// 查找GBK映射表
	for (uint32_t index = 0; index < GBK_MAPPING_SIZE; index++) {
		if (gbk_unicode_mapping[index] == unicodeChar) {
			gbkChar = Reverse(GBK_ENCODING_START + index);
			return 2;
		}
	}
	gbkChar = INVALID_CODE;
	return 0;
}

size_t GBKToUnicode(uint16_t gbkCode, uint32_t & unicodeChar) {
	// 单字节ASCII字符
	uint8_t high_byte = static_cast<uint8_t>(gbkCode >> 8);
	uint8_t low_byte = static_cast<uint8_t>(gbkCode & 0xFF);
	if (high_byte == 0x00) {
		unicodeChar = low_byte;
		return 1;
	}

	// 检查是否在GBK范围内
	gbkCode = Reverse(gbkCode);
	if (gbkCode < GBK_ENCODING_START || gbkCode > GBK_ENCODING_END) {
		unicodeChar = INVALID_CODE;
		return 0; // 无效字符
	}

	// 计算映射表索引
	size_t index = gbkCode - GBK_ENCODING_START;
	if (index >= GBK_MAPPING_SIZE) {
		unicodeChar = INVALID_CODE;
		return 0; // 索引越界
	}

	unicodeChar = gbk_unicode_mapping[index];
	return 2;
}

bool GBKCodePointToChars(uint16_t gbk_code, uint8_t* gbk_buf) {
	if (gbk_buf == nullptr)return 0;
	gbk_buf[0] = static_cast<uint8_t>(gbk_code >> 8);   // 高字节
	gbk_buf[1] = static_cast<uint8_t>(gbk_code & 0xFF); // 低字节
	return 1;
}

// 十六进制字符串转字符
void HexStrToChar(const std::wstring& input, wchar_t* output) {
	output[0] = 0;
	output[1] = 0;

	if (input.empty()) {
		output[0] = L' ';
		return;
	}

	// 尝试解析十六进制码点
	if (input.size() >= 3 && input[0] == L'0' && (input[1] == L'x' || input[1] == L'X')) {
		std::wstring hexStr = input.substr(2);
		if (!hexStr.empty()) {
			unsigned int code;
			std::wstringstream wss(hexStr);
			if (wss >> std::hex >> code && IsValidUniCodePoint(code)) {
				UniCodePointToChars(code, output);
				return;
			}
		}
	}

	// 直接作为字符处理
	output[0] = input[0];
	if (input.size() >= 2) {
		output[1] = input[1];
	}
}

// 字符转Unicode码点
uint32_t CharsToUniCodePoint(const uint16_t* uni_buf, bool* ok) {
	if (uni_buf[0] == 0) {
		if (ok)*ok = false;
		return 0;
	}

	// 处理代理对（UTF-16扩展字符）
	if (uni_buf[0] >= 0xD800 && uni_buf[0] <= 0xDBFF && uni_buf[1] >= 0xDC00 && uni_buf[1] <= 0xDFFF) {
		return ((uni_buf[0] - 0xD800) << 10) + (uni_buf[1] - 0xDC00) + 0x10000;
	}
	if (ok)*ok = true;
	return uni_buf[0];
}

// Unicode码点转字符
bool UniCodePointToChars(uint32_t uni_code, wchar_t* uni_buf) {
	uni_buf[0] = 0;
	uni_buf[1] = 0;

	if (!IsValidUniCodePoint(uni_code)) {
		uni_buf[0] = REPLACE_CHAR;
		return false;
	}

	// BMP范围内字符（单字符）
	if (uni_code <= 0xFFFF) {
		uni_buf[0] = static_cast<wchar_t>(uni_code);
		return true;
	}

	// 扩展字符（代理对）
	uni_code -= 0x10000;
	uni_buf[0] = static_cast<wchar_t>((uni_code >> 10) + 0xD800);
	uni_buf[1] = static_cast<wchar_t>((uni_code & 0x3FF) + 0xDC00);
	return true;
}

// 检查Unicode码点有效性
bool IsValidUniCodePoint(uint32_t uni_code) {
	return (uni_code <= 0x10FFFF) && !(uni_code >= 0xD800 && uni_code <= 0xDFFF);// 代理区
}

// 解析十六进制编码字符串
uint32_t StrToHex(const std::wstring& hexStr) {
	if (hexStr.size() < HEX_PREFIX_LEN || hexStr[0] != L'0' ||
		(hexStr[1] != L'x' && hexStr[1] != L'X')) {
		return 0;  // 非0x前缀格式，返回0
	}

	std::wstringstream wss(hexStr.substr(HEX_PREFIX_LEN));
	uint32_t code = 0;
	wss >> std::hex >> code;
	return code;
}

// 检查是否为十六进制字符
bool IsHexChar(wchar_t c) {
	return (c >= L'0' && c <= L'9') || (c >= L'A' && c <= L'F') || (c >= L'a' && c <= L'f');
}