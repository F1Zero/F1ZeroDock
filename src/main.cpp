// =====================================================================
//  F1Zero Dock 1.0.4 — barra/dock ligera para Windows 11
//  Win32 + Direct2D + DirectWrite. Sin .NET, sin WebView, sin PowerToys.
//  Accesos rapidos, monitor CPU/RAM/GPU/Disco/Red, reloj + calendario,
//  paleta de comandos (Win+Alt+Espacio), AppBar arriba/abajo/izq/der,
//  ocultamiento automatico, fondo Acrilico/Mica/Desenfoque/Solido.
// =====================================================================
#define NOMINMAX
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#include <winsock2.h>
#include <ws2ipdef.h>
#include <windows.h>
#include <windowsx.h>
#include <iphlpapi.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <shlwapi.h>
#include <shellscalingapi.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <uxtheme.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wincodec.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <powrprof.h>
#include <psapi.h>
#include <appmodel.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.ApplicationModel.h>
#include <string>
#include <vector>
#include <map>
#include <set>
#include <mutex>
#include <thread>
#include <atomic>
#include <algorithm>
#include <cmath>
#include <cwchar>
#include <cwctype>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "shcore.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "uxtheme.lib")
#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "pdh.lib")
#pragma comment(lib, "iphlpapi.lib")
#pragma comment(lib, "powrprof.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "normaliz.lib")
#pragma comment(lib, "windowsapp.lib")
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

#define APP_NAME L"F1Zero Dock"
#define APP_VER  L"1.0.4"
#define APP_AUTHOR L"Fernando Eduardo Balmes Moguel"
#define APP_EMAIL  L"fbdxaudio@gmail.com"
#define APP_REPO   L"https://github.com/F1Zero/F1ZeroDock"

static const wchar_t* kDockClass = L"F1ZeroDockWnd";
static const wchar_t* kCalClass  = L"F1ZeroCalWnd";
static const wchar_t* kPalClass  = L"F1ZeroPalWnd";
static const wchar_t* kAboutClass = L"F1ZeroAboutWnd";
static const wchar_t* kRunKey    = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";

enum { WM_APPBAR = WM_APP + 1, WM_APPCMD, WM_APPSREADY, WM_VIZWAKE };
enum { T_TICK = 1, T_HIDE, T_CARET, T_FLASH, T_ANIM, T_VIZ };
enum { CMD_PALETTE = 1, CMD_CALENDAR, CMD_EXIT, CMD_RELOAD, CMD_ABOUT };

// ------------------------------------------------------------------ globals
static HINSTANCE gInst;
static ID2D1Factory* gD2D;
static IDWriteFactory* gDW;
static IWICImagingFactory* gWIC;
static ID2D1StrokeStyle* gRoundCap;
static std::wstring gTextFont = L"Segoe UI Variable Text";
static std::wstring gIconFont = L"Segoe Fluent Icons";
static std::wstring gCfgPath, gCfgDir, gExePath;
static bool gEn = false;          // true = interfaz en ingles
static bool gSysEs = true;        // Windows esta en espanol
static const wchar_t* TR(const wchar_t* es, const wchar_t* en) { return gEn ? en : es; }
// configuracion regional para fechas: la del usuario si coincide con el idioma elegido
static const wchar_t* Loc() { return gEn == !gSysEs ? LOCALE_NAME_USER_DEFAULT : (gEn ? L"en-US" : L"es-MX"); }
static void DetectSystemLang() { gSysEs = PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_SPANISH; }

// ------------------------------------------------------------------ config
enum { BK_ACRYLIC = 0, BK_MICA, BK_BLUR, BK_SOLID };
struct DockItem { std::wstring path, name; };
struct Config {
    int edge = ABE_TOP;
    std::wstring monitor;
    bool autoHide = false;
    int backdrop = BK_ACRYLIC;
    int size = 40;
    int theme = 0;          // 0 auto, 1 oscuro, 2 claro
    int timeFmt = 0;        // 0 regional, 1 24h, 2 12h
    int lang = 0;           // 0 automatico (Windows), 1 espanol, 2 ingles
    bool showCpu = true, showRam = true, showGpu = true, showDisk = true, showNet = true;
    bool showSeconds = false, showDate = true, netBits = true;
    bool showLogo = true, animate = true;
    bool showViz = true, vizDust = true;   // visualizador de musica y polvo de estrellas
    std::wstring logoGif, logoApp, logoName;
    std::vector<DockItem> items;
} cfg;

// ------------------------------------------------------------------ helpers
static std::wstring Lower(std::wstring s) { if (!s.empty()) CharLowerBuffW(&s[0], (DWORD)s.size()); return s; }
static std::wstring Cap(std::wstring s) { if (!s.empty()) s[0] = (wchar_t)towupper(s[0]); return s; }
static std::wstring Trim(const std::wstring& s) {
    size_t a = s.find_first_not_of(L" \t\r\n"), b = s.find_last_not_of(L" \t\r\n");
    return a == std::wstring::npos ? L"" : s.substr(a, b - a + 1);
}
static std::wstring Norm(const std::wstring& s) {
    if (s.empty()) return s;
    std::wstring d;
    int n = NormalizeString(NormalizationD, s.c_str(), (int)s.size(), nullptr, 0);
    if (n > 0) { d.resize(n); n = NormalizeString(NormalizationD, s.c_str(), (int)s.size(), &d[0], n); if (n > 0) d.resize(n); else d = s; }
    else d = s;
    std::wstring o; o.reserve(d.size());
    for (wchar_t c : d) if (c < 0x300 || c > 0x36F) o.push_back(c);
    return Lower(o);
}
static bool StartsWithI(const std::wstring& s, const wchar_t* p) { size_t n = wcslen(p); return s.size() >= n && _wcsnicmp(s.c_str(), p, n) == 0; }
static std::wstring Fmt(const wchar_t* f, ...) { wchar_t b[512]; va_list a; va_start(a, f); vswprintf(b, 512, f, a); va_end(a); return b; }
static D2D1_COLOR_F Col(UINT rgb, float a = 1.f) { return D2D1::ColorF(rgb, a); }
static D2D1_COLOR_F WithA(D2D1_COLOR_F c, float a) { c.a = a; return c; }
static D2D1_RECT_F Inset(D2D1_RECT_F r, float dx, float dy) { return D2D1::RectF(r.left + dx, r.top + dy, r.right - dx, r.bottom - dy); }
static bool In(D2D1_RECT_F r, float x, float y) { return x >= r.left && x < r.right && y >= r.top && y < r.bottom; }
static float ScaleOf(HWND h) { UINT d = h ? GetDpiForWindow(h) : 96; return (d ? d : 96) / 96.f; }

static std::wstring KnownFolder(REFKNOWNFOLDERID id) {
    PWSTR p = nullptr; std::wstring r;
    if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &p))) r = p;
    CoTaskMemFree(p); return r;
}
static std::wstring ShellName(const std::wstring& path) {
    std::wstring r; IShellItem* si = nullptr;
    if (SUCCEEDED(SHCreateItemFromParsingName(path.c_str(), nullptr, IID_PPV_ARGS(&si)))) {
        PWSTR n = nullptr;
        if (SUCCEEDED(si->GetDisplayName(SIGDN_NORMALDISPLAY, &n))) { r = n; CoTaskMemFree(n); }
        si->Release();
    }
    if (r.empty()) { r = path; size_t k = r.find_last_of(L"\\/"); if (k != std::wstring::npos && k + 1 < r.size()) r = r.substr(k + 1); }
    return r;
}
static bool ShellExists(const std::wstring& path) {
    IShellItem* si = nullptr;
    if (SUCCEEDED(SHCreateItemFromParsingName(path.c_str(), nullptr, IID_PPV_ARGS(&si)))) { si->Release(); return true; }
    return false;
}

// ------------------------------------------------------------------ ini
static std::wstring IniGet(const wchar_t* s, const wchar_t* k, const wchar_t* def) {
    std::wstring b(4096, 0);
    DWORD n = GetPrivateProfileStringW(s, k, def, &b[0], (DWORD)b.size(), gCfgPath.c_str());
    b.resize(n); return b;
}
static int IniInt(const wchar_t* s, const wchar_t* k, int def) { return (int)GetPrivateProfileIntW(s, k, def, gCfgPath.c_str()); }
static void IniSet(const wchar_t* s, const wchar_t* k, const std::wstring& v) { WritePrivateProfileStringW(s, k, v.c_str(), gCfgPath.c_str()); }
static void IniSetI(const wchar_t* s, const wchar_t* k, int v) { IniSet(s, k, std::to_wstring(v)); }

static const wchar_t* kEdges[] = { L"left", L"top", L"right", L"bottom" };
static const wchar_t* kBacks[] = { L"acrylic", L"mica", L"blur", L"solid" };
static const wchar_t* kThemes[] = { L"auto", L"dark", L"light" };
static const wchar_t* kTimes[] = { L"auto", L"24", L"12" };
static const wchar_t* kLangs[] = { L"auto", L"es", L"en" };
static void ApplyLang() { gEn = cfg.lang == 2 || (cfg.lang == 0 && !gSysEs); }
static int FindStr(const wchar_t* const* a, int n, const std::wstring& v, int def) {
    for (int i = 0; i < n; i++) if (_wcsicmp(a[i], v.c_str()) == 0) return i;
    return def;
}

static void SaveConfig() {
    if (GetFileAttributesW(gCfgPath.c_str()) == INVALID_FILE_ATTRIBUTES) {
        HANDLE h = CreateFileW(gCfgPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, 0, nullptr);
        if (h != INVALID_HANDLE_VALUE) { BYTE bom[2] = { 0xFF, 0xFE }; DWORD w; WriteFile(h, bom, 2, &w, nullptr); CloseHandle(h); }
    }
    const wchar_t* S = L"Dock";
    IniSet(S, L"Position", kEdges[cfg.edge]);
    IniSet(S, L"Monitor", cfg.monitor);
    IniSetI(S, L"AutoHide", cfg.autoHide);
    IniSet(S, L"Backdrop", kBacks[cfg.backdrop]);
    IniSetI(S, L"Size", cfg.size);
    IniSet(S, L"Theme", kThemes[cfg.theme]);
    IniSet(S, L"TimeFormat", kTimes[cfg.timeFmt]);
    IniSet(S, L"Language", kLangs[cfg.lang]);
    S = L"Modules";
    IniSetI(S, L"CPU", cfg.showCpu); IniSetI(S, L"RAM", cfg.showRam); IniSetI(S, L"GPU", cfg.showGpu);
    IniSetI(S, L"Disk", cfg.showDisk); IniSetI(S, L"Network", cfg.showNet);
    IniSetI(S, L"Seconds", cfg.showSeconds); IniSetI(S, L"Date", cfg.showDate);
    IniSet(S, L"NetUnits", cfg.netBits ? L"bits" : L"bytes");
    IniSetI(S, L"Visualizer", cfg.showViz); IniSetI(S, L"Stardust", cfg.vizDust);
    S = L"Logo";
    IniSetI(S, L"Show", cfg.showLogo); IniSetI(S, L"Animate", cfg.animate);
    IniSet(S, L"Gif", cfg.logoGif); IniSet(S, L"App", cfg.logoApp); IniSet(S, L"Name", cfg.logoName);
    WritePrivateProfileStringW(L"Items", nullptr, nullptr, gCfgPath.c_str());
    for (size_t i = 0; i < cfg.items.size(); i++)
        IniSet(L"Items", std::to_wstring(i + 1).c_str(), cfg.items[i].path + L"|" + cfg.items[i].name);
}

static void DefaultItems() {
    cfg.items.clear();
    auto add = [](const std::wstring& p) { if (!p.empty() && ShellExists(p)) cfg.items.push_back({ p, ShellName(p) }); };
    add(L"shell:MyComputerFolder");
    add(KnownFolder(FOLDERID_Documents));
    add(KnownFolder(FOLDERID_Downloads));
    const wchar_t* chrome[] = { L"C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe",
                                L"C:\\Program Files (x86)\\Google\\Chrome\\Application\\chrome.exe" };
    for (auto c : chrome) if (GetFileAttributesW(c) != INVALID_FILE_ATTRIBUTES) { cfg.items.push_back({ c, L"Google Chrome" }); break; }
    add(L"shell:AppsFolder\\Microsoft.WindowsTerminal_8wekyb3d8bbwe!App");
    add(L"shell:AppsFolder\\windows.immersivecontrolpanel_cw5n1h2txyewy!microsoft.windows.immersivecontrolpanel");
}

static void LoadConfig() {
    bool fresh = GetFileAttributesW(gCfgPath.c_str()) == INVALID_FILE_ATTRIBUTES;
    const wchar_t* S = L"Dock";
    cfg.edge = FindStr(kEdges, 4, IniGet(S, L"Position", L"top"), ABE_TOP);
    cfg.monitor = IniGet(S, L"Monitor", L"");
    cfg.autoHide = IniInt(S, L"AutoHide", 0) != 0;
    cfg.backdrop = FindStr(kBacks, 4, IniGet(S, L"Backdrop", L"acrylic"), BK_ACRYLIC);
    cfg.size = std::min(64, std::max(28, IniInt(S, L"Size", 40)));
    cfg.theme = FindStr(kThemes, 3, IniGet(S, L"Theme", L"auto"), 0);
    cfg.timeFmt = FindStr(kTimes, 3, IniGet(S, L"TimeFormat", L"auto"), 0);
    cfg.lang = FindStr(kLangs, 3, IniGet(S, L"Language", L"auto"), 0);
    ApplyLang();
    S = L"Modules";
    cfg.showCpu = IniInt(S, L"CPU", 1) != 0; cfg.showRam = IniInt(S, L"RAM", 1) != 0; cfg.showGpu = IniInt(S, L"GPU", 1) != 0;
    cfg.showDisk = IniInt(S, L"Disk", 1) != 0; cfg.showNet = IniInt(S, L"Network", 1) != 0;
    cfg.showSeconds = IniInt(S, L"Seconds", 0) != 0; cfg.showDate = IniInt(S, L"Date", 1) != 0;
    cfg.netBits = _wcsicmp(IniGet(S, L"NetUnits", L"bits").c_str(), L"bytes") != 0;
    cfg.showViz = IniInt(S, L"Visualizer", 1) != 0; cfg.vizDust = IniInt(S, L"Stardust", 1) != 0;
    S = L"Logo";
    cfg.showLogo = IniInt(S, L"Show", 1) != 0; cfg.animate = IniInt(S, L"Animate", 1) != 0;
    cfg.logoGif = IniGet(S, L"Gif", L""); cfg.logoApp = IniGet(S, L"App", L""); cfg.logoName = IniGet(S, L"Name", L"");
    if (cfg.logoGif.empty()) {   // logo.gif dejado junto a la configuracion (lo copia el instalador)
        std::wstring def = gCfgDir + L"\\logo.gif";
        if (GetFileAttributesW(def.c_str()) != INVALID_FILE_ATTRIBUTES) cfg.logoGif = def;
    }
    cfg.items.clear();
    for (int i = 1; i <= 300; i++) {
        std::wstring v = IniGet(L"Items", std::to_wstring(i).c_str(), L"");
        if (v.empty()) break;
        size_t bar = v.find(L'|');
        DockItem it; it.path = Trim(bar == std::wstring::npos ? v : v.substr(0, bar));
        it.name = bar == std::wstring::npos ? L"" : Trim(v.substr(bar + 1));
        if (it.path.empty()) continue;
        if (it.name.empty()) it.name = ShellName(it.path);
        cfg.items.push_back(it);
    }
    if (fresh) { DefaultItems(); SaveConfig(); }
}

// ------------------------------------------------------------------ theme
struct Theme {
    bool dark = true;
    D2D1_COLOR_F text, dim, hover, press, ringBg, accent, onAccent, warn, crit, up, solid, tint, line, sel;
} TH;

static bool SystemDark() {
    DWORD v = 0, sz = sizeof(v);
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                     L"SystemUsesLightTheme", RRF_RT_REG_DWORD, nullptr, &v, &sz) == ERROR_SUCCESS) return v == 0;
    return true;
}
static void LoadTheme() {
    TH.dark = cfg.theme == 1 ? true : cfg.theme == 2 ? false : SystemDark();
    BYTE pal[32]; DWORD sz = sizeof(pal);
    bool got = RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Accent",
                            L"AccentPalette", RRF_RT_REG_BINARY, nullptr, pal, &sz) == ERROR_SUCCESS && sz >= 32;
    if (TH.dark) {
        TH.text = Col(0xFFFFFF); TH.dim = Col(0xFFFFFF, 0.62f); TH.hover = Col(0xFFFFFF, 0.085f); TH.press = Col(0xFFFFFF, 0.05f);
        TH.ringBg = Col(0xFFFFFF, 0.16f); TH.warn = Col(0xFFC83D); TH.crit = Col(0xFF6B6B); TH.up = Col(0xF7A35C);
        TH.solid = Col(0x202020); TH.tint = Col(0x1C1C1C, 0.62f); TH.line = Col(0xFFFFFF, 0.08f); TH.sel = Col(0xFFFFFF, 0.11f);
        TH.accent = got ? D2D1::ColorF(pal[4] / 255.f, pal[5] / 255.f, pal[6] / 255.f) : Col(0x60CDFF);
        TH.onAccent = Col(0x000000);
    } else {
        TH.text = Col(0x000000, 0.9f); TH.dim = Col(0x000000, 0.58f); TH.hover = Col(0x000000, 0.06f); TH.press = Col(0x000000, 0.035f);
        TH.ringBg = Col(0x000000, 0.12f); TH.warn = Col(0x9D5D00); TH.crit = Col(0xC42B1C); TH.up = Col(0xC25E00);
        TH.solid = Col(0xF3F3F3); TH.tint = Col(0xF3F3F3, 0.62f); TH.line = Col(0x000000, 0.08f); TH.sel = Col(0x000000, 0.07f);
        TH.accent = got ? D2D1::ColorF(pal[16] / 255.f, pal[17] / 255.f, pal[18] / 255.f) : Col(0x005FB8);
        TH.onAccent = Col(0xFFFFFF);
    }
}

// dark/light context menus (uxtheme ordinal 135/136)
static void ApplyMenuTheme() {
    HMODULE ux = GetModuleHandleW(L"uxtheme.dll");
    if (!ux) ux = LoadLibraryW(L"uxtheme.dll");
    if (!ux) return;
    typedef int (WINAPI* SetPrefMode)(int);
    typedef void (WINAPI* Flush)();
    auto sp = (SetPrefMode)GetProcAddress(ux, MAKEINTRESOURCEA(135));
    auto fl = (Flush)GetProcAddress(ux, MAKEINTRESOURCEA(136));
    if (sp) sp(TH.dark ? 2 : 3);
    if (fl) fl();
}

// backdrop: acrylic (accent policy / DWM), mica, blur, solid
struct ACCENT_POLICY { int AccentState; int AccentFlags; DWORD GradientColor; int AnimationId; };
struct WINCOMPATTRDATA { int Attrib; PVOID pvData; SIZE_T cbData; };
static void SetAccent(HWND h, int state, DWORD abgr) {
    typedef BOOL(WINAPI* pSWCA)(HWND, WINCOMPATTRDATA*);
    static pSWCA f = (pSWCA)GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetWindowCompositionAttribute");
    if (!f) return;
    ACCENT_POLICY ap{ state, state ? 2 : 0, abgr, 0 };
    WINCOMPATTRDATA d{ 19, &ap, sizeof(ap) };
    f(h, &d);
}
static void ApplyBackdrop(HWND h, bool popup) {
    BOOL dark = TH.dark;
    DwmSetWindowAttribute(h, 20 /*DWMWA_USE_IMMERSIVE_DARK_MODE*/, &dark, sizeof(dark));
    MARGINS m{ -1, -1, -1, -1 };
    DwmExtendFrameIntoClientArea(h, &m);
    int corner = popup ? 2 : 1;
    DwmSetWindowAttribute(h, 33 /*DWMWA_WINDOW_CORNER_PREFERENCE*/, &corner, sizeof(corner));
    if (!popup) { COLORREF none = 0xFFFFFFFE; DwmSetWindowAttribute(h, 34 /*DWMWA_BORDER_COLOR*/, &none, sizeof(none)); }
    DWORD tint = TH.dark ? 0xA0202020 : 0xA0F3F3F3;
    int sb = 1;
    switch (cfg.backdrop) {
    case BK_SOLID: SetAccent(h, 0, 0); sb = 1; break;
    case BK_MICA:  SetAccent(h, 0, 0); sb = popup ? 3 : 2; break;
    case BK_BLUR:  SetAccent(h, 3, tint); sb = 1; break;
    default:
        if (popup) { SetAccent(h, 0, 0); sb = 3; }
        else { SetAccent(h, 4, tint); sb = 1; }
    }
    DwmSetWindowAttribute(h, 38 /*DWMWA_SYSTEMBACKDROP_TYPE*/, &sb, sizeof(sb));
}

// ------------------------------------------------------------------ text
static std::map<std::wstring, IDWriteTextFormat*> gFmts;
static IDWriteTextFormat* TF(float size, int weight = 400, bool icon = false) {
    std::wstring key = Fmt(L"%d|%d|%d", (int)(size * 10), weight, (int)icon);
    auto it = gFmts.find(key);
    if (it != gFmts.end()) return it->second;
    IDWriteTextFormat* f = nullptr;
    gDW->CreateTextFormat(icon ? gIconFont.c_str() : gTextFont.c_str(), nullptr, (DWRITE_FONT_WEIGHT)weight,
                          DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, size, L"es-mx", &f);
    if (f) {
        f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        DWRITE_TRIMMING tr{ DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0 };
        IDWriteInlineObject* sign = nullptr;
        gDW->CreateEllipsisTrimmingSign(f, &sign);
        f->SetTrimming(&tr, sign);
        if (sign) sign->Release();
    }
    gFmts[key] = f;
    return f;
}
static float Measure(const std::wstring& t, IDWriteTextFormat* f) {
    if (t.empty() || !f) return 0;
    IDWriteTextLayout* l = nullptr;
    if (FAILED(gDW->CreateTextLayout(t.c_str(), (UINT32)t.size(), f, 4096, 512, &l))) return 0;
    DWRITE_TEXT_METRICS m{}; l->GetMetrics(&m); l->Release();
    return m.widthIncludingTrailingWhitespace;
}
static bool FontExists(const wchar_t* fam) {
    IDWriteFontCollection* c = nullptr; UINT32 idx; BOOL ok = FALSE;
    if (SUCCEEDED(gDW->GetSystemFontCollection(&c))) { c->FindFamilyName(fam, &idx, &ok); c->Release(); }
    return ok != FALSE;
}

// ------------------------------------------------------------------ icons
static std::map<std::wstring, IWICBitmap*> gWicIcons;
static IWICBitmap* ShellIconWic(const std::wstring& path, int px) {
    std::wstring key = path + L"#" + std::to_wstring(px);
    auto it = gWicIcons.find(key);
    if (it != gWicIcons.end()) return it->second;
    IWICBitmap* out = nullptr;
    IShellItemImageFactory* f = nullptr;
    if (SUCCEEDED(SHCreateItemFromParsingName(path.c_str(), nullptr, IID_PPV_ARGS(&f)))) {
        HBITMAP hb = nullptr; SIZE sz{ px, px };
        if (SUCCEEDED(f->GetImage(sz, SIIGBF_ICONONLY, &hb)) && hb) {
            IWICBitmap* wb = nullptr;
            if (SUCCEEDED(gWIC->CreateBitmapFromHBITMAP(hb, nullptr, WICBitmapUsePremultipliedAlpha, &wb))) {
                IWICFormatConverter* cv = nullptr;
                if (SUCCEEDED(gWIC->CreateFormatConverter(&cv))) {
                    if (SUCCEEDED(cv->Initialize(wb, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)))
                        gWIC->CreateBitmapFromSource(cv, WICBitmapCacheOnLoad, &out);
                    cv->Release();
                }
                wb->Release();
            }
            DeleteObject(hb);
        }
        f->Release();
    }
    gWicIcons[key] = out;
    return out;
}

