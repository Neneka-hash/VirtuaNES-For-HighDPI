#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <windowsx.h>
#include <ShlObj.h>
#include <Shlwapi.h>
#include <string.h>
#include <string>
#include <vector>
#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "ole32.lib")

#include "FileDialogHelper.h"
#include "Win11Theme.h"

namespace FileDialogHelper {

static std::wstring AnsiToWide(const char* s) {
    if (!s || !*s) return L"";
    int len = ::MultiByteToWideChar(CP_ACP, 0, s, -1, nullptr, 0);
    if (len <= 0) return L"";
    std::wstring w(len, 0);
    ::MultiByteToWideChar(CP_ACP, 0, s, -1, &w[0], len);
    if (!w.empty() && w.back() == L'\0') w.pop_back();
    return w;
}
static std::string WideToAnsi(const wchar_t* w) {
    if (!w || !*w) return "";
    int len = ::WideCharToMultiByte(CP_ACP, 0, w, -1, nullptr, 0, nullptr, nullptr);
    if (len <= 0) return "";
    std::string s(len, 0);
    ::WideCharToMultiByte(CP_ACP, 0, w, -1, &s[0], len, nullptr, nullptr);
    if (!s.empty() && s.back() == '\0') s.pop_back();
    return s;
}

// Fills specs with pointers into storage. storage must stay alive while specs are in use.
static std::vector<COMDLG_FILTERSPEC> ParseFilter(const char* filter, std::vector<std::wstring>& storage) {
    std::vector<COMDLG_FILTERSPEC> specs;
    storage.clear();
    if (!filter) return specs;
    const char* p = filter;
    while (*p) {
        const char* displayA = p;
        p += strlen(p) + 1;
        if (!*p) break;
        const char* patternA = p;
        p += strlen(p) + 1;
        storage.push_back(AnsiToWide(displayA));
        storage.push_back(AnsiToWide(patternA));
    }
    // Build specs only after storage is complete so no wstring buffer moves afterwards.
    const size_t pairs = storage.size() / 2;
    specs.reserve(pairs);
    for (size_t i = 0; i < pairs; ++i) {
        COMDLG_FILTERSPEC spec;
        spec.pszName = storage[i * 2].c_str();
        spec.pszSpec = storage[i * 2 + 1].c_str();
        specs.push_back(spec);
    }
    return specs;
}

// RAII COM initializer: only calls CoUninitialize when this call actually incremented the count.
struct ComInit {
    HRESULT hr;
    bool uninit;
    ComInit() : hr(E_FAIL), uninit(false) {
        hr = ::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
        if (SUCCEEDED(hr)) uninit = true; // S_OK or S_FALSE
    }
    ~ComInit() {
        if (uninit) ::CoUninitialize();
    }
    bool usable() const { return SUCCEEDED(hr) || hr == RPC_E_CHANGED_MODE; }
};

enum DialogResult {
    DialogErrorOrFallback = 0, // caller should fall back to classic common dialog
    DialogCancelled,
    DialogOk
};

static DialogResult RunFileDialog(bool isSave, HWND hwndOwner, const char* title, const char* filter,
                                  const char* initialDir, const char* defExt, const char* initialFileName,
                                  UINT filterIndex, DWORD ofnFlags, char* outPath, size_t outSize,
                                  UINT* outFilterIndex) {
    if (outFilterIndex) *outFilterIndex = filterIndex ? filterIndex : 1;
    if (outPath && outSize > 0) outPath[0] = 0;

    ComInit com;
    if (!com.usable()) return DialogErrorOrFallback;

    IFileDialog* pfd = nullptr;
    CLSID clsid = isSave ? CLSID_FileSaveDialog : CLSID_FileOpenDialog;
    HRESULT hr = ::CoCreateInstance(clsid, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&pfd));
    if (FAILED(hr) || !pfd) return DialogErrorOrFallback;

    DWORD opts = 0;
    pfd->GetOptions(&opts);
    opts |= FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST;
    if (isSave) {
        if (ofnFlags & OFN_OVERWRITEPROMPT) opts |= FOS_OVERWRITEPROMPT;
    } else {
        if (ofnFlags & OFN_FILEMUSTEXIST) opts |= FOS_FILEMUSTEXIST;
        if (ofnFlags & OFN_NOREADONLYRETURN) opts |= FOS_NOREADONLYRETURN;
    }
    if (ofnFlags & OFN_NOCHANGEDIR) opts |= FOS_NOCHANGEDIR;
    pfd->SetOptions(opts);

