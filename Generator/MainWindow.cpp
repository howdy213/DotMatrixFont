#include "CharacterMap.h"
#include "Converter.h"
#include "MainWindow.h"
using namespace std;

// 字符集范围定义
const MainWindow::CharSetRange MainWindow::m_charSetRanges[] = {
	{0x0000, 0xFEFE, L"GBK", 4},        // GBK字符集范围
	{0x0000, 0x10FFFF, L"Unicode", 6}   // Unicode字符集范围
};

// 构造函数
MainWindow::MainWindow(HINSTANCE hInstance)
	: m_hInst(hInstance), m_hDlg(nullptr), m_currentCharset(CharSet::CS_UNICODE),
	m_isSyncing(false), m_hUIFont(nullptr), m_fontSize(DEFAULT_FONT_SIZE),
	m_offsetX(0), m_offsetY(0), m_hExportThread(nullptr),
	m_bExportCancel(false), m_exportProgress(0), m_progressUpdateInterval(0xFF) {
	ZeroMemory(m_displayChars, sizeof(m_displayChars));
}

MainWindow& MainWindow::GetInstance(HINSTANCE hInstance) {
	static MainWindow instance(hInstance ? hInstance : GetModuleHandle(nullptr));
	return instance;
}

// 析构函数
MainWindow::~MainWindow() {
	if (m_hUIFont) {
		DeleteObject(m_hUIFont);
		m_hUIFont = nullptr;
	}
}

// 运行程序
int MainWindow::Run() {
	m_hUIFont = InitUIFont();
	if (!m_hUIFont) {
		MessageBox(nullptr, L"无法初始化界面字体！", L"错误", MB_ICONEXCLAMATION | MB_OK);
		return 0;
	}

	// 显示主对话框
	DialogBoxParam(m_hInst, MAKEINTRESOURCE(IDD_DIALOG), nullptr, MainDialogProc, (LPARAM)this);
	return 0;
}

// 主对话框过程
INT_PTR CALLBACK MainWindow::MainDialogProc(HWND hDlg, UINT msg, WPARAM wParam, LPARAM lParam) {
	MainWindow* pThis = nullptr;
	if (msg == WM_INITDIALOG) {
		pThis = (MainWindow*)lParam;
		SetWindowLongPtr(hDlg, GWLP_USERDATA, (LONG_PTR)pThis);
		pThis->m_hDlg = hDlg;
	}
	else  pThis = (MainWindow*)GetWindowLongPtr(hDlg, GWLP_USERDATA);
	if (pThis) return pThis->OnMainDialogMessage(hDlg, msg, wParam, lParam);
	return FALSE;
}

// 关于对话框过程
INT_PTR CALLBACK MainWindow::AboutDialogProc(HWND hDlg, UINT msg, WPARAM wParam, LPARAM lParam) {
	UNREFERENCED_PARAMETER(lParam);
	MainWindow* pThis = nullptr;
	if (msg == WM_NOTIFY) {
		switch (((LPNMHDR)lParam)->code)
		{
		case NM_CLICK:
		case NM_RETURN:
		{
			HWND g_hLink = GetDlgItem(hDlg, IDC_SYSLINK);
			PNMLINK pNMLink = (PNMLINK)lParam;
			LITEM item = pNMLink->item;
			if ((((LPNMHDR)lParam)->hwndFrom == g_hLink) && (item.iLink == 0))
			{
				ShellExecute(NULL, L"open", L"https://github.com/howdy213/DotMatrixFont", NULL, NULL, SW_SHOW);
			}
			break;
		}
		}
	}
	if (msg == WM_INITDIALOG) {
		pThis = (MainWindow*)GetWindowLongPtr(GetParent(hDlg), GWLP_USERDATA);
		SetWindowLongPtr(hDlg, GWLP_USERDATA, (LONG_PTR)pThis);
	}
	else pThis = (MainWindow*)GetWindowLongPtr(hDlg, GWLP_USERDATA);
	if (pThis) return pThis->OnAboutDialogMessage(hDlg, msg, wParam, lParam);
	return FALSE;
}

LRESULT MainWindow::CommonEditProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam, bool isHexOnly)
{
	WNDPROC originalProc = (WNDPROC)GetWindowLongPtr(hWnd, GWLP_USERDATA);
	if (!originalProc) return DefWindowProc(hWnd, msg, wParam, lParam);

	if (msg == WM_CHAR) {
		if (wParam == VK_BACK) return CallWindowProc(originalProc, hWnd, msg, wParam, lParam);
		HWND hParent = GetParent(hWnd);
		MainWindow* pThis = (MainWindow*)GetWindowLongPtr(hParent, GWLP_USERDATA);
		if (!pThis) return CallWindowProc(originalProc, hWnd, msg, wParam, lParam);
		wstring currentText = pThis->GetStringFromEdit(GetDlgCtrlID(hWnd));
		LRESULT validation = pThis->HexEditCommonValidation(hWnd, wParam, currentText, isHexOnly);
		if (validation != -1) return validation;
	}

	return CallWindowProc(originalProc, hWnd, msg, wParam, lParam);
}

// 十六进制或字符编辑框过程
LRESULT CALLBACK MainWindow::HexOrCharEditProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
	return CommonEditProc(hWnd, msg, wParam, lParam, false);
}