// ------------------------------------------------------------------ animated GIF logo
struct GifAnim { std::vector<IWICBitmap*> frames; std::vector<UINT> delays; std::wstring src; int hpx = -1; int gen = 0; float aspect = 1.f; } GA;
static UINT MetaU(IWICMetadataQueryReader* q, const wchar_t* name, UINT def) {
    PROPVARIANT v; PropVariantInit(&v); UINT r = def;
    if (q && SUCCEEDED(q->GetMetadataByName(name, &v))) {
        if (v.vt == VT_UI2) r = v.uiVal; else if (v.vt == VT_UI1) r = v.bVal; else if (v.vt == VT_UI4) r = v.ulVal;
    }
    PropVariantClear(&v); return r;
}
static void GifFree() { for (auto f : GA.frames) if (f) f->Release(); GA.frames.clear(); GA.delays.clear(); }
template <class F> static void GifCompose(IWICBitmapDecoder* dec, UINT W, UINT H, F onFrame) {
    UINT n = 0; dec->GetFrameCount(&n);
    std::vector<UINT> canvas((size_t)W * H, 0), saved;
    UINT prevDisp = 0; UINT px0 = 0, py0 = 0, pw = 0, ph = 0;
    for (UINT i = 0; i < n && i < 1000; i++) {
        IWICBitmapFrameDecode* fr = nullptr;
        if (FAILED(dec->GetFrame(i, &fr))) break;
        IWICMetadataQueryReader* q = nullptr; fr->GetMetadataQueryReader(&q);
        UINT fx = MetaU(q, L"/imgdesc/Left", 0), fy = MetaU(q, L"/imgdesc/Top", 0);
        UINT delay = MetaU(q, L"/grctlext/Delay", 10), disp = MetaU(q, L"/grctlext/Disposal", 0);
        if (q) q->Release();
        if (prevDisp == 2) {
            for (UINT y = py0; y < py0 + ph && y < H; y++) for (UINT x = px0; x < px0 + pw && x < W; x++) canvas[(size_t)y * W + x] = 0;
        } else if (prevDisp == 3 && !saved.empty()) canvas = saved;
        if (disp == 3) saved = canvas;
        UINT fw = 0, fh = 0; fr->GetSize(&fw, &fh);
        IWICFormatConverter* cv = nullptr;
        if (SUCCEEDED(gWIC->CreateFormatConverter(&cv)) &&
            SUCCEEDED(cv->Initialize(fr, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom))) {
            std::vector<UINT> px((size_t)fw * fh);
            if (SUCCEEDED(cv->CopyPixels(nullptr, fw * 4, (UINT)px.size() * 4, (BYTE*)px.data()))) {
                for (UINT y = 0; y < fh; y++) for (UINT x = 0; x < fw; x++) {
                    UINT cx = fx + x, cy = fy + y;
                    if (cx >= W || cy >= H) continue;
                    UINT p = px[(size_t)y * fw + x], a = p >> 24;
                    if (a == 255) canvas[(size_t)cy * W + cx] = p;
                    else if (a) {   // mezcla premultiplicada
                        UINT d = canvas[(size_t)cy * W + cx], r = 0;
                        for (int sh = 0; sh < 32; sh += 8) {
                            UINT s = (p >> sh) & 255, dd = (d >> sh) & 255;
                            r |= std::min(255u, s + dd * (255 - a) / 255) << sh;
                        }
                        canvas[(size_t)cy * W + cx] = r;
                    }
                }
            }
        }
        if (cv) cv->Release();
        fr->Release();
        prevDisp = disp; px0 = fx; py0 = fy; pw = fw; ph = fh;
        onFrame(canvas, delay);
    }
}
static bool GifLoad(const std::wstring& path, int hpx) {
    GifFree(); GA.src = path; GA.hpx = hpx; GA.gen++; GA.aspect = 1.f;
    if (hpx < 4) return false;
    IWICBitmapDecoder* dec = nullptr;
    bool ok = !path.empty() && SUCCEEDED(gWIC->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &dec));
    if (!ok) {
        if (HRSRC r = FindResourceW(nullptr, MAKEINTRESOURCEW(2), RT_RCDATA)) {
            HGLOBAL g = LoadResource(nullptr, r);
            if (IStream* st = SHCreateMemStream((const BYTE*)LockResource(g), SizeofResource(nullptr, r))) {
                ok = SUCCEEDED(gWIC->CreateDecoderFromStream(st, nullptr, WICDecodeMetadataCacheOnDemand, &dec));
                st->Release();
            }
        }
    }
    if (!ok || !dec) return false;
    UINT W = 0, H = 0;
    IWICMetadataQueryReader* q = nullptr;
    if (SUCCEEDED(dec->GetMetadataQueryReader(&q))) { W = MetaU(q, L"/logscrdesc/Width", 0); H = MetaU(q, L"/logscrdesc/Height", 0); q->Release(); }
    if (!W || !H) { IWICBitmapFrameDecode* f0 = nullptr; if (SUCCEEDED(dec->GetFrame(0, &f0))) { f0->GetSize(&W, &H); f0->Release(); } }
    if (!W || !H || (UINT64)W * H > 16000000) { dec->Release(); return false; }
    // pasada 1: recorte automatico del area transparente (union de todos los cuadros)
    UINT x0 = W, y0 = H, x1 = 0, y1 = 0;
    GifCompose(dec, W, H, [&](const std::vector<UINT>& c, UINT) {
        for (UINT y = 0; y < H; y++) for (UINT x = 0; x < W; x++)
            if ((c[(size_t)y * W + x] >> 24) > 16) { x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y); }
    });
    if (x1 < x0 || y1 < y0) { x0 = 0; y0 = 0; x1 = W - 1; y1 = H - 1; }
    UINT cw = x1 - x0 + 1, ch = y1 - y0 + 1;
    GA.aspect = (float)cw / ch;
    UINT outH = (UINT)hpx, outW = std::max(1u, (UINT)roundf(outH * GA.aspect));
    // pasada 2: cada cuadro recortado y escalado al alto del dock
    GifCompose(dec, W, H, [&](const std::vector<UINT>& c, UINT delay) {
        IWICBitmap* full = nullptr;
        if (FAILED(gWIC->CreateBitmapFromMemory(W, H, GUID_WICPixelFormat32bppPBGRA, W * 4, W * H * 4, (BYTE*)c.data(), &full))) return;
        IWICBitmapClipper* cl = nullptr; IWICBitmapScaler* sc = nullptr; IWICBitmap* out = nullptr;
        WICRect wr{ (INT)x0, (INT)y0, (INT)cw, (INT)ch };
        if (SUCCEEDED(gWIC->CreateBitmapClipper(&cl)) && SUCCEEDED(cl->Initialize(full, &wr)) &&
            SUCCEEDED(gWIC->CreateBitmapScaler(&sc)) && SUCCEEDED(sc->Initialize(cl, outW, outH, WICBitmapInterpolationModeHighQualityCubic)))
            gWIC->CreateBitmapFromSource(sc, WICBitmapCacheOnLoad, &out);
        if (sc) sc->Release();
        if (cl) cl->Release();
        full->Release();
        if (out) { GA.frames.push_back(out); GA.delays.push_back(std::max(20u, (delay ? delay : 10) * 10)); }
    });
    dec->Release();
    return !GA.frames.empty();
}

// ------------------------------------------------------------------ visualizador de musica (WASAPI loopback)
// Un hilo captura lo que suena en la salida predeterminada, calcula 12 bandas por canal (FFT 2048)
// y deja los niveles 0..1 en gVzLv. Cuando empieza a sonar algo avisa al dock con WM_VIZWAKE.
constexpr int VZ_B = 12, VZ_N = 2048;
static std::mutex gVzMx;
static float gVzLv[2][VZ_B];
static std::atomic<bool> gVzRun{ false }, gVzSound{ false };
static std::thread gVzThr;
static HWND gVzHwnd = nullptr;

static void VzAnalyze(const float* ring, int wpos, float sr, float* out) {
    static float win[VZ_N], twr[VZ_N / 2], twi[VZ_N / 2];
    static bool init = false;
    const double PI2 = 6.283185307179586;
    if (!init) {
        for (int i = 0; i < VZ_N; i++) win[i] = (float)(0.5 - 0.5 * cos(PI2 * i / (VZ_N - 1)));
        for (int k = 0; k < VZ_N / 2; k++) { twr[k] = (float)cos(PI2 * k / VZ_N); twi[k] = (float)-sin(PI2 * k / VZ_N); }
        init = true;
    }
    float re[VZ_N], im[VZ_N];
    for (int i = 0; i < VZ_N; i++) { re[i] = ring[(wpos + i) & (VZ_N - 1)] * win[i]; im[i] = 0; }
    for (int i = 1, j = 0; i < VZ_N; i++) {   // FFT radix-2 iterativa
        int bit = VZ_N >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) { std::swap(re[i], re[j]); std::swap(im[i], im[j]); }
    }
    for (int len = 2; len <= VZ_N; len <<= 1) {
        int half = len / 2, step = VZ_N / len;
        for (int i = 0; i < VZ_N; i += len)
            for (int k = 0; k < half; k++) {
                float wr = twr[k * step], wi = twi[k * step];
                float xr = re[i + k + half], xi = im[i + k + half];
                float vr = xr * wr - xi * wi, vi = xr * wi + xi * wr;
                re[i + k + half] = re[i + k] - vr; im[i + k + half] = im[i + k] - vi;
                re[i + k] += vr; im[i + k] += vi;
            }
    }
    float binHz = sr / VZ_N;
    for (int b = 0; b < VZ_B; b++) {   // bandas logaritmicas de 40 Hz a 16 kHz
        double lo = 40 * pow(400.0, b / (double)VZ_B), hi = 40 * pow(400.0, (b + 1) / (double)VZ_B);
        int k0 = std::max(1, (int)floor(lo / binHz)), k1 = std::min(VZ_N / 2 - 1, std::max(k0, (int)ceil(hi / binHz) - 1));
        double sum = 0;
        for (int k = k0; k <= k1; k++) sum += (double)re[k] * re[k] + (double)im[k] * im[k];
        double amp = sqrt(sum / 1.5) * 4.0 / VZ_N;                          // amplitud equivalente (ventana Hann)
        double db = 20 * log10(amp + 1e-9) + 1.5 * log2(sqrt(lo * hi) / 1000);  // leve realce de agudos
        out[b] = (float)std::min(1.0, std::max(0.0, (db + 58) / 50));   // -58 dB .. -8 dB
    }
}
static float VzSample(const BYTE* p, int bits, bool flt) {
    if (flt) return bits == 64 ? (float)*(const double*)p : *(const float*)p;
    switch (bits) {
    case 8: return (p[0] - 128) / 128.f;
    case 16: return *(const int16_t*)p / 32768.f;
    case 24: { int v = p[0] | (p[1] << 8) | (p[2] << 16); if (v & 0x800000) v -= 0x1000000; return v / 8388608.f; }
    case 32: return *(const int32_t*)p / 2147483648.f;
    }
    return 0;
}
static void VzNap(int ms) { for (int t = 0; t < ms && gVzRun; t += 50) Sleep(50); }
static void VzPublish(const float lv[2][VZ_B]) { std::lock_guard<std::mutex> lk(gVzMx); memcpy(gVzLv, lv, sizeof(gVzLv)); }
static std::wstring VzDefaultId(IMMDeviceEnumerator* en) {
    std::wstring s; IMMDevice* d = nullptr;
    if (en && SUCCEEDED(en->GetDefaultAudioEndpoint(eRender, eConsole, &d))) {
        LPWSTR id = nullptr;
        if (SUCCEEDED(d->GetId(&id)) && id) { s = id; CoTaskMemFree(id); }
        d->Release();
    }
    return s;
}
static void VzThreadProc() {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    static float ring[2][VZ_N];
    const float zero[2][VZ_B] = {};
    IMMDeviceEnumerator* en = nullptr;
    CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&en));
    while (gVzRun) {
        IMMDevice* dev = nullptr; IAudioClient* ac = nullptr; IAudioCaptureClient* cc = nullptr; WAVEFORMATEX* wf = nullptr;
        std::wstring curId = VzDefaultId(en);
        bool ok = en && SUCCEEDED(en->GetDefaultAudioEndpoint(eRender, eConsole, &dev))
               && SUCCEEDED(dev->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, (void**)&ac))
               && SUCCEEDED(ac->GetMixFormat(&wf))
               && SUCCEEDED(ac->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_LOOPBACK, 2000000, 0, wf, nullptr))
               && SUCCEEDED(ac->GetService(IID_PPV_ARGS(&cc)))
               && SUCCEEDED(ac->Start());
        if (ok) {
            int ch = wf->nChannels, bits = wf->wBitsPerSample, bpf = wf->nBlockAlign;
            float sr = (float)wf->nSamplesPerSec;
            bool flt = wf->wFormatTag == WAVE_FORMAT_IEEE_FLOAT ||
                       (wf->wFormatTag == WAVE_FORMAT_EXTENSIBLE && ((WAVEFORMATEXTENSIBLE*)wf)->SubFormat.Data1 == 3);
            memset(ring, 0, sizeof(ring));
            int wpos = 0;
            ULONGLONG lastData = 0, lastSound = 0, lastCheck = GetTickCount64();
            bool published0 = true;
            while (gVzRun) {
                UINT32 pk = 0; size_t got = 0; HRESULT hr;
                while (SUCCEEDED(hr = cc->GetNextPacketSize(&pk)) && pk) {
                    BYTE* data = nullptr; UINT32 fr = 0; DWORD fl = 0;
                    if (FAILED(hr = cc->GetBuffer(&data, &fr, &fl, nullptr, nullptr))) break;
                    bool sil = (fl & AUDCLNT_BUFFERFLAGS_SILENT) != 0;
                    for (UINT32 f = 0; f < fr; f++) {
                        float l = 0, r = 0;
                        if (!sil) { const BYTE* p = data + (size_t)f * bpf; l = VzSample(p, bits, flt); r = ch > 1 ? VzSample(p + bits / 8, bits, flt) : l; }
                        ring[0][wpos] = l; ring[1][wpos] = r; wpos = (wpos + 1) & (VZ_N - 1);
                    }
                    got += fr;
                    cc->ReleaseBuffer(fr);
                }
                if (FAILED(hr)) break;   // dispositivo invalidado: volver a abrir
                ULONGLONG now = GetTickCount64();
                if (got) {
                    float lv[2][VZ_B];
                    VzAnalyze(ring[0], wpos, sr, lv[0]); VzAnalyze(ring[1], wpos, sr, lv[1]);
                    VzPublish(lv); published0 = false; lastData = now;
                    bool any = false;
                    for (int c = 0; c < 2 && !any; c++) for (int b = 0; b < VZ_B; b++) if (lv[c][b] > 0.04f) { any = true; break; }
                    if (any) {
                        lastSound = now;
                        if (!gVzSound.exchange(true) && gVzHwnd) PostMessageW(gVzHwnd, WM_VIZWAKE, 0, 0);
                    }
                } else if (!published0 && now - lastData > 150) {   // sin paquetes: nada esta sonando
                    memset(ring, 0, sizeof(ring)); VzPublish(zero); published0 = true;
                }
                if (gVzSound && now - lastSound > 1500) gVzSound = false;
                if (now - lastCheck > 2000) { lastCheck = now; if (VzDefaultId(en) != curId) break; }   // cambio de salida
                Sleep(gVzSound ? 12 : 60);
            }
            ac->Stop();
        }
        if (cc) cc->Release();
        if (ac) ac->Release();
        if (dev) dev->Release();
        if (wf) CoTaskMemFree(wf);
        VzPublish(zero); gVzSound = false;
        VzNap(ok ? 300 : 3000);
    }
    if (en) en->Release();
    CoUninitialize();
}

// ------------------------------------------------------------------ surface (one D2D target per window)
struct Surface {
    HWND hwnd = nullptr;
    ID2D1HwndRenderTarget* rt = nullptr;
    ID2D1SolidColorBrush* br = nullptr;
    std::map<std::wstring, ID2D1Bitmap*> bmps;
    ID2D1LinearGradientBrush* grad = nullptr;   // degradado del visualizador
    D2D1_COLOR_F gradKey[3]{};
    UINT dpi = 96;
    bool clipped = false;
    ID2D1LinearGradientBrush* Grad(D2D1_COLOR_F a, D2D1_COLOR_F b, D2D1_COLOR_F c) {
        D2D1_COLOR_F k[3] = { a, b, c };
        if (grad && !memcmp(k, gradKey, sizeof(k))) return grad;
        if (grad) { grad->Release(); grad = nullptr; }
        D2D1_GRADIENT_STOP st[4] = { { 0.f, a }, { 0.55f, a }, { 0.75f, b }, { 0.95f, c } };
        ID2D1GradientStopCollection* col = nullptr;
        if (SUCCEEDED(rt->CreateGradientStopCollection(st, 4, &col))) {
            rt->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(0, 0), D2D1::Point2F(0, 1)), col, &grad);
            col->Release();
        }
        memcpy(gradKey, k, sizeof(k));
        return grad;
    }
    bool Begin(const D2D1_RECT_F* clip = nullptr) {
        if (!rt) {
            RECT rc; GetClientRect(hwnd, &rc);
            dpi = GetDpiForWindow(hwnd); if (!dpi) dpi = 96;
            auto props = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,
                D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), (float)dpi, (float)dpi);
            if (FAILED(gD2D->CreateHwndRenderTarget(props,
                D2D1::HwndRenderTargetProperties(hwnd, D2D1::SizeU(std::max<LONG>(1, rc.right), std::max<LONG>(1, rc.bottom)), D2D1_PRESENT_OPTIONS_RETAIN_CONTENTS), &rt))) return false;
            clip = nullptr;
            rt->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 1), &br);
            rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        }
        rt->BeginDraw();
        rt->SetTransform(D2D1::Matrix3x2F::Identity());
        clipped = clip != nullptr;
        if (clipped) rt->PushAxisAlignedClip(*clip, D2D1_ANTIALIAS_MODE_ALIASED);
        rt->Clear(D2D1::ColorF(0, 0, 0, 0));
        return true;
    }
    void End() { if (clipped) { rt->PopAxisAlignedClip(); clipped = false; } if (rt->EndDraw() == D2DERR_RECREATE_TARGET) Discard(); }
    void Resize() {
        if (!rt) return;
        if (GetDpiForWindow(hwnd) != dpi) { Discard(); return; }
        RECT rc; GetClientRect(hwnd, &rc);
        rt->Resize(D2D1::SizeU(std::max<LONG>(1, rc.right), std::max<LONG>(1, rc.bottom)));
    }
    void Discard() {
        for (auto& kv : bmps) if (kv.second) kv.second->Release();
        bmps.clear();
        if (grad) grad->Release(); grad = nullptr;
        if (br) br->Release(); br = nullptr;
        if (rt) rt->Release(); rt = nullptr;
    }
    ID2D1Bitmap* Icon(const std::wstring& path, int px) {
        std::wstring key = path + L"#" + std::to_wstring(px);
        auto it = bmps.find(key);
        if (it != bmps.end()) return it->second;
        ID2D1Bitmap* b = nullptr;
        if (IWICBitmap* w = ShellIconWic(path, px)) rt->CreateBitmapFromWicBitmap(w, nullptr, &b);
        bmps[key] = b;
        return b;
    }
    void Fill(D2D1_RECT_F r, D2D1_COLOR_F c, float rad = 0) {
        br->SetColor(c);
        if (rad > 0) rt->FillRoundedRectangle(D2D1::RoundedRect(r, rad, rad), br); else rt->FillRectangle(r, br);
    }
    void Line(float x1, float y1, float x2, float y2, D2D1_COLOR_F c, float w = 1) {
        br->SetColor(c); rt->DrawLine(D2D1::Point2F(x1, y1), D2D1::Point2F(x2, y2), br, w);
    }
    // ha: 0 left 1 center 2 right   va: 0 top 1 center 2 bottom
    void Text(const std::wstring& t, IDWriteTextFormat* f, D2D1_RECT_F r, D2D1_COLOR_F c, int ha = 0, int va = 1) {
        if (!f || t.empty()) return;
        f->SetTextAlignment(ha == 0 ? DWRITE_TEXT_ALIGNMENT_LEADING : ha == 1 ? DWRITE_TEXT_ALIGNMENT_CENTER : DWRITE_TEXT_ALIGNMENT_TRAILING);
        f->SetParagraphAlignment(va == 0 ? DWRITE_PARAGRAPH_ALIGNMENT_NEAR : va == 1 ? DWRITE_PARAGRAPH_ALIGNMENT_CENTER : DWRITE_PARAGRAPH_ALIGNMENT_FAR);
        br->SetColor(c);
        rt->DrawText(t.c_str(), (UINT32)t.size(), f, r, br, D2D1_DRAW_TEXT_OPTIONS_CLIP);
    }
    void Glyph(wchar_t g, float size, D2D1_RECT_F r, D2D1_COLOR_F c) { Text(std::wstring(1, g), TF(size, 400, true), r, c, 1, 1); }
    void Ring(float cx, float cy, float rad, float stroke, double frac, D2D1_COLOR_F col) {
        br->SetColor(TH.ringBg);
        rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), rad, rad), br, stroke);
        frac = std::min(1.0, std::max(0.0, frac));
        if (frac < 0.005) return;
        br->SetColor(col);
        if (frac > 0.995) { rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), rad, rad), br, stroke); return; }
        ID2D1PathGeometry* g = nullptr; ID2D1GeometrySink* s = nullptr;
        if (FAILED(gD2D->CreatePathGeometry(&g))) return;
        if (SUCCEEDED(g->Open(&s))) {
            double a = frac * 6.283185307179586;
            s->BeginFigure(D2D1::Point2F(cx, cy - rad), D2D1_FIGURE_BEGIN_HOLLOW);
            s->AddArc(D2D1::ArcSegment(D2D1::Point2F(cx + rad * (float)sin(a), cy - rad * (float)cos(a)), D2D1::SizeF(rad, rad), 0,
                      D2D1_SWEEP_DIRECTION_CLOCKWISE, frac > 0.5 ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL));
            s->EndFigure(D2D1_FIGURE_END_OPEN);
            s->Close(); s->Release();
            rt->DrawGeometry(g, br, stroke, gRoundCap);
        }
        g->Release();
    }
};

// ------------------------------------------------------------------ system stats
struct Stats {
    double cpu = 0, ram = 0, gpu = -1, disk = 0;
    double ramUsed = 0, ramTotal = 0, diskFree = 0, diskTotal = 0;
    double up = 0, down = 0;
    int cores = 1;
    std::wstring drive = L"C:\\";
} ST;
static ULONGLONG ft2u(FILETIME f) { return ((ULONGLONG)f.dwHighDateTime << 32) | f.dwLowDateTime; }
static ULONGLONG gPIdle, gPKern, gPUser, gNetT;
static ULONG64 gPIn, gPOut;
static PDH_HQUERY gGpuQ; static PDH_HCOUNTER gGpuC; static int gGpuAge, gTicks;

static void GpuClose() { if (gGpuQ) PdhCloseQuery(gGpuQ); gGpuQ = nullptr; gGpuC = nullptr; }
static void GpuOpen() {
    GpuClose();
    if (PdhOpenQueryW(nullptr, 0, &gGpuQ) != ERROR_SUCCESS) { gGpuQ = nullptr; return; }
    if (PdhAddEnglishCounterW(gGpuQ, L"\\GPU Engine(*engtype_3D)\\Utilization Percentage", 0, &gGpuC) != ERROR_SUCCESS) { GpuClose(); return; }
    PdhCollectQueryData(gGpuQ);
    gGpuAge = 0;
}
static double GpuRead() {
    if (!gGpuQ) return -1;
    if (PdhCollectQueryData(gGpuQ) != ERROR_SUCCESS) return -1;
    DWORD sz = 0, n = 0;
    if (PdhGetFormattedCounterArrayW(gGpuC, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, &sz, &n, nullptr) != PDH_MORE_DATA) return 0;
    std::vector<BYTE> buf(sz);
    auto items = (PDH_FMT_COUNTERVALUE_ITEM_W*)buf.data();
    if (PdhGetFormattedCounterArrayW(gGpuC, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, &sz, &n, items) != ERROR_SUCCESS) return 0;
    std::map<std::wstring, double> perGpu;   // suma por adaptador fisico (luid_..._phys_N)
    for (DWORD i = 0; i < n; i++) {
        if (items[i].FmtValue.CStatus != PDH_CSTATUS_VALID_DATA && items[i].FmtValue.CStatus != PDH_CSTATUS_NEW_DATA) continue;
        std::wstring name = items[i].szName ? items[i].szName : L"";
        size_t a = name.find(L"luid_"), b = name.find(L"_eng_");
        std::wstring key = (a != std::wstring::npos && b != std::wstring::npos && b > a) ? name.substr(a, b - a) : L"gpu";
        perGpu[key] += items[i].FmtValue.doubleValue;
    }
    double mx = 0;
    for (auto& kv : perGpu) mx = std::max(mx, kv.second);
    return std::min(100.0, mx);
}

static void UpdateStats() {
    gTicks++;
    FILETIME fi, fk, fu;
    if (GetSystemTimes(&fi, &fk, &fu)) {
        ULONGLONG i = ft2u(fi), k = ft2u(fk), u = ft2u(fu);
        ULONGLONG di = i - gPIdle, dt = (k - gPKern) + (u - gPUser);
        if (gPKern && dt) ST.cpu = std::min(100.0, std::max(0.0, 100.0 * (1.0 - (double)di / (double)dt)));
        gPIdle = i; gPKern = k; gPUser = u;
    }
    MEMORYSTATUSEX ms{ sizeof(ms) };
    if (GlobalMemoryStatusEx(&ms)) {
        ST.ramTotal = ms.ullTotalPhys / 1073741824.0;
        ST.ramUsed = (ms.ullTotalPhys - ms.ullAvailPhys) / 1073741824.0;
        ST.ram = ST.ramTotal > 0 ? 100.0 * ST.ramUsed / ST.ramTotal : 0;
    }
    if (cfg.showDisk && (gTicks % 10 == 1)) {
        ULARGE_INTEGER fa, tot, tf;
        if (GetDiskFreeSpaceExW(ST.drive.c_str(), &fa, &tot, &tf)) {
            ST.diskFree = fa.QuadPart / 1073741824.0; ST.diskTotal = tot.QuadPart / 1073741824.0;
            ST.disk = ST.diskTotal > 0 ? 100.0 * (1.0 - (double)tf.QuadPart / tot.QuadPart) : 0;
        }
    }
    if (cfg.showNet) {
        MIB_IF_TABLE2* t = nullptr;
        if (GetIfTable2(&t) == NO_ERROR) {
            ULONG64 in = 0, out = 0;
            for (ULONG i = 0; i < t->NumEntries; i++) {
                auto& r = t->Table[i];
                if (r.Type == IF_TYPE_SOFTWARE_LOOPBACK) continue;
                if (!r.InterfaceAndOperStatusFlags.HardwareInterface || r.InterfaceAndOperStatusFlags.FilterInterface) continue;
                if (r.OperStatus != IfOperStatusUp) continue;
                in += r.InOctets; out += r.OutOctets;
            }
            FreeMibTable(t);
            ULONGLONG now = GetTickCount64();
            if (gNetT && now > gNetT) {
                double s = (now - gNetT) / 1000.0;
                ST.down = in >= gPIn ? (in - gPIn) / s : 0;
                ST.up = out >= gPOut ? (out - gPOut) / s : 0;
            }
            gPIn = in; gPOut = out; gNetT = now;
        }
    }
    if (cfg.showGpu) {
        if (!gGpuQ || ++gGpuAge > 60) GpuOpen();
        ST.gpu = GpuRead();
    } else if (gGpuQ) { GpuClose(); ST.gpu = -1; }
}

