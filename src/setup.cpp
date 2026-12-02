// =====================================================================
//  Instalador de F1Zero Dock (F1ZeroDock-Setup.exe)
//  Lleva el programa incrustado; instala solo para el usuario actual
//  (sin administrador) en %LOCALAPPDATA%\Programs\F1ZeroDock.
//  Uso: F1ZeroDock-Setup.exe [/silent | /S | /quiet | /verysilent] [/nostartup] [/launch]
//    Modo silencioso: sin ventanas; no abre la barra (salvo que ya estuviera
//    abierta o se pase /launch). Elevado (admin/SYSTEM) instala para todo el
//    equipo en Program Files + HKLM; sin elevar, por usuario. Desinstalar en silencio:
//    "%LOCALAPPDATA%\Programs\F1ZeroDock\F1ZeroDock.exe" --uninstall --quiet
//  Codigos de salida: 0 = correcto, 1602 = cancelado, 1618 = otra instalacion
//    en curso, 112 = disco lleno, otro = código de error de Windows.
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

static const wchar_t* kVer = L"1.0.3";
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
static bool StopDock() {
#ifdef F1Z_TEST
    return false;   // compilacion de prueba: no toca la barra que ya este abierta
#endif
    HWND w = FindWindowW(L"F1ZeroDockWnd", nullptr);
    if (!w) return false;
    DWORD pid = 0; GetWindowThreadProcessId(w, &pid);
    PostMessageW(w, WM_APP + 2, 3, 0);   // WM_APPCMD / CMD_EXIT
    if (HANDLE h = OpenProcess(SYNCHRONIZE | PROCESS_TERMINATE, FALSE, pid)) {
        if (WaitForSingleObject(h, 4000) != WAIT_OBJECT_0) TerminateProcess(h, 0);
        CloseHandle(h);
    }
    Sleep(300);
    return true;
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

// Si el instalador corre elevado (administrador, SYSTEM, despliegues de empresa o pruebas de la
// Microsoft Store) se instala para todo el equipo: Program Files + HKLM + menu Inicio comun.
// Si no, por usuario (sin administrador): %LOCALAPPDATA%\Programs + HKCU.
static bool IsElevated() {
    bool r = false; HANDLE t = nullptr;
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &t)) {
        TOKEN_ELEVATION e{}; DWORD n = 0;
        if (GetTokenInformation(t, TokenElevation, &e, sizeof(e), &n)) r = e.TokenIsElevated != 0;
        CloseHandle(t);
    }
    return r;
}
static bool gMachine = false;
static std::wstring InstallDir() {
    return gMachine ? KF(FOLDERID_ProgramFiles) + L"\\F1ZeroDock" : KF(FOLDERID_LocalAppData) + L"\\Programs\\F1ZeroDock";
}
static DWORD Install(bool startup, bool launch) {
    HKEY root = gMachine ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER;
    std::wstring dir = InstallDir();
    std::wstring exe = dir + L"\\F1ZeroDock.exe";
    int dr = SHCreateDirectoryExW(nullptr, dir.c_str(), nullptr);
    if (dr != ERROR_SUCCESS && dr != ERROR_ALREADY_EXISTS && dr != ERROR_FILE_EXISTS) return (DWORD)dr;
    bool wasRunning = StopDock();
    if (DWORD e = WritePayload(exe)) {
        if (wasRunning) ShellExecuteW(nullptr, L"open", exe.c_str(), nullptr, dir.c_str(), SW_SHOWNORMAL);
        return e;
    }
    Shortcut(exe, KF(gMachine ? FOLDERID_CommonPrograms : FOLDERID_Programs) + L"\\F1Zero Dock.lnk");
    HKEY k;
    if (RegCreateKeyExW(root, kRunKey, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr) == ERROR_SUCCESS) {
        if (startup) SetStr(k, L"F1ZeroDock", L"\"" + exe + L"\"");
        else RegDeleteValueW(k, L"F1ZeroDock");
        RegCloseKey(k);
    }
    DWORD rr = RegCreateKeyExW(root, kUninstKey, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr);
    if (rr != ERROR_SUCCESS) return rr;
    {
        SYSTEMTIME st; GetLocalTime(&st);
        wchar_t date[16]; swprintf_s(date, L"%04u%02u%02u", st.wYear, st.wMonth, st.wDay);
        SetStr(k, L"DisplayName", L"F1Zero Dock");
        SetStr(k, L"DisplayVersion", kVer);
        SetStr(k, L"Publisher", kAuthor);
        SetStr(k, L"Comments", TR(L"Barra ligera para Windows 11", L"Lightweight bar for Windows 11"));
        SetStr(k, L"Contact", kEmail);
        SetStr(k, L"InstallDate", date);
        SetStr(k, L"URLUpdateInfo", std::wstring(kRepo) + L"/releases");
        SetDw(k, L"Language", GetUserDefaultUILanguage());
        SetDw(k, L"VersionMajor", 1); SetDw(k, L"VersionMinor", 0);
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
    if (launch || wasRunning) ShellExecuteW(nullptr, L"open", exe.c_str(), nullptr, dir.c_str(), SW_SHOWNORMAL);
    return 0;
}
static bool HasArg(int argc, wchar_t** argv, std::initializer_list<const wchar_t*> names) {
    for (int i = 1; i < argc; i++) {
        const wchar_t* a = argv[i];
        while (*a == L'/' || *a == L'-') a++;   // /S, -S, --silent...
        for (auto n : names) if (!_wcsicmp(a, n)) return true;
    }
    return false;
}

int WINAPI wWinMain(HINSTANCE hi, HINSTANCE, PWSTR cmd, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    gEn = PRIMARYLANGID(GetUserDefaultUILanguage()) != LANG_SPANISH;
    int argc = 0; wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    bool silent = HasArg(argc, argv, { L"s", L"silent", L"verysilent", L"quiet", L"q", L"qn", L"passive" });
    bool startup = !HasArg(argc, argv, { L"nostartup" });
    bool launch = HasArg(argc, argv, { L"launch" });
    LocalFree(argv);
    // Una sola instalacion a la vez (codigo estandar 1618 = ERROR_INSTALL_ALREADY_RUNNING).
    HANDLE mtx = CreateMutexW(nullptr, TRUE, L"Local\\F1ZeroDock.Setup");
    if (mtx && GetLastError() == ERROR_ALREADY_EXISTS) return ERROR_INSTALL_ALREADY_RUNNING;
    gMachine = IsElevated();
    if (silent) return (int)Install(startup, launch);

    HICON ico = nullptr;
    LoadIconWithScaleDown(hi, MAKEINTRESOURCEW(1), 64, 64, &ico);
    std::wstring dir = InstallDir();
    bool upgrade = GetFileAttributesW((dir + L"\\F1ZeroDock.exe").c_str()) != INVALID_FILE_ATTRIBUTES;
    std::wstring content = gEn ?
        L"A lightweight bar for Windows 11: animated logo, quick shortcuts, CPU/RAM/GPU/disk/network monitor, "
        L"clock with calendar and a command palette. No PowerToys, no .NET, under 1 MB.\n\n" +
        std::wstring(gMachine ? L"It installs for all users of this PC in:\n" : L"It installs just for your user (no administrator permission needed) in:\n") + dir :
        L"Barra ligera para Windows 11: logo animado, accesos r\u00e1pidos, monitor de CPU/RAM/GPU/disco/red, "
        L"reloj con calendario y paleta de comandos. Sin PowerToys, sin .NET, menos de 1 MB.\n\n" +
        std::wstring(gMachine ? L"Se instala para todos los usuarios de este equipo en:\n" : L"Se instala solo para tu usuario (no pide permisos de administrador) en:\n") + dir;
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
    tc.pszMainInstruction = upgrade ? TR(L"Actualizar F1Zero Dock 1.0.3", L"Update F1Zero Dock 1.0.3") : L"F1Zero Dock 1.0.3";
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
    if (FAILED(TaskDialogIndirect(&tc, &btn, nullptr, &verif)) || btn != 1001) return ERROR_INSTALL_USEREXIT;   // 1602

    DWORD err = Install(verif != FALSE, true);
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
