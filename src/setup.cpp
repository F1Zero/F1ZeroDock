// =====================================================================
//  Instalador de F1Zero Dock (F1ZeroDock-Setup.exe)
//  Lleva el programa incrustado; instala solo para el usuario actual
//  (sin administrador) en %LOCALAPPDATA%\Programs\F1ZeroDock.
//  Uso: F1ZeroDock-Setup.exe [/silent] [/nostartup]
// =====================================================================
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <shellapi.h>
#include <commctrl.h>
#include <string>
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

static const wchar_t* kVer = L"1.0.1";
static const wchar_t* kAuthor = L"Fernando Eduardo Balmes Moguel";
static const wchar_t* kEmail = L"fbdxaudio@gmail.com";
static const wchar_t* kRepo = L"https://github.com/F1Zero/F1ZeroDock";
static const wchar_t* kRunKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const wchar_t* kUninstKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\F1ZeroDock";

static bool gEn = false;
static const wchar_t* TR(const wchar_t* es, const wchar_t* en) { return gEn ? en : es; }
#define kTitle TR(L"Instalar F1Zero Dock", L"Install F1Zero Dock")
static std::wstring KF(REFKNOWNFOLDERID id) {
    PWSTR p = nullptr; std::wstring r;
    if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &p))) r = p;
    CoTaskMemFree(p); return r;
}
static void StopDock() {
    HWND w = FindWindowW(L"F1ZeroDockWnd", nullptr);
    if (!w) return;
    DWORD pid = 0; GetWindowThreadProcessId(w, &pid);
    PostMessageW(w, WM_APP + 2, 3, 0);   // WM_APPCMD / CMD_EXIT
    if (HANDLE h = OpenProcess(SYNCHRONIZE | PROCESS_TERMINATE, FALSE, pid)) {
        if (WaitForSingleObject(h, 4000) != WAIT_OBJECT_0) TerminateProcess(h, 0);
        CloseHandle(h);
    }
    Sleep(300);
}
static DWORD WritePayload(const std::wstring& path) {
    HRSRC r = FindResourceW(nullptr, MAKEINTRESOURCEW(1), RT_RCDATA);
    if (!r) return ERROR_RESOURCE_NOT_FOUND;
    HGLOBAL g = LoadResource(nullptr, r);
    DWORD sz = SizeofResource(nullptr, r);
    const void* data = LockResource(g);
    DWORD err = 0;
    for (int i = 0; i < 10; i++) {   // el .exe anterior puede tardar en liberarse
        HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h != INVALID_HANDLE_VALUE) {
            DWORD w = 0; BOOL ok = WriteFile(h, data, sz, &w, nullptr);
            CloseHandle(h);
            return ok && w == sz ? 0 : GetLastError();
        }
        err = GetLastError();
        Sleep(400);
    }
    return err;
}
static void Shortcut(const std::wstring& target, const std::wstring& lnk) {
    IShellLinkW* sl = nullptr;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&sl)))) return;
    sl->SetPath(target.c_str());
    sl->SetDescription(TR(L"F1Zero Dock \u2014 barra ligera para Windows 11", L"F1Zero Dock \u2014 lightweight bar for Windows 11"));
    sl->SetIconLocation(target.c_str(), 0);
    IPersistFile* pf = nullptr;
    if (SUCCEEDED(sl->QueryInterface(IID_PPV_ARGS(&pf)))) { pf->Save(lnk.c_str(), TRUE); pf->Release(); }
    sl->Release();
}
static void SetStr(HKEY k, const wchar_t* n, const std::wstring& v) { RegSetValueExW(k, n, 0, REG_SZ, (const BYTE*)v.c_str(), (DWORD)((v.size() + 1) * 2)); }
static void SetDw(HKEY k, const wchar_t* n, DWORD v) { RegSetValueExW(k, n, 0, REG_DWORD, (const BYTE*)&v, sizeof(v)); }