static std::wstring NetStr(double bps, bool compact) {
    double v; const wchar_t* u;
    if (cfg.netBits) {
        v = bps * 8;
        if (v < 1000) u = compact ? L"b" : L"bps";
        else if (v < 1e6) { v /= 1e3; u = compact ? L"K" : L"Kbps"; }
        else if (v < 1e9) { v /= 1e6; u = compact ? L"M" : L"Mbps"; }
        else { v /= 1e9; u = compact ? L"G" : L"Gbps"; }
    } else {
        v = bps;
        if (v < 1024) u = compact ? L"B" : L"B/s";
        else if (v < 1048576) { v /= 1024; u = compact ? L"K" : L"KB/s"; }
        else if (v < 1073741824) { v /= 1048576; u = compact ? L"M" : L"MB/s"; }
        else { v /= 1073741824; u = compact ? L"G" : L"GB/s"; }
    }
    if (v < 100 && v != (int)v) return Fmt(compact ? L"%.1f%s" : L"%.1f %s", v, u);
    return Fmt(compact ? L"%.0f%s" : L"%.0f %s", v, u);
}
static std::wstring GBStr(double gb) { return gb < 10 ? Fmt(L"%.1f GB", gb) : gb < 1000 ? Fmt(L"%.0f GB", gb) : Fmt(L"%.1f TB", gb / 1024); }
static D2D1_COLOR_F LevelColor(double pct) { return pct >= 90 ? TH.crit : pct >= 70 ? TH.warn : TH.accent; }

// ------------------------------------------------------------------ date/time
static std::wstring DateStr(const SYSTEMTIME& st, DWORD flags, const wchar_t* fmt) {
    wchar_t b[160] = {};
    GetDateFormatEx(Loc(), fmt ? 0 : flags, &st, fmt, b, 160, nullptr);
    return b;
}
static std::wstring TimeStr(const SYSTEMTIME& st, bool secs, bool compact) {
    wchar_t b[96] = {};
    if (cfg.timeFmt == 1) GetTimeFormatEx(Loc(), 0, &st, secs ? L"HH:mm:ss" : L"HH:mm", b, 96);
    else if (cfg.timeFmt == 2) GetTimeFormatEx(Loc(), 0, &st, secs ? (compact ? L"h:mm:ss" : L"h:mm:ss tt") : (compact ? L"h:mm" : L"h:mm tt"), b, 96);
    else GetTimeFormatEx(Loc(), (secs ? 0 : TIME_NOSECONDS) | (compact ? TIME_NOTIMEMARKER : 0), &st, nullptr, b, 96);
    return Trim(b);
}
static int DayOfWeek(int y, int m, int d) { static int t[] = { 0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4 }; if (m < 3) y -= 1; return (y + y / 4 - y / 100 + y / 400 + t[m - 1] + d) % 7; }
static int DaysIn(int y, int m) { static int d[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 }; return m == 2 && ((y % 4 == 0 && y % 100 != 0) || y % 400 == 0) ? 29 : d[m - 1]; }
static int FirstDow() {   // 0 = domingo
    wchar_t b[8] = {};
    GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_IFIRSTDAYOFWEEK, b, 8);
    return (_wtoi(b) + 1) % 7;
}

// ------------------------------------------------------------------ launching
static HWND gDockHwnd;
static bool Launch(const std::wstring& path, const wchar_t* verb = nullptr, const wchar_t* params = nullptr) {
    SHELLEXECUTEINFOW sei{ sizeof(sei) };
    sei.hwnd = gDockHwnd; sei.lpVerb = verb; sei.nShow = SW_SHOWNORMAL; sei.lpParameters = params;
    PIDLIST_ABSOLUTE pidl = nullptr;
    std::wstring dir;
    if (StartsWithI(path, L"shell:") && SUCCEEDED(SHParseDisplayName(path.c_str(), nullptr, &pidl, 0, nullptr))) {
        sei.fMask |= SEE_MASK_IDLIST; sei.lpIDList = pidl;
    } else {
        sei.lpFile = path.c_str();
        DWORD at = GetFileAttributesW(path.c_str());
        if (at != INVALID_FILE_ATTRIBUTES && !(at & FILE_ATTRIBUTE_DIRECTORY)) {
            dir = path; size_t k = dir.find_last_of(L"\\/"); if (k != std::wstring::npos) { dir.resize(k); sei.lpDirectory = dir.c_str(); }
        }
    }
    BOOL ok = ShellExecuteExW(&sei);
    if (pidl) CoTaskMemFree(pidl);
    return ok != FALSE;
}
static void OpenLocation(const std::wstring& path) {
    PIDLIST_ABSOLUTE pidl = nullptr;
    if (SUCCEEDED(SHParseDisplayName(path.c_str(), nullptr, &pidl, 0, nullptr))) {
        SHOpenFolderAndSelectItems(pidl, 0, nullptr, 0);
        CoTaskMemFree(pidl);
    }
}
// Instalacion para todo el equipo: el inicio va en HKLM\...\Run y cada usuario lo activa o
// desactiva con StartupApproved (igual que el Administrador de tareas).
static const wchar_t* kApprovedKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run";
static bool MachineRun() {
    wchar_t b[2048]; DWORD sz = sizeof(b);
    return RegGetValueW(HKEY_LOCAL_MACHINE, kRunKey, L"F1ZeroDock", RRF_RT_REG_SZ, nullptr, b, &sz) == ERROR_SUCCESS;
}
// --- Version de la Microsoft Store (paquete MSIX): el inicio con Windows es una StartupTask
static bool gPackaged = false;
static std::wstring gPkgFamily;
static void DetectPackage() {
    UINT32 n = 0;
    if (GetCurrentPackageFamilyName(&n, nullptr) != ERROR_INSUFFICIENT_BUFFER || !n) return;
    std::wstring s(n, L'\0');
    if (GetCurrentPackageFamilyName(&n, &s[0]) != ERROR_SUCCESS) return;
    s.resize(wcslen(s.c_str()));
    gPkgFamily = s; gPackaged = true;
}
// set: -1 consultar, 0 desactivar, 1 activar. Devuelve 1 activado, 0 desactivado,
// 2 desactivado por el usuario en Configuracion (no se puede activar desde la app), -1 error.
static int PkgStartup(int set) {
    int r = -1;
    std::thread([&] {
        try {
            winrt::init_apartment(winrt::apartment_type::multi_threaded);
            using namespace winrt::Windows::ApplicationModel;
            StartupTask t = StartupTask::GetAsync(L"F1ZeroDockStartup").get();
            if (set == 1) t.RequestEnableAsync().get();
            else if (set == 0) t.Disable();
            StartupTaskState s = t.State();
            r = (s == StartupTaskState::Enabled || s == StartupTaskState::EnabledByPolicy) ? 1
              : (s == StartupTaskState::DisabledByUser || s == StartupTaskState::DisabledByPolicy) ? 2 : 0;
        } catch (...) {}
        winrt::uninit_apartment();
    }).join();
    return r;
}
static bool StartupEnabled() {
    if (gPackaged) return PkgStartup(-1) == 1;
    wchar_t b[2048]; DWORD sz = sizeof(b);
    if (RegGetValueW(HKEY_CURRENT_USER, kRunKey, L"F1ZeroDock", RRF_RT_REG_SZ, nullptr, b, &sz) == ERROR_SUCCESS) return true;
    if (!MachineRun()) return false;
    BYTE a[12] = {}; DWORD n = sizeof(a);
    if (RegGetValueW(HKEY_CURRENT_USER, kApprovedKey, L"F1ZeroDock", RRF_RT_REG_BINARY, nullptr, a, &n) != ERROR_SUCCESS) return true;
    return (a[0] & 1) == 0;   // 02 = activado, 03 = desactivado
}
static void SetStartup(bool on) {
    if (gPackaged) {
        if (PkgStartup(on ? 1 : 0) == 2 && on)
            MessageBoxW(nullptr, TR(L"Windows tiene desactivado el inicio de F1Zero Dock.\n\nActívalo en Configuración → Aplicaciones → Inicio.",
                                    L"Windows has F1Zero Dock's startup turned off.\n\nTurn it on in Settings → Apps → Startup."), APP_NAME, MB_OK | MB_ICONINFORMATION | MB_TOPMOST);
        return;
    }
    HKEY k;
    if (MachineRun()) {
        RegDeleteKeyValueW(HKEY_CURRENT_USER, kRunKey, L"F1ZeroDock");
        if (RegCreateKeyExW(HKEY_CURRENT_USER, kApprovedKey, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr) != ERROR_SUCCESS) return;
        BYTE a[12] = { (BYTE)(on ? 2 : 3) };
        if (!on) { FILETIME ft; GetSystemTimeAsFileTime(&ft); memcpy(a + 4, &ft, sizeof(ft)); }
        RegSetValueExW(k, L"F1ZeroDock", 0, REG_BINARY, a, sizeof(a));
        RegCloseKey(k);
        return;
    }
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunKey, 0, KEY_SET_VALUE, &k) != ERROR_SUCCESS) return;
    if (on) { std::wstring v = L"\"" + gExePath + L"\""; RegSetValueExW(k, L"F1ZeroDock", 0, REG_SZ, (const BYTE*)v.c_str(), (DWORD)((v.size() + 1) * 2)); }
    else RegDeleteValueW(k, L"F1ZeroDock");
    RegCloseKey(k);
}

// ====================================================================== DOCK
enum { SK_SEARCH, SK_SEP, SK_ITEM, SK_FLEX, SK_CPU, SK_RAM, SK_GPU, SK_DISK, SK_NET, SK_CLOCK, SK_LOGO, SK_ABOUT, SK_VIZ };
// medidas del visualizador (DIP). Dos grupos de barras verticales lado a lado (canal L | canal R),
// graves a la izquierda de cada grupo. En la barra vertical caben 6 bandas por canal (se combinan de 2 en 2).
constexpr float VZ_PAD = 7.f, VZ_BARS_V = 46.f, VZ_HEAD_V = 34.f;
struct Seg { int kind, idx; D2D1_RECT_F rc; };
struct DockState {
    HWND hwnd = nullptr, tip = nullptr;
    Surface s;
    std::vector<Seg> segs;
    int hot = -1, pressed = -1, tipCount = 0;
    bool tracking = false, appbar = false, inPlace = false;
    bool autoHidden = false, fullHidden = false, menuOpen = false, shellFull = false;
    int leaveTicks = 0, fullTicks = 0;
    RECT rc{}, mon{}, work{};
    int abEdge = -1; std::wstring abMon;
    bool vert = false;
    UINT taskbarCreated = 0;
    int hotkey = 0;   // 0 ninguno, 1 Win+Alt+Espacio, 2 Ctrl+Alt+Espacio
} D;
static int VzBands() { return D.vert ? VZ_B / 2 : VZ_B; }
static float VzBW() { return D.vert ? 2.f : 3.f; }
static float VzPitch() { return D.vert ? 3.f : 5.f; }
static float VzGap() { return D.vert ? 5.f : 10.f; }
static float VzGroupW() { return VzBands() * VzPitch() - (VzPitch() - VzBW()); }

static std::wstring HotkeyLabel() {
    if (D.hotkey == 1) return TR(L"Win+Alt+Espacio", L"Win+Alt+Space");
    if (D.hotkey == 2) return TR(L"Ctrl+Alt+Espacio", L"Ctrl+Alt+Space");
    return TR(L"sin atajo (ocupado)", L"no shortcut (in use)");
}
struct PalState;  struct CalState;
static void PaletteToggle(bool pick = false);
static int gLogoFrame = 0;
static void CalendarToggle();
static void AboutToggle();
static bool PopupVisible();

static float DockT() { return D.vert ? (float)std::max(cfg.size, 48) : (float)cfg.size; }
static float FBig() { return D.vert ? 12.5f : std::max(10.f, cfg.size * 0.31f); }
static float FSmall() { return D.vert ? 9.f : std::max(8.5f, cfg.size * 0.25f); }
static bool TwoLines() { return D.vert || cfg.size >= 36; }

static std::wstring MonLabel(int k) {
    switch (k) { case SK_CPU: return L"CPU"; case SK_RAM: return L"RAM"; case SK_GPU: return L"GPU"; case SK_DISK: return ST.drive.substr(0, 2); }
    return L"";
}
static double MonValue(int k) { switch (k) { case SK_CPU: return ST.cpu; case SK_RAM: return ST.ram; case SK_GPU: return std::max(0.0, ST.gpu); case SK_DISK: return ST.disk; } return 0; }
static std::wstring MonText(int k) { return k == SK_DISK ? GBStr(ST.diskFree) : Fmt(L"%.0f%%", MonValue(k)); }

static std::wstring ClockTime() { SYSTEMTIME st; GetLocalTime(&st); return TimeStr(st, cfg.showSeconds, D.vert); }
static std::wstring ClockDate() {
    SYSTEMTIME st; GetLocalTime(&st);
    return D.vert ? DateStr(st, 0, L"d MMM") : DateStr(st, 0, TR(L"ddd d 'de' MMM", L"ddd, MMM d"));
}

static float SegLen(int kind, float T) {
    float itemLen = std::min((float)cfg.size, T) - 4;
    switch (kind) {
    case SK_SEARCH: case SK_ITEM: return itemLen;
    case SK_SEP: return 9;
    case SK_FLEX: return 0;
    case SK_CPU: case SK_RAM: case SK_GPU: case SK_DISK: {
        if (D.vert) return 54;
        float ring = roundf(cfg.size * 0.46f);
        std::wstring tmpl = kind == SK_DISK ? L"888 GB" : L"100%";
        float tw = Measure(tmpl, TF(FBig(), 600));
        if (TwoLines()) tw = std::max(tw, Measure(MonLabel(kind), TF(FSmall())));
        return 8 + ring + 6 + tw + 8;
    }
    case SK_NET: {
        if (D.vert) return 38;
        float tw = Measure(cfg.netBits ? L"\u2193 888.8 Mbps" : L"\u2193 888.8 MB/s", TF(FSmall() + 0.5f));
        return 8 + tw + 8;
    }
    case SK_CLOCK: {
        if (D.vert) return 44;
        float tw = Measure(ClockTime(), TF(FBig(), 600));
        if (cfg.showDate && TwoLines()) tw = std::max(tw, Measure(ClockDate(), TF(FSmall())));
        return 10 + tw + 10;
    }
    case SK_VIZ:
        return D.vert ? 5 + VZ_BARS_V + VZ_HEAD_V : 2 * VZ_PAD + 2 * VzGroupW() + VzGap();
    }
    return 0;
}

static void TipSync();
static void DockLayout() {
    if (!D.hwnd) return;
    RECT cr; GetClientRect(D.hwnd, &cr);
    float sc = ScaleOf(D.hwnd);
    float T = (D.vert ? cr.right : cr.bottom) / sc;
    float L = (D.vert ? cr.bottom : cr.right) / sc;
    struct Tmp { int kind, idx; float len; };
    std::vector<Tmp> left, right;
    if (cfg.showLogo) {
        int hpx = (int)roundf((D.vert ? (T - 8) * 0.8f : T - 6) * sc);
        if (cfg.logoGif != GA.src || hpx != GA.hpx) {
            for (auto it = D.s.bmps.begin(); it != D.s.bmps.end();) {
                if (StartsWithI(it->first, L"#logo")) { if (it->second) it->second->Release(); it = D.s.bmps.erase(it); } else ++it;
            }
            GifLoad(cfg.logoGif, hpx);
            gLogoFrame = 0;
            KillTimer(D.hwnd, T_ANIM);
            if (cfg.animate && GA.frames.size() > 1) SetTimer(D.hwnd, T_ANIM, GA.delays[0], nullptr);
        }
        float len = GA.frames.empty() ? SegLen(SK_ITEM, T) : (D.vert ? hpx / sc + 8 : (T - 6) * GA.aspect + 10);
        left.push_back({ SK_LOGO, 0, len });
    }
    left.push_back({ SK_SEARCH, 0, SegLen(SK_SEARCH, T) });
    if (!cfg.items.empty()) left.push_back({ SK_SEP, 0, 9 });
    float itemLen = SegLen(SK_ITEM, T);
    if (cfg.showViz) right.push_back({ SK_VIZ, 0, SegLen(SK_VIZ, T) });
    if (cfg.showCpu) right.push_back({ SK_CPU, 0, SegLen(SK_CPU, T) });
    if (cfg.showRam) right.push_back({ SK_RAM, 0, SegLen(SK_RAM, T) });
    if (cfg.showGpu && ST.gpu >= 0) right.push_back({ SK_GPU, 0, SegLen(SK_GPU, T) });
    if (cfg.showDisk) right.push_back({ SK_DISK, 0, SegLen(SK_DISK, T) });
    if (cfg.showNet) right.push_back({ SK_NET, 0, SegLen(SK_NET, T) });
    if (!right.empty()) right.push_back({ SK_SEP, 1, 9 });
    right.push_back({ SK_CLOCK, 0, SegLen(SK_CLOCK, T) });
    right.push_back({ SK_ABOUT, 0, 12 });
    const float pad = 4;
    float fixed = pad * 2;
    for (auto& t : left) fixed += t.len;
    for (auto& t : right) fixed += t.len;
    size_t nItems = cfg.items.size();
    while (nItems > 0 && fixed + nItems * itemLen > L) nItems--;
    for (size_t i = 0; i < nItems; i++) left.push_back({ SK_ITEM, (int)i, itemLen });
    fixed += nItems * itemLen;
    std::vector<Tmp> all = left;
    all.push_back({ SK_FLEX, 0, std::max(0.f, L - fixed) });
    all.insert(all.end(), right.begin(), right.end());
    std::vector<Seg> segs;
    float pos = pad;
    for (auto& t : all) {
        Seg s; s.kind = t.kind; s.idx = t.idx;
        s.rc = D.vert ? D2D1::RectF(0, pos, T, pos + t.len) : D2D1::RectF(pos, 0, pos + t.len, T);
        pos += t.len;
        segs.push_back(s);
    }
    bool changed = segs.size() != D.segs.size();
    for (size_t i = 0; !changed && i < segs.size(); i++)
        changed = segs[i].kind != D.segs[i].kind || segs[i].idx != D.segs[i].idx ||
                  fabsf(segs[i].rc.left - D.segs[i].rc.left) > 0.5f || fabsf(segs[i].rc.right - D.segs[i].rc.right) > 0.5f ||
                  fabsf(segs[i].rc.top - D.segs[i].rc.top) > 0.5f || fabsf(segs[i].rc.bottom - D.segs[i].rc.bottom) > 0.5f;
    D.segs = segs;
    if (changed) { D.hot = -1; TipSync(); }
}

static bool Interactive(int kind) { return kind != SK_SEP && kind != SK_FLEX; }
static int DockHit(float x, float y) {
    for (size_t i = 0; i < D.segs.size(); i++) if (Interactive(D.segs[i].kind) && In(D.segs[i].rc, x, y)) return (int)i;
    return -1;
}

static void DrawMonitor(Surface& s, const Seg& g) {
    D2D1_RECT_F r = g.rc;
    double v = MonValue(g.kind);
    D2D1_COLOR_F c = LevelColor(v);
    if (D.vert) {
        float cx = (r.left + r.right) / 2, cy = r.top + 7 + 13;
        s.Ring(cx, cy, 11.5f, 2.6f, v / 100.0, c);
        std::wstring val = g.kind == SK_DISK ? Fmt(L"%.0f", ST.diskFree) : Fmt(L"%.0f", v);
        s.Text(val, TF(val.size() > 2 ? 8.f : 9.f, 600), D2D1::RectF(cx - 13, cy - 13, cx + 13, cy + 13), TH.text, 1, 1);
        s.Text(MonLabel(g.kind), TF(8.5f), D2D1::RectF(r.left, cy + 14, r.right, cy + 28), TH.dim, 1, 1);
        return;
    }
    float ring = roundf(cfg.size * 0.46f);
    float stroke = std::max(2.f, ring * 0.14f);
    float cy = (r.top + r.bottom) / 2, cx = r.left + 8 + ring / 2;
    s.Ring(cx, cy, ring / 2 - stroke / 2, stroke, v / 100.0, c);
    float tx = r.left + 8 + ring + 6;
    if (TwoLines()) {
        float lh = FSmall() * 1.3f, vh = FBig() * 1.3f, y0 = cy - (lh + vh) / 2;
        s.Text(MonLabel(g.kind), TF(FSmall()), D2D1::RectF(tx, y0, r.right, y0 + lh), TH.dim, 0, 1);
        s.Text(MonText(g.kind), TF(FBig(), 600), D2D1::RectF(tx, y0 + lh, r.right, y0 + lh + vh), TH.text, 0, 1);
    } else {
        s.Text(MonText(g.kind), TF(FBig(), 600), D2D1::RectF(tx, r.top, r.right, r.bottom), TH.text, 0, 1);
    }
}
static void DrawNet(Surface& s, const Seg& g) {
    D2D1_RECT_F r = g.rc;
    bool cmp = D.vert;
    float fs = cmp ? 9.f : FSmall() + 0.5f, lh = fs * 1.35f;
    float cy = (r.top + r.bottom) / 2, y0 = cy - lh;
    IDWriteTextFormat* f = TF(fs, 600);
    std::wstring lines[2] = { NetStr(ST.up, cmp), NetStr(ST.down, cmp) };
    const wchar_t* arrows[2] = { L"\u2191", L"\u2193" };
    D2D1_COLOR_F cols[2] = { TH.up, TH.accent };
    for (int i = 0; i < 2; i++) {
        float y = y0 + i * lh;
        if (cmp) {
            float aw = Measure(arrows[i], f), tw = Measure(lines[i], f);
            float x = (r.left + r.right - aw - tw - 1) / 2;
            s.Text(arrows[i], f, D2D1::RectF(x, y, x + aw + 1, y + lh), cols[i], 0, 1);
            s.Text(lines[i], f, D2D1::RectF(x + aw + 1, y, r.right, y + lh), TH.text, 0, 1);
        } else {
            float aw = Measure(arrows[i], f);
            s.Text(arrows[i], f, D2D1::RectF(r.left + 8, y, r.left + 8 + aw + 2, y + lh), cols[i], 0, 1);
            s.Text(lines[i], f, D2D1::RectF(r.left + 8 + aw + 4, y, r.right, y + lh), TH.text, 0, 1);
        }
    }
}
static void DrawClock(Surface& s, const Seg& g) {
    D2D1_RECT_F r = g.rc;
    std::wstring t = ClockTime();
    float big = D.vert ? 12.5f : FBig() + 0.5f;
    if (cfg.showDate && TwoLines()) {
        float sml = D.vert ? 9.f : FSmall();
        float lh1 = big * 1.3f, lh2 = sml * 1.3f, cy = (r.top + r.bottom) / 2, y0 = cy - (lh1 + lh2) / 2;
        s.Text(t, TF(big, 600), D2D1::RectF(r.left, y0, r.right, y0 + lh1), TH.text, 1, 1);
        s.Text(ClockDate(), TF(sml),D2D1::RectF(r.left, y0 + lh1, r.right, y0 + lh1 + lh2), TH.dim, 1, 1);
    } else {
        s.Text(t, TF(big, 600), r, TH.text, 1, 1);
    }
}

