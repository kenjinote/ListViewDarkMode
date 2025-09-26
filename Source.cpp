#define UNICODE
#define _UNICODE

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00 // Windows 10 以上を想定
#endif

#include <windows.h>
#include <commctrl.h>
#include <uxtheme.h>
#include <dwmapi.h>

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "uxtheme.lib")
#pragma comment(lib, "dwmapi.lib")

#pragma comment(linker,"\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

// --- ダークモード用 非公開APIの定義 ---
enum class PreferredAppMode { Default, AllowDark, ForceDark, ForceLight, Max };
using fnSetPreferredAppMode = PreferredAppMode(WINAPI*)(PreferredAppMode appMode); // Ordinal 135
using fnAllowDarkModeForWindow = bool(WINAPI*)(HWND hWnd, bool allow);          // Ordinal 137
using fnFlushMenuThemes = void(WINAPI*)();                                    // Ordinal 138

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif

// --- グローバル変数 ---
static HWND g_hListView = NULL;
static HWND g_hHeader = NULL;
#define IDC_LISTVIEW 101

// --- 関数のプロトタイプ宣言 ---
LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
bool IsDarkMode();
void UpdateTheme(HWND hWnd);

// 非公開APIの関数ポインタ
fnSetPreferredAppMode pfnSetPreferredAppMode = nullptr;
fnAllowDarkModeForWindow pfnAllowDarkModeForWindow = nullptr;
fnFlushMenuThemes pfnFlushMenuThemes = nullptr;

// ヘッダー用サブクラスプロシージャ（追加）
LRESULT CALLBACK HeaderSubclassProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam,
    UINT_PTR uIdSubclass, DWORD_PTR dwRefData) {
    switch (uMsg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hWnd, &ps);

        // 色は IsDarkMode() を参照
        bool dark = IsDarkMode();
        COLORREF bg = dark ? RGB(0x2B, 0x2B, 0x2B) : GetSysColor(COLOR_BTNFACE);
        COLORREF text = dark ? RGB(0xFF, 0xFF, 0xFF) : GetSysColor(COLOR_BTNTEXT);
        COLORREF sep = dark ? RGB(0x40, 0x40, 0x40) : RGB(0xC0, 0xC0, 0xC0);

        RECT rcClient;
        GetClientRect(hWnd, &rcClient);
        HBRUSH hbr = CreateSolidBrush(bg);
        FillRect(hdc, &rcClient, hbr);
        DeleteObject(hbr);

        // ヘッダ項目数
        int count = Header_GetItemCount(hWnd);

        // ヘッダのフォントを取得（存在しなければ親ウィンドウのフォントを使う）
        HFONT hFont = (HFONT)SendMessage(hWnd, WM_GETFONT, 0, 0);
        if (!hFont) hFont = (HFONT)SendMessage(GetParent(hWnd), WM_GETFONT, 0, 0);
        HFONT hOldFont = (HFONT)SelectObject(hdc, hFont ? hFont : (HFONT)GetStockObject(DEFAULT_GUI_FONT));

        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, text);

        for (int i = 0; i < count; ++i) {
            RECT rcItem;
            Header_GetItemRect(hWnd, i, &rcItem);

            // テキスト取得
            wchar_t szText[256] = {};
            HDITEMW hdi = {};
            hdi.mask = HDI_TEXT;
            hdi.pszText = szText;
            hdi.cchTextMax = _countof(szText);
            Header_GetItem(hWnd, i, &hdi);

            RECT rcText = rcItem;
            rcText.left += 8;
            rcText.right -= 8;
            DrawTextW(hdc, szText, -1, &rcText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

            // 区切り線
            if (i < count - 1) {
                HPEN hPen = CreatePen(PS_SOLID, 1, sep);
                HPEN hOldPen = (HPEN)SelectObject(hdc, hPen);
                MoveToEx(hdc, rcItem.right - 1, rcItem.top + 3, NULL);
                LineTo(hdc, rcItem.right - 1, rcItem.bottom - 3);
                SelectObject(hdc, hOldPen);
                DeleteObject(hPen);
            }
        }

        SelectObject(hdc, hOldFont);
        EndPaint(hWnd, &ps);
        return 0;
    }
    case WM_NCDESTROY:
        RemoveWindowSubclass(hWnd, HeaderSubclassProc, uIdSubclass);
        break;
    }
    return DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