// 仅十六进制编辑框过程
LRESULT CALLBACK MainWindow::HexOnlyEditProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
	return CommonEditProc(hWnd, msg, wParam, lParam, true);
}

// 字体枚举回调函数
int CALLBACK MainWindow::FontEnumProc(const LOGFONT* lplf, const TEXTMETRIC* lptm, DWORD dwType, LPARAM lpData) {
	HWND hListBox = (HWND)lpData;
	wstring fontName = lplf->lfFaceName;
	static unordered_set<wstring> addedFonts;

	// 只添加TrueType字体，且不重复添加
	if ((dwType & TRUETYPE_FONTTYPE) && !fontName.empty() && addedFonts.find(fontName) == addedFonts.end()) {
		addedFonts.insert(fontName);
		SendMessage(hListBox, LB_ADDSTRING, 0, (LPARAM)fontName.c_str());

		// 默认选中"宋体"
		if (fontName == L"宋体") {
			SendMessage(hListBox, LB_SELECTSTRING, -1, (LPARAM)fontName.c_str());
		}
	}

	return 1;
}

// 主对话框消息处理
INT_PTR MainWindow::OnMainDialogMessage(HWND hDlg, UINT msg, WPARAM wParam, LPARAM lParam) {
	switch (msg) {
	case WM_INITDIALOG: {
		InitControls();
		return TRUE;
	}

	case WM_PAINT: {
		PAINTSTRUCT ps;
		HDC hdc = BeginPaint(hDlg, &ps);
		RECT clientRect;
		GetClientRect(hDlg, &clientRect);

		// 绘制点阵
		DrawDotMatrix(hdc, clientRect.right - FIXED_FRAME_WIDTH - FRAME_MARGIN, FRAME_MARGIN);
		EndPaint(hDlg, &ps);
		return (INT_PTR)TRUE;
	}

	case WM_COMMAND: {
		int wmId = LOWORD(wParam);
		int wmEvent = HIWORD(wParam);

		// 编辑框内容变化事件
		if (wmEvent == EN_CHANGE) {
			if (wmId == IDC_EDIT_UNICODECP && !m_isSyncing) {
				SyncCodePointEdits(false);
				UpdateDotMatrix();
			}
			else if (wmId == IDC_EDIT_ACTUALCP && !m_isSyncing) {
				SyncCodePointEdits(true);
				UpdateDotMatrix();
			}
			else if (wmId == IDC_EDIT_FONTSIZE || wmId == IDC_EDIT_XOFFSET ||
				wmId == IDC_EDIT_YOFFSET || wmId == IDC_EDIT_STARTINGCHAR ||
				wmId == IDC_EDIT_ENDINGCHAR) {
				UpdateDotMatrix();
			}
			return (INT_PTR)TRUE;
		}

		// 字体列表选择变化
		if (wmId == IDC_LIST_FONT && wmEvent == LBN_SELCHANGE) {
			UpdateDotMatrix();
			return (INT_PTR)TRUE;
		}

		// 字符集下拉框选择变化
		if (wmId == IDC_COMBO_CHARSET && wmEvent == CBN_SELCHANGE) {
			HWND hCharSetCombo = GetDlgItem(hDlg, IDC_COMBO_CHARSET);
			int selected = (int)SendMessage(hCharSetCombo, CB_GETCURSEL, 0, 0);

			if (selected != CB_ERR && selected < static_cast<int>(CharSet::CS_COUNT)) {
				m_currentCharset = static_cast<CharSet>(selected);
				UpdateHexEditLimits();
				UpdateCharRangeFromCharset();
				SyncCodePointEdits(false);
				UpdateDotMatrix();
			}

			return (INT_PTR)TRUE;
		}

		// 按钮点击事件
		switch (wmId) {
		case IDC_BUTTON_EXPORT:
			if (m_hExportThread) {
				m_bExportCancel = true;
				HWND hExportBtn = GetDlgItem(m_hDlg, IDC_BUTTON_EXPORT);
				if (hExportBtn) SetWindowText(hExportBtn, L"取消中...");
			}
			else ExportDMF();
			return (INT_PTR)TRUE;

		case IDC_BUTTON_ABOUT:
			DialogBox(m_hInst, MAKEINTRESOURCE(IDD_ABOUTBOX), hDlg, AboutDialogProc);
			return (INT_PTR)TRUE;

		case IDCANCEL:
			EndDialog(hDlg, LOWORD(wParam));
			return (INT_PTR)TRUE;
		}
		break;
	}

	case WM_UPDATE_PROGRESS: {
		uint32_t totalCount = m_exportEndCode - m_exportStartCode;
		double percentage = totalCount > 0 ? (double)m_exportProgress / totalCount * 100 : 0;
		UpdateProgress(percentage);
		return (INT_PTR)TRUE;
	}

	case WM_EXPORT_COMPLETED: {
		CloseExportThread();
		wstring msg = L"成功导出 " + to_wstring((WPARAM)wParam) + L" 个字符";
		MessageBox(m_hDlg, msg.c_str(), L"导出完成", MB_ICONINFORMATION | MB_OK);
		return (INT_PTR)TRUE;
	}

	case WM_EXPORT_CANCELLED: {
		CloseExportThread();
		ShowWarningMessage(L"导出已取消");
		return (INT_PTR)TRUE;
	}

	case WM_EXPORT_ERROR: {
		CloseExportThread();
		ShowWarningMessage((const wchar_t*)lParam);
		return (INT_PTR)TRUE;
	}
	}

	return (INT_PTR)FALSE;
}