// --- visualizador: geometria, animacion (barras + polvo de estrellas) y dibujo
struct VzDust { float x, y, vx, vy, age, life, size, ph, tw; D2D1_COLOR_F c; };
struct VzUi {
    float disp[2][VZ_B] = {}, cap[2][VZ_B] = {}, hold[2][VZ_B] = {};
    std::vector<VzDust> dust;
    LARGE_INTEGER last{};
    bool timer = false;
    unsigned rng = 0x2545F491u;
} VU;
static float VzRand() { VU.rng = VU.rng * 1664525u + 1013904223u; return (VU.rng >> 8) / 16777216.f; }
static D2D1_COLOR_F Mix(D2D1_COLOR_F a, D2D1_COLOR_F b, float t) {
    return D2D1::ColorF(a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t);
}
static D2D1_COLOR_F VzColor(float v) {   // mismo degradado que las barras: colores de los medidores
    if (v < 0.55f) return TH.accent;
    if (v < 0.75f) return Mix(TH.accent, TH.warn, (v - 0.55f) / 0.2f);
    return Mix(TH.warn, TH.crit, std::min(1.f, (v - 0.75f) / 0.2f));
}
static float VzMaxLen(const D2D1_RECT_F& r) {
    if (D.vert) return VZ_BARS_V;
    float T = r.bottom - r.top;
    return T - 5 - std::max(9.f, T * 0.3f);
}
static float VzLen(float v, float maxLen) { return 1.5f + v * (maxLen - 1.5f); }
// barra i (0 = graves) del canal c (0 = L a la izquierda, 1 = R a la derecha): crece hacia arriba desde la base
static D2D1_RECT_F VzBar(const D2D1_RECT_F& r, int c, int i, float len) {
    float gw = VzGroupW(), x0 = roundf((r.left + r.right) / 2 - (2 * gw + VzGap()) / 2);
    float x = x0 + c * (gw + VzGap()) + i * VzPitch(), base = r.bottom - 5;
    return D2D1::RectF(x, base - len, x + VzBW(), base);
}
// nivel mostrado de la barra i: en la barra vertical cada barra junta 2 bandas
static float VzVal(const float (&a)[2][VZ_B], int c, int i) {
    return D.vert ? std::max(a[c][2 * i], a[c][2 * i + 1]) : a[c][i];
}
static const Seg* VzSeg() { for (auto& g : D.segs) if (g.kind == SK_VIZ) return &g; return nullptr; }
static void VzInvalidate() {
    const Seg* g = VzSeg();
    if (!g || !IsWindowVisible(D.hwnd)) return;
    float sc = ScaleOf(D.hwnd);
    RECT r{ (LONG)floorf(g->rc.left * sc), (LONG)floorf(g->rc.top * sc), (LONG)ceilf(g->rc.right * sc), (LONG)ceilf(g->rc.bottom * sc) };
    InvalidateRect(D.hwnd, &r, FALSE);
}
static void VzWake() {
    if (VU.timer || !cfg.showViz || !D.hwnd) return;
    VU.timer = true; VU.last.QuadPart = 0;
    SetTimer(D.hwnd, T_VIZ, 30, nullptr);   // ~32 fps: fluido y barato
}
static void VzReset() {
    if (VU.timer && D.hwnd) KillTimer(D.hwnd, T_VIZ);
    VU.timer = false; VU.dust.clear();
    memset(VU.disp, 0, sizeof(VU.disp)); memset(VU.cap, 0, sizeof(VU.cap)); memset(VU.hold, 0, sizeof(VU.hold));
}
static void VzEnsure() {   // arranca o detiene el hilo de captura segun la configuracion
    bool want = cfg.showViz && D.hwnd;
    if (want && !gVzThr.joinable()) { gVzHwnd = D.hwnd; gVzRun = true; gVzThr = std::thread(VzThreadProc); }
    else if (!want && gVzThr.joinable()) { gVzRun = false; gVzThr.join(); gVzSound = false; }
    if (!want) VzReset();
}
static void VzStop() { if (gVzThr.joinable()) { gVzRun = false; gVzThr.join(); } }
static void VzTick() {
    LARGE_INTEGER now, fq; QueryPerformanceCounter(&now); QueryPerformanceFrequency(&fq);
    float dt = VU.last.QuadPart ? (float)((now.QuadPart - VU.last.QuadPart) / (double)fq.QuadPart) : 0.016f;
    VU.last = now; dt = std::min(0.1f, std::max(0.001f, dt));
    float tgt[2][VZ_B];
    { std::lock_guard<std::mutex> lk(gVzMx); memcpy(tgt, gVzLv, sizeof(tgt)); }
    const Seg* seg = VzSeg();
    float maxLen = seg ? VzMaxLen(seg->rc) : 0;
    bool alive = false;
    float prevDisp[2][VZ_B];
    memcpy(prevDisp, VU.disp, sizeof(prevDisp));
    for (int c = 0; c < 2; c++) for (int b = 0; b < VZ_B; b++) {
        float& d = VU.disp[c][b];
        float t = tgt[c][b];
        d = t > d ? d + (t - d) * std::min(1.f, dt * 30) : std::max(t, d - dt * 1.5f);   // sube rapido, cae suave
        float& cp = VU.cap[c][b]; float& hd = VU.hold[c][b];
        if (d >= cp) { cp = d; hd = 0.4f; } else if ((hd -= dt) < 0) cp = std::max(d, cp - dt * 0.6f);
        if (d > 0.004f || cp > 0.004f) alive = true;
    }
    int nb = VzBands();
    for (int c = 0; c < 2 && seg && cfg.vizDust; c++) for (int i = 0; i < nb; i++) {
        float d = VzVal(VU.disp, c, i), prev = VzVal(prevDisp, c, i);
        if (d < 0.06f || VU.dust.size() >= 180) continue;
        float want = dt * (D.vert ? 45 : 30) * d * d + (d - prev > 0.1f ? 2.f : 0.f);   // mas fuerte = mas polvo, y rafaga en cada golpe
        int n = (int)want + (VzRand() < want - (int)want ? 1 : 0);
        D2D1_RECT_F br = VzBar(seg->rc, c, i, VzLen(d, maxLen));
        for (int k = 0; k < n; k++) {   // nace en la punta de la barra y sube
            VzDust p{};
            p.x = br.left + VzRand() * VzBW(); p.y = br.top - 0.5f; p.vx = (VzRand() - 0.5f) * (D.vert ? 7 : 10);
            p.vy = -(16 + VzRand() * 30) * (0.65f + 0.6f * d);
            p.life = 0.6f + VzRand() * 1.0f; p.size = 0.45f + VzRand() * 0.8f;
            p.ph = VzRand() * 6.2832f; p.tw = 7 + VzRand() * 14;
            p.c = VzColor(d);
            VU.dust.push_back(p);
        }
    }
    float top = seg ? seg->rc.top - 2 : 1e9f;
    for (auto& p : VU.dust) {
        p.age += dt;
        p.x += (p.vx + sinf(p.age * 3.2f + p.ph) * 7) * dt;
        p.y += p.vy * dt;
        p.vy *= 1 - 0.4f * dt;   // frena un poco: flota como polvo
        p.vx *= 1 - 1.2f * dt;
    }
    VU.dust.erase(std::remove_if(VU.dust.begin(), VU.dust.end(), [&](const VzDust& p) { return p.age >= p.life || p.y < top; }), VU.dust.end());
    if (!VU.dust.empty()) alive = true;
    VzInvalidate();
    if (!alive && !gVzSound) { KillTimer(D.hwnd, T_VIZ); VU.timer = false; }
}
static void DrawViz(Surface& s, const Seg& g) {
    D2D1_RECT_F r = g.rc;
    s.rt->PushAxisAlignedClip(r, D2D1_ANTIALIAS_MODE_ALIASED);   // el polvo no se sale del segmento
    float maxLen = VzMaxLen(r);
    ID2D1LinearGradientBrush* gb = s.Grad(TH.accent, TH.warn, TH.crit);
    if (gb) {   // eje del degradado: de la base a la altura maxima (bajo = acento, alto = amarillo/rojo)
        D2D1_RECT_F full = VzBar(r, 0, 0, maxLen);
        gb->SetStartPoint(D2D1::Point2F(0, full.bottom));
        gb->SetEndPoint(D2D1::Point2F(0, full.top));
    }
    int nb = VzBands();
    for (int c = 0; c < 2; c++) for (int i = 0; i < nb; i++) {
        float d = VzVal(VU.disp, c, i);
        if (d > 0.01f) {
            D2D1_RECT_F br = VzBar(r, c, i, VzLen(d, maxLen));
            if (gb) s.rt->FillRectangle(br, gb); else s.Fill(br, VzColor(d));
        } else s.Fill(VzBar(r, c, i, 1.5f), TH.ringBg);   // en reposo
        float cp = VzVal(VU.cap, c, i);
        if (cp > 0.05f) {   // marca de pico
            D2D1_RECT_F pr = VzBar(r, c, i, VzLen(cp, maxLen) + 2.2f);
            pr.bottom = pr.top + 1.2f;
            s.Fill(pr, WithA(VzColor(cp), 0.9f));
        }
    }
    // polvo de estrellas: halo + nucleo brillante que titila. Cada particula es un "sprite" de brillo
    // (mascara gaussiana pre-renderizada) tenido con su color: mucho mas barato que trazar elipses.
    ID2D1Bitmap* dot = nullptr;
    auto it = s.bmps.find(L"#vzdot");
    if (it != s.bmps.end()) dot = it->second;
    else {
        const int N = 32;
        std::vector<uint32_t> px(N * N);
        for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
            float dx = (x + 0.5f - N / 2.f) / (N / 2.f), dy = (y + 0.5f - N / 2.f) / (N / 2.f), r2 = dx * dx + dy * dy;
            uint32_t a = r2 >= 1 ? 0 : (uint32_t)(255 * expf(-r2 * 5.f) * (1 - r2));
            px[y * N + x] = (a << 24) | (a << 16) | (a << 8) | a;   // blanco premultiplicado
        }
        s.rt->CreateBitmap(D2D1::SizeU(N, N), px.data(), N * 4,
            D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)), &dot);
        s.bmps[L"#vzdot"] = dot;
    }
    if (dot && !VU.dust.empty()) {
        const D2D1_COLOR_F white = D2D1::ColorF(1, 1, 1, 1);
        s.rt->SetAntialiasMode(D2D1_ANTIALIAS_MODE_ALIASED);   // requisito de FillOpacityMask
        for (auto& p : VU.dust) {
            float f = 1 - p.age / p.life;
            float a = std::min(1.f, p.age / 0.08f) * f * (0.55f + 0.45f * sinf(p.age * p.tw + p.ph));
            if (a <= 0.02f) continue;
            float h = p.size * 3.6f;
            D2D1_RECT_F rr = D2D1::RectF(p.x - h, p.y - h, p.x + h, p.y + h);
            s.br->SetColor(WithA(p.c, 0.45f * a));
            s.rt->FillOpacityMask(dot, s.br, D2D1_OPACITY_MASK_CONTENT_GRAPHICS, &rr, nullptr);
            h = p.size * 1.5f;
            rr = D2D1::RectF(p.x - h, p.y - h, p.x + h, p.y + h);
            s.br->SetColor(WithA(TH.dark ? Mix(p.c, white, 0.7f) : p.c, a));
            s.rt->FillOpacityMask(dot, s.br, D2D1_OPACITY_MASK_CONTENT_GRAPHICS, &rr, nullptr);
            if (p.size > 1.1f && a > 0.75f) {   // destello en cruz en las mas grandes
                float l = p.size * 3.2f;
                D2D1_COLOR_F k = WithA(TH.dark ? white : p.c, a * 0.45f);
                s.Fill(D2D1::RectF(p.x - l, p.y - 0.25f, p.x + l, p.y + 0.25f), k);
                s.Fill(D2D1::RectF(p.x - 0.25f, p.y - l, p.x + 0.25f, p.y + l), k);
            }
        }
        s.rt->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    }
    s.rt->PopAxisAlignedClip();
}

static void DockPaint(const RECT* upd = nullptr) {
    Surface& s = D.s;
    float sc = ScaleOf(D.hwnd);
    RECT cr; GetClientRect(D.hwnd, &cr);
    D2D1_RECT_F clip{}; bool partial = upd && (upd->left > 0 || upd->top > 0 || upd->right < cr.right || upd->bottom < cr.bottom);
    if (partial) clip = D2D1::RectF(upd->left / sc, upd->top / sc, upd->right / sc, upd->bottom / sc);
    if (!s.Begin(partial ? &clip : nullptr)) return;
    partial = s.clipped;
    float W = cr.right / sc, H = cr.bottom / sc;
    D2D1_RECT_F all = D2D1::RectF(0, 0, W, H);
    if (cfg.backdrop == BK_SOLID) s.Fill(all, TH.solid);
    else if (cfg.backdrop == BK_BLUR) s.Fill(all, TH.tint);
    switch (cfg.edge) {   // linea sutil en el borde interior
    case ABE_TOP: s.Line(0, H - 0.5f, W, H - 0.5f, TH.line); break;
    case ABE_BOTTOM: s.Line(0, 0.5f, W, 0.5f, TH.line); break;
    case ABE_LEFT: s.Line(W - 0.5f, 0, W - 0.5f, H, TH.line); break;
    case ABE_RIGHT: s.Line(0.5f, 0, 0.5f, H, TH.line); break;
    }
    float T = D.vert ? W : H;
    int iconPx = (int)roundf(std::min((float)cfg.size, T) * 0.6f);
    for (size_t i = 0; i < D.segs.size(); i++) {
        const Seg& g = D.segs[i];
        if (g.kind == SK_FLEX) continue;
        if (partial && (g.rc.right <= clip.left || g.rc.left >= clip.right || g.rc.bottom <= clip.top || g.rc.top >= clip.bottom)) continue;
        if (g.kind == SK_SEP) {
            if (D.vert) { float y = (g.rc.top + g.rc.bottom) / 2; s.Line(g.rc.left + T * 0.25f, y, g.rc.right - T * 0.25f, y, TH.ringBg); }
            else { float x = (g.rc.left + g.rc.right) / 2; s.Line(x, g.rc.top + T * 0.25f, x, g.rc.bottom - T * 0.25f, TH.ringBg); }
            continue;
        }
        if ((int)i == D.hot) s.Fill(Inset(g.rc, 1.5f, D.vert ? 1.5f : 3.f), D.pressed == (int)i ? TH.press : TH.hover, 5);
        switch (g.kind) {
        case SK_LOGO: {
            float cx = (g.rc.left + g.rc.right) / 2, cy = (g.rc.top + g.rc.bottom) / 2;
            if (!GA.frames.empty()) {
                int fi = gLogoFrame % (int)GA.frames.size();
                std::wstring key = Fmt(L"#logo%d#%d", GA.gen, fi);
                ID2D1Bitmap* b = nullptr;
                auto it = s.bmps.find(key);
                if (it != s.bmps.end()) b = it->second;
                else { s.rt->CreateBitmapFromWicBitmap(GA.frames[fi], nullptr, &b); s.bmps[key] = b; }
                if (b) {
                    D2D1_SIZE_U px = b->GetPixelSize();
                    float w = px.width / sc, hh = px.height / sc;
                    D2D1_RECT_F ir = D2D1::RectF(roundf(cx - w / 2), roundf(cy - hh / 2), roundf(cx - w / 2) + w, roundf(cy - hh / 2) + hh);
                    s.rt->DrawBitmap(b, ir, D.pressed == (int)i ? 0.75f : 1.f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
                }
            } else {
                float h = iconPx / 2.f;
                ID2D1Bitmap* b = s.Icon(gExePath, (int)roundf(iconPx * sc));
                if (b) s.rt->DrawBitmap(b, D2D1::RectF(roundf(cx - h), roundf(cy - h), roundf(cx - h) + iconPx, roundf(cy - h) + iconPx));
            }
            break;
        }
        case SK_SEARCH: s.Glyph(0xE721, std::max(13.f, cfg.size * 0.37f), g.rc, TH.text); break;
        case SK_ITEM: {
            float cx = (g.rc.left + g.rc.right) / 2, cy = (g.rc.top + g.rc.bottom) / 2, h = iconPx / 2.f;
            D2D1_RECT_F ir = D2D1::RectF(roundf(cx - h), roundf(cy - h), roundf(cx - h) + iconPx, roundf(cy - h) + iconPx);
            ID2D1Bitmap* b = g.idx < (int)cfg.items.size() ? s.Icon(cfg.items[g.idx].path, (int)roundf(iconPx * sc)) : nullptr;
            if (b) s.rt->DrawBitmap(b, ir, (D.pressed == (int)i) ? 0.75f : 1.f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
            else s.Glyph(0xE8A5, iconPx * 0.8f, g.rc, TH.dim);
            break;
        }
        case SK_CPU: case SK_RAM: case SK_GPU: case SK_DISK: DrawMonitor(s, g); break;
        case SK_NET: DrawNet(s, g); break;
        case SK_CLOCK: DrawClock(s, g); break;
        case SK_VIZ: DrawViz(s, g); break;
        case SK_ABOUT: {   // barrita "Acerca de"
            float cx = (g.rc.left + g.rc.right) / 2, cy = (g.rc.top + g.rc.bottom) / 2, l = T * 0.42f;
            D2D1_RECT_F pr = D.vert ? D2D1::RectF(cx - l / 2, cy - 2, cx + l / 2, cy + 2) : D2D1::RectF(cx - 2, cy - l / 2, cx + 2, cy + l / 2);
            s.Fill(pr, (int)i == D.hot ? TH.accent : WithA(TH.dim, 0.45f), 2);
            break;
        }
        }
    }
    s.End();
}

// --- tooltips
static std::wstring gTipBuf;
static std::wstring TipText(int i) {
    if (i < 0 || i >= (int)D.segs.size()) return L"";
    const Seg& g = D.segs[i];
    switch (g.kind) {
    case SK_LOGO:
        if (cfg.logoApp.empty()) return TR(L"Logo F1Zero\nClic: elegir qu\u00e9 aplicaci\u00f3n abre\nClic derecho: cambiar GIF o aplicaci\u00f3n", L"F1Zero logo\nClick: choose which app it opens\nRight-click: change the GIF or the app");
        return TR(L"Abrir ", L"Open ") + cfg.logoName + TR(L"\nClic derecho: cambiar aplicaci\u00f3n o GIF", L"\nRight-click: change the app or the GIF");
    case SK_SEARCH: return TR(L"Paleta de comandos (", L"Command palette (") + HotkeyLabel() + TR(L")\nBusca y abre apps, carpetas, comandos", L")\nSearch and open apps, folders, commands");
    case SK_ITEM: if (g.idx < (int)cfg.items.size()) {
            const auto& it = cfg.items[g.idx];
            return StartsWithI(it.path, L"shell:") ? it.name : it.name + L"\n" + it.path;
        } break;
    case SK_CPU: return Fmt(TR(L"Procesador: %.0f%%  \u00b7  %d n\u00facleos l\u00f3gicos\nClic: Administrador de tareas", L"Processor: %.0f%%  \u00b7  %d logical cores\nClick: Task Manager"), ST.cpu, ST.cores);
    case SK_RAM: return Fmt(TR(L"Memoria: %.1f GB de %.1f GB en uso (%.0f%%)\nClic: Administrador de tareas", L"Memory: %.1f GB of %.1f GB in use (%.0f%%)\nClick: Task Manager"), ST.ramUsed, ST.ramTotal, ST.ram);
    case SK_GPU: return Fmt(TR(L"GPU (3D): %.0f%%\nClic: Administrador de tareas", L"GPU (3D): %.0f%%\nClick: Task Manager"), std::max(0.0, ST.gpu));
    case SK_DISK: return Fmt(TR(L"Disco %s %s libres de %s (%.0f%% usado)\nClic: abrir unidad", L"Drive %s %s free of %s (%.0f%% used)\nClick: open the drive"), ST.drive.substr(0, 2).c_str(), GBStr(ST.diskFree).c_str(), GBStr(ST.diskTotal).c_str(), ST.disk);
    case SK_NET: return TR(L"Subida: ", L"Upload: ") + NetStr(ST.up, false) + TR(L"\nBajada: ", L"\nDownload: ") + NetStr(ST.down, false) + TR(L"\nClic: estado de la red", L"\nClick: network status");
    case SK_CLOCK: { SYSTEMTIME st; GetLocalTime(&st); return Cap(DateStr(st, DATE_LONGDATE, nullptr)) + TR(L"\nClic: calendario", L"\nClick: calendar"); }
    case SK_ABOUT: return TR(L"Acerca de F1Zero Dock", L"About F1Zero Dock");
    case SK_VIZ: return TR(L"Visualizador de música (estéreo)\nIzquierda: canal L  ·  Derecha: canal R  ·  graves → agudos\nClic: mezclador de volumen",
                           L"Music visualizer (stereo)\nLeft: L channel  ·  Right: R channel  ·  bass → treble\nClick: volume mixer");
    }
    return L"";
}
static void TipSync() {
    if (!D.tip) return;
    for (int i = 0; i < D.tipCount; i++) {
        TOOLINFOW ti{ sizeof(ti) }; ti.hwnd = D.hwnd; ti.uId = i + 1;
        SendMessageW(D.tip, TTM_DELTOOLW, 0, (LPARAM)&ti);
    }
    float sc = ScaleOf(D.hwnd);
    D.tipCount = (int)D.segs.size();
    for (int i = 0; i < D.tipCount; i++) {
        if (!Interactive(D.segs[i].kind)) continue;
        TOOLINFOW ti{ sizeof(ti) };
        ti.uFlags = TTF_SUBCLASS; ti.hwnd = D.hwnd; ti.uId = i + 1; ti.lpszText = LPSTR_TEXTCALLBACKW;
        auto r = D.segs[i].rc;
        ti.rect = { (LONG)(r.left * sc), (LONG)(r.top * sc), (LONG)(r.right * sc), (LONG)(r.bottom * sc) };
        SendMessageW(D.tip, TTM_ADDTOOLW, 0, (LPARAM)&ti);
    }
}

// --- placement / appbar
struct MonInfo { HMONITOR h; RECT rc, work; std::wstring dev; bool primary; };
static std::vector<MonInfo> Monitors() {
    std::vector<MonInfo> v;
    EnumDisplayMonitors(nullptr, nullptr, [](HMONITOR h, HDC, LPRECT, LPARAM p) -> BOOL {
        MONITORINFOEXW mi{}; mi.cbSize = sizeof(mi);
        if (GetMonitorInfoW(h, &mi)) ((std::vector<MonInfo>*)p)->push_back({ h, mi.rcMonitor, mi.rcWork, mi.szDevice, (mi.dwFlags & MONITORINFOF_PRIMARY) != 0 });
        return TRUE;
    }, (LPARAM)&v);
    std::sort(v.begin(), v.end(), [](const MonInfo& a, const MonInfo& b) { return a.rc.left != b.rc.left ? a.rc.left < b.rc.left : a.rc.top < b.rc.top; });
    return v;
}
static MonInfo DockMonitor() {
    auto v = Monitors();
    for (auto& m : v) if (!cfg.monitor.empty() && _wcsicmp(m.dev.c_str(), cfg.monitor.c_str()) == 0) return m;
    for (auto& m : v) if (m.primary) return m;
    return v.empty() ? MonInfo{ nullptr, { 0, 0, 1920, 1080 }, { 0, 0, 1920, 1080 }, L"", true } : v[0];
}
static void AppBarRemove() {
    if (!D.appbar) return;
    APPBARDATA abd{ sizeof(abd) }; abd.hWnd = D.hwnd;
    SHAppBarMessage(ABM_REMOVE, &abd);
    D.appbar = false;
}
static void DockUpdateVisibility() {
    bool show = !D.fullHidden && !(cfg.autoHide && D.autoHidden);
    if (show && !IsWindowVisible(D.hwnd)) {
        SetWindowPos(D.hwnd, HWND_TOPMOST, D.rc.left, D.rc.top, D.rc.right - D.rc.left, D.rc.bottom - D.rc.top, SWP_NOACTIVATE | SWP_SHOWWINDOW);
        InvalidateRect(D.hwnd, nullptr, FALSE);
    } else if (!show && IsWindowVisible(D.hwnd)) ShowWindow(D.hwnd, SW_HIDE);
}
static void DockPlace() {
    if (D.inPlace || !D.hwnd) return;
    D.inPlace = true;
    D.vert = cfg.edge == ABE_LEFT || cfg.edge == ABE_RIGHT;
    MonInfo m = DockMonitor();
    UINT dpix = 96, dpiy = 96;
    if (m.h) GetDpiForMonitor(m.h, MDT_EFFECTIVE_DPI, &dpix, &dpiy);
    float sc = dpix / 96.f;
    int T = (int)roundf(DockT() * sc);
    if (D.appbar && (D.abEdge != cfg.edge || _wcsicmp(D.abMon.c_str(), m.dev.c_str()) != 0 || cfg.autoHide)) AppBarRemove();
    RECT r = m.rc;
    if (!cfg.autoHide) {
        if (!D.appbar) {
            APPBARDATA abd{ sizeof(abd) }; abd.hWnd = D.hwnd; abd.uCallbackMessage = WM_APPBAR;
            D.appbar = SHAppBarMessage(ABM_NEW, &abd) != FALSE;
            D.abEdge = cfg.edge; D.abMon = m.dev;
        }
        APPBARDATA abd{ sizeof(abd) }; abd.hWnd = D.hwnd; abd.uEdge = cfg.edge; abd.rc = m.rc;
        SHAppBarMessage(ABM_QUERYPOS, &abd);
        switch (cfg.edge) {
        case ABE_TOP: abd.rc.bottom = abd.rc.top + T; break;
        case ABE_BOTTOM: abd.rc.top = abd.rc.bottom - T; break;
        case ABE_LEFT: abd.rc.right = abd.rc.left + T; break;
        case ABE_RIGHT: abd.rc.left = abd.rc.right - T; break;
        }
        SHAppBarMessage(ABM_SETPOS, &abd);
        r = abd.rc;
    } else {
        switch (cfg.edge) {
        case ABE_TOP: r.bottom = r.top + T; break;
        case ABE_BOTTOM: r.top = r.bottom - T; break;
        case ABE_LEFT: r.right = r.left + T; break;
        case ABE_RIGHT: r.left = r.right - T; break;
        }
    }
    D.rc = r; D.mon = m.rc;
    MONITORINFO mi{ sizeof(mi) };
    if (m.h && GetMonitorInfoW(m.h, &mi)) D.work = mi.rcWork; else D.work = m.work;
    bool vis = !D.fullHidden && !(cfg.autoHide && D.autoHidden);
    SetWindowPos(D.hwnd, HWND_TOPMOST, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOACTIVATE | (vis ? SWP_SHOWWINDOW : 0));
    if (!vis) ShowWindow(D.hwnd, SW_HIDE);
    D.s.Resize();
    D.segs.clear();
    DockLayout();
    InvalidateRect(D.hwnd, nullptr, FALSE);
    D.inPlace = false;
}
// Windows shell surfaces (Start/Search in ShellHost, Widgets, Alt+Tab, touch keyboard, snipping...)
// are borderless windows the size of the whole monitor; they must never count as "fullscreen".
static bool IsShellProcess(HWND h) {
    DWORD pid = 0; GetWindowThreadProcessId(h, &pid);
    if (!pid || pid == GetCurrentProcessId()) return true;
    bool shell = false;
    if (HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) {
        wchar_t path[MAX_PATH]; DWORD n = MAX_PATH;
        if (QueryFullProcessImageNameW(p, 0, path, &n)) {
            const wchar_t* b = wcsrchr(path, L'\\'); b = b ? b + 1 : path;
            static const wchar_t* k[] = { L"explorer.exe", L"ShellHost.exe", L"StartMenuExperienceHost.exe", L"SearchHost.exe",
                L"SearchApp.exe", L"ShellExperienceHost.exe", L"TextInputHost.exe", L"Widgets.exe", L"WidgetBoard.exe",
                L"MicrosoftStartFeedProvider.exe", L"LockApp.exe", L"ScreenClippingHost.exe", L"SnippingTool.exe",
                L"LogonUI.exe", L"PeopleExperienceHost.exe", L"CrossDeviceResume.exe" };
            for (auto s : k) if (!_wcsicmp(b, s)) { shell = true; break; }
        }
        CloseHandle(p);
    }
    return shell;
}
static bool FullscreenOnDockMonitor() {
    HWND fg = GetForegroundWindow();
    if (!fg || fg == D.hwnd || !IsWindowVisible(fg)) return false;
    wchar_t cls[96] = {}; GetClassNameW(fg, cls, 96);
    static const wchar_t* skip[] = { L"Progman", L"WorkerW", L"Shell_TrayWnd", L"Shell_SecondaryTrayWnd", L"Windows.UI.Core.CoreWindow",
        L"XamlExplorerHostIslandWindow", L"MultitaskingViewFrame", L"ForegroundStaging", L"ShellUXFrameWindowClass", L"Wnd_StartFeed",
        L"TopLevelWindowForOverflowXamlIsland", L"NotifyIconOverflowWindow", L"Xaml_WindowedPopupClass", L"#32768", kPalClass, kCalClass, kAboutClass };
    for (auto s : skip) if (!wcscmp(cls, s)) return false;
    LONG st = GetWindowLongW(fg, GWL_STYLE), ex = GetWindowLongW(fg, GWL_EXSTYLE);
    if (ex & (WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT)) return false;
    if (IsZoomed(fg) && (st & WS_CAPTION) == WS_CAPTION) return false;
    DWORD cloaked = 0;
    if (SUCCEEDED(DwmGetWindowAttribute(fg, DWMWA_CLOAKED, &cloaked, sizeof(cloaked))) && cloaked) return false;
    RECT r; if (!GetWindowRect(fg, &r)) return false;
    if (!(r.left <= D.mon.left && r.top <= D.mon.top && r.right >= D.mon.right && r.bottom >= D.mon.bottom)) return false;
    if (IsShellProcess(fg)) return false;
    // Ask the shell too: it tells appbars (ABN_FULLSCREENAPP) and reports busy/D3D/presentation states.
    if (D.shellFull) return true;
    QUERY_USER_NOTIFICATION_STATE q;
    if (SUCCEEDED(SHQueryUserNotificationState(&q)) &&
        (q == QUNS_BUSY || q == QUNS_RUNNING_D3D_FULL_SCREEN || q == QUNS_PRESENTATION_MODE)) return true;
    return false;
}
static void CheckFullscreen(bool now = false) {
    bool fs = FullscreenOnDockMonitor();
    // Hide only after it holds for 2 checks (or the shell just told us); show again right away.
    if (fs && !D.fullHidden) { if (!now && ++D.fullTicks < 2) return; }
    D.fullTicks = 0;
    if (fs != D.fullHidden) { D.fullHidden = fs; DockUpdateVisibility(); }
}
static void AutoHideTick() {
    if (!cfg.autoHide) return;
    POINT pt; GetCursorPos(&pt);
    if (D.autoHidden) {
        bool atEdge = pt.x >= D.mon.left && pt.x < D.mon.right && pt.y >= D.mon.top && pt.y < D.mon.bottom;
        switch (cfg.edge) {
        case ABE_TOP: atEdge = atEdge && pt.y <= D.mon.top + 1; break;
        case ABE_BOTTOM: atEdge = atEdge && pt.y >= D.mon.bottom - 2; break;
        case ABE_LEFT: atEdge = atEdge && pt.x <= D.mon.left + 1; break;
        case ABE_RIGHT: atEdge = atEdge && pt.x >= D.mon.right - 2; break;
        }
        if (atEdge && !D.fullHidden) { D.autoHidden = false; D.leaveTicks = 0; DockUpdateVisibility(); }
    } else {
        RECT r = D.rc; InflateRect(&r, 2, 2);
        if (!PtInRect(&r, pt) && !D.menuOpen && !PopupVisible()) {
            if (++D.leaveTicks >= 6) { D.autoHidden = true; D.hot = -1; DockUpdateVisibility(); }
        } else D.leaveTicks = 0;
    }
}

// --- item management
static void AddItems(const std::vector<std::wstring>& paths, int at = -1) {
    if (at < 0 || at > (int)cfg.items.size()) at = (int)cfg.items.size();
    for (auto& p : paths) {
        bool dup = false;
        for (auto& it : cfg.items) if (_wcsicmp(it.path.c_str(), p.c_str()) == 0) dup = true;
        if (dup) continue;
        cfg.items.insert(cfg.items.begin() + at, DockItem{ p, ShellName(p) });
        at++;
    }
    SaveConfig(); DockLayout(); InvalidateRect(D.hwnd, nullptr, FALSE);
}
static std::vector<std::wstring> PickFiles(bool folders, bool images = false) {
    std::vector<std::wstring> out;
    IFileOpenDialog* d = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&d)))) return out;
    DWORD o = 0; d->GetOptions(&o);
    o |= FOS_FORCEFILESYSTEM | FOS_NODEREFERENCELINKS | (images ? 0 : FOS_ALLOWMULTISELECT);
    if (folders) o |= FOS_PICKFOLDERS;
    d->SetOptions(o);
    d->SetTitle(images ? TR(L"Elegir GIF para el logo", L"Choose a GIF for the logo") : folders ? TR(L"Agregar carpetas al dock", L"Add folders to the dock") : TR(L"Agregar programas o archivos al dock", L"Add programs or files to the dock"));
    if (images) {
        COMDLG_FILTERSPEC f[] = { { TR(L"Im\u00e1genes (GIF animado, PNG\u2026)", L"Images (animated GIF, PNG\u2026)"), L"*.gif;*.png;*.webp;*.jpg;*.jpeg;*.bmp" } };
        d->SetFileTypes(1, f);
    } else if (!folders) {
        COMDLG_FILTERSPEC f[] = { { TR(L"Programas y accesos directos", L"Programs and shortcuts"), L"*.exe;*.lnk;*.url;*.bat;*.cmd;*.msc;*.appref-ms" }, { TR(L"Todos los archivos", L"All files"), L"*.*" } };
        d->SetFileTypes(2, f);
    }
    if (SUCCEEDED(d->Show(D.hwnd))) {
        IShellItemArray* arr = nullptr;
        if (SUCCEEDED(d->GetResults(&arr))) {
            DWORD n = 0; arr->GetCount(&n);
            for (DWORD i = 0; i < n; i++) {
                IShellItem* si = nullptr;
                if (SUCCEEDED(arr->GetItemAt(i, &si))) {
                    PWSTR p = nullptr;
                    if (SUCCEEDED(si->GetDisplayName(SIGDN_FILESYSPATH, &p))) { out.push_back(p); CoTaskMemFree(p); }
                    si->Release();
                }
            }
            arr->Release();
        }
    }
    d->Release();
    return out;
}

