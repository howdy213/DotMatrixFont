#include "DotMatrixParser.h"
#include <fstream>
#include <iostream>
DotMatrixParser::DotMatrixParser(int fontSize, CharSet encoding, const std::string& filePath)
	: m_fontSize(fontSize), m_encoding(encoding), m_filePath(filePath),
	m_charByteSize(calcCharByteSize(fontSize)), m_startCode(0),
	m_totalChars(0), m_isLoaded(false) {
}

// 码点转索引
uint32_t DotMatrixParser::codeToIndex(uint32_t charCode) const {
	if (m_encoding != CharSet::CS_GBK) {
		if (charCode < m_startCode) return UINT32_MAX;
		uint32_t index = charCode - m_startCode;
		return (index < m_totalChars) ? index : UINT32_MAX;
	}
	if (charCode < m_startCode) return UINT32_MAX;
	uint32_t index = charCode - m_startCode;
	return (index < m_totalChars) ? index : UINT32_MAX;
}

// 计算单个字符字节数
uint32_t DotMatrixParser::calcCharByteSize(int fontSize) {
	int bytesPerLine = (fontSize + 7) / 8;  // 向上取整（支持非8倍数）
	return static_cast<uint32_t>(bytesPerLine * fontSize);
}

// 析构函数
DotMatrixParser::~DotMatrixParser() {
	if (m_fontFile.is_open()) {
		m_fontFile.close();
	}
}

// 设置DMF文件第一个字符的码点
void DotMatrixParser::setStartCode(uint32_t startCode) {
	m_startCode = startCode;
}

// 加载DMF文件
bool DotMatrixParser::loadFile() {
	if (m_fontFile.is_open()) {
		m_fontFile.close();
	}

	// 打开文件并计算总字符数
	m_fontFile.open(m_filePath, std::ios::binary | std::ios::ate);  // 定位到文件尾
	if (!m_fontFile.is_open()) {
		std::cerr << u8"错误：无法打开DMF文件 " << m_filePath << std::endl;
		return false;
	}

	uint64_t fileSize = m_fontFile.tellg();
	m_totalChars = static_cast<uint32_t>(fileSize / m_charByteSize);
	m_fontFile.seekg(0, std::ios::beg);  // 回到文件开头

	m_isLoaded = true;
	std::cout << u8"DMF文件加载成功：" << std::endl;
	std::cout << u8"  字体大小：" << m_fontSize << u8"x" << m_fontSize << std::endl;
	std::cout << u8"  单个字符字节数：" << m_charByteSize << std::endl;
	std::cout << u8"  总字符数：" << m_totalChars << std::endl;
	std::cout << u8"  起始码点：U+" << std::hex << m_startCode << std::dec << std::endl;
	return true;
}


unsigned char* DotMatrixParser::allocBuffer(int capacity)
{
	return new unsigned char[getCharByteSize() * capacity];
}

bool DotMatrixParser::readCharByOffset(uint64_t offset, unsigned char* buffer, size_t bytes)
{
	bytes = bytes > 0 ? bytes : m_charByteSize;
	m_fontFile.seekg(offset);
	m_fontFile.read(reinterpret_cast<char*>(buffer), bytes);
	return true;
}

bool DotMatrixParser::readCharByIndex(uint32_t index, unsigned char* buffer)
{
	uint64_t offset = static_cast<uint64_t>(index) * m_charByteSize;
	return readCharByOffset(offset, buffer);
}

// 读取单个字符的点阵
bool DotMatrixParser::readChar(uint32_t code, unsigned char* buffer) {
	if (!m_isLoaded) {
		std::cerr << u8"错误：未加载DMF文件" << std::endl;
		return false;
	}

	uint32_t index = codeToIndex(code);
	if (index == UINT32_MAX) {
		std::cerr << u8"错误：字符不在DMF文件范围内（码点：U+" << std::hex << code << std::dec << u8"）" << std::endl;
		return false;
	}

	readCharByIndex(index, buffer);

	if (m_fontFile.fail()) {
		std::cerr << u8"错误：读取点阵数据失败" << std::endl;
		return false;
	}
	return true;
}

// 批量读取范围内的字符
bool DotMatrixParser::readRange(uint32_t startIndex, uint32_t endIndex, RangeCallback callback, void* userData) {
	if (!m_isLoaded || startIndex > endIndex || endIndex >= m_totalChars) {
		std::cerr << u8"错误：无效的读取范围" << std::endl;
		return false;
	}

	bool success = true;
	unsigned char* buffer = allocBuffer();
	// 遍历范围内的每个字符（按文件索引顺序）
	for (uint32_t i = startIndex; i <= endIndex; ++i) {
		readCharByIndex(i, buffer);

		if (m_fontFile.fail()) {
			success = false;
			std::cerr << u8"错误：读取索引 " << i << u8" 时失败" << std::endl;
			break;
		}

		// 调用回调处理（返回false则终止遍历）
		if (!callback(i, buffer, userData))break;
	}
	delete[] buffer;

	return success;
}

// 打印点阵数据
void DotMatrixParser::printMatrix(const unsigned char* buffer) const {
	if (!buffer) {
		std::cerr << u8"错误：无效的点阵数据" << std::endl;
		return;
	}

	const int lines = m_fontSize;
	const int bytesPerLine = (m_fontSize + 7) / 8;

	for (int line = 0; line < lines; ++line) {
		int lineStart = line * bytesPerLine;
		for (int b = 0; b < bytesPerLine; ++b) {
			unsigned char byte = buffer[lineStart + b];
			// 打印8个bit（过滤非8倍数的无效位）
			for (int bit = 7; bit >= 0; --bit) {
				int col = b * 8 + (7 - bit);  // 当前列坐标
				if (col < m_fontSize) {
					std::cout << ((byte >> bit) & 1 ? u8"##" : u8"  ");
				}
			}
		}
		std::cout << std::endl;
	}
}