// 关于对话框消息处理
INT_PTR MainWindow::OnAboutDialogMessage(HWND hDlg, UINT msg, WPARAM wParam, LPARAM lParam) {
	UNREFERENCED_PARAMETER(lParam);
	switch (msg) {
	case WM_INITDIALOG: {
		SetControlFont(GetDlgItem(hDlg, IDOK), m_hUIFont);
		return (INT_PTR)TRUE;
	}

	case WM_COMMAND:
		if (LOWORD(wParam) == IDOK || LOWORD(wParam) == IDCANCEL) {
			EndDialog(hDlg, LOWORD(wParam));
			return (INT_PTR)TRUE;
		}
		break;
	}

	return (INT_PTR)FALSE;
}

// 初始化控件
void MainWindow::InitControls() {
	m_isSyncing = false;

	// 初始化字体列表
	HWND hFontList = GetDlgItem(m_hDlg, IDC_LIST_FONT);
	EnumSystemFonts(hFontList);

	// 初始化字符集下拉框
	HWND hCharSetCombo = GetDlgItem(m_hDlg, IDC_COMBO_CHARSET);
	InitCharSetCombo(hCharSetCombo);

	// 编辑框初始化信息
	struct EditInitInfo {
		int id;
		LRESULT(*proc)(HWND, UINT, WPARAM, LPARAM);
		const wchar_t* initText;
		int limit;
	};

	const EditInitInfo edits[] = {
		{IDC_EDIT_UNICODECP, HexOrCharEditProc, L"!", 8},
		{IDC_EDIT_ACTUALCP, HexOnlyEditProc, L"0x000021", 0},
		{IDC_EDIT_STARTINGCHAR, HexOrCharEditProc, L"", 0},
		{IDC_EDIT_ENDINGCHAR, HexOrCharEditProc, L"", 0},
		{IDC_EDIT_FONTSIZE, nullptr, L"12", 3},
		{IDC_EDIT_XOFFSET, nullptr, L"0", 0},
		{IDC_EDIT_YOFFSET, nullptr, L"0", 0},
	};

	// 初始化编辑框
	for (const auto& edit : edits) {
		HWND hEdit = GetDlgItem(m_hDlg, edit.id);
		if (!hEdit) continue;

		SetControlFont(hEdit, m_hUIFont);
		if (edit.initText) SetWindowText(hEdit, edit.initText);
		if (edit.limit > 0) SendMessage(hEdit, EM_SETLIMITTEXT, edit.limit, 0);
		if (edit.proc) {
			SetWindowLongPtr(hEdit, GWLP_USERDATA, (LONG_PTR)GetWindowLongPtr(hEdit, GWLP_WNDPROC));
			SetWindowLongPtr(hEdit, GWLP_WNDPROC, (LONG_PTR)edit.proc);
		}
	}

	// 设置其他控件字体
	int hCtrl[] = { IDC_STATIC_WARNING, IDC_BUTTON_EXPORT, IDC_BUTTON_ABOUT, IDC_STATIC_STATUS, IDC_PROGRESS_EXPORT };
	for (int id : hCtrl) {
		SetControlFont(GetDlgItem(m_hDlg, id), m_hUIFont);
	}

	// 设置按钮和状态文本
	SetWindowText(GetDlgItem(m_hDlg, IDC_BUTTON_ABOUT), L"关于");
	SetWindowText(GetDlgItem(m_hDlg, IDC_STATIC_STATUS), L"就绪");

	// 初始化进度相关控件
	InitProgress();

	// 保存导出按钮原始文本
	HWND hExportBtn = GetDlgItem(m_hDlg, IDC_BUTTON_EXPORT);
	if (hExportBtn) {
		m_exportBtnOriginalText = GetStringFromEdit(IDC_BUTTON_EXPORT);
	}

	// 初始化字体信息
	m_logFont.lfHeight = -m_fontSize;
	wcscpy_s(m_logFont.lfFaceName, FONT_FACE_BUF_SIZE, L"宋体");
	m_logFont.lfCharSet = DEFAULT_CHARSET;
	m_logFont.lfQuality = PROOF_QUALITY;

	// 初始化其他设置
	UpdateHexEditLimits();
	UpdateCharRangeFromCharset();
	SyncCodePointEdits(false);
	GenerateDotMatrix(m_displayChars);
}

// 初始化UI字体
HFONT MainWindow::InitUIFont() {
	LOGFONT lf = { 0 };
	lf.lfHeight = -12;
	lf.lfWeight = FW_NORMAL;
	lf.lfCharSet = DEFAULT_CHARSET;
	lf.lfQuality = CLEARTYPE_QUALITY;
	lf.lfPitchAndFamily = DEFAULT_PITCH | FF_DONTCARE;
	wcscpy_s(lf.lfFaceName, FONT_FACE_BUF_SIZE, L"宋体");

	HFONT hFont = CreateFontIndirect(&lf);

	if (hFont) {
		HDC hdc = GetDC(nullptr);
		HFONT hOldFont = (HFONT)SelectObject(hdc, hFont);
		TEXTMETRIC tm;

		if (GetTextMetrics(hdc, &tm)) {
			SelectObject(hdc, hOldFont);
			ReleaseDC(nullptr, hdc);
			return hFont;
		}

		DeleteObject(hFont);
		SelectObject(hdc, hOldFont);
		ReleaseDC(nullptr, hdc);
	}

	return (HFONT)GetStockObject(DEFAULT_GUI_FONT);
}