// --- menus
enum {
    ID_ADD_APP = 100, ID_ADD_FOLDER, ID_POS_L, ID_POS_T, ID_POS_R, ID_POS_B,
    ID_BK_0, ID_BK_1, ID_BK_2, ID_BK_3, ID_SZ_S, ID_SZ_M, ID_SZ_L, ID_SZ_XL, ID_TH_0, ID_TH_1, ID_TH_2,
    ID_TF_0, ID_TF_1, ID_TF_2, ID_SH_CPU, ID_SH_RAM, ID_SH_GPU, ID_SH_DISK, ID_SH_NET, ID_SH_SEC, ID_SH_DATE, ID_NET_BITS,
    ID_AUTOHIDE, ID_STARTUP, ID_PALETTE, ID_CONFIG, ID_RELOAD, ID_ABOUT, ID_EXIT,
    ID_LANG_0, ID_LANG_1, ID_LANG_2,
    ID_LG_OPEN, ID_LG_PICK, ID_LG_FILE, ID_LG_GIF, ID_LG_ANIM, ID_LG_HIDE, ID_SH_LOGO,
    ID_IT_OPEN, ID_IT_ADMIN, ID_IT_LOC, ID_IT_LEFT, ID_IT_RIGHT, ID_IT_REMOVE, ID_IT_RENAME,
    ID_SH_VIZ, ID_SH_DUST, ID_VZ_MIXER,
    ID_MON_BASE = 1000
};
static void ApplyAll();
static ULONGLONG gAppsAt = 0;
static void AppendCheck(HMENU m, UINT id, const wchar_t* t, bool on, bool radio = false) {
    AppendMenuW(m, MF_STRING | (on ? MF_CHECKED : 0), id, t);
    if (radio && on) CheckMenuRadioItem(m, id, id, id, MF_BYCOMMAND);
}
static void ShowAbout() { AboutToggle(); }
static void DockMenu(int segIdx, POINT pt) {
    HMENU m = CreatePopupMenu();
    int item = -1;
    if (segIdx >= 0 && D.segs[segIdx].kind == SK_ITEM) {
        item = D.segs[segIdx].idx;
        bool shellp = StartsWithI(cfg.items[item].path, L"shell:");
        AppendMenuW(m, MF_STRING, ID_IT_OPEN, TR(L"Abrir", L"Open"));
        AppendMenuW(m, MF_STRING, ID_IT_ADMIN, TR(L"Ejecutar como administrador", L"Run as administrator"));
        AppendMenuW(m, MF_STRING | (shellp ? MF_GRAYED : 0), ID_IT_LOC, TR(L"Abrir ubicaci\u00f3n", L"Open file location"));
        AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(m, MF_STRING | (item == 0 ? MF_GRAYED : 0), ID_IT_LEFT, D.vert ? TR(L"Mover arriba", L"Move up") : TR(L"Mover a la izquierda", L"Move left"));
        AppendMenuW(m, MF_STRING | (item + 1 >= (int)cfg.items.size() ? MF_GRAYED : 0), ID_IT_RIGHT, D.vert ? TR(L"Mover abajo", L"Move down") : TR(L"Mover a la derecha", L"Move right"));
        AppendMenuW(m, MF_STRING, ID_IT_REMOVE, TR(L"Quitar del dock", L"Remove from dock"));
        AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    }
    if (segIdx >= 0 && D.segs[segIdx].kind == SK_LOGO) {
        if (!cfg.logoApp.empty()) AppendMenuW(m, MF_STRING, ID_LG_OPEN, (TR(L"Abrir ", L"Open ") + cfg.logoName).c_str());
        AppendMenuW(m, MF_STRING, ID_LG_PICK, TR(L"Elegir aplicaci\u00f3n que abre el logo\u2026", L"Choose the app the logo opens\u2026"));
        AppendMenuW(m, MF_STRING, ID_LG_FILE, TR(L"Elegir programa o archivo desde disco\u2026", L"Choose a program or file from disk\u2026"));
        AppendMenuW(m, MF_STRING, ID_LG_GIF, TR(L"Cambiar GIF del logo\u2026", L"Change the logo GIF\u2026"));
        AppendCheck(m, ID_LG_ANIM, TR(L"Animar GIF", L"Animate GIF"), cfg.animate);
        AppendMenuW(m, MF_STRING, ID_LG_HIDE, TR(L"Ocultar logo", L"Hide logo"));
        AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    }
    if (segIdx >= 0 && D.segs[segIdx].kind == SK_VIZ) {
        AppendMenuW(m, MF_STRING, ID_VZ_MIXER, TR(L"Abrir mezclador de volumen", L"Open volume mixer"));
        AppendCheck(m, ID_SH_DUST, TR(L"Polvo de estrellas", L"Stardust"), cfg.vizDust);
        AppendMenuW(m, MF_STRING, ID_SH_VIZ, TR(L"Ocultar visualizador", L"Hide visualizer"));
        AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    }
    AppendMenuW(m, MF_STRING, ID_ADD_APP, TR(L"Agregar programa o archivo\u2026", L"Add program or file\u2026"));
    AppendMenuW(m, MF_STRING, ID_ADD_FOLDER, TR(L"Agregar carpeta\u2026", L"Add folder\u2026"));
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);

    HMENU pos = CreatePopupMenu();
    AppendCheck(pos, ID_POS_T, TR(L"Arriba", L"Top"), cfg.edge == ABE_TOP, true);
    AppendCheck(pos, ID_POS_B, TR(L"Abajo", L"Bottom"), cfg.edge == ABE_BOTTOM, true);
    AppendCheck(pos, ID_POS_L, TR(L"Izquierda", L"Left"), cfg.edge == ABE_LEFT, true);
    AppendCheck(pos, ID_POS_R, TR(L"Derecha", L"Right"), cfg.edge == ABE_RIGHT, true);
    AppendMenuW(m, MF_POPUP, (UINT_PTR)pos, TR(L"Posici\u00f3n", L"Position"));

    auto mons = Monitors();
    HMENU mm = CreatePopupMenu();
    MonInfo cur = DockMonitor();
    for (size_t i = 0; i < mons.size() && i < 16; i++) {
        std::wstring t = Fmt(L"Monitor %d  \u00b7  %d\u00d7%d%s", (int)i + 1, mons[i].rc.right - mons[i].rc.left, mons[i].rc.bottom - mons[i].rc.top, mons[i].primary ? TR(L"  (principal)", L"  (primary)") : L"");
        AppendCheck(mm, ID_MON_BASE + (UINT)i, t.c_str(), mons[i].dev == cur.dev, true);
    }
    AppendMenuW(m, MF_POPUP, (UINT_PTR)mm, L"Monitor");

    HMENU bk = CreatePopupMenu();
    AppendCheck(bk, ID_BK_0, TR(L"Acr\u00edlico", L"Acrylic"), cfg.backdrop == BK_ACRYLIC, true);
    AppendCheck(bk, ID_BK_1, L"Mica", cfg.backdrop == BK_MICA, true);
    AppendCheck(bk, ID_BK_2, TR(L"Desenfoque", L"Blur"), cfg.backdrop == BK_BLUR, true);
    AppendCheck(bk, ID_BK_3, TR(L"S\u00f3lido", L"Solid"), cfg.backdrop == BK_SOLID, true);
    AppendMenuW(bk, MF_SEPARATOR, 0, nullptr);
    AppendCheck(bk, ID_TH_0, TR(L"Tema del sistema", L"System theme"), cfg.theme == 0, true);
    AppendCheck(bk, ID_TH_1, TR(L"Oscuro", L"Dark"), cfg.theme == 1, true);
    AppendCheck(bk, ID_TH_2, TR(L"Claro", L"Light"), cfg.theme == 2, true);
    AppendMenuW(m, MF_POPUP, (UINT_PTR)bk, TR(L"Apariencia", L"Appearance"));

    HMENU sz = CreatePopupMenu();
    AppendCheck(sz, ID_SZ_S, TR(L"Compacto (32)", L"Compact (32)"), cfg.size == 32, true);
    AppendCheck(sz, ID_SZ_M, L"Normal (40)", cfg.size == 40, true);
    AppendCheck(sz, ID_SZ_L, TR(L"Grande (48)", L"Large (48)"), cfg.size == 48, true);
    AppendCheck(sz, ID_SZ_XL, TR(L"Muy grande (56)", L"Extra large (56)"), cfg.size == 56, true);
    AppendMenuW(m, MF_POPUP, (UINT_PTR)sz, TR(L"Tama\u00f1o", L"Size"));

    HMENU sh = CreatePopupMenu();
    AppendCheck(sh, ID_SH_LOGO, TR(L"Logo animado", L"Animated logo"), cfg.showLogo);
    AppendCheck(sh, ID_SH_VIZ, TR(L"Visualizador de música", L"Music visualizer"), cfg.showViz);
    AppendMenuW(sh, MF_STRING | (cfg.showViz && cfg.vizDust ? MF_CHECKED : 0) | (cfg.showViz ? 0 : MF_GRAYED), ID_SH_DUST, TR(L"Polvo de estrellas", L"Stardust"));
    AppendCheck(sh, ID_SH_CPU, L"CPU", cfg.showCpu);
    AppendCheck(sh, ID_SH_RAM, TR(L"Memoria RAM", L"RAM memory"), cfg.showRam);
    AppendCheck(sh, ID_SH_GPU, L"GPU", cfg.showGpu);
    AppendCheck(sh, ID_SH_DISK, TR(L"Disco", L"Disk"), cfg.showDisk);
    AppendCheck(sh, ID_SH_NET, TR(L"Red (subida/bajada)", L"Network (up/down)"), cfg.showNet);
    AppendCheck(sh, ID_NET_BITS, TR(L"Red en bits (Kbps) en vez de bytes (KB/s)", L"Network in bits (Kbps) instead of bytes (KB/s)"), cfg.netBits);
    AppendMenuW(sh, MF_SEPARATOR, 0, nullptr);
    AppendCheck(sh, ID_SH_DATE, TR(L"Fecha bajo la hora", L"Date under the time"), cfg.showDate);
    AppendCheck(sh, ID_SH_SEC, TR(L"Segundos en el reloj", L"Seconds on the clock"), cfg.showSeconds);
    AppendCheck(sh, ID_TF_0, TR(L"Hora: formato regional", L"Time: regional format"), cfg.timeFmt == 0, true);
    AppendCheck(sh, ID_TF_1, TR(L"Hora: 24 horas", L"Time: 24-hour"), cfg.timeFmt == 1, true);
    AppendCheck(sh, ID_TF_2, TR(L"Hora: 12 horas", L"Time: 12-hour"), cfg.timeFmt == 2, true);
    AppendMenuW(m, MF_POPUP, (UINT_PTR)sh, TR(L"Mostrar", L"Show"));

    HMENU lg = CreatePopupMenu();
    AppendCheck(lg, ID_LANG_0, TR(L"Autom\u00e1tico (idioma de Windows)", L"Automatic (Windows language)"), cfg.lang == 0, true);
    AppendCheck(lg, ID_LANG_1, L"Espa\u00f1ol", cfg.lang == 1, true);
    AppendCheck(lg, ID_LANG_2, L"English", cfg.lang == 2, true);
    AppendMenuW(m, MF_POPUP, (UINT_PTR)lg, TR(L"Idioma / Language", L"Language / Idioma"));
    AppendCheck(m, ID_AUTOHIDE, TR(L"Ocultar autom\u00e1ticamente", L"Auto-hide"), cfg.autoHide);
    AppendCheck(m, ID_STARTUP, TR(L"Iniciar con Windows", L"Start with Windows"), StartupEnabled());
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING, ID_PALETTE, (TR(L"Paleta de comandos\t", L"Command palette\t") + HotkeyLabel()).c_str());
    AppendMenuW(m, MF_STRING, ID_CONFIG, TR(L"Editar configuraci\u00f3n (config.ini)", L"Edit settings (config.ini)"));
    AppendMenuW(m, MF_STRING, ID_RELOAD, TR(L"Recargar configuraci\u00f3n", L"Reload settings"));
    AppendMenuW(m, MF_STRING, ID_ABOUT, TR(L"Acerca de F1Zero Dock", L"About F1Zero Dock"));
    AppendMenuW(m, MF_STRING, ID_EXIT, TR(L"Salir", L"Exit"));

    D.menuOpen = true;
    SetForegroundWindow(D.hwnd);
    UINT cmd = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, pt.x, pt.y, 0, D.hwnd, nullptr);
    PostMessageW(D.hwnd, WM_NULL, 0, 0);
    D.menuOpen = false;
    DestroyMenu(m);
    if (!cmd) return;

    bool relayout = true;
    switch (cmd) {
    case ID_IT_OPEN: Launch(cfg.items[item].path); relayout = false; break;
    case ID_IT_ADMIN: Launch(cfg.items[item].path, L"runas"); relayout = false; break;
    case ID_IT_LOC: OpenLocation(cfg.items[item].path); relayout = false; break;
    case ID_IT_LEFT: std::swap(cfg.items[item], cfg.items[item - 1]); break;
    case ID_IT_RIGHT: std::swap(cfg.items[item], cfg.items[item + 1]); break;
    case ID_IT_REMOVE: cfg.items.erase(cfg.items.begin() + item); break;
    case ID_LG_OPEN: Launch(cfg.logoApp); relayout = false; break;
    case ID_LG_PICK: PaletteToggle(true); relayout = false; break;
    case ID_LG_FILE: { auto v = PickFiles(false); if (v.empty()) { relayout = false; break; } cfg.logoApp = v[0]; cfg.logoName = ShellName(v[0]); break; }
    case ID_LG_GIF: { auto v = PickFiles(false, true); if (v.empty()) { relayout = false; break; } cfg.logoGif = v[0]; break; }
    case ID_LG_ANIM: cfg.animate = !cfg.animate; GA.hpx = -1; break;
    case ID_LG_HIDE: case ID_SH_LOGO: cfg.showLogo = !cfg.showLogo; GA.hpx = -1; if (!cfg.showLogo) KillTimer(D.hwnd, T_ANIM); break;
    case ID_ADD_APP: { auto v = PickFiles(false); if (!v.empty()) AddItems(v); relayout = false; break; }
    case ID_ADD_FOLDER: { auto v = PickFiles(true); if (!v.empty()) AddItems(v); relayout = false; break; }
    case ID_POS_L: cfg.edge = ABE_LEFT; break;
    case ID_POS_T: cfg.edge = ABE_TOP; break;
    case ID_POS_R: cfg.edge = ABE_RIGHT; break;
    case ID_POS_B: cfg.edge = ABE_BOTTOM; break;
    case ID_BK_0: case ID_BK_1: case ID_BK_2: case ID_BK_3: cfg.backdrop = cmd - ID_BK_0; break;
    case ID_TH_0: case ID_TH_1: case ID_TH_2: cfg.theme = cmd - ID_TH_0; break;
    case ID_TF_0: case ID_TF_1: case ID_TF_2: cfg.timeFmt = cmd - ID_TF_0; break;
    case ID_LANG_0: case ID_LANG_1: case ID_LANG_2: cfg.lang = cmd - ID_LANG_0; ApplyLang(); gAppsAt = 0; D.segs.clear(); break;
    case ID_SZ_S: cfg.size = 32; break;
    case ID_SZ_M: cfg.size = 40; break;
    case ID_SZ_L: cfg.size = 48; break;
    case ID_SZ_XL: cfg.size = 56; break;
    case ID_SH_CPU: cfg.showCpu = !cfg.showCpu; break;
    case ID_SH_RAM: cfg.showRam = !cfg.showRam; break;
    case ID_SH_GPU: cfg.showGpu = !cfg.showGpu; break;
    case ID_SH_DISK: cfg.showDisk = !cfg.showDisk; gTicks = 0; break;
    case ID_SH_NET: cfg.showNet = !cfg.showNet; break;
    case ID_SH_SEC: cfg.showSeconds = !cfg.showSeconds; break;
    case ID_SH_DATE: cfg.showDate = !cfg.showDate; break;
    case ID_NET_BITS: cfg.netBits = !cfg.netBits; break;
    case ID_SH_VIZ: cfg.showViz = !cfg.showViz; break;
    case ID_SH_DUST: cfg.vizDust = !cfg.vizDust; break;
    case ID_VZ_MIXER: Launch(L"ms-settings:apps-volume"); relayout = false; break;
    case ID_AUTOHIDE: cfg.autoHide = !cfg.autoHide; D.autoHidden = false; D.leaveTicks = 0; break;
    case ID_STARTUP: SetStartup(!StartupEnabled()); relayout = false; break;
    case ID_PALETTE: PaletteToggle(); relayout = false; break;
    case ID_CONFIG: SaveConfig(); Launch(L"notepad.exe", nullptr, (L"\"" + gCfgPath + L"\"").c_str()); relayout = false; break;
    case ID_RELOAD: LoadConfig(); break;
    case ID_ABOUT: ShowAbout(); relayout = false; break;
    case ID_EXIT: DestroyWindow(D.hwnd); return;
    default:
        if (cmd >= ID_MON_BASE && cmd < ID_MON_BASE + 16 && cmd - ID_MON_BASE < mons.size()) cfg.monitor = mons[cmd - ID_MON_BASE].dev;
    }
    if (relayout) { SaveConfig(); ApplyAll(); }
}