// --- 初期化関数 ---
void InitializeDarkMode() {
    HMODULE hUxtheme = LoadLibraryExW(L"uxtheme.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (hUxtheme) {
        pfnSetPreferredAppMode = reinterpret_cast<fnSetPreferredAppMode>(GetProcAddress(hUxtheme, MAKEINTRESOURCEA(135)));
        pfnAllowDarkModeForWindow = reinterpret_cast<fnAllowDarkModeForWindow>(GetProcAddress(hUxtheme, MAKEINTRESOURCEA(137)));
        pfnFlushMenuThemes = reinterpret_cast<fnFlushMenuThemes>(GetProcAddress(hUxtheme, MAKEINTRESOURCEA(138)));
    }
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int nCmdShow) {
    InitializeDarkMode();

    if (pfnSetPreferredAppMode) {
        pfnSetPreferredAppMode(PreferredAppMode::AllowDark);
    }
    if (pfnFlushMenuThemes) {
        pfnFlushMenuThemes();
    }

    INITCOMMONCONTROLSEX icex = { sizeof(INITCOMMONCONTROLSEX), ICC_LISTVIEW_CLASSES };
    InitCommonControlsEx(&icex);

    const wchar_t CLASS_NAME[] = L"ListView DarkMode Sample";
    WNDCLASSW wc = {};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = CLASS_NAME;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = CreateSolidBrush(RGB(0x20, 0x20, 0x20));
    RegisterClassW(&wc);

    HWND hWnd = CreateWindowExW(0, CLASS_NAME, L"ListView DarkMode Sample (Fixed)", WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, 800, 600,
        NULL, NULL, hInstance, NULL);

    if (hWnd == NULL) return 0;

    UpdateTheme(hWnd);

    ShowWindow(hWnd, nCmdShow);
    UpdateWindow(hWnd);

    MSG msg = {};
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return 0;
}

LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE: {
        g_hListView = CreateWindowExW(0, WC_LISTVIEWW, L"",
            WS_CHILD | WS_VISIBLE | LVS_REPORT,
            0, 0, 0, 0, hWnd, (HMENU)IDC_LISTVIEW, (HINSTANCE)GetWindowLongPtr(hWnd, GWLP_HINSTANCE), NULL);

        ListView_SetExtendedListViewStyle(g_hListView, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
        g_hHeader = ListView_GetHeader(g_hListView);

        // ヘッダーをサブクラス化して自前描画（ダークモード対応）
        if (g_hHeader) {
            SetWindowSubclass(g_hHeader, HeaderSubclassProc, 0, 0);
        }

        LVCOLUMNW lvc = { LVCF_TEXT | LVCF_WIDTH };
        lvc.cx = 200;
        lvc.pszText = (LPWSTR)L"項目";
        ListView_InsertColumn(g_hListView, 0, &lvc);
        lvc.cx = 500;
        lvc.pszText = (LPWSTR)L"値";
        ListView_InsertColumn(g_hListView, 1, &lvc);

        for (int i = 0; i < 50; i++) {
            wchar_t buffer1[64], buffer2[256];
            wsprintf(buffer1, L"アイテム %d-1", i + 1);
            wsprintf(buffer2, L"これはアイテム %d の詳細な値です。", i + 1);
            LVITEMW lvi = { LVIF_TEXT, i, 0, 0, 0, buffer1 };
            ListView_InsertItem(g_hListView, &lvi);
            ListView_SetItemText(g_hListView, i, 1, buffer2);
        }
        break;
    }
    case WM_SIZE: {
        if (g_hListView) {
            RECT rc;
            GetClientRect(hWnd, &rc);
            MoveWindow(g_hListView, 0, 0, rc.right, rc.bottom, TRUE);
        }
        break;
    }
    case WM_SETTINGCHANGE: {
        if (lParam != 0 && wcscmp((LPCWSTR)lParam, L"ImmersiveColorSet") == 0) {
            UpdateTheme(hWnd);
        }
        break;
    }
    case WM_DESTROY: {
        PostQuitMessage(0);
        break;
    }
    default:
        return DefWindowProc(hWnd, msg, wParam, lParam);
    }
    return 0;
}

bool IsDarkMode() {
    HKEY hKey;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
        DWORD dwValue = 1;
        DWORD dwSize = sizeof(dwValue);
        if (RegQueryValueExW(hKey, L"AppsUseLightTheme", NULL, NULL, (LPBYTE)&dwValue, &dwSize) == ERROR_SUCCESS) {
            RegCloseKey(hKey);
            return (dwValue == 0);
        }
        RegCloseKey(hKey);
    }
    return false;
}

void UpdateTheme(HWND hWnd) {
    bool useDarkMode = IsDarkMode();
    if (pfnAllowDarkModeForWindow) {
        pfnAllowDarkModeForWindow(hWnd, useDarkMode);
    }

    BOOL darkModeAttr = useDarkMode;
    DwmSetWindowAttribute(hWnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &darkModeAttr, sizeof(darkModeAttr));

    if (g_hListView) {
        // ListView のテーマ（スクロールバー含む）を OS に任せる
        SetWindowTheme(g_hListView, useDarkMode ? L"DarkMode_Explorer" : L"Explorer", NULL);

        ListView_SetBkColor(g_hListView, useDarkMode ? RGB(0x20, 0x20, 0x20) : GetSysColor(COLOR_WINDOW));
        ListView_SetTextColor(g_hListView, useDarkMode ? RGB(0xFF, 0xFF, 0xFF) : GetSysColor(COLOR_WINDOWTEXT));
        ListView_SetTextBkColor(g_hListView, useDarkMode ? RGB(0x20, 0x20, 0x20) : GetSysColor(COLOR_WINDOW));
    }

    if (g_hHeader) {
        // ヘッダーはサブクラスで自前描画するため、テーマを空にして OS の描画を抑制しておく（安定的に自前描画したい場合）
        SetWindowTheme(g_hHeader, L"", L"");
        InvalidateRect(g_hHeader, NULL, TRUE);
    }

    RedrawWindow(hWnd, NULL, NULL, RDW_ERASE | RDW_INVALIDATE | RDW_FRAME | RDW_ALLCHILDREN);
}