static DWORD Install(bool startup) {
    std::wstring dir = KF(FOLDERID_LocalAppData) + L"\\Programs\\F1ZeroDock";
    std::wstring exe = dir + L"\\F1ZeroDock.exe";
    SHCreateDirectoryExW(nullptr, dir.c_str(), nullptr);
    StopDock();
    if (DWORD e = WritePayload(exe)) return e;
    Shortcut(exe, KF(FOLDERID_Programs) + L"\\F1Zero Dock.lnk");
    HKEY k;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunKey, 0, KEY_SET_VALUE, &k) == ERROR_SUCCESS) {
        if (startup) SetStr(k, L"F1ZeroDock", L"\"" + exe + L"\"");
        else RegDeleteValueW(k, L"F1ZeroDock");
        RegCloseKey(k);
    }
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kUninstKey, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr) == ERROR_SUCCESS) {
        SetStr(k, L"DisplayName", L"F1Zero Dock");
        SetStr(k, L"DisplayVersion", kVer);
        SetStr(k, L"Publisher", kAuthor);
        SetStr(k, L"DisplayIcon", exe);
        SetStr(k, L"InstallLocation", dir);
        SetStr(k, L"UninstallString", L"\"" + exe + L"\" --uninstall");
        SetStr(k, L"QuietUninstallString", L"\"" + exe + L"\" --uninstall --quiet");
        SetStr(k, L"URLInfoAbout", kRepo);
        SetStr(k, L"HelpLink", std::wstring(L"mailto:") + kEmail);
        SetDw(k, L"NoModify", 1); SetDw(k, L"NoRepair", 1);
        WIN32_FILE_ATTRIBUTE_DATA fa{};
        if (GetFileAttributesExW(exe.c_str(), GetFileExInfoStandard, &fa)) SetDw(k, L"EstimatedSize", fa.nFileSizeLow / 1024 + 1);
        RegCloseKey(k);
    }
    ShellExecuteW(nullptr, L"open", exe.c_str(), nullptr, dir.c_str(), SW_SHOWNORMAL);
    return 0;
}