// ====================================================================== CALENDAR
struct CalState { HWND hwnd = nullptr; Surface s; int y = 0, m = 0, hot = -1; ULONGLONG closedAt = 0; } C;
static const float CAL_W = 330, CAL_PAD = 18, CAL_GRID_Y = 176, CAL_CELL_H = 38;
static float CalH() { return CAL_GRID_Y + 6 * CAL_CELL_H + 16; }
static D2D1_RECT_F CalBtn(int i) { float x = CAL_W - CAL_PAD - (2 - i) * 34; return D2D1::RectF(x, 112, x + 32, 144); }
static D2D1_RECT_F CalToday() { return D2D1::RectF(CAL_PAD - 4, 64, CAL_W - CAL_PAD, 88); }
static int CalHit(float x, float y) {
    if (In(CalBtn(0), x, y)) return 0;
    if (In(CalBtn(1), x, y)) return 1;
    if (In(CalToday(), x, y)) return 2;
    return -1;
}
static void CalPaint() {
    Surface& s = C.s;
    if (!s.Begin()) return;
    float W = CAL_W, H = CalH();
    if (cfg.backdrop == BK_SOLID) s.Fill(D2D1::RectF(0, 0, W, H), TH.solid);
    else if (cfg.backdrop == BK_BLUR) s.Fill(D2D1::RectF(0, 0, W, H), TH.tint);
    SYSTEMTIME now; GetLocalTime(&now);
    s.Text(TimeStr(now, true, false), TF(34, 300), D2D1::RectF(CAL_PAD, 14, W - CAL_PAD, 62), TH.text, 0, 1);
    if (C.hot == 2) s.Fill(CalToday(), TH.hover, 4);
    s.Text(Cap(DateStr(now, DATE_LONGDATE, nullptr)), TF(12.5f), D2D1::RectF(CAL_PAD, 64, W - CAL_PAD, 88), TH.accent, 0, 1);
    s.Line(0, 100.5f, W, 100.5f, TH.line);
    SYSTEMTIME mt{}; mt.wYear = (WORD)C.y; mt.wMonth = (WORD)C.m; mt.wDay = 1;
    s.Text(Cap(DateStr(mt, DATE_YEARMONTH, nullptr)), TF(13.5f, 600), D2D1::RectF(CAL_PAD, 112, W - 90, 144), TH.text, 0, 1);
    for (int i = 0; i < 2; i++) {
        if (C.hot == i) s.Fill(CalBtn(i), TH.hover, 5);
        s.Glyph(i == 0 ? 0xE70E : 0xE70D, 11, CalBtn(i), TH.text);
    }
    int fdw = FirstDow();
    float cw = (W - 2 * CAL_PAD) / 7;
    for (int c = 0; c < 7; c++) {
        int dow = (fdw + c) % 7;
        int idx = dow == 0 ? 7 : dow;
        wchar_t b[32] = {};
        GetLocaleInfoEx(Loc(), LOCALE_SSHORTESTDAYNAME1 + idx - 1, b, 32);
        s.Text(Cap(b), TF(11, 600), D2D1::RectF(CAL_PAD + c * cw, 148, CAL_PAD + (c + 1) * cw, 172), TH.dim, 1, 1);
    }
    int first = DayOfWeek(C.y, C.m, 1);
    int off = (first - fdw + 7) % 7;
    int dim = DaysIn(C.y, C.m);
    int py = C.m == 1 ? C.y - 1 : C.y, pm = C.m == 1 ? 12 : C.m - 1;
    int pdim = DaysIn(py, pm);
    for (int i = 0; i < 42; i++) {
        int d = i - off + 1; bool cur = true;
        if (d < 1) { d += pdim; cur = false; } else if (d > dim) { d -= dim; cur = false; }
        int row = i / 7, col = i % 7;
        D2D1_RECT_F cell = D2D1::RectF(CAL_PAD + col * cw, CAL_GRID_Y + row * CAL_CELL_H, CAL_PAD + (col + 1) * cw, CAL_GRID_Y + (row + 1) * CAL_CELL_H);
        bool today = cur && d == now.wDay && C.m == now.wMonth && C.y == now.wYear;
        float cx = (cell.left + cell.right) / 2, cy = (cell.top + cell.bottom) / 2;
        if (today) { s.br->SetColor(TH.accent); s.rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 16, 16), s.br); }
        else if (C.hot == 10 + i) { s.br->SetColor(TH.hover); s.rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 16, 16), s.br); }
        s.Text(std::to_wstring(d), TF(12.5f, today ? 600 : 400), cell, today ? TH.onAccent : cur ? TH.text : WithA(TH.dim, TH.dim.a * 0.6f), 1, 1);
    }
    s.End();
}
static void CalShift(int delta) {
    C.m += delta;
    while (C.m < 1) { C.m += 12; C.y--; }
    while (C.m > 12) { C.m -= 12; C.y++; }
    InvalidateRect(C.hwnd, nullptr, FALSE);
}
static RECT SegScreenRect(int kind) {
    float sc = ScaleOf(D.hwnd);
    for (auto& g : D.segs) if (g.kind == kind) {
        RECT r{ (LONG)(g.rc.left * sc), (LONG)(g.rc.top * sc), (LONG)(g.rc.right * sc), (LONG)(g.rc.bottom * sc) };
        OffsetRect(&r, D.rc.left, D.rc.top);
        return r;
    }
    return D.rc;
}
static void PlacePopupNearDock(HWND h, int w, int hgt, RECT anchor) {
    int gap = (int)(8 * ScaleOf(D.hwnd));
    RECT wa = D.mon;
    int x = 0, y = 0;
    switch (cfg.edge) {
    case ABE_TOP: x = anchor.right - w; y = D.rc.bottom + gap; break;
    case ABE_BOTTOM: x = anchor.right - w; y = D.rc.top - gap - hgt; break;
    case ABE_LEFT: x = D.rc.right + gap; y = anchor.bottom - hgt; break;
    case ABE_RIGHT: x = D.rc.left - gap - w; y = anchor.bottom - hgt; break;
    }
    x = std::max((int)wa.left + gap, std::min(x, (int)wa.right - w - gap));
    y = std::max((int)wa.top + gap, std::min(y, (int)wa.bottom - hgt - gap));
    SetWindowPos(h, HWND_TOPMOST, x, y, w, hgt, SWP_SHOWWINDOW);
}
static void CalendarToggle() {
    if (IsWindowVisible(C.hwnd)) { ShowWindow(C.hwnd, SW_HIDE); return; }
    if (GetTickCount64() - C.closedAt < 250) return;
    SYSTEMTIME st; GetLocalTime(&st); C.y = st.wYear; C.m = st.wMonth; C.hot = -1;
    ApplyBackdrop(C.hwnd, true);
    float sc = ScaleOf(D.hwnd);
    PlacePopupNearDock(C.hwnd, (int)(CAL_W * sc), (int)(CalH() * sc), SegScreenRect(SK_CLOCK));
    C.s.Resize();
    SetForegroundWindow(C.hwnd);
    InvalidateRect(C.hwnd, nullptr, FALSE);
}
static LRESULT CALLBACK CalProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_PAINT: { PAINTSTRUCT ps; BeginPaint(h, &ps); CalPaint(); EndPaint(h, &ps); return 0; }
    case WM_ERASEBKGND: return 1;
    case WM_SIZE: C.s.Resize(); InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_DPICHANGED: C.s.Discard(); return 0;
    case WM_ACTIVATE: if (LOWORD(wp) == WA_INACTIVE) { ShowWindow(h, SW_HIDE); C.closedAt = GetTickCount64(); } return 0;
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE) ShowWindow(h, SW_HIDE);
        else if (wp == VK_PRIOR || wp == VK_UP || wp == VK_LEFT) CalShift(-1);
        else if (wp == VK_NEXT || wp == VK_DOWN || wp == VK_RIGHT) CalShift(1);
        else if (wp == VK_HOME) { SYSTEMTIME st; GetLocalTime(&st); C.y = st.wYear; C.m = st.wMonth; InvalidateRect(h, nullptr, FALSE); }
        return 0;
    case WM_MOUSEWHEEL: CalShift(GET_WHEEL_DELTA_WPARAM(wp) > 0 ? -1 : 1); return 0;
    case WM_MOUSEMOVE: {
        float sc = ScaleOf(h), x = GET_X_LPARAM(lp) / sc, y = GET_Y_LPARAM(lp) / sc;
        int hit = CalHit(x, y);
        if (hit < 0 && y >= CAL_GRID_Y && y < CAL_GRID_Y + 6 * CAL_CELL_H && x >= CAL_PAD && x < CAL_W - CAL_PAD) {
            int col = (int)((x - CAL_PAD) / ((CAL_W - 2 * CAL_PAD) / 7)), row = (int)((y - CAL_GRID_Y) / CAL_CELL_H);
            hit = 10 + row * 7 + std::min(6, col);
        }
        if (hit != C.hot) { C.hot = hit; InvalidateRect(h, nullptr, FALSE); }
        TRACKMOUSEEVENT t{ sizeof(t), TME_LEAVE, h, 0 }; TrackMouseEvent(&t);
        return 0;
    }
    case WM_MOUSELEAVE: C.hot = -1; InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_LBUTTONUP: {
        float sc = ScaleOf(h);
        int hit = CalHit(GET_X_LPARAM(lp) / sc, GET_Y_LPARAM(lp) / sc);
        if (hit == 0) CalShift(-1);
        else if (hit == 1) CalShift(1);
        else if (hit == 2) { SYSTEMTIME st; GetLocalTime(&st); C.y = st.wYear; C.m = st.wMonth; InvalidateRect(h, nullptr, FALSE); }
        return 0;
    }
    }
    return DefWindowProcW(h, msg, wp, lp);
}

// ====================================================================== PALETTE
enum { K_APP, K_PIN, K_SYS, K_RUN, K_WEB, K_OPEN };
enum { A_LAUNCH, A_LOCK, A_SLEEP, A_REBOOT, A_SHUTDOWN, A_LOGOFF, A_CONFIG, A_EXIT, A_RUN, A_WEB };
struct Entry { std::wstring name, sub, path, key; int kind = K_APP, act = A_LAUNCH; wchar_t glyph = 0; int score = 0; };
static std::vector<Entry> gApps;
static std::mutex gAppsMx;
static std::atomic<bool> gAppsLoading{ false };

struct PalState {
    HWND hwnd = nullptr; Surface s;
    std::wstring q; std::vector<Entry> res;
    int sel = 0, top = 0, hot = -1; bool caret = true;
    ULONGLONG closedAt = 0; std::wstring flash; bool pickLogo = false;
} P;
static const float PAL_W = 660, PAL_HEAD = 58, PAL_ROW = 46, PAL_FOOT = 32; static const int PAL_ROWS = 8;
static float PalH() { return PAL_HEAD + 6 + PAL_ROWS * PAL_ROW + 6 + PAL_FOOT; }

static void LoadAppsAsync() {
    if (gAppsLoading.exchange(true)) return;
    HWND notify = P.hwnd;
    std::thread([notify]() {
        CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        std::vector<Entry> v;
        IShellItem* folder = nullptr;
        if (SUCCEEDED(SHGetKnownFolderItem(FOLDERID_AppsFolder, KF_FLAG_DEFAULT, nullptr, IID_PPV_ARGS(&folder)))) {
            IEnumShellItems* en = nullptr;
            if (SUCCEEDED(folder->BindToHandler(nullptr, BHID_EnumItems, IID_PPV_ARGS(&en)))) {
                IShellItem* it = nullptr;
                while (en->Next(1, &it, nullptr) == S_OK) {
                    PWSTR n = nullptr, rel = nullptr;
                    if (SUCCEEDED(it->GetDisplayName(SIGDN_NORMALDISPLAY, &n)) && SUCCEEDED(it->GetDisplayName(SIGDN_PARENTRELATIVEPARSING, &rel))) {
                        Entry e; e.name = n; e.path = std::wstring(L"shell:AppsFolder\\") + rel; e.key = Norm(e.name);
                        e.kind = K_APP; e.sub = TR(L"Aplicaci\u00f3n", L"App");
                        if (StartsWithI(rel, L"http://") || StartsWithI(rel, L"https://")) e.sub = TR(L"Sitio web", L"Website");
                        v.push_back(e);
                    }
                    CoTaskMemFree(n); CoTaskMemFree(rel);
                    it->Release();
                }
                en->Release();
            }
            folder->Release();
        }
        std::sort(v.begin(), v.end(), [](const Entry& a, const Entry& b) { return a.key < b.key; });
        { std::lock_guard<std::mutex> lk(gAppsMx); gApps.swap(v); gAppsAt = GetTickCount64(); }
        gAppsLoading = false;
        CoUninitialize();
        if (notify) PostMessageW(notify, WM_APPSREADY, 0, 0);
    }).detach();
}

static std::vector<Entry> SysEntries() {
    std::vector<Entry> v;
    auto add = [&](const wchar_t* n, const wchar_t* sub, const wchar_t* path, int act, wchar_t g) {
        Entry e; e.name = n; e.sub = sub; e.path = path ? path : L""; e.act = act; e.glyph = g; e.kind = K_SYS; e.key = Norm(n); v.push_back(e);
    };
    add(TR(L"Configuraci\u00f3n de Windows", L"Windows Settings"), TR(L"Sistema", L"System"), L"ms-settings:", A_LAUNCH, 0xE713);
    add(TR(L"Panel de control", L"Control Panel"), TR(L"Sistema", L"System"), L"shell:ControlPanelFolder", A_LAUNCH, 0);
    add(TR(L"Administrador de tareas", L"Task Manager"), TR(L"Sistema", L"System"), L"taskmgr.exe", A_LAUNCH, 0xE9D9);
    add(TR(L"Papelera de reciclaje", L"Recycle Bin"), TR(L"Sistema", L"System"), L"shell:RecycleBinFolder", A_LAUNCH, 0);
    add(TR(L"Bloquear equipo", L"Lock PC"), TR(L"Sistema \u00b7 Win+L", L"System \u00b7 Win+L"), nullptr, A_LOCK, 0xE72E);
    add(TR(L"Suspender", L"Sleep"), TR(L"Sistema", L"System"), nullptr, A_SLEEP, 0xE708);
    add(TR(L"Reiniciar", L"Restart"), TR(L"Sistema \u00b7 pide confirmaci\u00f3n", L"System \u00b7 asks for confirmation"), nullptr, A_REBOOT, 0xE777);
    add(TR(L"Apagar", L"Shut down"), TR(L"Sistema \u00b7 pide confirmaci\u00f3n", L"System \u00b7 asks for confirmation"), nullptr, A_SHUTDOWN, 0xE7E8);
    add(TR(L"Cerrar sesi\u00f3n", L"Sign out"), TR(L"Sistema \u00b7 pide confirmaci\u00f3n", L"System \u00b7 asks for confirmation"), nullptr, A_LOGOFF, 0xF3B1);
    add(TR(L"F1Zero Dock: editar configuraci\u00f3n", L"F1Zero Dock: edit settings"), L"F1Zero Dock", nullptr, A_CONFIG, 0xE70F);
    add(TR(L"F1Zero Dock: salir", L"F1Zero Dock: exit"), L"F1Zero Dock", nullptr, A_EXIT, 0xE711);
    return v;
}
static int Score(const std::wstring& key, const std::wstring& q) {
    if (q.empty()) return 1;
    size_t p = key.find(q);
    int len = (int)std::min<size_t>(key.size(), 200);
    if (p == 0) return 1000 - len;
    if (p != std::wstring::npos) return (iswalnum(key[p - 1]) ? 600 : 800) - len;
    // iniciales / subsecuencia
    size_t k = 0; bool wordStartOnly = true;
    for (size_t i = 0; i < key.size() && k < q.size(); i++) {
        if (key[i] == q[k]) { if (i > 0 && iswalnum(key[i - 1])) wordStartOnly = false; k++; }
    }
    if (k == q.size()) return (wordStartOnly ? 450 : 250) - len;
    return 0;
}
static bool LooksUrl(const std::wstring& q) {
    if (q.find(L' ') != std::wstring::npos) return false;
    return StartsWithI(q, L"http://") || StartsWithI(q, L"https://") || StartsWithI(q, L"www.");
}
static void PalRebuild() {
    P.res.clear();
    std::wstring q = Trim(P.q), nq = Norm(q);
    std::set<std::wstring> seen;
    if (P.pickLogo) {
        std::vector<Entry> pool;
        { std::lock_guard<std::mutex> lk(gAppsMx); pool = gApps; }
        for (auto& it : cfg.items) { Entry e; e.name = it.name; e.path = it.path; e.kind = K_PIN; e.key = Norm(it.name); e.sub = TR(L"Anclado en el dock", L"Pinned to the dock"); pool.insert(pool.begin(), e); }
        for (auto& e : pool) {
            int sc = Score(e.key, nq);
            if (sc <= 0 || !seen.insert(Lower(e.path)).second) continue;
            e.score = sc; P.res.push_back(e);
        }
        if (!q.empty()) std::stable_sort(P.res.begin(), P.res.end(), [](const Entry& a, const Entry& b) { return a.score > b.score; });
    } else if (!q.empty() && q[0] == L'>') {
        std::wstring c = Trim(q.substr(1));
        Entry e; e.kind = K_RUN; e.act = A_RUN; e.path = c; e.glyph = 0xE756;
        e.name = c.empty() ? TR(L"Escribe un comando\u2026", L"Type a command\u2026") : TR(L"Ejecutar: ", L"Run: ") + c; e.sub = TR(L"Enter = ejecutar  \u00b7  Ctrl+Enter = como administrador", L"Enter = run  \u00b7  Ctrl+Enter = as administrator");
        P.res.push_back(e);
    } else {
        std::vector<Entry> pool;
        for (auto& it : cfg.items) {
            Entry e; e.name = it.name; e.path = it.path; e.kind = K_PIN; e.key = Norm(it.name);
            e.sub = StartsWithI(it.path, L"shell:") ? TR(L"Anclado en el dock", L"Pinned to the dock") : TR(L"Anclado  \u00b7  ", L"Pinned  \u00b7  ") + it.path;
            pool.push_back(e);
        }
        {
            std::lock_guard<std::mutex> lk(gAppsMx);
            pool.insert(pool.end(), gApps.begin(), gApps.end());
        }
        auto sys = SysEntries();
        if (q.empty()) {
            for (auto& e : pool) if (seen.insert(Lower(e.path)).second) P.res.push_back(e);
        } else {
            for (auto& e : sys) pool.push_back(e);
            for (auto& e : pool) {
                int sc = Score(e.key, nq);
                if (sc <= 0) continue;
                if (e.kind == K_PIN) sc += 60; else if (e.kind == K_SYS) sc += 20;
                if (!e.path.empty() && !seen.insert(Lower(e.path)).second) continue;
                e.score = sc; P.res.push_back(e);
            }
            std::stable_sort(P.res.begin(), P.res.end(), [](const Entry& a, const Entry& b) { return a.score > b.score; });
            if (P.res.size() > 300) P.res.resize(300);
            wchar_t exp[MAX_PATH * 2] = {};
            ExpandEnvironmentStringsW(q.c_str(), exp, MAX_PATH * 2);
            std::wstring eq = exp[0] ? exp : q;
            if (eq.size() >= 2 && eq.front() == L'"' && eq.back() == L'"') eq = eq.substr(1, eq.size() - 2);
            if (LooksUrl(q)) {
                Entry e; e.kind = K_OPEN; e.name = TR(L"Abrir ", L"Open ") + q; e.sub = TR(L"Sitio web", L"Website"); e.glyph = 0xE774;
                e.path = StartsWithI(q, L"www.") ? L"https://" + q : q;
                P.res.insert(P.res.begin(), e);
            } else if ((eq.size() > 2 && (eq[1] == L':' || StartsWithI(eq, L"\\\\"))) && GetFileAttributesW(eq.c_str()) != INVALID_FILE_ATTRIBUTES) {
                Entry e; e.kind = K_OPEN; e.name = eq; e.sub = TR(L"Abrir ruta  \u00b7  Ctrl+D = anclar al dock", L"Open path  \u00b7  Ctrl+D = pin to the dock"); e.path = eq;
                P.res.insert(P.res.begin(), e);
            }
            Entry r; r.kind = K_RUN; r.act = A_RUN; r.path = q; r.glyph = 0xE756;
            r.name = TR(L"Ejecutar: ", L"Run: ") + q; r.sub = TR(L"Como comando  \u00b7  Ctrl+Enter = como administrador", L"As a command  \u00b7  Ctrl+Enter = as administrator");
            P.res.push_back(r);
            Entry w; w.kind = K_WEB; w.act = A_WEB; w.path = q; w.glyph = 0xF6FA;
            w.name = TR(L"Buscar en la web: ", L"Search the web: ") + q; w.sub = L"Google";
            P.res.push_back(w);
        }
    }
    P.sel = 0; P.top = 0; P.hot = -1;
}
static void PalEnsureVisible() {
    if (P.sel < P.top) P.top = P.sel;
    if (P.sel >= P.top + PAL_ROWS) P.top = P.sel - PAL_ROWS + 1;
    P.top = std::max(0, std::min(P.top, std::max(0, (int)P.res.size() - PAL_ROWS)));
}
static std::wstring UrlEncode(const std::wstring& s) {
    int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0, nullptr, nullptr);
    std::string u(n, 0); WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), &u[0], n, nullptr, nullptr);
    std::wstring o;
    for (unsigned char c : u) {
        if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') o.push_back(c);
        else if (c == ' ') o.push_back(L'+');
        else o += Fmt(L"%%%02X", c);
    }
    return o;
}
static bool Confirm(const wchar_t* what) {
    return MessageBoxW(nullptr, (std::wstring(TR(L"\u00bfSeguro que quieres ", L"Are you sure you want to ")) + what + TR(L" ahora?", L" now?")).c_str(), APP_NAME, MB_YESNO | MB_ICONQUESTION | MB_TOPMOST | MB_SETFOREGROUND) == IDYES;
}
static void RunCommand(const std::wstring& cmd, bool admin) {
    std::wstring c = Trim(cmd), file, args;
    if (c.empty()) return;
    if (c[0] == L'"') { size_t e = c.find(L'"', 1); file = c.substr(1, e == std::wstring::npos ? std::wstring::npos : e - 1); if (e != std::wstring::npos) args = Trim(c.substr(e + 1)); }
    else { size_t sp = c.find(L' '); file = c.substr(0, sp); if (sp != std::wstring::npos) args = Trim(c.substr(sp + 1)); }
    wchar_t exp[MAX_PATH * 2] = {};
    ExpandEnvironmentStringsW(file.c_str(), exp, MAX_PATH * 2);
    if (!Launch(exp[0] ? exp : file, admin ? L"runas" : nullptr, args.empty() ? nullptr : args.c_str()) && GetLastError() != ERROR_CANCELLED)
        Launch(L"cmd.exe", admin ? L"runas" : nullptr, (L"/k " + c).c_str());
}
static void PalExecute(int i, bool admin) {
    if (i < 0 || i >= (int)P.res.size()) return;
    Entry e = P.res[i];
    if (P.pickLogo) {
        if (e.path.empty() || e.act != A_LAUNCH) return;
        cfg.logoApp = e.path; cfg.logoName = e.name;
        SaveConfig(); TipSync();
        ShowWindow(P.hwnd, SW_HIDE);
        return;
    }
    ShowWindow(P.hwnd, SW_HIDE);
    switch (e.act) {
    case A_LAUNCH: Launch(e.path, admin ? L"runas" : nullptr); break;
    case A_RUN: RunCommand(e.path, admin); break;
    case A_WEB: Launch(L"https://www.google.com/search?q=" + UrlEncode(e.path)); break;
    case A_LOCK: LockWorkStation(); break;
    case A_SLEEP: SetSuspendState(FALSE, FALSE, FALSE); break;
    case A_REBOOT: if (Confirm(TR(L"reiniciar el equipo", L"restart the PC"))) Launch(L"shutdown.exe", nullptr, L"/r /t 0"); break;
    case A_SHUTDOWN: if (Confirm(TR(L"apagar el equipo", L"shut down the PC"))) Launch(L"shutdown.exe", nullptr, L"/s /t 0"); break;
    case A_LOGOFF: if (Confirm(TR(L"cerrar la sesi\u00f3n", L"sign out"))) ExitWindowsEx(EWX_LOGOFF, SHTDN_REASON_FLAG_PLANNED); break;
    case A_CONFIG: SaveConfig(); Launch(L"notepad.exe", nullptr, (L"\"" + gCfgPath + L"\"").c_str()); break;
    case A_EXIT: DestroyWindow(D.hwnd); break;
    }
}
static void PalPin() {
    if (P.sel < 0 || P.sel >= (int)P.res.size()) return;
    const Entry& e = P.res[P.sel];
    if ((e.kind != K_APP && e.kind != K_OPEN) || e.path.empty() || StartsWithI(e.path, L"http")) { P.flash = TR(L"Este resultado no se puede anclar", L"This result can\u2019t be pinned"); }
    else {
        cfg.items.push_back({ e.path, e.kind == K_OPEN ? ShellName(e.path) : e.name });
        SaveConfig(); DockLayout(); InvalidateRect(D.hwnd, nullptr, FALSE);
        P.flash = TR(L"Anclado al dock: ", L"Pinned to the dock: ") + cfg.items.back().name;
    }
    SetTimer(P.hwnd, T_FLASH, 2200, nullptr);
    InvalidateRect(P.hwnd, nullptr, FALSE);
}
static void PalPaint() {
    Surface& s = P.s;
    if (!s.Begin()) return;
    float W = PAL_W, H = PalH(), sc = ScaleOf(P.hwnd);
    if (cfg.backdrop == BK_SOLID) s.Fill(D2D1::RectF(0, 0, W, H), TH.solid);
    else if (cfg.backdrop == BK_BLUR) s.Fill(D2D1::RectF(0, 0, W, H), TH.tint);
    // cabecera
    s.Glyph(0xE721, 16, D2D1::RectF(14, 0, 46, PAL_HEAD), TH.dim);
    IDWriteTextFormat* qf = TF(17);
    if (P.q.empty()) s.Text(P.pickLogo ? TR(L"Elige la aplicaci\u00f3n que abrir\u00e1 el logo\u2026", L"Choose the app the logo will open\u2026") : TR(L"Buscar aplicaciones, carpetas, comandos\u2026  ( > para ejecutar )", L"Search apps, folders, commands\u2026  ( > to run )"), qf, D2D1::RectF(52, 0, W - 16, PAL_HEAD), TH.dim, 0, 1);
    else s.Text(P.q, qf, D2D1::RectF(52, 0, W - 16, PAL_HEAD), TH.text, 0, 1);
    if (P.caret) {
        float cx = 52 + Measure(P.q, qf) + 1;
        s.Line(cx, PAL_HEAD / 2 - 11, cx, PAL_HEAD / 2 + 11, TH.accent, 1.5f);
    }
    s.Line(0, PAL_HEAD - 0.5f, W, PAL_HEAD - 0.5f, TH.line);
    // filas
    float y0 = PAL_HEAD + 6;
    int iconPx = (int)roundf(24 * sc);
    if (P.res.empty()) {
        std::wstring msg = gAppsLoading ? TR(L"Cargando aplicaciones\u2026", L"Loading apps\u2026") : TR(L"Sin resultados", L"No results");
        s.Text(msg, TF(13), D2D1::RectF(0, y0, W, y0 + PAL_ROW * 2), TH.dim, 1, 1);
    }
    for (int r = 0; r < PAL_ROWS; r++) {
        int i = P.top + r;
        if (i >= (int)P.res.size()) break;
        const Entry& e = P.res[i];
        D2D1_RECT_F row = D2D1::RectF(8, y0 + r * PAL_ROW, W - 8, y0 + (r + 1) * PAL_ROW);
        if (i == P.sel) {
            s.Fill(Inset(row, 0, 1), TH.sel, 6);
            s.Fill(D2D1::RectF(row.left, (row.top + row.bottom) / 2 - 8, row.left + 3, (row.top + row.bottom) / 2 + 8), TH.accent, 1.5f);
        } else if (i == P.hot) s.Fill(Inset(row, 0, 1), TH.hover, 6);
        D2D1_RECT_F ir = D2D1::RectF(row.left + 14, (row.top + row.bottom) / 2 - 12, row.left + 38, (row.top + row.bottom) / 2 + 12);
        ID2D1Bitmap* b = nullptr;
        if (!e.glyph && !e.path.empty() && e.act == A_LAUNCH) b = s.Icon(e.path, iconPx);
        if (b) s.rt->DrawBitmap(b, ir, 1.f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
        else s.Glyph(e.glyph ? e.glyph : (e.kind == K_OPEN ? 0xE8B7 : 0xE7C3), 17, ir, e.glyph ? TH.accent : TH.dim);
        float tx = row.left + 50;
        if (e.sub.empty()) s.Text(e.name, TF(13.5f), D2D1::RectF(tx, row.top, row.right - 12, row.bottom), TH.text, 0, 1);
        else {
            s.Text(e.name, TF(13.5f), D2D1::RectF(tx, row.top + 4, row.right - 12, row.top + 25), TH.text, 0, 1);
            s.Text(e.sub, TF(10.5f), D2D1::RectF(tx, row.top + 24, row.right - 12, row.bottom - 4), TH.dim, 0, 1);
        }
    }
    // barra de desplazamiento
    if ((int)P.res.size() > PAL_ROWS) {
        float th = PAL_ROWS * PAL_ROW, hgt = std::max(24.f, th * PAL_ROWS / P.res.size());
        float yy = y0 + (th - hgt) * P.top / std::max(1, (int)P.res.size() - PAL_ROWS);
        s.Fill(D2D1::RectF(W - 5, yy, W - 2, yy + hgt), TH.ringBg, 1.5f);
    }
    // pie
    float fy = H - PAL_FOOT;
    s.Line(0, fy + 0.5f, W, fy + 0.5f, TH.line);
    std::wstring foot = !P.flash.empty() ? P.flash : P.pickLogo ? TR(L"\u21b5 Usar para el logo    Esc Cancelar", L"\u21b5 Use for the logo    Esc Cancel") :
        TR(L"\u21b5 Abrir    Ctrl+\u21b5 Administrador    Ctrl+D Anclar al dock    Esc Cerrar", L"\u21b5 Open    Ctrl+\u21b5 Administrator    Ctrl+D Pin to dock    Esc Close");
    s.Text(foot, TF(10.5f), D2D1::RectF(16, fy, W - 16, H), P.flash.empty() ? TH.dim : TH.accent, 0, 1);
    if (P.flash.empty()) {
        std::wstring cnt = P.res.empty() ? L"" : Fmt(TR(L"%d resultados", L"%d results"), (int)P.res.size());
        s.Text(cnt, TF(10.5f), D2D1::RectF(16, fy, W - 16, H), TH.dim, 2, 1);
    }
    s.End();
}
static HWND gAboutHwnd;
static bool PopupVisible() { return (P.hwnd && IsWindowVisible(P.hwnd)) || (C.hwnd && IsWindowVisible(C.hwnd)) || (gAboutHwnd && IsWindowVisible(gAboutHwnd)); }
static void PaletteToggle(bool pick) {
    if (IsWindowVisible(P.hwnd)) { ShowWindow(P.hwnd, SW_HIDE); if (!pick) return; }
    if (!pick && GetTickCount64() - P.closedAt < 250) return;
    P.pickLogo = pick;
    if (IsWindowVisible(C.hwnd)) ShowWindow(C.hwnd, SW_HIDE);
    P.q.clear(); P.flash.clear(); P.caret = true;
    if (gApps.empty() || GetTickCount64() - gAppsAt > 120000) LoadAppsAsync();
    PalRebuild();
    ApplyBackdrop(P.hwnd, true);
    MonInfo m = DockMonitor();
    UINT dx = 96, dy = 96; if (m.h) GetDpiForMonitor(m.h, MDT_EFFECTIVE_DPI, &dx, &dy);
    float sc = dx / 96.f;
    int w = (int)(PAL_W * sc), h = (int)(PalH() * sc);
    int x = m.rc.left + ((m.rc.right - m.rc.left) - w) / 2;
    int y = m.rc.top + (int)((m.rc.bottom - m.rc.top) * 0.18);
    SetWindowPos(P.hwnd, HWND_TOPMOST, x, y, w, h, SWP_SHOWWINDOW);
    P.s.Resize();
    SetForegroundWindow(P.hwnd);
    SetFocus(P.hwnd);
    SetTimer(P.hwnd, T_CARET, 530, nullptr);
    InvalidateRect(P.hwnd, nullptr, FALSE);
}
static int PalRowAt(float y) {
    float y0 = PAL_HEAD + 6;
    if (y < y0 || y >= y0 + PAL_ROWS * PAL_ROW) return -1;
    int i = P.top + (int)((y - y0) / PAL_ROW);
    return i < (int)P.res.size() ? i : -1;
}
static LRESULT CALLBACK PalProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_PAINT: { PAINTSTRUCT ps; BeginPaint(h, &ps); PalPaint(); EndPaint(h, &ps); return 0; }
    case WM_ERASEBKGND: return 1;
    case WM_SIZE: P.s.Resize(); InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_DPICHANGED: P.s.Discard(); return 0;
    case WM_ACTIVATE:
        if (LOWORD(wp) == WA_INACTIVE) { ShowWindow(h, SW_HIDE); KillTimer(h, T_CARET); P.closedAt = GetTickCount64(); }
        return 0;
    case WM_TIMER:
        if (wp == T_CARET) { P.caret = !P.caret; InvalidateRect(h, nullptr, FALSE); }
        else if (wp == T_FLASH) { KillTimer(h, T_FLASH); P.flash.clear(); InvalidateRect(h, nullptr, FALSE); }
        return 0;
    case WM_APPSREADY: if (IsWindowVisible(h)) { int sel = P.sel; PalRebuild(); P.sel = std::min(sel, std::max(0, (int)P.res.size() - 1)); PalEnsureVisible(); InvalidateRect(h, nullptr, FALSE); } return 0;
    case WM_KEYDOWN: {
        bool ctrl = GetKeyState(VK_CONTROL) < 0;
        int n = (int)P.res.size();
        switch (wp) {
        case VK_ESCAPE: if (!P.q.empty()) { P.q.clear(); PalRebuild(); } else ShowWindow(h, SW_HIDE); break;
        case VK_DOWN: if (n) P.sel = (P.sel + 1) % n; break;
        case VK_UP: if (n) P.sel = (P.sel - 1 + n) % n; break;
        case VK_NEXT: P.sel = std::min(n - 1, P.sel + PAL_ROWS); break;
        case VK_PRIOR: P.sel = std::max(0, P.sel - PAL_ROWS); break;
        case VK_HOME: if (ctrl) P.sel = 0; break;
        case VK_END: if (ctrl) P.sel = std::max(0, n - 1); break;
        case VK_RETURN: PalExecute(P.sel, ctrl); return 0;
        case 'D': if (ctrl && !P.pickLogo) PalPin(); break;
        case 'V':
            if (ctrl && OpenClipboard(h)) {
                if (HANDLE hd = GetClipboardData(CF_UNICODETEXT)) {
                    if (auto p = (const wchar_t*)GlobalLock(hd)) {
                        std::wstring t = p; GlobalUnlock(hd);
                        for (auto& c : t) if (c == L'\r' || c == L'\n' || c == L'\t') c = L' ';
                        P.q += Trim(t); PalRebuild();
                    }
                }
                CloseClipboard();
            }
            break;
        default: return 0;
        }
        P.sel = std::max(0, P.sel);
        PalEnsureVisible(); P.caret = true;
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    }
    case WM_CHAR: {
        wchar_t c = (wchar_t)wp;
        if (c == 8) { if (!P.q.empty()) P.q.pop_back(); }
        else if (c == 127) {   // Ctrl+Backspace: borrar palabra
            while (!P.q.empty() && P.q.back() == L' ') P.q.pop_back();
            while (!P.q.empty() && P.q.back() != L' ') P.q.pop_back();
        }
        else if (c >= 32 && GetKeyState(VK_CONTROL) >= 0) P.q.push_back(c);
        else if (c >= 32 && GetKeyState(VK_MENU) < 0) P.q.push_back(c);   // AltGr
        else return 0;
        PalRebuild(); P.caret = true;
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    }
    case WM_MOUSEWHEEL: {
        int n = (int)P.res.size();
        P.top -= GET_WHEEL_DELTA_WPARAM(wp) / 40;
        P.top = std::max(0, std::min(P.top, std::max(0, n - PAL_ROWS)));
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    }
    case WM_MOUSEMOVE: {
        int r = PalRowAt(GET_Y_LPARAM(lp) / ScaleOf(h));
        if (r != P.hot) { P.hot = r; InvalidateRect(h, nullptr, FALSE); }
        TRACKMOUSEEVENT t{ sizeof(t), TME_LEAVE, h, 0 }; TrackMouseEvent(&t);
        return 0;
    }
    case WM_MOUSELEAVE: P.hot = -1; InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_LBUTTONUP: { int r = PalRowAt(GET_Y_LPARAM(lp) / ScaleOf(h)); if (r >= 0) PalExecute(r, GetKeyState(VK_CONTROL) < 0); return 0; }
    }
    return DefWindowProcW(h, msg, wp, lp);
}

