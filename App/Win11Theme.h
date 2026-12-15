#pragma once
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>

// Win11 ultimate theme helper
// - Mica backdrop + rounded corners (DWM)
// - PerMonitorV2 is handled via manifest + WM_DPICHANGED
// - Perfect dark mode for title bar + HMENU dropdown (white text on dark)
//   via undocumented uxtheme (SetPreferredAppMode / AllowDarkModeForWindow)
//   Used by Notepad++, 7-Zip, validated on Win11 22H2+

namespace Win11Theme {

// Call once at WinMain startup, before any window creation
void Initialize();

// System dark mode (HKCU\...\Personalize\AppsUseLightTheme == 0)
bool IsSystemDarkMode();

// Effective dark mode respecting Config.general.nThemeMode (0=system,1=light,2=dark)
bool IsEffectiveDarkMode();

// Apply full Win11 style to a window.
// isMainWindow = true for main frame (Mica + rounded corner)
// isMainWindow = false for dialogs (dark mode + Explorer theme, no Mica)
void ApplyWindowTheme(HWND hWnd, bool isMainWindow);

// Refresh after system theme change (WM_SETTINGCHANGE)
void RefreshTitleBarTheme(HWND hWnd);

// Force refresh all top-level windows (broadcast)
void RefreshAllWindows();

// Safe check for WM_SETTINGCHANGE lParam == "ImmersiveColorSet".
// Uses the window's Unicode/ANSI type so the string is never read with the wrong width.
bool IsImmersiveColorSetChange(HWND hWnd, LPARAM lParam);

// Kept for compat (no longer used for clarity - vlp template font is source)
void ApplyModernFont(HWND hDlg);

} // namespace Win11Theme