// 枚举系统字体
void MainWindow::EnumSystemFonts(HWND hListBox) {
	SetControlFont(hListBox, m_hUIFont);
	HDC hdc = GetDC(hListBox);
	LOGFONT f = { 0 };
	EnumFontFamiliesEx(hdc, &f, FontEnumProc, (LPARAM)hListBox, 0);
	ReleaseDC(hListBox, hdc);
}

// 初始化字符集下拉框
void MainWindow::InitCharSetCombo(HWND hCombo) {
	SetControlFont(hCombo, m_hUIFont);
	for (const auto& range : m_charSetRanges) SendMessage(hCombo, CB_ADDSTRING, 0, (LPARAM)range.name);
	SendMessage(hCombo, CB_SETCURSEL, (WPARAM)CharSet::CS_UNICODE, 0);
}

// 设置控件字体
void MainWindow::SetControlFont(HWND hControl, HFONT hFont) {
	if (hControl && hFont) SendMessage(hControl, WM_SETFONT, (WPARAM)hFont, TRUE);
}

// 从字符集更新字符范围
void MainWindow::UpdateCharRangeFromCharset() {
	HWND hStartChar = GetDlgItem(m_hDlg, IDC_EDIT_STARTINGCHAR);
	HWND hEndChar = GetDlgItem(m_hDlg, IDC_EDIT_ENDINGCHAR);

	if (!hStartChar || !hEndChar) return;

	const auto& range = m_charSetRanges[(int)m_currentCharset];
	wchar_t startBuf[20], endBuf[20];
	swprintf_s(startBuf, L"0x%0*X", range.hexDigits, range.start);
	swprintf_s(endBuf, L"0x%0*X", range.hexDigits, range.end);

	SetWindowText(hStartChar, startBuf);
	SetWindowText(hEndChar, endBuf);
}

// 更新点阵数据
void MainWindow::UpdateDotMatrix() {
	if (m_isSyncing) return;

	wstring charStr = GetStringFromEdit(IDC_EDIT_UNICODECP);
	wchar_t chars[DISPLAY_CHARS_BUF_SIZE] = { 0 };
	wcscpy_s(chars, DISPLAY_CHARS_BUF_SIZE, charStr.c_str());
	HexStrToChar(charStr, m_displayChars);

	// 更新字体大小（确保在有效范围内）
	m_fontSize = GetIntFromEdit(IDC_EDIT_FONTSIZE, DEFAULT_FONT_SIZE);
	m_fontSize = clamp(m_fontSize, MIN_FONT_SIZE, MAX_FONT_SIZE);
	m_logFont.lfHeight = -m_fontSize;

	// 更新偏移量
	m_offsetX = GetIntFromEdit(IDC_EDIT_XOFFSET, 0);
	m_offsetY = GetIntFromEdit(IDC_EDIT_YOFFSET, 0);

	// 更新选中的字体
	HWND hListBox = GetDlgItem(m_hDlg, IDC_LIST_FONT);
	int selected = (int)SendMessage(hListBox, LB_GETCURSEL, 0, 0);

	if (selected != LB_ERR) {
		int len = (int)SendMessage(hListBox, LB_GETTEXTLEN, selected, 0) + 1;
		vector<wchar_t> fontName(len);
		SendMessage(hListBox, LB_GETTEXT, selected, (LPARAM)fontName.data());
		wcscpy_s(m_logFont.lfFaceName, FONT_FACE_BUF_SIZE, fontName.data());
		m_logFont.lfCharSet = DEFAULT_CHARSET;
	}

	// 更新状态栏信息
	uint32_t codePoint = CharsToUniCodePoint((uint16_t*)m_displayChars, nullptr);
	wstringstream codeStr;
	codeStr << L"U+" << hex << uppercase << setw(6) << setfill(L'0') << codePoint;
	wstring status = L"当前字符: " + wstring(m_displayChars) + L" " + codeStr.str() + L" " + m_logFont.lfFaceName + L" " + to_wstring(m_fontSize) + L"px";
	SetWindowText(GetDlgItem(m_hDlg, IDC_STATIC_STATUS), status.c_str());

	// 生成点阵数据并刷新显示
	try {
		GenerateDotMatrix(m_displayChars);
		InvalidateRect(m_hDlg, nullptr, TRUE);
	}
	catch (const exception& e) {
		string msgA = "生成字模失败: ";
		msgA += e.what();
		ShowWarningMessage(String2Wstring(msgA).c_str());
	}
	catch (...) {
		ShowWarningMessage(L"生成字模失败");
	}
}

// 更新十六进制编辑框限制
void MainWindow::UpdateHexEditLimits() {
	const int hexEditIDs[] = { IDC_EDIT_ACTUALCP, IDC_EDIT_STARTINGCHAR, IDC_EDIT_ENDINGCHAR };
	int maxLen = HEX_PREFIX_LEN + m_charSetRanges[(int)m_currentCharset].hexDigits;

	for (int id : hexEditIDs) {
		HWND hEdit = GetDlgItem(m_hDlg, id);
		if (hEdit) SendMessage(hEdit, EM_SETLIMITTEXT, maxLen, 0);
	}
}

