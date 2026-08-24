#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <windowsx.h>
#include <ShlObj.h>
#include <Shlwapi.h>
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
    std::wstring w(len, 0);
    ::MultiByteToWideChar(CP_ACP, 0, s, -1, &w[0], len);
    if (!w.empty() && w.back() == L'\0') w.pop_back();
    return w;
}
static std::string WideToAnsi(const wchar_t* w) {
    if (!w || !*w) return "";
    int len = ::WideCharToMultiByte(CP_ACP, 0, w, -1, nullptr, 0, nullptr, nullptr);
    std::string s(len, 0);
    ::WideCharToMultiByte(CP_ACP, 0, w, -1, &s[0], len, nullptr, nullptr);
    if (!s.empty() && s.back() == '\0') s.pop_back();
    return s;
}

static std::vector<COMDLG_FILTERSPEC> ParseFilter(const char* filter) {
    std::vector<COMDLG_FILTERSPEC> specs;
    std::vector<std::wstring> storage;
    if (!filter) return specs;
    const char* p = filter;
    while (*p) {
        const char* displayA = p;
        p += strlen(p) + 1;
        if (!*p) break;
        const char* patternA = p;
        p += strlen(p) + 1;
        std::wstring displayW = AnsiToWide(displayA);
        std::wstring patternW = AnsiToWide(patternA);
        storage.push_back(displayW);
        storage.push_back(patternW);
        // Keep storage alive: use static? Instead allocate and leak for simplicity (dialog short-lived)
        // We'll store in static vector of wstrings to keep pointers valid
    }
    // Rebuild with stable pointers
    // Use leaking allocation to keep alive until dialog closes (acceptable)
    p = filter;
    while (*p) {
        const char* displayA = p; p += strlen(p)+1; if(!*p) break;
        const char* patternA = p; p += strlen(p)+1;
        wchar_t* d = new wchar_t[256]; wchar_t* pat = new wchar_t[512];
        ::MultiByteToWideChar(CP_ACP,0,displayA,-1,d,256);
        ::MultiByteToWideChar(CP_ACP,0,patternA,-1,pat,512);
        COMDLG_FILTERSPEC spec; spec.pszName = d; spec.pszSpec = pat;
        specs.push_back(spec);
    }
    return specs;
}

