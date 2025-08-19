#pragma once
#include "Converter.h"
#include <cstdint>
#include <fstream>
#include <string>

class DotMatrixParser {
public:
	DotMatrixParser(int fontSize, CharSet encoding, const std::string& filePath);
	~DotMatrixParser();

	bool loadFile();
	void setStartCode(uint32_t startCode);

	using RangeCallback = bool (*)(uint32_t index, const unsigned char* matrix, void* userData);
	unsigned char* allocBuffer(int capacity = 1);
	bool readCharByOffset(uint64_t offset, unsigned char* buffer, size_t bytes = 0);
	bool readCharByIndex(uint32_t index, unsigned char* buffer);
	bool readRange(uint32_t startIndex, uint32_t endIndex, RangeCallback callback, void* userData = nullptr);
	bool readChar(uint32_t code, unsigned char* buffer);

	void printMatrix(const unsigned char* buffer) const;
	uint32_t getTotalChars() const { return m_totalChars; }
	uint32_t getCharByteSize() const { return m_charByteSize; }
	uint32_t getStartCode() const { return m_startCode; }
	bool isLoaded() const { return m_isLoaded; }

private:
	int m_fontSize;
	uint32_t m_charByteSize;
	CharSet m_encoding;
	std::ifstream m_fontFile;
	std::string m_filePath;
	uint32_t m_startCode;
	uint32_t m_totalChars;
	bool m_isLoaded;

	static uint32_t calcCharByteSize(int fontSize);
	uint32_t codeToIndex(uint32_t charCode) const;
};