#pragma once
#include <Windows.h>
#include <commdlg.h>

// Win11 IFileDialog wrapper - PerMonitorV2 sharp, places bar, dark title bar
// Falls back to GetOpenFileNameA if COM unavailable
// Auto-redirect old API to new: include this header after <commdlg.h> to make all GetOpenFileName -> IFileDialog

namespace FileDialogHelper {

// filter: double-null terminated ANSI string like "All Support Types\0*.nes;*.fds\0NES ROM (*.nes)\0*.nes\0\0"
// title: ANSI, initialDir: ANSI, defExt: ANSI (without dot)
// outPath: buffer to receive full path ANSI
bool ShowOpenFile(HWND hwndOwner, const char* title, const char* filter, const char* initialDir, const char* defExt, char* outPath, size_t outSize);
bool ShowSaveFile(HWND hwndOwner, const char* title, const char* filter, const char* initialDir, const char* defExt, char* outPath, size_t outSize);

} // namespace FileDialogHelper

// Auto-redirect legacy Common Dialog to IFileDialog (PerMonitorV2 sharp)
// Must be included after <commdlg.h>
extern "C" BOOL WINAPI FileDialogHelper_GetOpenFileNameA(LPOPENFILENAMEA ofn);
extern "C" BOOL WINAPI FileDialogHelper_GetSaveFileNameA(LPOPENFILENAMEA ofn);
#ifdef GetOpenFileNameA
#undef GetOpenFileNameA
#endif
#ifdef GetSaveFileNameA
#undef GetSaveFileNameA
#endif
#ifdef GetOpenFileName
#undef GetOpenFileName
#endif
#ifdef GetSaveFileName
#undef GetSaveFileName
#endif
#define GetOpenFileNameA FileDialogHelper_GetOpenFileNameA
#define GetSaveFileNameA FileDialogHelper_GetSaveFileNameA
#define GetOpenFileName FileDialogHelper_GetOpenFileNameA
#define GetSaveFileName FileDialogHelper_GetSaveFileNameA