    if (title && *title) {
        std::wstring wTitle = AnsiToWide(title);
        pfd->SetTitle(wTitle.c_str());
    }
    if (initialDir && *initialDir) {
        std::wstring wDir = AnsiToWide(initialDir);
        IShellItem* psi = nullptr;
        if (SUCCEEDED(::SHCreateItemFromParsingName(wDir.c_str(), nullptr, IID_PPV_ARGS(&psi))) && psi) {
            pfd->SetFolder(psi);
            psi->Release();
        }
    }
    if (defExt && *defExt) {
        std::wstring wExt = AnsiToWide(defExt);
        pfd->SetDefaultExtension(wExt.c_str());
    }
    std::vector<std::wstring> filterStorage;
    std::vector<COMDLG_FILTERSPEC> specs;
    if (filter && *filter) {
        specs = ParseFilter(filter, filterStorage);
        if (!specs.empty()) {
            pfd->SetFileTypes((UINT)specs.size(), specs.data());
            pfd->SetFileTypeIndex(filterIndex ? filterIndex : 1);
        }
    }
    if (initialFileName && *initialFileName) {
        std::wstring wName = AnsiToWide(initialFileName);
        if (!wName.empty()) pfd->SetFileName(wName.c_str());
    }

    hr = pfd->Show(hwndOwner);
    DialogResult result = DialogErrorOrFallback;
    if (SUCCEEDED(hr)) {
        // The user already confirmed; do not reopen a fallback dialog on post-processing errors.
        result = DialogCancelled;
        IShellItem* psi = nullptr;
        if (SUCCEEDED(pfd->GetResult(&psi)) && psi) {
            wchar_t* psz = nullptr;
            if (SUCCEEDED(psi->GetDisplayName(SIGDN_FILESYSPATH, &psz)) && psz) {
                std::string ansi = WideToAnsi(psz);
                if (outPath && outSize > 0)
                    ::strncpy_s(outPath, outSize, ansi.c_str(), _TRUNCATE);
                if (outFilterIndex) {
                    UINT idx = filterIndex ? filterIndex : 1;
                    pfd->GetFileTypeIndex(&idx);
                    *outFilterIndex = idx;
                }
                ::CoTaskMemFree(psz);
                result = DialogOk;
            }
            psi->Release();
        }
    } else if (hr == HRESULT_FROM_WIN32(ERROR_CANCELLED)) {
        result = DialogCancelled;
    }
    pfd->Release();
    return result;
}

static const char* BaseName(const char* path) {
    if (!path) return "";
    const char* p = strrchr(path, '\\');
    const char* p2 = strrchr(path, '/');
    if (p2 && (!p || p2 > p)) p = p2;
    return p ? p + 1 : path;
}

static void FillOfnExtras(LPOPENFILENAMEA ofn, const char* fullPath) {
    if (!ofn || !fullPath) return;
    const char* base = BaseName(fullPath);
    if (ofn->lpstrFileTitle && ofn->nMaxFileTitle > 0)
        ::strncpy_s(ofn->lpstrFileTitle, ofn->nMaxFileTitle, base, _TRUNCATE);
    if (ofn->lpstrFile) {
        // nFileExtension is the offset of the extension (without dot) inside lpstrFile
        const char* dot = strrchr(base, '.');
        if (dot && dot[1] != '\0') {
            size_t offset = (size_t)((dot + 1) - ofn->lpstrFile);
            ofn->nFileExtension = (WORD)offset;
        }
    }
}

static bool ClassicDialog(bool isSave, LPOPENFILENAMEA ofn) {
    HMODULE hComDlg = ::GetModuleHandleA("comdlg32.dll");
    if (!hComDlg) return false;
    if (isSave) {
        auto pfn = (BOOL(WINAPI*)(LPOPENFILENAMEA))::GetProcAddress(hComDlg, "GetSaveFileNameA");
        return pfn && pfn(ofn);
    }
    auto pfn = (BOOL(WINAPI*)(LPOPENFILENAMEA))::GetProcAddress(hComDlg, "GetOpenFileNameA");
    return pfn && pfn(ofn);
}

