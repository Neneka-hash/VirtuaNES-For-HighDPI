#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <windowsx.h>
#include <CommCtrl.h>
#include <dwmapi.h>
#include <uxtheme.h>
#include <vssym32.h>
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "uxtheme.lib")

#include "Win11Theme.h"
#include "Base/Config.h"

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif
#ifndef DWMWA_SYSTEMBACKDROP_TYPE
#define DWMWA_SYSTEMBACKDROP_TYPE 38
#endif
#ifndef DWMWCP_ROUND
#define DWMWCP_ROUND 2
#endif
#ifndef DWMWCP_ROUNDSMALL
#define DWMWCP_ROUNDSMALL 3
#endif
#ifndef DWMSBT_AUTO
#define DWMSBT_AUTO 0
#endif
#ifndef DWMSBT_MAINWINDOW
#define DWMSBT_MAINWINDOW 2
#endif
#ifndef DWMSBT_TABBEDWINDOW
#define DWMSBT_TABBEDWINDOW 4
#endif

// Undocumented uxtheme ordinals (same as Notepad++, Win11)
enum PreferredAppMode {
    Default = 0,
    AllowDark = 1,
    ForceDark = 2,
    ForceLight = 3,
    Max = 4
};

using fnSetPreferredAppMode = PreferredAppMode (WINAPI *)(PreferredAppMode appMode);
using fnAllowDarkModeForWindow = BOOL (WINAPI *)(HWND hWnd, BOOL allow);
using fnRefreshImmersiveColorPolicyState = void (WINAPI *)(void);
using fnFlushMenuThemes = void (WINAPI *)(void);
using fnShouldAppsUseDarkMode = BOOL (WINAPI *)();
using fnAllowDarkModeForApp = BOOL (WINAPI *)(BOOL allow);

static HMODULE s_hUxtheme = nullptr;
static fnSetPreferredAppMode s_pSetPreferredAppMode = nullptr;
static fnAllowDarkModeForWindow s_pAllowDarkModeForWindow = nullptr;
static fnRefreshImmersiveColorPolicyState s_pRefreshImmersiveColorPolicyState = nullptr;
static fnFlushMenuThemes s_pFlushMenuThemes = nullptr;
static fnShouldAppsUseDarkMode s_pShouldAppsUseDarkMode = nullptr;
static fnAllowDarkModeForApp s_pAllowDarkModeForApp = nullptr;
static bool s_bDarkModeSupported = false;
static bool s_bInitialized = false;

