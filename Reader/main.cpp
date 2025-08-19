#include "DotMatrixParser.h"
#include <iostream>
#include <locale>
#include <Windows.h>
using namespace std;

void setupConsole() {
	SetConsoleCP(CP_UTF8);
	SetConsoleOutputCP(CP_UTF8);
	setlocale(LC_ALL, u8"zh-CN.UTF-8");
}

bool printRangeCallback(uint32_t index, const unsigned char* matrix, void* userData) {
	if (!matrix || !userData) return false;
	DotMatrixParser* parser = static_cast<DotMatrixParser*>(userData);
	uint32_t codePoint = parser->getStartCode() + index;
	std::cout << u8"\n===== 索引: " << index
		<< u8" (码点: 0x" << std::hex << codePoint << std::dec << u8") =====" << std::endl;
	parser->printMatrix(matrix);
	return true;
}

void testUnicodeFont(DotMatrixParser& parser) {
	std::cout << u8"\n===== 测试Unicode字库 =====" << std::endl;

	parser.setStartCode(0x0030);  // 字库从'0'开始
	if (!parser.loadFile()) {
		std::cerr << u8"Unicode字库加载失败" << std::endl;
		return;
	}

	// 读取单个字符 '4'
	unsigned char* buffer = parser.allocBuffer();
	if (parser.readChar(u'4', buffer)) {
		parser.printMatrix(buffer);
	}
	delete[] buffer;

	// 批量读取0-4索引的字符
	std::cout << u8"\n批量读取0-4索引的字符：" << std::endl;
	parser.readRange(0, 4, printRangeCallback, &parser);
}

void testGBKFont(DotMatrixParser& parser) {
	std::cout << u8"\n===== 测试GBK字库 =====" << std::endl;

	parser.setStartCode(0x0000);
	if (!parser.loadFile()) {
		std::cerr << u8"GBK字库加载失败" << std::endl;
		return;
	}

	unsigned char* buffer = parser.allocBuffer();
	auto test = [&](uint32_t code) {
		uint16_t gbk = 0;
		UnicodeToGBK(code, gbk);
		wchar_t uni_buf[3] = {};
		if (parser.readChar(gbk, buffer))parser.printMatrix(buffer);
		else std::cout << u8"无法读取字符，可能不在字库范围内" << std::endl;
		};

	test(u'4');
	test(u'亖');
	delete[] buffer;
}


int main(int argc, char* argv[]) {
	setupConsole();
	std::cout << u8"===== 点阵字库解析器测试程序 =====" << std::endl;

	try {
		DotMatrixParser unicodeParser(12, CharSet::CS_UNICODE, u8"Unicode12.dmf");
		testUnicodeFont(unicodeParser);
		DotMatrixParser gbkParser(32, CharSet::CS_GBK, u8"GBK32.dmf");
		testGBKFont(gbkParser);
	}
	catch (const std::exception& e) {
		std::cerr << u8"程序异常：" << e.what() << std::endl;
		return 1;
	}

	std::cout << u8"\n===== 测试完成 =====" << std::endl;
	return 0;
}