// 同步编码编辑框
void MainWindow::SyncCodePointEdits(bool fromActualCP) {
	if (m_isSyncing) return;

	m_isSyncing = true;
	ClearWarning();

	try {
		if (fromActualCP)SyncFromActualCP();
		else SyncFromUnicodeCP();
	}
	catch (const exception& e) {
		string msgA = "同步失败: ";
		msgA += e.what();
		ShowWarningMessage(String2Wstring(msgA).c_str());
	}
	catch (...) {
		ShowWarningMessage(L"同步失败：无效输入");
	}

	m_isSyncing = false;
}

// 从实际编码同步到Unicode编码
void MainWindow::SyncFromActualCP() {
	HWND hUnicodeCP = GetDlgItem(m_hDlg, IDC_EDIT_UNICODECP);
	if (!hUnicodeCP) return;

	wstring actualStr = GetStringFromEdit(IDC_EDIT_ACTUALCP);
	uint32_t actualCode = StrToHex(actualStr);
	bool valid = true;
	uint32_t unicodeCode = 0;

	// 根据当前字符集进行编码转换
	if (m_currentCharset == CharSet::CS_GBK) {
		valid &= (GBKToUnicode(actualCode, unicodeCode) != 0);
	}
	else unicodeCode = actualCode;

	wchar_t unicodeChars[DISPLAY_CHARS_BUF_SIZE] = { 0 };
	valid &= (UniCodePointToChars(unicodeCode, unicodeChars) != 0);
	if (!valid) throw invalid_argument("字符不在范围内");

	SetWindowText(hUnicodeCP, unicodeChars);
}

// 从Unicode编码同步到实际编码
void MainWindow::SyncFromUnicodeCP() {
	HWND hActualCP = GetDlgItem(m_hDlg, IDC_EDIT_ACTUALCP);
	if (!hActualCP) return;

	wstring unicodeStr = GetStringFromEdit(IDC_EDIT_UNICODECP);
	uint32_t unicodeCode = 0;

	// 解析Unicode编码
	if (unicodeStr.size() >= HEX_PREFIX_LEN && unicodeStr[0] == L'0' && (unicodeStr[1] == L'x' || unicodeStr[1] == L'X')) {
		unicodeCode = StrToHex(unicodeStr);
	}
	else unicodeCode = CharsToUniCodePoint((uint16_t*)unicodeStr.c_str());

	wstringstream actualStr;
	const auto& range = m_charSetRanges[(int)m_currentCharset];

	// 根据当前字符集进行编码转换
	if (m_currentCharset == CharSet::CS_GBK) {
		uint16_t gbkCode = 0;
		size_t len = UnicodeToGBK(unicodeCode, gbkCode);

		if (!len) throw invalid_argument("字符不在范围内");

		uint8_t gbkBuf[2] = { 0 };
		GBKCodePointToChars(gbkCode, gbkBuf);
		uint32_t gbCode = (len != 1) ? ((uint32_t)gbkBuf[0] << 8 | gbkBuf[1]) : gbkBuf[1];
		actualStr << L"0x" << hex << uppercase << setw(range.hexDigits) << setfill(L'0') << gbCode;
	}
	else actualStr << L"0x" << hex << uppercase << setw(range.hexDigits) << setfill(L'0') << unicodeCode;

	SetWindowText(hActualCP, actualStr.str().c_str());
}

// 生成点阵
void MainWindow::GenerateDotMatrix(const wchar_t* chars) {
	GenerateDotMatrixForExport(
		chars,
		m_logFont.lfFaceName,
		m_fontSize,
		m_currentDotMatrix
	);
}