int WINAPI wWinMain(HINSTANCE hi, HINSTANCE, PWSTR cmd, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    gEn = PRIMARYLANGID(GetUserDefaultUILanguage()) != LANG_SPANISH;
    std::wstring a = cmd ? cmd : L"";
    for (auto& c : a) c = (wchar_t)towlower(c);
    bool silent = a.find(L"/silent") != std::wstring::npos || a.find(L"/s") == 0;
    bool startup = a.find(L"/nostartup") == std::wstring::npos;
    if (silent) return (int)Install(startup);

    HICON ico = nullptr;
    LoadIconWithScaleDown(hi, MAKEINTRESOURCEW(1), 64, 64, &ico);
    std::wstring dir = KF(FOLDERID_LocalAppData) + L"\\Programs\\F1ZeroDock";
    bool upgrade = GetFileAttributesW((dir + L"\\F1ZeroDock.exe").c_str()) != INVALID_FILE_ATTRIBUTES;
    std::wstring content = gEn ?
        L"A lightweight bar for Windows 11: animated logo, quick shortcuts, CPU/RAM/GPU/disk/network monitor, "
        L"clock with calendar and a command palette. No PowerToys, no .NET, under 1 MB.\n\n"
        L"It installs just for your user (no administrator permission needed) in:\n" + dir :
        L"Barra ligera para Windows 11: logo animado, accesos r\u00e1pidos, monitor de CPU/RAM/GPU/disco/red, "
        L"reloj con calendario y paleta de comandos. Sin PowerToys, sin .NET, menos de 1 MB.\n\n"
        L"Se instala solo para tu usuario (no pide permisos de administrador) en:\n" + dir;
    if (upgrade) content += TR(L"\n\nYa hay una versi\u00f3n instalada: se actualizar\u00e1 y tu configuraci\u00f3n se conserva.",
                               L"\n\nA version is already installed: it will be updated and your settings are kept.");
    std::wstring footer = std::wstring(TR(L"Hecho por ", L"Made by ")) + kAuthor + L" \u00b7 <a href=\"mailto:" + kEmail + L"\">" + kEmail + L"</a>";
    TASKDIALOG_BUTTON btns[] = { { 1001, upgrade ? TR(L"Actualizar", L"Update") : TR(L"Instalar", L"Install") } };
    TASKDIALOGCONFIG tc{ sizeof(tc) };
    tc.hInstance = hi;
    tc.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | TDF_ENABLE_HYPERLINKS | TDF_VERIFICATION_FLAG_CHECKED | (ico ? TDF_USE_HICON_MAIN : 0) | TDF_POSITION_RELATIVE_TO_WINDOW;
    tc.dwCommonButtons = TDCBF_CANCEL_BUTTON;
    tc.pszWindowTitle = kTitle;
    tc.hMainIcon = ico;
    tc.pszMainInstruction = upgrade ? TR(L"Actualizar F1Zero Dock 1.0.1", L"Update F1Zero Dock 1.0.1") : L"F1Zero Dock 1.0.1";
    tc.pszContent = content.c_str();
    tc.cButtons = 1; tc.pButtons = btns; tc.nDefaultButton = 1001;
    tc.pszVerificationText = TR(L"Iniciar con Windows", L"Start with Windows");
    tc.pszFooter = footer.c_str();
    tc.pszFooterIcon = TD_INFORMATION_ICON;
    tc.pfCallback = [](HWND, UINT n, WPARAM, LPARAM lp, LONG_PTR) -> HRESULT {
        if (n == TDN_HYPERLINK_CLICKED) ShellExecuteW(nullptr, L"open", (LPCWSTR)lp, nullptr, nullptr, SW_SHOWNORMAL);
        return S_OK;
    };
    int btn = 0; BOOL verif = TRUE;
    if (FAILED(TaskDialogIndirect(&tc, &btn, nullptr, &verif)) || btn != 1001) return 1;

    DWORD err = Install(verif != FALSE);
    TASKDIALOGCONFIG d{ sizeof(d) };
    d.hInstance = hi;
    d.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | (ico && !err ? TDF_USE_HICON_MAIN : 0);
    d.dwCommonButtons = TDCBF_OK_BUTTON;
    d.pszWindowTitle = kTitle;
    std::wstring msg;
    if (err) {
        wchar_t* sys = nullptr;
        FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, err, 0, (LPWSTR)&sys, 0, nullptr);
        msg = TR(L"No se pudo copiar el programa.\n\n", L"The program could not be copied.\n\n") + std::wstring(sys ? sys : L"") +
              TR(L"\nCierra F1Zero Dock e int\u00e9ntalo de nuevo.", L"\nClose F1Zero Dock and try again.");
        LocalFree(sys);
        d.pszMainIcon = TD_ERROR_ICON;
        d.pszMainInstruction = TR(L"La instalaci\u00f3n no se complet\u00f3", L"Setup did not finish");
    } else {
        msg = gEn ?
              L"F1Zero Dock is up and running.\n\n"
              L"\u2022 Win+Alt+Space opens the command palette.\n"
              L"\u2022 Right-click the dock: position, monitor, appearance, language and more.\n"
              L"\u2022 Right-click the logo: choose which app it opens or use your own GIF.\n"
              L"\u2022 Drag programs, folders or files onto the dock to pin them.\n"
              L"\u2022 The small bar at the end opens \u201cAbout\u201d.\n\n"
              L"To uninstall: Settings \u2192 Apps \u2192 F1Zero Dock." :
              L"F1Zero Dock ya est\u00e1 funcionando.\n\n"
              L"\u2022 Win+Alt+Espacio abre la paleta de comandos.\n"
              L"\u2022 Clic derecho en el dock: posici\u00f3n, monitor, apariencia, idioma y m\u00e1s.\n"
              L"\u2022 Clic derecho en el logo: elige qu\u00e9 app abre o pon tu propio GIF.\n"
              L"\u2022 Arrastra programas, carpetas o archivos al dock para anclarlos.\n"
              L"\u2022 La barrita al final abre \u201cAcerca de\u201d.\n\n"
              L"Para desinstalar: Configuraci\u00f3n \u2192 Aplicaciones \u2192 F1Zero Dock.";
        d.hMainIcon = ico;
        d.pszMainInstruction = TR(L"\u00a1Listo!", L"All set!");
    }
    d.pszContent = msg.c_str();
    TaskDialogIndirect(&d, nullptr, nullptr, nullptr);
    return (int)err;
}