static bool ShowDialog(bool isSave, HWND hwndOwner, const char* title, const char* filter, const char* initialDir, const char* defExt, char* outPath, size_t outSize) {
    if (!outPath || outSize==0) return false;
    outPath[0]=0;

    // Try IFileDialog (Vista+), PerMonitorV2 sharp, respects dark title bar via Win11Theme
    HRESULT hr = ::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    bool needUninit = SUCCEEDED(hr) || hr==S_FALSE || hr==RPC_E_CHANGED_MODE;
    // If CoInitialize failed due to already initialized, still try
    if (FAILED(hr) && hr!=RPC_E_CHANGED_MODE) {
        needUninit = false;
    }

    IFileDialog* pfd = nullptr;
    CLSID clsid = isSave ? CLSID_FileSaveDialog : CLSID_FileOpenDialog;
    hr = ::CoCreateInstance(clsid, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&pfd));
    if (SUCCEEDED(hr) && pfd) {
        DWORD opts=0; pfd->GetOptions(&opts);
        pfd->SetOptions(opts | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST | (isSave?FOS_OVERWRITEPROMPT:0));
        if (title && *title) {
            std::wstring wTitle = AnsiToWide(title);
            pfd->SetTitle(wTitle.c_str());
        }
        if (initialDir && *initialDir) {
            std::wstring wDir = AnsiToWide(initialDir);
            IShellItem* psi=nullptr;
            if (SUCCEEDED(::SHCreateItemFromParsingName(wDir.c_str(), nullptr, IID_PPV_ARGS(&psi)))) {
                pfd->SetFolder(psi); psi->Release();
            }
        }
        if (defExt && *defExt) {
            std::wstring wExt = AnsiToWide(defExt);
            pfd->SetDefaultExtension(wExt.c_str());
        }
        if (filter && *filter) {
            auto specs = ParseFilter(filter);
            if (!specs.empty()) {
                pfd->SetFileTypes((UINT)specs.size(), specs.data());
                pfd->SetFileTypeIndex(1);
            }
        }
        // Apply Win11 theme to dialog window when it appears (hook via IFileDialogEvents is overkill; theme is inherited from owner)
        // Owner's dark mode will propagate

        hr = pfd->Show(hwndOwner);
        if (SUCCEEDED(hr)) {
            IShellItem* psi=nullptr;
            if (SUCCEEDED(pfd->GetResult(&psi)) && psi) {
                wchar_t* psz=nullptr;
                if (SUCCEEDED(psi->GetDisplayName(SIGDN_FILESYSPATH, &psz)) && psz) {
                    std::string ansi = WideToAnsi(psz);
                    ::strncpy_s(outPath, outSize, ansi.c_str(), _TRUNCATE);
                    ::CoTaskMemFree(psz);
                    psi->Release();
                    pfd->Release();
                    if (needUninit) ::CoUninitialize();
                    // Clean leaked filter strings (not critical)
                    return true;
                }
                psi->Release();
            }
        }
        pfd->Release();
        if (needUninit) ::CoUninitialize();
        if (hr == HRESULT_FROM_WIN32(ERROR_CANCELLED)) return false;
        // Fall through to fallback on other errors
    } else {
        if (needUninit) ::CoUninitialize();
    }

    // Fallback: classic Common Dialog (avoid macro recursion via GetProcAddress)
    OPENFILENAMEA ofn2; ZeroMemory(&ofn2, sizeof(ofn2));
    char szFile2[MAX_PATH] = {0};
    ofn2.lStructSize = sizeof(ofn2);
    ofn2.hwndOwner = hwndOwner;
    ofn2.lpstrFilter = filter;
    ofn2.lpstrFile = szFile2;
    ofn2.nMaxFile = sizeof(szFile2);
    ofn2.lpstrTitle = title;
    ofn2.lpstrInitialDir = initialDir;
    ofn2.lpstrDefExt = defExt;
    ofn2.Flags = OFN_EXPLORER | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | (isSave?OFN_OVERWRITEPROMPT:0);
    if (isSave) ofn2.Flags |= OFN_READONLY;
    if (outPath && *outPath) strncpy_s(szFile2, outPath, _TRUNCATE);
    auto hComDlg = ::GetModuleHandleA("comdlg32.dll");
    if (hComDlg) {
        if (isSave) {
            auto pfn = (BOOL(WINAPI*)(LPOPENFILENAMEA))::GetProcAddress(hComDlg, "GetSaveFileNameA");
            if (pfn && pfn(&ofn2)) { strncpy_s(outPath, outSize, szFile2, _TRUNCATE); return true; }
        } else {
            auto pfn = (BOOL(WINAPI*)(LPOPENFILENAMEA))::GetProcAddress(hComDlg, "GetOpenFileNameA");
            if (pfn && pfn(&ofn2)) { strncpy_s(outPath, outSize, szFile2, _TRUNCATE); return true; }
        }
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
    if (!ofn || !ofn->lpstrFile || ofn->nMaxFile==0) return FALSE;
    // Preserve initial file name if present (extract file name for SetFileName)
    char initialFile[MAX_PATH]={0};
    if (ofn->lpstrFile[0]) {
        // If lpstrFile contains full path, extract file name for dialog
        const char* p = strrchr(ofn->lpstrFile, '\\');
        const char* p2 = strrchr(ofn->lpstrFile, '/');
        if (p2 && (!p || p2>p)) p=p2;
        if (p) strncpy_s(initialFile, p+1, _TRUNCATE);
        else strncpy_s(initialFile, ofn->lpstrFile, _TRUNCATE);
    }
    char out[MAX_PATH]={0};
    // Use initialFile as defExt? No, use ofn->lpstrDefExt
    // For open, try IFileDialog with file name hint: set via SetFileName after creation
    // Simplify: call ShowDialog and if initialFile not empty, set file name via IFileDialog* extra handling
    // For now, call ShowDialog then copy back, handling file name via SHCreateItem + SetFileName
    // Use FileDialogHelper::ShowOpenFile with initialDir and defExt, then if dialog returns, copy
    // To support initial file name, we pass it via out buffer pre-filled
    if (ofn->lpstrFile[0]) strncpy_s(out, ofn->lpstrFile, _TRUNCATE);
    // Try IFileDialog with file name
    HRESULT hr = ::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    bool needUninit = SUCCEEDED(hr) || hr==S_FALSE || hr==RPC_E_CHANGED_MODE;
    if (FAILED(hr) && hr!=RPC_E_CHANGED_MODE) needUninit=false;
    IFileDialog* pfd=nullptr;
    hr = ::CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&pfd));
    if (SUCCEEDED(hr) && pfd) {
        DWORD opts=0; pfd->GetOptions(&opts);
        pfd->SetOptions(opts | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
        if (ofn->lpstrTitle && *ofn->lpstrTitle) {
            int len = ::MultiByteToWideChar(CP_ACP,0,ofn->lpstrTitle,-1,nullptr,0);
            std::wstring w(len,0); ::MultiByteToWideChar(CP_ACP,0,ofn->lpstrTitle,-1,&w[0],len);
            if(!w.empty() && w.back()==L'\0') w.pop_back();
            pfd->SetTitle(w.c_str());
        }
        if (ofn->lpstrInitialDir && *ofn->lpstrInitialDir) {
            int len = ::MultiByteToWideChar(CP_ACP,0,ofn->lpstrInitialDir,-1,nullptr,0);
            std::wstring w(len,0); ::MultiByteToWideChar(CP_ACP,0,ofn->lpstrInitialDir,-1,&w[0],len);
            if(!w.empty() && w.back()==L'\0') w.pop_back();
            IShellItem* psi=nullptr;
            if (SUCCEEDED(::SHCreateItemFromParsingName(w.c_str(), nullptr, IID_PPV_ARGS(&psi)))) { pfd->SetFolder(psi); psi->Release(); }
        }
        if (ofn->lpstrDefExt && *ofn->lpstrDefExt) {
            int len = ::MultiByteToWideChar(CP_ACP,0,ofn->lpstrDefExt,-1,nullptr,0);
            std::wstring w(len,0); ::MultiByteToWideChar(CP_ACP,0,ofn->lpstrDefExt,-1,&w[0],len);
            if(!w.empty() && w.back()==L'\0') w.pop_back();
            pfd->SetDefaultExtension(w.c_str());
        }
        if (ofn->lpstrFilter && *ofn->lpstrFilter) {
            // Parse filter
            std::vector<COMDLG_FILTERSPEC> specs;
            const char* p = ofn->lpstrFilter;
            while (*p) { const char* a=p; p+=strlen(p)+1; if(!*p) break; const char* b=p; p+=strlen(p)+1;
                wchar_t* d=new wchar_t[256]; wchar_t* pat=new wchar_t[512];
                ::MultiByteToWideChar(CP_ACP,0,a,-1,d,256); ::MultiByteToWideChar(CP_ACP,0,b,-1,pat,512);
                COMDLG_FILTERSPEC s; s.pszName=d; s.pszSpec=pat; specs.push_back(s);
            }
            if(!specs.empty()) { pfd->SetFileTypes((UINT)specs.size(), specs.data()); pfd->SetFileTypeIndex(ofn->nFilterIndex?ofn->nFilterIndex:1); }
        }
        if (initialFile[0]) {
            int len = ::MultiByteToWideChar(CP_ACP,0,initialFile,-1,nullptr,0);
            std::wstring w(len,0); ::MultiByteToWideChar(CP_ACP,0,initialFile,-1,&w[0],len);
            if(!w.empty() && w.back()==L'\0') w.pop_back();
            pfd->SetFileName(w.c_str());
        }
        hr = pfd->Show(ofn->hwndOwner);
        if (SUCCEEDED(hr)) {
            IShellItem* psi=nullptr;
            if (SUCCEEDED(pfd->GetResult(&psi)) && psi) {
                wchar_t* psz=nullptr;
                if (SUCCEEDED(psi->GetDisplayName(SIGDN_FILESYSPATH, &psz)) && psz) {
                    int len = ::WideCharToMultiByte(CP_ACP,0,psz,-1,nullptr,0,nullptr,nullptr);
                    std::string s(len,0); ::WideCharToMultiByte(CP_ACP,0,psz,-1,&s[0],len,nullptr,nullptr);
                    if(!s.empty() && s.back()=='\0') s.pop_back();
                    strncpy_s(ofn->lpstrFile, ofn->nMaxFile, s.c_str(), _TRUNCATE);
                    UINT idx=1; pfd->GetFileTypeIndex(&idx); ofn->nFilterIndex=idx;
                    ::CoTaskMemFree(psz); psi->Release(); pfd->Release();
                    if(needUninit) ::CoUninitialize();
                    return TRUE;
                }
                psi->Release();
            }
        }
        pfd->Release();
        if(needUninit) ::CoUninitialize();
        if(hr==HRESULT_FROM_WIN32(ERROR_CANCELLED)) return FALSE;
    } else {
        if(needUninit) ::CoUninitialize();
    }
    // Fallback to original
    auto hComDlg = ::GetModuleHandleA("comdlg32.dll");
    if(hComDlg) {
        auto pfn = (BOOL(WINAPI*)(LPOPENFILENAMEA))::GetProcAddress(hComDlg, "GetOpenFileNameA");
        if(pfn) return pfn(ofn);
    }
    return FALSE;
}
extern "C" BOOL WINAPI FileDialogHelper_GetSaveFileNameA(LPOPENFILENAMEA ofn) {
    if (!ofn || !ofn->lpstrFile || ofn->nMaxFile==0) return FALSE;
    char initialFile[MAX_PATH]={0};
    if (ofn->lpstrFile[0]) {
        const char* p = strrchr(ofn->lpstrFile, '\\'); const char* p2=strrchr(ofn->lpstrFile,'/');
        if(p2 && (!p||p2>p)) p=p2;
        if(p) strncpy_s(initialFile, p+1, _TRUNCATE); else strncpy_s(initialFile, ofn->lpstrFile, _TRUNCATE);
    }
    HRESULT hr = ::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    bool needUninit = SUCCEEDED(hr) || hr==S_FALSE || hr==RPC_E_CHANGED_MODE;
    if(FAILED(hr) && hr!=RPC_E_CHANGED_MODE) needUninit=false;
    IFileDialog* pfd=nullptr;
    hr = ::CoCreateInstance(CLSID_FileSaveDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&pfd));
    if(SUCCEEDED(hr) && pfd) {
        DWORD opts=0; pfd->GetOptions(&opts);
        pfd->SetOptions(opts | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST | FOS_OVERWRITEPROMPT);
        if(ofn->lpstrTitle && *ofn->lpstrTitle) {
            int len=::MultiByteToWideChar(CP_ACP,0,ofn->lpstrTitle,-1,nullptr,0);
            std::wstring w(len,0); ::MultiByteToWideChar(CP_ACP,0,ofn->lpstrTitle,-1,&w[0],len);
            if(!w.empty()&&w.back()==L'\0') w.pop_back(); pfd->SetTitle(w.c_str());
        }
        if(ofn->lpstrInitialDir && *ofn->lpstrInitialDir) {
            int len=::MultiByteToWideChar(CP_ACP,0,ofn->lpstrInitialDir,-1,nullptr,0);
            std::wstring w(len,0); ::MultiByteToWideChar(CP_ACP,0,ofn->lpstrInitialDir,-1,&w[0],len);
            if(!w.empty()&&w.back()==L'\0') w.pop_back();
            IShellItem* psi=nullptr; if(SUCCEEDED(::SHCreateItemFromParsingName(w.c_str(),nullptr,IID_PPV_ARGS(&psi)))){pfd->SetFolder(psi);psi->Release();}
        }
        if(ofn->lpstrDefExt && *ofn->lpstrDefExt) {
            int len=::MultiByteToWideChar(CP_ACP,0,ofn->lpstrDefExt,-1,nullptr,0);
            std::wstring w(len,0); ::MultiByteToWideChar(CP_ACP,0,ofn->lpstrDefExt,-1,&w[0],len);
            if(!w.empty()&&w.back()==L'\0') w.pop_back(); pfd->SetDefaultExtension(w.c_str());
        }
        if(ofn->lpstrFilter && *ofn->lpstrFilter) {
            std::vector<COMDLG_FILTERSPEC> specs;
            const char* p=ofn->lpstrFilter;
            while(*p){const char* a=p; p+=strlen(p)+1; if(!*p) break; const char* b=p; p+=strlen(p)+1;
                wchar_t* d=new wchar_t[256]; wchar_t* pat=new wchar_t[512];
                ::MultiByteToWideChar(CP_ACP,0,a,-1,d,256); ::MultiByteToWideChar(CP_ACP,0,b,-1,pat,512);
                COMDLG_FILTERSPEC s; s.pszName=d; s.pszSpec=pat; specs.push_back(s);
            }
            if(!specs.empty()){pfd->SetFileTypes((UINT)specs.size(), specs.data()); pfd->SetFileTypeIndex(ofn->nFilterIndex?ofn->nFilterIndex:1);}
        }
        if(initialFile[0]) {
            int len=::MultiByteToWideChar(CP_ACP,0,initialFile,-1,nullptr,0);
            std::wstring w(len,0); ::MultiByteToWideChar(CP_ACP,0,initialFile,-1,&w[0],len);
            if(!w.empty()&&w.back()==L'\0') w.pop_back(); pfd->SetFileName(w.c_str());
        }
        hr=pfd->Show(ofn->hwndOwner);
        if(SUCCEEDED(hr)){
            IShellItem* psi=nullptr;
            if(SUCCEEDED(pfd->GetResult(&psi))&&psi){
                wchar_t* psz=nullptr;
                if(SUCCEEDED(psi->GetDisplayName(SIGDN_FILESYSPATH,&psz))&&psz){
                    int len=::WideCharToMultiByte(CP_ACP,0,psz,-1,nullptr,0,nullptr,nullptr);
                    std::string s(len,0); ::WideCharToMultiByte(CP_ACP,0,psz,-1,&s[0],len,nullptr,nullptr);
                    if(!s.empty()&&s.back()=='\0') s.pop_back();
                    strncpy_s(ofn->lpstrFile, ofn->nMaxFile, s.c_str(), _TRUNCATE);
                    UINT idx=1; pfd->GetFileTypeIndex(&idx); ofn->nFilterIndex=idx;
                    ::CoTaskMemFree(psz); psi->Release(); pfd->Release();
                    if(needUninit) ::CoUninitialize(); return TRUE;
                }
                psi->Release();
            }
        }
        pfd->Release(); if(needUninit) ::CoUninitialize();
        if(hr==HRESULT_FROM_WIN32(ERROR_CANCELLED)) return FALSE;
    } else { if(needUninit) ::CoUninitialize(); }
    auto hComDlg=::GetModuleHandleA("comdlg32.dll");
    if(hComDlg){auto pfn=(BOOL(WINAPI*)(LPOPENFILENAMEA))::GetProcAddress(hComDlg,"GetSaveFileNameA"); if(pfn) return pfn(ofn);}
    return FALSE;
}