// ====================================================================== ACERCA DE
enum { AB_H, AB_P, AB_LI, AB_QUOTE, AB_LINK, AB_FOOT };
struct ABlock { int type; std::wstring text, link; IDWriteTextLayout* lay = nullptr; float x = 0, y = 0, w = 0, h = 0; };
struct AboutState {
    HWND hwnd = nullptr; Surface s; std::vector<ABlock> blocks;
    float scroll = 0, contentH = 0; int hot = -1; ULONGLONG closedAt = 0; bool copied = false;
} AB;
static const float AB_W = 520, AB_HEAD = 150, AB_PAD = 28;
static float AboutH() { return 660; }
static std::map<std::wstring, IDWriteTextFormat*> gWFmts;
static IDWriteTextFormat* TFW(float size, int weight = 400, bool italic = false) {
    std::wstring key = Fmt(L"%d|%d|%d", (int)(size * 10), weight, (int)italic);
    auto it = gWFmts.find(key);
    if (it != gWFmts.end()) return it->second;
    IDWriteTextFormat* f = nullptr;
    gDW->CreateTextFormat(gTextFont.c_str(), nullptr, (DWRITE_FONT_WEIGHT)weight, italic ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL,
                          DWRITE_FONT_STRETCH_NORMAL, size, L"es-mx", &f);
    if (f) { f->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP); f->SetLineSpacing(DWRITE_LINE_SPACING_METHOD_PROPORTIONAL, 1.12f, 0.8f); }
    gWFmts[key] = f;
    return f;
}
static void AboutBuild() {
    for (auto& b : AB.blocks) if (b.lay) b.lay->Release();
    AB.blocks.clear();
    const bool en = gEn;
    auto H = [](const wchar_t* t) { AB.blocks.push_back({ AB_H, t }); };
    auto Pp = [](const std::wstring& t) { AB.blocks.push_back({ AB_P, t }); };
    auto LI = [](const wchar_t* t) { AB.blocks.push_back({ AB_LI, t }); };
    auto LK = [](const wchar_t* t, const std::wstring& l) { AB.blocks.push_back({ AB_LINK, t, l }); };
    if (!en) {
        H(L"\u00bfQu\u00e9 es?");
        Pp(L"F1Zero Dock es una barra ligera para Windows 11 que re\u00fane en un solo lugar tus accesos r\u00e1pidos, el estado de tu equipo y el reloj. "
           L"Es una alternativa independiente al Dock de la Paleta de comandos de PowerToys: no necesitas instalar PowerToys, .NET ni navegadores integrados; "
           L"es un solo programa de menos de 1 MB.");
        H(L"Funciones principales");
        LI(L"Logo animado (GIF) que abre la aplicaci\u00f3n que t\u00fa elijas; clic derecho para cambiar la app o el GIF.");
        LI(L"Accesos r\u00e1pidos a aplicaciones, carpetas y archivos. Arrastra cualquier cosa al dock para anclarla.");
        LI(L"Monitor de CPU, memoria RAM, GPU, disco y red (subida y bajada).");
        LI(L"Reloj con fecha y calendario mensual.");
        LI(L"Paleta de comandos (Win+Alt+Espacio): busca y abre apps, carpetas, comandos y acciones del sistema.");
        LI(L"Arriba, abajo, a la izquierda o a la derecha, en el monitor que elijas.");
        LI(L"Fondo Acr\u00edlico, Mica, Desenfoque o S\u00f3lido; tema claro u oscuro.");
        LI(L"En espa\u00f1ol o en ingl\u00e9s: se traduce solo seg\u00fan el idioma de Windows.");
        H(L"Automatizaciones");
        Pp(L"F1Zero Dock se ajusta solo para que funcione bien sin que configures nada:");
        LI(L"Reserva su espacio en la pantalla: las ventanas maximizadas no lo tapan.");
        LI(L"Se quita solo cuando un juego o un video est\u00e1 en pantalla completa.");
        LI(L"Sigue el tema claro/oscuro, el color de acento y el idioma de Windows.");
        LI(L"Ocultamiento autom\u00e1tico opcional: aparece al llevar el mouse al borde.");
        LI(L"Tus cambios se guardan al momento; no hay bot\u00f3n de \u201cguardar\u201d.");
        H(L"Tecnolog\u00eda usada");
        Pp(L"N\u00facleo nativo en C++ (Win32) con Direct2D y DirectWrite para dibujar, WIC para \u00edconos y GIF animados, PDH para la GPU "
           L"y la API AppBar de Windows. Sin dependencias externas: un solo archivo .exe.");
        H(L"Aviso de privacidad");
        Pp(L"F1Zero Dock no recopila, almacena ni env\u00eda datos a ning\u00fan servidor y funciona sin internet. Tu configuraci\u00f3n se guarda \u00fanicamente en tu computadora ("
           + gCfgPath + L"). La \u00fanica conexi\u00f3n posible es la que t\u00fa inicies, por ejemplo \u201cBuscar en la web\u201d desde la paleta, que abre tu navegador.");
        H(L"Avisos legales");
        Pp(L"Software libre bajo licencia MIT. Se proporciona \u201ctal cual\u201d, sin garant\u00eda de ning\u00fan tipo; el autor no se hace responsable del uso que se le d\u00e9. "
           L"F1Zero Dock no est\u00e1 afiliado ni patrocinado por Microsoft; Windows y PowerToys son marcas de Microsoft. \u00a9 2026 " APP_AUTHOR L".");
        H(L"Contacto");
        Pp(L"\u00bfDudas, ideas o encontraste un error? Escr\u00edbeme, con gusto te leo:");
        LK(L"\u2709  " APP_EMAIL, L"mailto:" APP_EMAIL L"?subject=F1Zero%20Dock");
        LK(L"\u2197  C\u00f3digo y descargas: github.com/F1Zero/F1ZeroDock", APP_REPO);
        H(L"Por qu\u00e9 existe");
        AB.blocks.push_back({ AB_QUOTE, L"Me gustaba la barra de la Paleta de comandos de PowerToys, pero para tenerla hab\u00eda que instalar todo PowerToys, que consume mucha memoria en una computadora de trabajo. "
                                        L"Yo quer\u00eda lo mismo \u2014mis apps a un clic, el estado del equipo y el reloj\u2014 sin cargar nada extra. "
                                        L"F1Zero Dock es eso: una barra peque\u00f1a, r\u00e1pida y gratuita, hecha para que cualquier persona pueda usarla. Si te sirve, vali\u00f3 la pena." });
    } else {
        H(L"What is it?");
        Pp(L"F1Zero Dock is a lightweight bar for Windows 11 that brings your shortcuts, your PC\u2019s status and the clock together in one place. "
           L"It\u2019s an independent alternative to the PowerToys Command Palette Dock: no need to install PowerToys, .NET or embedded browsers; "
           L"it\u2019s a single program under 1 MB.");
        H(L"Main features");
        LI(L"Animated logo (GIF) that opens the app you choose; right-click to change the app or the GIF.");
        LI(L"Quick access to apps, folders and files. Drag anything onto the dock to pin it.");
        LI(L"CPU, RAM, GPU, disk and network (upload and download) monitor.");
        LI(L"Clock with date and monthly calendar.");
        LI(L"Command palette (Win+Alt+Space): search and open apps, folders, commands and system actions.");
        LI(L"Top, bottom, left or right, on the monitor you choose.");
        LI(L"Acrylic, Mica, Blur or Solid background; light or dark theme.");
        LI(L"English or Spanish: it translates itself to match your Windows language.");
        H(L"Automations");
        Pp(L"F1Zero Dock adjusts itself so it works well without any setup:");
        LI(L"Reserves its space on the screen: maximized windows don\u2019t cover it.");
        LI(L"Gets out of the way when a game or a video is full screen.");
        LI(L"Follows the Windows light/dark theme, accent color and language.");
        LI(L"Optional auto-hide: it shows up when you move the mouse to the edge.");
        LI(L"Your changes are saved instantly; there\u2019s no \u201csave\u201d button.");
        H(L"Technology");
        Pp(L"Native C++ core (Win32) with Direct2D and DirectWrite for drawing, WIC for icons and animated GIFs, PDH for the GPU "
           L"and the Windows AppBar API. No external dependencies: a single .exe file.");
        H(L"Privacy notice");
        Pp(L"F1Zero Dock does not collect, store or send data to any server, and it works offline. Your settings are saved only on your computer ("
           + gCfgPath + L"). The only possible connection is one you start yourself, for example \u201cSearch the web\u201d from the palette, which opens your browser.");
        H(L"Legal notices");
        Pp(L"Free software under the MIT license. Provided \u201cas is\u201d, without warranty of any kind; the author is not responsible for how it is used. "
           L"F1Zero Dock is not affiliated with or sponsored by Microsoft; Windows and PowerToys are trademarks of Microsoft. \u00a9 2026 " APP_AUTHOR L".");
        H(L"Contact");
        Pp(L"Questions, ideas or found a bug? Write to me, I\u2019d love to hear from you:");
        LK(L"\u2709  " APP_EMAIL, L"mailto:" APP_EMAIL L"?subject=F1Zero%20Dock");
        LK(L"\u2197  Code and downloads: github.com/F1Zero/F1ZeroDock", APP_REPO);
        H(L"Why it exists");
        AB.blocks.push_back({ AB_QUOTE, L"I liked the PowerToys Command Palette bar, but to get it you had to install all of PowerToys, which uses a lot of memory on a work computer. "
                                        L"I wanted the same thing \u2014my apps one click away, my PC\u2019s status and the clock\u2014 without loading anything extra. "
                                        L"F1Zero Dock is just that: a small, fast and free bar, made so anyone can use it. If it helps you, it was worth it." });
    }
    PROCESS_MEMORY_COUNTERS pmc{ sizeof(pmc) };
    GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc));
    AB.blocks.push_back({ AB_FOOT, Fmt(gEn ? L"v%s \u00b7 made in M\u00e9rida, Mexico \u00b7 using %.0f MB of RAM" : L"v%s \u00b7 hecho en M\u00e9rida, M\u00e9xico \u00b7 usando %.0f MB de RAM", APP_VER, pmc.WorkingSetSize / 1048576.0) });
    float y = 4, full = AB_W - 2 * AB_PAD;
    for (auto& b : AB.blocks) {
        IDWriteTextFormat* f = b.type == AB_H ? TFW(14.5f, 600) : b.type == AB_QUOTE ? TFW(12.5f, 400, true) : b.type == AB_FOOT ? TFW(11) : b.type == AB_LINK ? TFW(13, 600) : TFW(12.5f);
        float indent = b.type == AB_LI ? 18.f : b.type == AB_QUOTE ? 16.f : 0.f;
        b.x = AB_PAD + indent; b.w = full - indent;
        if (b.type == AB_H) y += 14;
        if (b.type == AB_QUOTE) y += 4;
        gDW->CreateTextLayout(b.text.c_str(), (UINT32)b.text.size(), f, b.w, 4000, &b.lay);
        if (b.type == AB_FOOT && b.lay) b.lay->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        DWRITE_TEXT_METRICS m{}; if (b.lay) b.lay->GetMetrics(&m);
        b.h = m.height; b.y = y;
        if (b.type == AB_LINK) b.w = std::min(b.w, m.widthIncludingTrailingWhitespace + 4);
        y += b.h + (b.type == AB_H ? 6 : b.type == AB_LI ? 5 : b.type == AB_FOOT ? 0 : b.type == AB_LINK ? 6 : 10);
        if (b.type == AB_QUOTE) y += 14;
    }
    AB.contentH = y + 20;
}
static float AboutMaxScroll() { return std::max(0.f, AB.contentH - (AboutH() - AB_HEAD)); }
static D2D1_RECT_F AbClose() { return D2D1::RectF(AB_W - 46, 12, AB_W - 12, 46); }
static D2D1_RECT_F AbMail() { return D2D1::RectF(96, 106, 96 + Measure(L"\u2709  " APP_EMAIL, TF(12.5f, 600)) + 4, 128); }
static D2D1_RECT_F AbCopy() { D2D1_RECT_F m = AbMail(); return D2D1::RectF(m.right + 10, 106, m.right + 10 + Measure(TR(L"Copiar", L"Copy"), TF(11.5f)) + 12, 128); }
static int AboutHit(float x, float y) {
    if (In(AbClose(), x, y)) return 1000;
    if (In(AbMail(), x, y)) return 1001;
    if (In(AbCopy(), x, y)) return 1002;
    if (y < AB_HEAD) return -1;
    for (size_t i = 0; i < AB.blocks.size(); i++) {
        const ABlock& b = AB.blocks[i];
        if (b.type != AB_LINK) continue;
        float top = AB_HEAD + b.y - AB.scroll;
        if (In(D2D1::RectF(b.x, top, b.x + b.w, top + b.h), x, y)) return (int)i;
    }
    return -1;
}
static void AboutPaint() {
    Surface& s = AB.s;
    if (!s.Begin()) return;
    float W = AB_W, H = AboutH(), sc = ScaleOf(AB.hwnd);
    if (cfg.backdrop == BK_SOLID) s.Fill(D2D1::RectF(0, 0, W, H), TH.solid);
    else if (cfg.backdrop == BK_BLUR) s.Fill(D2D1::RectF(0, 0, W, H), TH.tint);
    // cabecera fija
    ID2D1Bitmap* ic = s.Icon(gExePath, (int)roundf(56 * sc));
    if (ic) s.rt->DrawBitmap(ic, D2D1::RectF(AB_PAD, 26, AB_PAD + 56, 82));
    s.Text(APP_NAME, TF(21, 600), D2D1::RectF(96, 22, W - 60, 52), TH.text, 0, 1);
    s.Text(gEn ? L"Version " APP_VER : L"Versi\u00f3n " APP_VER, TF(11.5f), D2D1::RectF(96, 52, W - 60, 70), TH.dim, 0, 1);
    s.Text(gEn ? L"Created by: " APP_AUTHOR : L"Creado por: " APP_AUTHOR, TF(12.5f), D2D1::RectF(96, 72, W - 30, 96), TH.text, 0, 1);
    D2D1_RECT_F mr = AbMail(), cr = AbCopy();
    s.Text(L"\u2709  " APP_EMAIL, TF(12.5f, 600), mr, TH.accent, 0, 1);
    if (AB.hot == 1001) s.Line(mr.left + 22, mr.bottom - 3, mr.right - 4, mr.bottom - 3, TH.accent);
    if (AB.hot == 1002 || AB.copied) s.Fill(cr, TH.hover, 4);
    s.Text(AB.copied ? TR(L"\u00a1Copiado!", L"Copied!") : TR(L"Copiar", L"Copy"), TF(11.5f), cr, AB.copied ? TH.accent : TH.dim, 1, 1);
    if (AB.hot == 1000) s.Fill(AbClose(), TH.hover, 5);
    s.Glyph(0xE711, 11, AbClose(), TH.text);
    s.Line(0, AB_HEAD - 0.5f, W, AB_HEAD - 0.5f, TH.line);
    // contenido con desplazamiento
    s.rt->PushAxisAlignedClip(D2D1::RectF(0, AB_HEAD, W, H), D2D1_ANTIALIAS_MODE_ALIASED);
    for (size_t i = 0; i < AB.blocks.size(); i++) {
        const ABlock& b = AB.blocks[i];
        float top = AB_HEAD + b.y - AB.scroll;
        if (top > H || top + b.h < AB_HEAD || !b.lay) continue;
        D2D1_COLOR_F c = TH.text;
        switch (b.type) {
        case AB_P: c = WithA(TH.text, TH.text.a * 0.86f); break;
        case AB_LI: s.br->SetColor(TH.accent); s.rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(b.x - 10, top + 9), 2.4f, 2.4f), s.br); c = WithA(TH.text, TH.text.a * 0.86f); break;
        case AB_QUOTE: s.Fill(D2D1::RectF(AB_PAD, top - 4, AB_PAD + 3, top + b.h + 4), TH.accent, 1.5f); c = TH.dim; break;
        case AB_LINK: c = TH.accent; if ((int)i == AB.hot) s.Fill(D2D1::RectF(b.x - 6, top - 3, b.x + b.w + 4, top + b.h + 3), TH.hover, 5); break;
        case AB_FOOT: c = TH.dim; break;
        }
        s.br->SetColor(c);
        s.rt->DrawTextLayout(D2D1::Point2F(b.x, top), b.lay, s.br);
    }
    s.rt->PopAxisAlignedClip();
    float ms = AboutMaxScroll();
    if (ms > 0) {
        float th = H - AB_HEAD - 12, hh = std::max(30.f, th * (H - AB_HEAD) / AB.contentH);
        float yy = AB_HEAD + 6 + (th - hh) * AB.scroll / ms;
        s.Fill(D2D1::RectF(W - 6, yy, W - 3, yy + hh), TH.ringBg, 1.5f);
    }
    s.End();
}
static void CopyText(HWND h, const std::wstring& t) {
    if (!OpenClipboard(h)) return;
    EmptyClipboard();
    HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, (t.size() + 1) * sizeof(wchar_t));
    if (g) { memcpy(GlobalLock(g), t.c_str(), (t.size() + 1) * sizeof(wchar_t)); GlobalUnlock(g); SetClipboardData(CF_UNICODETEXT, g); }
    CloseClipboard();
}
static void AboutScroll(float d) { AB.scroll = std::max(0.f, std::min(AboutMaxScroll(), AB.scroll + d)); InvalidateRect(AB.hwnd, nullptr, FALSE); }
static void AboutToggle() {
    if (IsWindowVisible(AB.hwnd)) { ShowWindow(AB.hwnd, SW_HIDE); return; }
    if (GetTickCount64() - AB.closedAt < 250) return;
    if (IsWindowVisible(C.hwnd)) ShowWindow(C.hwnd, SW_HIDE);
    AboutBuild();
    AB.scroll = 0; AB.hot = -1; AB.copied = false;
    ApplyBackdrop(AB.hwnd, true);
    float sc = ScaleOf(D.hwnd);
    int hpx = std::min((int)(AboutH() * sc), (int)(D.mon.bottom - D.mon.top) - 60);
    PlacePopupNearDock(AB.hwnd, (int)(AB_W * sc), hpx, SegScreenRect(SK_ABOUT));
    AB.s.Resize();
    SetForegroundWindow(AB.hwnd);
    InvalidateRect(AB.hwnd, nullptr, FALSE);
}
static LRESULT CALLBACK AboutProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_PAINT: { PAINTSTRUCT ps; BeginPaint(h, &ps); AboutPaint(); EndPaint(h, &ps); return 0; }
    case WM_ERASEBKGND: return 1;
    case WM_SIZE: AB.s.Resize(); InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_DPICHANGED: AB.s.Discard(); return 0;
    case WM_ACTIVATE: if (LOWORD(wp) == WA_INACTIVE) { ShowWindow(h, SW_HIDE); AB.closedAt = GetTickCount64(); } return 0;
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE) ShowWindow(h, SW_HIDE);
        else if (wp == VK_DOWN) AboutScroll(40); else if (wp == VK_UP) AboutScroll(-40);
        else if (wp == VK_NEXT || wp == VK_SPACE) AboutScroll(300); else if (wp == VK_PRIOR) AboutScroll(-300);
        else if (wp == VK_HOME) AboutScroll(-1e6f); else if (wp == VK_END) AboutScroll(1e6f);
        return 0;
    case WM_MOUSEWHEEL: AboutScroll(-GET_WHEEL_DELTA_WPARAM(wp) / 120.f * 60); return 0;
    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT && AB.hot >= 0) { SetCursor(LoadCursorW(nullptr, IDC_HAND)); return TRUE; }
        break;
    case WM_MOUSEMOVE: {
        float sc = ScaleOf(h);
        int hit = AboutHit(GET_X_LPARAM(lp) / sc, GET_Y_LPARAM(lp) / sc);
        if (hit != AB.hot) { AB.hot = hit; InvalidateRect(h, nullptr, FALSE); }
        TRACKMOUSEEVENT t{ sizeof(t), TME_LEAVE, h, 0 }; TrackMouseEvent(&t);
        return 0;
    }
    case WM_MOUSELEAVE: AB.hot = -1; InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_LBUTTONUP: {
        float sc = ScaleOf(h);
        int hit = AboutHit(GET_X_LPARAM(lp) / sc, GET_Y_LPARAM(lp) / sc);
        if (hit == 1000) ShowWindow(h, SW_HIDE);
        else if (hit == 1001) { ShowWindow(h, SW_HIDE); Launch(L"mailto:" APP_EMAIL L"?subject=F1Zero%20Dock"); }
        else if (hit == 1002) { CopyText(h, APP_EMAIL); AB.copied = true; InvalidateRect(h, nullptr, FALSE); }
        else if (hit >= 0 && hit < (int)AB.blocks.size()) { std::wstring l = AB.blocks[hit].link; ShowWindow(h, SW_HIDE); Launch(l); }
        return 0;
    }
    }
    return DefWindowProcW(h, msg, wp, lp);
}