static bool ShowDialog(bool isSave, HWND hwndOwner, const char* title, const char* filter,
                       const char* initialDir, const char* defExt, char* outPath, size_t outSize) {
    if (!outPath || outSize == 0) return false;
    char initialPath[MAX_PATH] = { 0 };
    ::strncpy_s(initialPath, outPath, _TRUNCATE);

    DialogResult r = RunFileDialog(isSave, hwndOwner, title, filter, initialDir, defExt,
                                   initialPath[0] ? BaseName(initialPath) : nullptr, 1,
                                   OFN_EXPLORER | OFN_PATHMUSTEXIST | OFN_OVERWRITEPROMPT | OFN_HIDEREADONLY | OFN_READONLY,
                                   outPath, outSize, nullptr);
    if (r == DialogOk) return true;
    if (r == DialogCancelled) return false;

    // Fallback: classic Common Dialog
    OPENFILENAMEA ofn;
    ZeroMemory(&ofn, sizeof(ofn));
    char szFile[MAX_PATH] = { 0 };
    ::strncpy_s(szFile, initialPath, _TRUNCATE);
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwndOwner;
    ofn.lpstrFilter = filter;
    ofn.lpstrFile = szFile;
    ofn.nMaxFile = sizeof(szFile);
    ofn.lpstrTitle = title;
    ofn.lpstrInitialDir = initialDir;
    ofn.lpstrDefExt = defExt;
    ofn.Flags = OFN_EXPLORER | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | (isSave ? OFN_OVERWRITEPROMPT : 0);
    if (ClassicDialog(isSave, &ofn)) {
        ::strncpy_s(outPath, outSize, szFile, _TRUNCATE);
        return true;
    }
    return false;
}

bool ShowOpenFile(HWND hwndOwner, const char* title, const char* filter, const char* initialDir, const char* defExt, char* outPath, size_t outSize) {
    return ShowDialog(false, hwndOwner, title, filter, initialDir, defExt, outPath, outSize);
}
bool ShowSaveFile(HWND hwndOwner, const char* title, const char* filter, const char* initialDir, const char* defExt, char* outPath, size_t outSize) {
    return ShowDialog(true, hwndOwner, title, filter, initialDir, defExt, outPath, outSize);
}

} // namespace FileDialogHelper

extern "C" BOOL WINAPI FileDialogHelper_GetOpenFileNameA(LPOPENFILENAMEA ofn) {
    if (!ofn || !ofn->lpstrFile || ofn->nMaxFile == 0) return FALSE;
    char initialFile[MAX_PATH] = { 0 };
    if (ofn->lpstrFile[0])
        ::strncpy_s(initialFile, FileDialogHelper::BaseName(ofn->lpstrFile), _TRUNCATE);

    std::vector<char> out(ofn->nMaxFile, 0);
    UINT filterIndex = ofn->nFilterIndex;
    FileDialogHelper::DialogResult r = FileDialogHelper::RunFileDialog(
        false, ofn->hwndOwner, ofn->lpstrTitle, ofn->lpstrFilter,
        ofn->lpstrInitialDir, ofn->lpstrDefExt,
        initialFile[0] ? initialFile : nullptr, filterIndex, ofn->Flags,
        out.data(), out.size(), &filterIndex);
    if (r == FileDialogHelper::DialogOk) {
        ::strncpy_s(ofn->lpstrFile, ofn->nMaxFile, out.data(), _TRUNCATE);
        ofn->nFilterIndex = filterIndex;
        FileDialogHelper::FillOfnExtras(ofn, ofn->lpstrFile);
        return TRUE;
    }
    if (r == FileDialogHelper::DialogCancelled) return FALSE;
    return FileDialogHelper::ClassicDialog(false, ofn) ? TRUE : FALSE;
}

extern "C" BOOL WINAPI FileDialogHelper_GetSaveFileNameA(LPOPENFILENAMEA ofn) {
    if (!ofn || !ofn->lpstrFile || ofn->nMaxFile == 0) return FALSE;
    char initialFile[MAX_PATH] = { 0 };
    if (ofn->lpstrFile[0])
        ::strncpy_s(initialFile, FileDialogHelper::BaseName(ofn->lpstrFile), _TRUNCATE);

    std::vector<char> out(ofn->nMaxFile, 0);
    UINT filterIndex = ofn->nFilterIndex;
    FileDialogHelper::DialogResult r = FileDialogHelper::RunFileDialog(
        true, ofn->hwndOwner, ofn->lpstrTitle, ofn->lpstrFilter,
        ofn->lpstrInitialDir, ofn->lpstrDefExt,
        initialFile[0] ? initialFile : nullptr, filterIndex, ofn->Flags,
        out.data(), out.size(), &filterIndex);
    if (r == FileDialogHelper::DialogOk) {
        ::strncpy_s(ofn->lpstrFile, ofn->nMaxFile, out.data(), _TRUNCATE);
        ofn->nFilterIndex = filterIndex;
        FileDialogHelper::FillOfnExtras(ofn, ofn->lpstrFile);
        return TRUE;
    }
    if (r == FileDialogHelper::DialogCancelled) return FALSE;
    return FileDialogHelper::ClassicDialog(true, ofn) ? TRUE : FALSE;
}

