#ifndef MAIN_WINDOW_H
#define MAIN_WINDOW_H

#include <windows.h>

#include "Converter.h"
#include "resource.h"
#include <algorithm>
#include <commctrl.h>
#include <commdlg.h>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <stdint.h>
#include <string>
#include <unordered_set>
#include <vector>

// 主窗口类，负责程序的UI交互和核心逻辑
class MainWindow {
private:
	MainWindow(HINSTANCE hInstance);
	MainWindow(const MainWindow&) = delete;
	MainWindow& operator=(const MainWindow&) = delete;

public:
	static MainWindow& GetInstance(HINSTANCE hInstance = nullptr);
	virtual ~MainWindow();
	int Run();

private:
	// 自定义消息
	static const UINT WM_UPDATE_PROGRESS = WM_USER + 1;    // 更新进度消息
	static const UINT WM_EXPORT_COMPLETED = WM_USER + 2;   // 导出完成消息
	static const UINT WM_EXPORT_CANCELLED = WM_USER + 3;   // 导出取消消息
	static const UINT WM_EXPORT_ERROR = WM_USER + 4;       // 导出错误消息

	// 回调函数声明
	static INT_PTR CALLBACK MainDialogProc(HWND hDlg, UINT msg, WPARAM wParam, LPARAM lParam);
	static INT_PTR CALLBACK AboutDialogProc(HWND hDlg, UINT msg, WPARAM wParam, LPARAM lParam);
	static LRESULT CommonEditProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam,bool isHexOnly);
	static LRESULT CALLBACK HexOrCharEditProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
	static LRESULT CALLBACK HexOnlyEditProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

	// 字体枚举回调
	static int CALLBACK FontEnumProc(const LOGFONT* lplf, const TEXTMETRIC* lptm, DWORD dwType, LPARAM lpData);
	INT_PTR OnMainDialogMessage(HWND hDlg, UINT msg, WPARAM wParam, LPARAM lParam);
	INT_PTR OnAboutDialogMessage(HWND hDlg, UINT msg, WPARAM wParam, LPARAM lParam);

	void InitControls();
	HFONT InitUIFont();
	void EnumSystemFonts(HWND hListBox);
	void InitCharSetCombo(HWND hCombo);
	void SetControlFont(HWND hControl, HFONT hFont);

	void UpdateCharRangeFromCharset();
	void UpdateDotMatrix();
	void UpdateHexEditLimits();
	void SyncCodePointEdits(bool fromActualCP);
	void SyncFromActualCP();
	void SyncFromUnicodeCP();

	void GenerateDotMatrix(const wchar_t* chars);
	void GenerateDotMatrixForExport(const wchar_t* chars, const wchar_t* fontName, int fontSize, std::vector<uint8_t>& dotMatrix);
	void DrawDotMatrix(HDC hdc, int x, int y);

	bool InitProgress();
	bool UpdateProgress(double percentage);

	void ExportDMF();
	static DWORD WINAPI ExportThreadProc(LPVOID lpParam);
	void DoExport();
	void CloseExportThread();

	std::wstring GetStringFromEdit(int nID);
	int GetIntFromEdit(int nID, int defaultValue);
	void ShowWarningMessage(const wchar_t* msg);
	void ClearWarning();

	std::wstring String2Wstring(std::string str);
	LRESULT HexEditCommonValidation(HWND hWnd, WPARAM wParam, const std::wstring& currentText, bool isHexOnly);
private:
	// 字符集范围结构：定义不同字符集的编码范围和名称
	struct CharSetRange {
		uint32_t start;       // 起始编码
		uint32_t end;         // 结束编码
		const wchar_t* name;  // 字符集名称
		int hexDigits;        // 十六进制位数
	};
private:
	// 常量定义：界面元素尺寸、字体大小范围等
	static constexpr int FIXED_FRAME_WIDTH = 300;       // 点阵显示框宽度
	static constexpr int FIXED_FRAME_HEIGHT = 300;      // 点阵显示框高度
	static constexpr int MAX_FONT_SIZE = 64;             // 最大字体大小
	static constexpr int MIN_FONT_SIZE = 8;              // 最小字体大小
	static constexpr int HEX_PREFIX_LEN = 2;             // 十六进制前缀长度（"0x"）
	static constexpr int DISPLAY_CHARS_BUF_SIZE = 3;     // 显示字符缓冲区大小
	static constexpr int FONT_FACE_BUF_SIZE = LF_FACESIZE; // 字体名称缓冲区大小
	static constexpr int STATUS_BAR_HEIGHT = 20;         // 状态栏高度
	static constexpr int FRAME_MARGIN = 14;              // 边框边距
	static constexpr int DEFAULT_FONT_SIZE = 12;         // 默认字体大小
private:
	// 成员变量
	HINSTANCE m_hInst;                  // 应用实例句柄
	HWND m_hDlg;                        // 主对话框句柄
	CharSet m_currentCharset;           // 当前字符集
	bool m_isSyncing;                   // 编码同步标志
	LOGFONT m_logFont = {};             // 字体信息结构
	HFONT m_hUIFont;                    // UI字体句柄
	int m_fontSize;                     // 字体大小
	int m_offsetX;                      // X方向偏移量
	int m_offsetY;                      // Y方向偏移量
	uint32_t m_progressUpdateInterval;  // 进度更新间隔
	wchar_t m_displayChars[DISPLAY_CHARS_BUF_SIZE];  // 显示字符缓冲区
	std::vector<uint8_t> m_currentDotMatrix;         // 当前点阵数据
	HANDLE m_hExportThread;             // 导出线程句柄
	volatile bool m_bExportCancel;      // 导出取消标志
	uint32_t m_exportProgress;          // 导出进度
	std::wstring m_exportFileName;      // 导出文件名
	uint32_t m_exportStartCode = 0;     // 导出起始编码
	uint32_t m_exportEndCode = 0;       // 导出结束编码
	std::wstring m_exportBtnOriginalText;  // 导出按钮原始文本
	static const CharSetRange m_charSetRanges[];
};

#endif // MAIN_WINDOW_H