// ====================================================================== DOCK WNDPROC
static void ApplyAll() {
    LoadTheme();
    ApplyMenuTheme();
    if (D.tip) SetWindowTheme(D.tip, TH.dark ? L"DarkMode_Explorer" : nullptr, nullptr);
    ApplyBackdrop(D.hwnd, false);
    if (C.hwnd) ApplyBackdrop(C.hwnd, true);
    if (P.hwnd) ApplyBackdrop(P.hwnd, true);
    if (AB.hwnd) ApplyBackdrop(AB.hwnd, true);
    if (!cfg.autoHide) D.autoHidden = false;
    KillTimer(D.hwnd, T_HIDE);
    if (cfg.autoHide) SetTimer(D.hwnd, T_HIDE, 120, nullptr);
    UpdateStats();
    DockPlace();
    VzEnsure();
}
static void DockActivate(int i) {
    if (i < 0 || i >= (int)D.segs.size()) return;
    const Seg& g = D.segs[i];
    switch (g.kind) {
    case SK_SEARCH: PaletteToggle(); break;
    case SK_LOGO: if (cfg.logoApp.empty()) PaletteToggle(true); else Launch(cfg.logoApp); break;
    case SK_ITEM: if (g.idx < (int)cfg.items.size()) Launch(cfg.items[g.idx].path); break;
    case SK_CPU: case SK_RAM: case SK_GPU: Launch(L"taskmgr.exe"); break;
    case SK_DISK: Launch(ST.drive); break;
    case SK_NET: Launch(L"ms-settings:network-status"); break;
    case SK_VIZ: Launch(L"ms-settings:apps-volume"); break;
    case SK_CLOCK: CalendarToggle(); break;
    case SK_ABOUT: AboutToggle(); break;
    }
}
static LRESULT CALLBACK DockProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (D.taskbarCreated && msg == D.taskbarCreated) { D.appbar = false; DockPlace(); return 0; }
    switch (msg) {
    case WM_PAINT: { PAINTSTRUCT ps; BeginPaint(h, &ps); DockPaint(&ps.rcPaint); EndPaint(h, &ps); return 0; }
    case WM_ERASEBKGND: return 1;
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_SIZE: D.s.Resize(); DockLayout(); InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_DPICHANGED: D.s.Discard(); DockPlace(); return 0;
    case WM_DISPLAYCHANGE: DockPlace(); return 0;
    case WM_SETTINGCHANGE:
        if (lp && !wcscmp((const wchar_t*)lp, L"ImmersiveColorSet")) ApplyAll();
        return 0;
    case WM_DWMCOLORIZATIONCOLORCHANGED: LoadTheme(); InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_ACTIVATE: if (D.appbar) { APPBARDATA a{ sizeof(a) }; a.hWnd = h; SHAppBarMessage(ABM_ACTIVATE, &a); } return 0;
    case WM_WINDOWPOSCHANGED: if (D.appbar) { APPBARDATA a{ sizeof(a) }; a.hWnd = h; SHAppBarMessage(ABM_WINDOWPOSCHANGED, &a); } break;
    case WM_APPBAR:
        if (wp == ABN_POSCHANGED) DockPlace();
        else if (wp == ABN_FULLSCREENAPP) { D.shellFull = lp != 0; CheckFullscreen(D.shellFull); }
        return 0;
    case WM_TIMER:
        if (wp == T_TICK) {
            UpdateStats(); CheckFullscreen(); DockLayout();
            if (IsWindowVisible(h)) InvalidateRect(h, nullptr, FALSE);
            if (C.hwnd && IsWindowVisible(C.hwnd)) InvalidateRect(C.hwnd, nullptr, FALSE);
        } else if (wp == T_HIDE) AutoHideTick();
        else if (wp == T_VIZ) VzTick();
        else if (wp == T_ANIM) {
            if (!cfg.animate || GA.frames.size() < 2) { KillTimer(h, T_ANIM); return 0; }
            gLogoFrame = (gLogoFrame + 1) % (int)GA.frames.size();
            SetTimer(h, T_ANIM, GA.delays[gLogoFrame], nullptr);
            if (IsWindowVisible(h)) {
                float sc = ScaleOf(h);
                for (auto& g : D.segs) if (g.kind == SK_LOGO) {
                    RECT r{ (LONG)(g.rc.left * sc), (LONG)(g.rc.top * sc), (LONG)ceilf(g.rc.right * sc), (LONG)ceilf(g.rc.bottom * sc) };
                    InvalidateRect(h, &r, FALSE);
                }
            }
        }
        return 0;
    case WM_HOTKEY: PaletteToggle(); return 0;
    case WM_VIZWAKE: VzWake(); return 0;
    case WM_APPCMD:
        if (wp == CMD_PALETTE) PaletteToggle();
        else if (wp == CMD_CALENDAR) CalendarToggle();
        else if (wp == CMD_EXIT) DestroyWindow(h);
        else if (wp == CMD_RELOAD) { LoadConfig(); ApplyAll(); }
        else if (wp == CMD_ABOUT) AboutToggle();
        return 0;
    case WM_MOUSEMOVE: {
        float sc = ScaleOf(h);
        int hit = DockHit(GET_X_LPARAM(lp) / sc, GET_Y_LPARAM(lp) / sc);
        if (hit != D.hot) { D.hot = hit; InvalidateRect(h, nullptr, FALSE); }
        if (!D.tracking) { TRACKMOUSEEVENT t{ sizeof(t), TME_LEAVE, h, 0 }; TrackMouseEvent(&t); D.tracking = true; }
        return 0;
    }
    case WM_MOUSELEAVE: D.tracking = false; D.hot = -1; D.pressed = -1; InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_LBUTTONDOWN: D.pressed = D.hot; SetCapture(h); InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_LBUTTONUP: {
        ReleaseCapture();
        float sc = ScaleOf(h);
        int hit = DockHit(GET_X_LPARAM(lp) / sc, GET_Y_LPARAM(lp) / sc);
        int p = D.pressed; D.pressed = -1;
        InvalidateRect(h, nullptr, FALSE);
        if (hit >= 0 && hit == p) DockActivate(hit);
        return 0;
    }
    case WM_RBUTTONUP: {
        float sc = ScaleOf(h);
        int hit = DockHit(GET_X_LPARAM(lp) / sc, GET_Y_LPARAM(lp) / sc);
        POINT pt{ GET_X_LPARAM(lp), GET_Y_LPARAM(lp) }; ClientToScreen(h, &pt);
        DockMenu(hit, pt);
        return 0;
    }
    case WM_CONTEXTMENU: return 0;
    case WM_DROPFILES: {
        HDROP dr = (HDROP)wp;
        POINT pt; DragQueryPoint(dr, &pt);
        float sc = ScaleOf(h), pos = (D.vert ? pt.y : pt.x) / sc;
        int at = 0;
        for (auto& g : D.segs) if (g.kind == SK_ITEM && (D.vert ? (g.rc.top + g.rc.bottom) / 2 : (g.rc.left + g.rc.right) / 2) < pos) at = g.idx + 1;
        UINT n = DragQueryFileW(dr, 0xFFFFFFFF, nullptr, 0);
        std::vector<std::wstring> v;
        for (UINT i = 0; i < n; i++) { wchar_t b[MAX_PATH * 2]; if (DragQueryFileW(dr, i, b, MAX_PATH * 2)) v.push_back(b); }
        DragFinish(dr);
        AddItems(v, at);
        return 0;
    }
    case WM_NOTIFY: {
        auto nm = (NMHDR*)lp;
        if (nm->hwndFrom == D.tip && nm->code == TTN_GETDISPINFOW) {
            auto di = (NMTTDISPINFOW*)lp;
            gTipBuf = TipText((int)nm->idFrom - 1);
            di->lpszText = (LPWSTR)gTipBuf.c_str();
            return 0;
        }
        if (nm->hwndFrom == D.tip && nm->code == TTN_SHOW) {
            SetWindowPos(D.tip, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        }
        break;
    }
    case WM_QUERYENDSESSION: return TRUE;
    case WM_ENDSESSION: if (wp) AppBarRemove(); return 0;
    case WM_DESTROY:
        AppBarRemove();
        UnregisterHotKey(h, 1);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

// ====================================================================== DESINSTALAR
static const wchar_t* kUninstKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\F1ZeroDock";
static bool IsElevated() {
    bool r = false; HANDLE t = nullptr;
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &t)) {
        TOKEN_ELEVATION e{}; DWORD n = 0;
        if (GetTokenInformation(t, TokenElevation, &e, sizeof(e), &n)) r = e.TokenIsElevated != 0;
        CloseHandle(t);
    }
    return r;
}
static void DoUninstall(bool quiet) {
    wchar_t exe[MAX_PATH * 2]; GetModuleFileNameW(nullptr, exe, MAX_PATH * 2);
    std::wstring dir = exe; dir = dir.substr(0, dir.find_last_of(L'\\'));
    std::wstring userDir = KnownFolder(FOLDERID_LocalAppData) + L"\\Programs\\F1ZeroDock";
    std::wstring machineDir = KnownFolder(FOLDERID_ProgramFiles) + L"\\F1ZeroDock";
    bool machine = _wcsicmp(dir.c_str(), machineDir.c_str()) == 0;
    if (machine && !IsElevated()) {   // instalado para todo el equipo: pedir permiso (UAC) y repetir
        SHELLEXECUTEINFOW se{ sizeof(se) };
        se.fMask = SEE_MASK_NOCLOSEPROCESS; se.lpVerb = L"runas"; se.lpFile = exe;
        se.lpParameters = quiet ? L"--uninstall --quiet" : L"--uninstall"; se.nShow = SW_SHOWNORMAL;
        if (ShellExecuteExW(&se) && se.hProcess) { WaitForSingleObject(se.hProcess, INFINITE); CloseHandle(se.hProcess); }
        return;
    }
    if (!quiet && MessageBoxW(nullptr, TR(L"\u00bfDesinstalar F1Zero Dock de este equipo?", L"Uninstall F1Zero Dock from this PC?"), APP_NAME, MB_YESNO | MB_ICONQUESTION | MB_TOPMOST) != IDYES) return;
#ifdef F1Z_TEST
    if (HWND w = nullptr) {   // compilacion de prueba: no cierra la barra que ya este abierta
#else
    if (HWND w = FindWindowW(kDockClass, nullptr)) {
#endif
        DWORD pid = 0; GetWindowThreadProcessId(w, &pid);
        PostMessageW(w, WM_APPCMD, CMD_EXIT, 0);
        if (HANDLE hp = OpenProcess(SYNCHRONIZE | PROCESS_TERMINATE, FALSE, pid)) {
            if (WaitForSingleObject(hp, 4000) != WAIT_OBJECT_0) TerminateProcess(hp, 0);
            CloseHandle(hp);
        }
    }
    RegDeleteKeyValueW(HKEY_CURRENT_USER, kRunKey, L"F1ZeroDock");
    RegDeleteKeyValueW(HKEY_CURRENT_USER, kApprovedKey, L"F1ZeroDock");
    if (machine) {
        RegDeleteKeyValueW(HKEY_LOCAL_MACHINE, kRunKey, L"F1ZeroDock");
        RegDeleteTreeW(HKEY_LOCAL_MACHINE, kUninstKey);
        DeleteFileW((KnownFolder(FOLDERID_CommonPrograms) + L"\\F1Zero Dock.lnk").c_str());
    } else {
        RegDeleteTreeW(HKEY_CURRENT_USER, kUninstKey);
        DeleteFileW((KnownFolder(FOLDERID_Programs) + L"\\F1Zero Dock.lnk").c_str());
    }
    std::wstring cfgDir = KnownFolder(FOLDERID_RoamingAppData) + L"\\F1ZeroDock";
    bool delCfg = quiet ? false : MessageBoxW(nullptr, TR(L"\u00bfBorrar tambi\u00e9n tu configuraci\u00f3n (accesos anclados y logo)?\n\nElige \u201cNo\u201d si piensas volver a instalarlo.", L"Also delete your settings (pinned items and logo)?\n\nChoose \u201cNo\u201d if you plan to reinstall it."),
                                               APP_NAME, MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2 | MB_TOPMOST) == IDYES;
    if (!quiet) MessageBoxW(nullptr, TR(L"F1Zero Dock se desinstal\u00f3. \u00a1Gracias por probarlo!", L"F1Zero Dock was uninstalled. Thanks for trying it!"), APP_NAME, MB_OK | MB_ICONINFORMATION | MB_TOPMOST);
    std::wstring cmd = L"/c ping -n 3 127.0.0.1 >nul";
    if (machine || _wcsicmp(dir.c_str(), userDir.c_str()) == 0) cmd += L" & rmdir /s /q \"" + dir + L"\"";   // solo borra la carpeta de instalacion
    if (delCfg) cmd += L" & rmdir /s /q \"" + cfgDir + L"\"";
    ShellExecuteW(nullptr, L"open", L"cmd.exe", cmd.c_str(), nullptr, SW_HIDE);
}

// ====================================================================== MAIN
int WINAPI wWinMain(HINSTANCE hi, HINSTANCE, PWSTR cmdLine, int) {
    gInst = hi;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    std::wstring args = cmdLine ? cmdLine : L"";
    int cmd = 0;
    if (args.find(L"--palette") != std::wstring::npos) cmd = CMD_PALETTE;
    else if (args.find(L"--calendar") != std::wstring::npos) cmd = CMD_CALENDAR;
    else if (args.find(L"--exit") != std::wstring::npos) cmd = CMD_EXIT;
    else if (args.find(L"--reload") != std::wstring::npos) cmd = CMD_RELOAD;
    else if (args.find(L"--about") != std::wstring::npos) cmd = CMD_ABOUT;

    DetectSystemLang(); gEn = !gSysEs;
    DetectPackage();
    if (args.find(L"--uninstall") != std::wstring::npos) { if (!gPackaged) DoUninstall(args.find(L"--quiet") != std::wstring::npos); return 0; }
    HANDLE mtx = CreateMutexW(nullptr, TRUE, L"Local\\F1ZeroDock.Instance");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        if (HWND w = FindWindowW(kDockClass, nullptr)) {
            AllowSetForegroundWindow(ASFW_ANY);
            if (cmd) PostMessageW(w, WM_APPCMD, cmd, 0);
        }
        return 0;
    }
    if (cmd == CMD_EXIT) return 0;

    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    INITCOMMONCONTROLSEX icc{ sizeof(icc), ICC_WIN95_CLASSES };
    InitCommonControlsEx(&icc);
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &gD2D)) ||
        FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), (IUnknown**)&gDW)) ||
        FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&gWIC)))) {
        MessageBoxW(nullptr, TR(L"No se pudo iniciar Direct2D/DirectWrite.", L"Could not start Direct2D/DirectWrite."), APP_NAME, MB_ICONERROR);
        return 1;
    }
    gD2D->CreateStrokeStyle(D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND), nullptr, 0, &gRoundCap);
    if (!FontExists(gTextFont.c_str())) gTextFont = L"Segoe UI";
    if (!FontExists(gIconFont.c_str())) gIconFont = L"Segoe MDL2 Assets";

    wchar_t exe[MAX_PATH * 2]; GetModuleFileNameW(nullptr, exe, MAX_PATH * 2); gExePath = exe;
    // En el paquete MSIX las escrituras en AppData se redirigen; se usa la carpeta real del paquete
    // (LocalState) para que "Editar configuracion" abra el archivo correcto.
    gCfgDir = gPackaged ? KnownFolder(FOLDERID_LocalAppData) + L"\\Packages\\" + gPkgFamily + L"\\LocalState"
                        : KnownFolder(FOLDERID_RoamingAppData) + L"\\F1ZeroDock";
    CreateDirectoryW(gCfgDir.c_str(), nullptr);
    gCfgPath = gCfgDir + L"\\config.ini";
    DetectSystemLang();
    LoadConfig();
    wchar_t win[MAX_PATH]; if (GetWindowsDirectoryW(win, MAX_PATH) >= 2) ST.drive = std::wstring(win, 2) + L"\\";
    SYSTEM_INFO si; GetSystemInfo(&si); ST.cores = (int)si.dwNumberOfProcessors;
    LoadTheme();
    ApplyMenuTheme();

    HICON ico = LoadIconW(hi, MAKEINTRESOURCEW(1));
    WNDCLASSEXW wc{ sizeof(wc) };
    wc.hInstance = hi; wc.hCursor = LoadCursorW(nullptr, IDC_ARROW); wc.hIcon = ico; wc.hIconSm = ico;
    wc.lpfnWndProc = DockProc; wc.lpszClassName = kDockClass; RegisterClassExW(&wc);
    wc.lpfnWndProc = CalProc; wc.lpszClassName = kCalClass; wc.style = CS_DROPSHADOW; RegisterClassExW(&wc);
    wc.lpfnWndProc = PalProc; wc.lpszClassName = kPalClass; RegisterClassExW(&wc);
    wc.lpfnWndProc = AboutProc; wc.lpszClassName = kAboutClass; wc.hCursor = LoadCursorW(nullptr, IDC_ARROW); RegisterClassExW(&wc);

    D.hwnd = gDockHwnd = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_ACCEPTFILES,
                                         kDockClass, APP_NAME, WS_POPUP, 0, 0, 100, 40, nullptr, nullptr, hi, nullptr);
    D.s.hwnd = D.hwnd;
    C.hwnd = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, kCalClass, TR(L"Calendario", L"Calendar"), WS_POPUP, 0, 0, 330, 420, D.hwnd, nullptr, hi, nullptr);
    C.s.hwnd = C.hwnd;
    P.hwnd = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, kPalClass, TR(L"Paleta de comandos", L"Command palette"), WS_POPUP, 0, 0, 660, 480, D.hwnd, nullptr, hi, nullptr);
    P.s.hwnd = P.hwnd;
    AB.hwnd = gAboutHwnd = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, kAboutClass, TR(L"Acerca de F1Zero Dock", L"About F1Zero Dock"), WS_POPUP, 0, 0, 520, 660, D.hwnd, nullptr, hi, nullptr);
    AB.s.hwnd = AB.hwnd;
    D.taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    ChangeWindowMessageFilterEx(D.hwnd, WM_DROPFILES, MSGFLT_ALLOW, nullptr);
    ChangeWindowMessageFilterEx(D.hwnd, WM_COPYDATA, MSGFLT_ALLOW, nullptr);
    ChangeWindowMessageFilterEx(D.hwnd, 0x0049 /*WM_COPYGLOBALDATA*/, MSGFLT_ALLOW, nullptr);

    D.tip = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, nullptr, WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX,
                            CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, D.hwnd, nullptr, hi, nullptr);
    SendMessageW(D.tip, TTM_SETMAXTIPWIDTH, 0, 420);
    SendMessageW(D.tip, TTM_SETDELAYTIME, TTDT_INITIAL, 450);

    if (RegisterHotKey(D.hwnd, 1, MOD_WIN | MOD_ALT | MOD_NOREPEAT, VK_SPACE)) D.hotkey = 1;
    else if (RegisterHotKey(D.hwnd, 1, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, VK_SPACE)) D.hotkey = 2;

    UpdateStats();
    ApplyAll();
    SetTimer(D.hwnd, T_TICK, 1000, nullptr);
    if (cmd && cmd != CMD_RELOAD) PostMessageW(D.hwnd, WM_APPCMD, cmd, 0);
    // precarga de aplicaciones para la paleta (en segundo plano)
    LoadAppsAsync();
    SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);

    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0)) { TranslateMessage(&m); DispatchMessageW(&m); }
    VzStop();
    GpuClose();
    if (mtx) { ReleaseMutex(mtx); CloseHandle(mtx); }
    CoUninitialize();
    return 0;
}