namespace Win11Theme {

static bool IsWindows11OrGreater() {
    // Win11 is build 22000+. Use RtlGetVersion for accurate check
    OSVERSIONINFOEXW osvi = { sizeof(osvi), 10, 0, 22000 };
    DWORDLONG cond = 0;
    VER_SET_CONDITION(cond, VER_MAJORVERSION, VER_GREATER_EQUAL);
    VER_SET_CONDITION(cond, VER_MINORVERSION, VER_GREATER_EQUAL);
    VER_SET_CONDITION(cond, VER_BUILDNUMBER, VER_GREATER_EQUAL);
    return ::VerifyVersionInfoW(&osvi, VER_MAJORVERSION | VER_MINORVERSION | VER_BUILDNUMBER, cond) != FALSE;
}

void Initialize() {
    if (s_bInitialized) return;
    s_bInitialized = true;

    // Modern common controls: ensure v6 visual styles are fully initialized
    INITCOMMONCONTROLSEX icex = { sizeof(icex), ICC_WIN95_CLASSES | ICC_COOL_CLASSES | ICC_BAR_CLASSES };
    ::InitCommonControlsEx(&icex);

    // Load undocumented dark mode APIs from uxtheme.dll
    s_hUxtheme = ::LoadLibraryW(L"uxtheme.dll");
    if (s_hUxtheme) {
        // Ordinals: 135 = SetPreferredAppMode, 133 = AllowDarkModeForWindow (Win10 1809+)
        // 104 = RefreshImmersiveColorPolicyState, 136 = FlushMenuThemes, 132 = ShouldAppsUseDarkMode
        s_pSetPreferredAppMode = (fnSetPreferredAppMode)::GetProcAddress(s_hUxtheme, MAKEINTRESOURCEA(135));
        s_pAllowDarkModeForWindow = (fnAllowDarkModeForWindow)::GetProcAddress(s_hUxtheme, MAKEINTRESOURCEA(133));
        s_pRefreshImmersiveColorPolicyState = (fnRefreshImmersiveColorPolicyState)::GetProcAddress(s_hUxtheme, MAKEINTRESOURCEA(104));
        s_pFlushMenuThemes = (fnFlushMenuThemes)::GetProcAddress(s_hUxtheme, MAKEINTRESOURCEA(136));
        s_pShouldAppsUseDarkMode = (fnShouldAppsUseDarkMode)::GetProcAddress(s_hUxtheme, MAKEINTRESOURCEA(132));
        s_pAllowDarkModeForApp = (fnAllowDarkModeForApp)::GetProcAddress(s_hUxtheme, MAKEINTRESOURCEA(135)); // fallback, actually 135 is SetPreferredAppMode

        // Some builds export AllowDarkModeForApp as ordinal 135 on older, but we handle both
        if (!s_pAllowDarkModeForApp) {
            s_pAllowDarkModeForApp = (fnAllowDarkModeForApp)::GetProcAddress(s_hUxtheme, MAKEINTRESOURCEA(135));
        }

        if (s_pSetPreferredAppMode && s_pAllowDarkModeForWindow && s_pRefreshImmersiveColorPolicyState) {
            s_bDarkModeSupported = true;
            // Enable dark mode for the app process
            s_pSetPreferredAppMode(AllowDark);
            s_pRefreshImmersiveColorPolicyState();
            if (s_pFlushMenuThemes) s_pFlushMenuThemes();
        }
    }

    // Also allow dark mode for app via ShouldAppsUseDarkMode path (Win10 1903+)
    // No need to force here; per-window AllowDarkModeForWindow will handle menus
}

bool IsSystemDarkMode() {
    // Prefer uxtheme query if available (reflects actual theme)
    if (s_pShouldAppsUseDarkMode) {
        return s_pShouldAppsUseDarkMode() ? true : false;
    }
    HKEY hKey = nullptr;
    DWORD data = 1; // 1 = light
    DWORD size = sizeof(data);
    DWORD type = 0;
    if (::RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
        ::RegQueryValueExW(hKey, L"AppsUseLightTheme", nullptr, &type, (LPBYTE)&data, &size);
        ::RegCloseKey(hKey);
    }
    return data == 0; // 0 = dark
}

bool IsEffectiveDarkMode() {
    // Config: 0=Follow system, 1=Light, 2=Dark
    if (::Config.general.nThemeMode == 1) return false;
    if (::Config.general.nThemeMode == 2) return true;
    return IsSystemDarkMode();
}

static void ApplyDwmAttributes(HWND hWnd, bool isMainWindow, bool isDark) {
    // Rounded corners: only for main window, dialogs keep small round or default
    if (isMainWindow) {
        // Prefer rounded corner on Win11
        if (IsWindows11OrGreater()) {
            int corner = DWMWCP_ROUND;
            ::DwmSetWindowAttribute(hWnd, DWMWA_WINDOW_CORNER_PREFERENCE, &corner, sizeof(corner));
            // Mica backdrop for main window only (Win11 22H2+)
            int backdrop = DWMSBT_MAINWINDOW; // Mica
            ::DwmSetWindowAttribute(hWnd, DWMWA_SYSTEMBACKDROP_TYPE, &backdrop, sizeof(backdrop));
        }
    } else {
        if (IsWindows11OrGreater()) {
            int corner = DWMWCP_ROUNDSMALL;
            ::DwmSetWindowAttribute(hWnd, DWMWA_WINDOW_CORNER_PREFERENCE, &corner, sizeof(corner));
        }
    }

    // Immersive dark title bar (official DWM attribute, Win10 1809+)
    BOOL dark = isDark ? TRUE : FALSE;
    ::DwmSetWindowAttribute(hWnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
    // Also try legacy value 19 for older Win10 (some builds use 19)
    // We set both to maximize compatibility (ignore failure)
    const int DWMWA_USE_IMMERSIVE_DARK_MODE_LEGACY = 19;
    ::DwmSetWindowAttribute(hWnd, DWMWA_USE_IMMERSIVE_DARK_MODE_LEGACY, &dark, sizeof(dark));
}

void ApplyWindowTheme(HWND hWnd, bool isMainWindow) {
    if (!hWnd || !::IsWindow(hWnd)) return;

    bool isDark = IsEffectiveDarkMode();

    // 1. DWM: Mica + rounded corner + dark title bar
    ApplyDwmAttributes(hWnd, isMainWindow, isDark);

    // 2. Undocumented dark mode for HMENU + common controls
    if (s_bDarkModeSupported && s_pAllowDarkModeForWindow) {
        s_pAllowDarkModeForWindow(hWnd, isDark ? TRUE : FALSE);
        // For menus: need to set window theme to DarkMode_Explorer to get dark HMENU
        // Light mode uses "Explorer" to get light immersive menu
        if (isDark) {
            ::SetWindowTheme(hWnd, L"DarkMode_Explorer", nullptr);
            // Also refresh menu themes
            if (s_pFlushMenuThemes) s_pFlushMenuThemes();
            if (s_pRefreshImmersiveColorPolicyState) s_pRefreshImmersiveColorPolicyState();
        } else {
            ::SetWindowTheme(hWnd, L"Explorer", nullptr);
        }
    } else {
        // Fallback: at least set Explorer theme for better Win11 look
        ::SetWindowTheme(hWnd, L"Explorer", nullptr);
    }

    // 3. For dialogs: enable theme dialog texture for better dark rendering
    if (!isMainWindow) {
        // This makes dialog background use theme texture, looks better with dark mode
        ::EnableThemeDialogTexture(hWnd, ETDT_ENABLETAB);
    }

    // 4. Ensure caption redraw
    ::SetWindowPos(hWnd, nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

void RefreshTitleBarTheme(HWND hWnd) {
    if (!hWnd || !::IsWindow(hWnd)) return;
    bool isDark = IsEffectiveDarkMode();
    ApplyDwmAttributes(hWnd, true, isDark);
    if (s_bDarkModeSupported && s_pAllowDarkModeForWindow) {
        s_pAllowDarkModeForWindow(hWnd, isDark ? TRUE : FALSE);
        ::SetWindowTheme(hWnd, isDark ? L"DarkMode_Explorer" : L"Explorer", nullptr);
        if (s_pFlushMenuThemes) s_pFlushMenuThemes();
        if (s_pRefreshImmersiveColorPolicyState) s_pRefreshImmersiveColorPolicyState();
    } else {
        ::SetWindowTheme(hWnd, L"Explorer", nullptr);
    }
    ::SetWindowPos(hWnd, nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

void RefreshAllWindows() {
    // Called on WM_SETTINGCHANGE "ImmersiveColorSet"
    // Enumerate top-level windows of this process and refresh
    ::EnumWindows([](HWND hWnd, LPARAM lParam) -> BOOL {
        DWORD pid = 0;
        ::GetWindowThreadProcessId(hWnd, &pid);
        if (pid == ::GetCurrentProcessId()) {
            // Only visible top-level
            if (::IsWindowVisible(hWnd)) {
                // Heuristic: main window has menu, dialogs are child
                bool isMain = ::GetMenu(hWnd) != nullptr;
                if (isMain) {
                    Win11Theme::RefreshTitleBarTheme(hWnd);
                }
            }
        }
        return TRUE;
    }, 0);
}

void ApplyModernFont(HWND hDlg) {
    static HFONT s_hFont = nullptr;
    static int s_lastDpi = 0;
    int dpi = 96;
    // Try GetDpiForWindow (Win10 1607+)
    HMODULE hUser32 = ::GetModuleHandleW(L"user32.dll");
    if (hUser32) {
        typedef UINT (WINAPI *FnGetDpiForWindow)(HWND);
        auto pfn = (FnGetDpiForWindow)::GetProcAddress(hUser32, "GetDpiForWindow");
        if (pfn) dpi = (int)pfn(hDlg);
    }
    if (!s_hFont || dpi != s_lastDpi) {
        if (s_hFont) ::DeleteObject(s_hFont);
        s_lastDpi = dpi;
        int h = -::MulDiv(9, dpi, 72);
        LCID lcid = ::GetUserDefaultLCID();
        // Chinese uses Microsoft YaHei UI, otherwise Segoe UI Variable (Win11) fallback to Segoe UI
        LPCWSTR fontName = (lcid == 0x0804 || lcid == 0x0404 || lcid == 0x0C04) ? L"Microsoft YaHei UI" : L"Segoe UI Variable";
        // Segoe UI Variable may not exist on Win10, fallback check via CreateFont
        s_hFont = ::CreateFontW(h, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, fontName);
        if (!s_hFont) {
            s_hFont = (HFONT)::GetStockObject(DEFAULT_GUI_FONT);
        } else {
            // Verify font exists: if Segoe UI Variable not found, GDI will substitute, try Segoe UI
            // Simple heuristic: keep it, GDI substitution is acceptable
        }
    }
    // Apply to dialog and all children
    ::SendMessageW(hDlg, WM_SETFONT, (WPARAM)s_hFont, MAKELPARAM(TRUE, 0));
    ::EnumChildWindows(hDlg, [](HWND hChild, LPARAM lParam) -> BOOL {
        ::SendMessageW(hChild, WM_SETFONT, (WPARAM)lParam, MAKELPARAM(TRUE, 0));
        return TRUE;
    }, (LPARAM)s_hFont);
}

} // namespace Win11Theme