// 点阵生成函数
void MainWindow::GenerateDotMatrixForExport(const wchar_t* chars, const wchar_t* fontName,
	int fontSize, std::vector<uint8_t>& dotMatrix) {
	dotMatrix.clear();

	if (!chars || !fontName || fontSize <= 0) throw std::invalid_argument("无效的输入参数");

	// 计算点阵尺寸
	const int bytesPerLine = (fontSize + 7) / 8;
	const int totalBytes = bytesPerLine * fontSize;

	if (bytesPerLine <= 0 || totalBytes <= 0) throw std::invalid_argument("无效的字体大小");

	dotMatrix.resize(totalBytes, 0);

	// GDI资源管理
	HDC hdc = GetDC(nullptr);
	if (!hdc) throw std::runtime_error("无法获取设备上下文");

	HDC memDC = CreateCompatibleDC(hdc);
	if (!memDC) {
		ReleaseDC(nullptr, hdc);
		throw std::runtime_error("无法创建内存DC");
	}

	// 创建字体（使用传入的字体参数）
	LOGFONT lf = { 0 };
	lf.lfHeight = -fontSize;
	lf.lfWeight = FW_NORMAL;
	lf.lfCharSet = DEFAULT_CHARSET;
	lf.lfQuality = PROOF_QUALITY;
	lf.lfPitchAndFamily = DEFAULT_PITCH | FF_DONTCARE;
	wcsncpy_s(lf.lfFaceName, LF_FACESIZE, fontName, _TRUNCATE);

	HFONT hFont = CreateFontIndirect(&lf);
	if (!hFont) {
		DeleteDC(memDC);
		ReleaseDC(nullptr, hdc);
		throw std::runtime_error("无法创建指定字体");
	}

	HFONT hOldFont = (HFONT)SelectObject(memDC, hFont);
	HBITMAP hBmp = CreateCompatibleBitmap(hdc, fontSize, fontSize);
	if (!hBmp) {
		SelectObject(memDC, hOldFont);
		DeleteObject(hFont);
		DeleteDC(memDC);
		ReleaseDC(nullptr, hdc);
		throw std::runtime_error("无法创建位图");
	}

	HBITMAP hOldBmp = (HBITMAP)SelectObject(memDC, hBmp);

	// 配置DC并绘制字符
	SetMapMode(memDC, MM_TEXT);
	SetTextColor(memDC, RGB(255, 255, 255));
	SetBkColor(memDC, RGB(0, 0, 0));
	SetBkMode(memDC, OPAQUE);

	RECT bgRect = { 0, 0, fontSize, fontSize };
	FillRect(memDC, &bgRect, (HBRUSH)GetStockObject(BLACK_BRUSH));

	RECT textRect = { m_offsetX, m_offsetY, fontSize + m_offsetX, fontSize + m_offsetY };
	const int charLength = (chars[1] != 0) ? 2 : 1;
	DrawText(memDC, chars, charLength, &textRect,
		DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

	// 获取位图数据并生成点阵
	std::vector<BYTE> bits(fontSize * fontSize * 4);
	BITMAPINFO bmi = { 0 };
	bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	bmi.bmiHeader.biWidth = fontSize;
	bmi.bmiHeader.biHeight = -fontSize;
	bmi.bmiHeader.biPlanes = 1;
	bmi.bmiHeader.biBitCount = 32;
	bmi.bmiHeader.biCompression = BI_RGB;

	if (!GetDIBits(memDC, hBmp, 0, fontSize, bits.data(), &bmi, DIB_RGB_COLORS)) {
		throw std::runtime_error("无法获取位图数据");
	}

	// 处理像素数据
	for (int y = 0; y < fontSize; ++y) {
		for (int x = 0; x < fontSize; ++x) {
			const int pixelIndex = (y * fontSize + x) * 4;
			if (pixelIndex < 0 || pixelIndex >= static_cast<int>(bits.size())) continue;

			const int brightness = (bits[pixelIndex] + bits[pixelIndex + 1] + bits[pixelIndex + 2]) / 3;
			if (brightness > 128) {
				const int byteIndex = y * bytesPerLine + (x / 8);
				const int bitPos = 7 - (x % 8);
				if (byteIndex >= 0 && byteIndex < static_cast<int>(dotMatrix.size())) {
					dotMatrix[byteIndex] |= (1 << bitPos);
				}
			}
		}
	}

	// 释放GDI资源
	SelectObject(memDC, hOldBmp);
	DeleteObject(hBmp);
	SelectObject(memDC, hOldFont);
	DeleteObject(hFont);
	DeleteDC(memDC);
	ReleaseDC(nullptr, hdc);
}

// 绘制点阵
void MainWindow::DrawDotMatrix(HDC hdc, int x, int y) {
	if (m_currentDotMatrix.empty() || m_fontSize <= 0) return;

	const int bytesPerLine = (m_fontSize + 7) / 8;
	const int scaleX = FIXED_FRAME_WIDTH / m_fontSize;
	const int scaleY = FIXED_FRAME_HEIGHT / m_fontSize;
	const int scaleFactor = min(scaleX, scaleY);
	const int scale = max(scaleFactor, 1);  // 确保至少为1
	const int actualWidth = m_fontSize * scale;
	const int actualHeight = m_fontSize * scale;
	const int offsetX = (FIXED_FRAME_WIDTH - actualWidth) / 2;  // 居中偏移
	const int offsetY = (FIXED_FRAME_HEIGHT - actualHeight) / 2;

	// 绘制边框
	HBRUSH hGrayBrush = (HBRUSH)GetStockObject(WHITE_BRUSH);
	HBRUSH hOldBrush = (HBRUSH)SelectObject(hdc, hGrayBrush);
	Rectangle(hdc, x - 1, y - 1, x + FIXED_FRAME_WIDTH + 1, y + FIXED_FRAME_HEIGHT + 1);
	SelectObject(hdc, hOldBrush);

	// 绘制点阵
	HBRUSH hBlackBrush = (HBRUSH)GetStockObject(BLACK_BRUSH);
	hOldBrush = (HBRUSH)SelectObject(hdc, hBlackBrush);

	for (int row = 0; row < m_fontSize; ++row) {
		for (int col = 0; col < m_fontSize; ++col) {
			const int byteIndex = row * bytesPerLine + (col / 8);

			if (byteIndex < 0 || byteIndex >= static_cast<int>(m_currentDotMatrix.size())) {
				continue;
			}

			const int bitPos = 7 - (col % 8);

			if (m_currentDotMatrix[byteIndex] & (1 << bitPos)) {
				// 计算绘制位置
				const int drawX = x + offsetX + col * scale;
				const int drawY = y + offsetY + row * scale;
				Rectangle(hdc, drawX, drawY, drawX + scale - 1, drawY + scale - 1);
			}
		}
	}

	SelectObject(hdc, hOldBrush);
}

bool MainWindow::InitProgress()
{
	m_exportProgress = 0;
	HWND hProgress = GetDlgItem(m_hDlg, IDC_PROGRESS_EXPORT);
	HWND hProgressText = GetDlgItem(m_hDlg, IDC_STATIC_PROGRESS);
	if (hProgress) {
		SendMessage(hProgress, PBM_SETRANGE, 0, MAKELPARAM(0, 100)); // 百分比范围
		SendMessage(hProgress, PBM_SETPOS, 0, 0);
	}
	if (hProgressText) SetWindowText(hProgressText, L"0.00%");
	return true;
}

bool MainWindow::UpdateProgress(double percentage)
{
	HWND hProgress = GetDlgItem(m_hDlg, IDC_PROGRESS_EXPORT);
	HWND hProgressText = GetDlgItem(m_hDlg, IDC_STATIC_PROGRESS);
	if (hProgress && hProgressText) {
		SendMessage(hProgress, PBM_SETPOS, (int)percentage, 0);
		wchar_t progressStr[32];
		swprintf_s(progressStr, L"%.2f%%", percentage);
		SetWindowText(hProgressText, progressStr);
	}
	return true;
}

void MainWindow::ExportDMF() { // 检查是否已有导出线程在运行 
	// 初始化文件对话框
	OPENFILENAME ofn = { 0 };
	WCHAR szFileName[MAX_PATH] = { 0 };
	ofn.lStructSize = sizeof(OPENFILENAME);
	ofn.hwndOwner = m_hDlg;
	ofn.lpstrFilter = L"DMF 基本字模文件 (.dmf)\0*.dmf\0"
		L"DMFX 字模文件 (.dmfx)\0*.dmfx\0";// 带文件头的字模文件，暂未实现
	ofn.lpstrFile = szFileName;
	ofn.nMaxFile = MAX_PATH;
	ofn.Flags = OFN_EXPLORER | OFN_OVERWRITEPROMPT | OFN_HIDEREADONLY;
	ofn.lpstrDefExt = L"dmf";
	ofn.lpstrTitle = L"导出字模文件"; // 添加对话框标题

	// 显示文件选择对话框
	if (!GetSaveFileName(&ofn)) {
		DWORD err = CommDlgExtendedError();
		if (err != ERROR_SUCCESS && err != ERROR_CANCELLED) {
			ShowWarningMessage(L"文件选择失败！");
		}
		return;
	}

	// 验证字符范围
	std::wstring startStr = GetStringFromEdit(IDC_EDIT_STARTINGCHAR);
	std::wstring endStr = GetStringFromEdit(IDC_EDIT_ENDINGCHAR);
	wchar_t startChars[DISPLAY_CHARS_BUF_SIZE] = { 0 },
		endChars[DISPLAY_CHARS_BUF_SIZE] = { 0 };
	HexStrToChar(startStr, startChars);
	HexStrToChar(endStr, endChars);
	m_exportStartCode = CharsToUniCodePoint((uint16_t*)startChars, nullptr);
	m_exportEndCode = CharsToUniCodePoint((uint16_t*)endChars, nullptr);
	if (m_exportStartCode > m_exportEndCode) {
		ShowWarningMessage(L"无效的字符范围");
		return;
	}
	uint32_t totalCount = m_exportEndCode - m_exportStartCode + 1; // 包含首尾

	// 保存文件名并初始化进度控件
	m_exportFileName = szFileName;
	m_bExportCancel = false;
	InitProgress();

	// 保存原始按钮文本并更改按钮状态
	HWND hExportBtn = GetDlgItem(m_hDlg, IDC_BUTTON_EXPORT);
	if (hExportBtn) {
		if (m_exportBtnOriginalText.empty()) {
			m_exportBtnOriginalText = GetStringFromEdit(IDC_BUTTON_EXPORT);
		}
		SetWindowText(hExportBtn, L"取消/Cancel");
	}

	// 创建导出线程
	m_hExportThread = CreateThread(nullptr, 0, ExportThreadProc, this, 0, nullptr);
	if (!m_hExportThread) {
		ShowWarningMessage(L"无法创建导出线程！");
		CloseExportThread(); // 恢复界面状态
	}
	else ClearWarning();
}

// 导出线程函数
DWORD WINAPI MainWindow::ExportThreadProc(LPVOID lpParam) {
	MainWindow* pThis = static_cast<MainWindow*>(lpParam);
	if (pThis)pThis->DoExport();
	return 0;
}

// 执行导出操作
void MainWindow::DoExport() {
	const wstring fileName = m_exportFileName;
	const uint32_t startCode = m_exportStartCode;
	const uint32_t endCode = m_exportEndCode;
	const int fontSize = m_fontSize;
	const CharSet charset = m_currentCharset;
	const LOGFONT logFont = m_logFont;
	const uint32_t totalCount = endCode - startCode;
	int successCount = 0;
	m_exportProgress = 0;
	wstring lastError;

	// 打开文件
	ofstream file(fileName, ios::binary);
	if (!file.is_open()) {
		PostMessage(m_hDlg, WM_EXPORT_ERROR, 0, (LPARAM)L"无法创建文件！");
		return;
	}

	const auto& range = m_charSetRanges[(int)charset];

	// 准备字体名称
	wchar_t fontName[LF_FACESIZE] = { 0 };
	wcsncpy_s(fontName, LF_FACESIZE, logFont.lfFaceName, _TRUNCATE);

	// 计算进度更新间隔
	const uint32_t updateInterval = totalCount / 1024 + 1;
	wchar_t currentChars[DISPLAY_CHARS_BUF_SIZE] = { 0 };

	// 遍历编码范围，生成并导出点阵数据
	for (uint32_t code = startCode; code <= endCode && !m_bExportCancel; ++code) {
		try {
			uint32_t unicodeCode = 0;

			// 转换为Unicode编码
			if (charset == CharSet::CS_GBK) {
				if (!GBKToUnicode(code, unicodeCode));//throw
			}
			else unicodeCode = code;
			if (!UniCodePointToChars(unicodeCode, currentChars));//throw

			// 生成点阵数据
			vector<uint8_t> dotMatrix;
			GenerateDotMatrixForExport(currentChars, fontName, fontSize, dotMatrix);

			file.write(reinterpret_cast<const char*>(dotMatrix.data()), dotMatrix.size());
			successCount++;
		}
		catch (const exception& e) {
			wstringstream errMsg;
			errMsg << L"编码 0x" << hex << code << L" 处理失败: " << String2Wstring(e.what());
			lastError = errMsg.str();
		}
		catch (...) {
			wstringstream errMsg;
			errMsg << L"编码 0x" << hex << code << L" 处理时发生未知错误";
			lastError = errMsg.str();
		}

		// 更新进度
		m_exportProgress = code - startCode;
		if ((m_exportProgress % updateInterval == 0) || code == endCode) {
			PostMessage(m_hDlg, WM_UPDATE_PROGRESS, 0, 0);
		}
	}

	file.close();

	// 处理导出结果
	if (m_bExportCancel) {
		PostMessage(m_hDlg, WM_EXPORT_CANCELLED, 0, 0);
		return;
	}

	if (!lastError.empty()) PostMessage(m_hDlg, WM_EXPORT_ERROR, 0, (LPARAM)_wcsdup(lastError.c_str()));
	else  PostMessage(m_hDlg, WM_EXPORT_COMPLETED, successCount, 0);

}

// 关闭导出线程
void MainWindow::CloseExportThread() {
	if (m_hExportThread) {
		WaitForSingleObject(m_hExportThread, 5000);
		CloseHandle(m_hExportThread);
		m_hExportThread = nullptr;
	}

	// 恢复导出按钮原始文本
	HWND hExportBtn = GetDlgItem(m_hDlg, IDC_BUTTON_EXPORT);
	if (hExportBtn && !m_exportBtnOriginalText.empty()) {
		SetWindowText(hExportBtn, m_exportBtnOriginalText.c_str());
	}
}

// 从编辑框获取字符串
wstring MainWindow::GetStringFromEdit(int nID) {
	HWND hEdit = GetDlgItem(m_hDlg, nID);
	if (!hEdit) return L"";
	int len = GetWindowTextLength(hEdit);
	if (len <= 0) return L"";

	vector<wchar_t> buffer(len + 1);
	GetWindowText(hEdit, buffer.data(), len + 1);
	return wstring(buffer.data(), len);
}

// 从编辑框获取整数
int MainWindow::GetIntFromEdit(int nID, int defaultValue) {
	wstring text = GetStringFromEdit(nID);
	if (text.empty()) return defaultValue;

	try {
		return stoi(text);
	}
	catch (...) {
		return defaultValue;
	}
}

// 显示警告消息
void MainWindow::ShowWarningMessage(const wchar_t* msg) {
	HWND hWarning = GetDlgItem(m_hDlg, IDC_STATIC_WARNING);
	if (hWarning && msg) SetWindowText(hWarning, msg);
}

// 清除警告
void MainWindow::ClearWarning() {
	ShowWarningMessage(L"");
}

// 字符串转宽字符串
wstring MainWindow::String2Wstring(string str) {
	wstring res;
	int len = MultiByteToWideChar(CP_ACP, 0, str.c_str(), (int)str.size(), nullptr, 0);
	if (len < 0) return res;
	wchar_t* buffer = new wchar_t[len + 1];
	if (buffer == nullptr) return res;
	MultiByteToWideChar(CP_ACP, 0, str.c_str(), (int)str.size(), buffer, len);
	buffer[len] = '\0';
	res.append(buffer);
	delete[] buffer;
	return res;
}

// 十六进制编辑框通用验证
LRESULT MainWindow::HexEditCommonValidation(HWND hWnd, WPARAM wParam, const wstring& currentText, bool isHexOnly) {
	const auto& range = m_charSetRanges[(int)m_currentCharset];
	bool isHexMode = (currentText.size() >= HEX_PREFIX_LEN && currentText[0] == L'0' && (currentText[1] == L'x' || currentText[1] == L'X'));

	// 验证十六进制前缀
	if (isHexOnly && currentText.size() < HEX_PREFIX_LEN) {
		if ((currentText.empty() && wParam != L'0') ||
			(currentText.size() == 1 && currentText[0] == L'0' && !(wParam == L'x' || wParam == L'X'))) {
			MessageBeep(0);
			return 0;
		}
	}

	// 验证长度限制
	int maxLength = isHexMode ? (HEX_PREFIX_LEN + range.hexDigits) : (isHexOnly ? HEX_PREFIX_LEN + range.hexDigits : 2);
	if (currentText.size() >= (size_t)maxLength) {
		MessageBeep(0);
		return 0;
	}

	// 验证十六进制字符
	if (isHexMode || (isHexOnly && currentText.size() >= HEX_PREFIX_LEN)) {
		if (!IsHexChar((WCHAR)wParam)) {
			MessageBeep(0);
			return 0;
		}
	}

	return -1;
}