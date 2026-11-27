// Wintux — Linux desktop looks (Ubuntu, Arch KDE, Arch GNOME, Fedora) on top of Windows 11.
// Native C++: Win32 + GDI+ layered windows. Replaces the taskbar while it runs; quitting brings it back.
//   Quit:            right-click the panel > Quit Wintux, or Ctrl+Alt+Shift+F12
//   App launcher:    tap the Win key, click Activities / the launcher button, or the dock grid button
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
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
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <dwmapi.h>
#include <powrprof.h>
#include <psapi.h>
#include <iphlpapi.h>
#include <netioapi.h>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#ifdef __MINGW32__   // MinGW only forward-declares this one
MIDL_INTERFACE("C02216F6-8C67-4B5B-9D00-D008E73E0064")
IAudioMeterInformation : public IUnknown {
public:
    virtual HRESULT STDMETHODCALLTYPE GetPeakValue(float* pfPeak) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetMeteringChannelCount(UINT* pnChannelCount) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetChannelsPeakValues(UINT32 u32ChannelCount, float* afPeakValues) = 0;
    virtual HRESULT STDMETHODCALLTYPE QueryHardwareSupport(DWORD* pdwHardwareSupportMask) = 0;
};
__CRT_UUID_DECL(IAudioMeterInformation, 0xC02216F6, 0x8C67, 0x4B5B, 0x9D, 0x00, 0xD0, 0x08, 0xE7, 0x3E, 0x00, 0x64)
#endif
#include <gdiplus.h>
#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include <functional>
#include <deque>
#include <cwctype>

using namespace Gdiplus;
using std::wstring;
using std::vector;

// ------------------------------------------------------------------ themes
enum DockMode { DOCK_NONE, DOCK_LEFT, DOCK_BOTTOM, DOCK_RIGHT };
struct Theme {
    const wchar_t* key; const wchar_t* name; const wchar_t* mark;
    ARGB accent, bar, dock, wallA, wallB, wallGlow;
    bool barTop; DockMode dock_; bool kdeMenu; bool activitiesText;
    bool vbar = false;    // Caelestia-style vertical bar on the left edge
    bool islands = false; // komorebi-style rice: monospace bar split into rounded islands, tiling
};
static Theme THEMES[] = {
    {L"ubuntu",    L"Ubuntu (GNOME \x00B7 Yaru)", L"U", 0xFFE95420, 0xFF000000, 0xD8191919, 0xFF2C001E, 0xFF77216F, 0xFFE95420, true,  DOCK_LEFT,   false, true },
    {L"archkde",   L"Arch Linux + KDE Plasma",   L"A", 0xFF1793D1, 0xF5202326, 0x00000000, 0xFF0B1D2B, 0xFF123A57, 0xFF1793D1, false, DOCK_NONE,   true,  false},
    {L"archgnome", L"Arch Linux + GNOME",        L"A", 0xFF1793D1, 0xFF000000, 0xC8282828, 0xFF0F2027, 0xFF2C5364, 0xFF1793D1, true,  DOCK_BOTTOM, false, false},
    {L"fedora",    L"Fedora Workstation",        L"F", 0xFF3C6EB4, 0xFF000000, 0xC8282828, 0xFF0B1430, 0xFF294172, 0xFF51A2DA, true,  DOCK_BOTTOM, false, false},
    // Caelestia (Hyprland), as ported to Windows by Stellaria: Material You colors, vertical bar, drawer launcher
    {L"caelestia", L"Caelestia (Hyprland \x00B7 Material You)", L"\x2726", 0xFFD0BCFF, 0xFF141218, 0x00000000, 0xFF1D1B20, 0xFF381E72, 0xFFD0BCFF, true, DOCK_NONE, false, false, true},
    // "Pixel Rain": a komorebi-style Windows rice - monospace island bar, tiling windows, pixel-art wallpaper
    {L"pixelrain", L"Pixel Rain (komorebi-style tiling)", L"\x25A0", 0xFFC9C3F0, 0xFF1E1E2A, 0x00000000, 0xFF2B2B3C, 0xFF5A5878, 0xFFB7B2E0, true, DOCK_NONE, false, false, false, true},
};
static const int NTHEMES = 6;
static int g_theme = 0;

// Color schemes popular in the Linux "ricing" community (palette values from each project's published colors)
struct Palette { const wchar_t* name; ARGB accent, bar, dock, wallA, wallB, glow; };
static Palette PALETTES[] = {
    {L"Look's own colors", 0, 0, 0, 0, 0, 0},
    {L"Nord",              0xFF88C0D0, 0xFF2E3440, 0xD83B4252, 0xFF2E3440, 0xFF434C5E, 0xFF5E81AC},
    {L"Catppuccin Mocha",  0xFFCBA6F7, 0xFF11111B, 0xD8181825, 0xFF1E1E2E, 0xFF313244, 0xFFF5C2E7},
    {L"Gruvbox Dark",      0xFFFE8019, 0xFF1D2021, 0xD8282828, 0xFF282828, 0xFF3C3836, 0xFFD65D0E},
    {L"Dracula",           0xFFBD93F9, 0xFF21222C, 0xD8282A36, 0xFF282A36, 0xFF44475A, 0xFFFF79C6},
    {L"Tokyo Night",       0xFF7AA2F7, 0xFF16161E, 0xD81A1B26, 0xFF1A1B26, 0xFF24283B, 0xFFBB9AF7},
    {L"Colors from wallpaper (Material You)", 0xFFD0BCFF, 0xFF141218, 0xD81D1B20, 0xFF1D1B20, 0xFF381E72, 0xFFD0BCFF},
};
static const int NPALETTES = 7;
static const int PAL_MATERIAL = 6;

// User customization on top of the look ("mix and match", like on Linux)
struct Config {
    int palette = 0;
    int barPos = 0;        // 0 look default, 1 top, 2 bottom
    int barSize = 1;       // 0 compact, 1 normal, 2 large
    int barAlpha = 100;    // percent
    int dockPos = 0;       // 0 look default, 1 hidden, 2 left, 3 bottom, 4 right
    int dockSize = 1;      // 0 small, 1 normal, 2 large
    bool dockAutohide = true;
    bool cpuWidget = false;
    bool seconds = false;
    bool syncDark = false;
    bool workspaceKeys = true;
    // top bar
    int actStyle = 0;            // Activities button: 0 look default, 1 text, 2 logo, 3 workspace dots, 4 hidden
    wstring actText = L"Activities";
    bool clkWeekday = true, clkDate = true, clkBold = true, batPct = true, floating = false;
    int clk24 = -1;              // -1 follow Windows, 0 12-hour, 1 24-hour
    ARGB barColor = 0;           // 0 = look / color scheme
    bool barGlass = false;
    wstring font;                // "" = the look's font (Segoe UI, or monospace for Pixel Rain)
    int fontSize = 1;            // 0 small, 1 normal, 2 large
    bool mCpu = true, mRam = true, mDisk = true;
    int dockStyle = 0;           // 0 glass, 1 music bars, 2 neon wave, 3 VU peaks, 4 bass pulse, 5 invisible, 6 glass + song tab
    int liveWall = 0;            // 0 off, 1 snow, 2 sakura, 3 rain, 4 fireflies, 5 stars
    int meterStyle = 0;          // 0 bars, 1 numbers, 2 bars + numbers       // blur what is behind the bar (Windows acrylic/blur-behind)
    wstring zoneL = L"activities,appname", zoneC = L"clock", zoneR = L"meters,status";
    int iconStyle = 0;     // 0 default, 1 dark, 2 clear, 3 tinted (like macOS)
    ARGB tint = 0;         // 0 = follow accent color
} g_cfg;
static Theme g_eff;
static void computeTheme() {
    g_eff = THEMES[g_theme];
    if (g_cfg.palette > 0 && g_cfg.palette < NPALETTES) {
        auto& p = PALETTES[g_cfg.palette];
        g_eff.accent = p.accent; g_eff.bar = p.bar; g_eff.wallA = p.wallA; g_eff.wallB = p.wallB; g_eff.wallGlow = p.glow;
        if (g_eff.dock_ != DOCK_NONE) g_eff.dock = p.dock;
    }
    if (g_cfg.barPos && !g_eff.vbar) g_eff.barTop = g_cfg.barPos == 1;
    if (g_cfg.dockPos) {
        static const DockMode m[] = { DOCK_NONE, DOCK_NONE, DOCK_LEFT, DOCK_BOTTOM, DOCK_RIGHT };
        g_eff.dock_ = m[g_cfg.dockPos];
        if (!(g_eff.dock >> 24)) g_eff.dock = 0xD8202326;
    }
    if (g_cfg.barColor) g_eff.bar = (g_eff.bar & 0xFF000000) | (g_cfg.barColor & 0x00FFFFFF);
    if (g_cfg.barGlass) g_eff.bar = (g_eff.bar & 0x00FFFFFF) | 0x80000000;
    ARGB a = (ARGB)(((g_eff.bar >> 24) * std::max(30, std::min(100, g_cfg.barAlpha))) / 100);
    g_eff.bar = (g_eff.bar & 0x00FFFFFF) | (a << 24);
}
static Theme& T() { return g_eff; }
static ARGB T_accent() { return g_eff.accent; }
static float sizeF(int s) { return s == 0 ? 0.8f : s == 2 ? 1.25f : 1.0f; }
static bool g_lnCompact;    // set when the menu opens: Look default, full screen, or compact Start menu
static bool lnKde() { return g_lnCompact; }
static bool listMode() { return lnKde() || g_eff.vbar; }
static bool vertDock() { return T().dock_ == DOCK_LEFT || T().dock_ == DOCK_RIGHT; }

// ------------------------------------------------------------------ globals
static HINSTANCE g_inst;
static UINT g_dpi = 96;
static int S(int v) { return MulDiv(v, g_dpi, 96); }
static ULONG_PTR g_gdipToken;
static wstring g_dir, g_ini;
static wstring g_iconFont = L"Segoe Fluent Icons";
static UINT WM_TASKBARCREATED;
#define WM_APPBAR      (WM_APP + 1)
#define WM_LAUNCHER    (WM_APP + 2)
#define HOTKEY_QUIT    1

static HWND g_panel, g_dock, g_launcher, g_tip, g_root;
static bool g_gdShown, g_gdDlg, g_gdOpening; static DWORD g_gdT0;       // GlassDesk menu / dialog state
static HWND findGlassDeskWindow(); static void paintSettings(); static void showGlassDeskShowcase(); static Bitmap* glassDeskLogo();
static vector<HWND> g_gdBefore; static void gdSnapshot();
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
static bool retile(bool force);
static std::wstring makePixelWallpaper();

// ------------------------------------------------------------------ settings
static wstring iniGet(const wchar_t* key, const wchar_t* def) {
    wchar_t buf[2048]; GetPrivateProfileStringW(L"Wintux", key, def, buf, 2048, g_ini.c_str()); return buf;
}
static void iniSet(const wchar_t* key, const wstring& v) { WritePrivateProfileStringW(L"Wintux", key, v.c_str(), g_ini.c_str()); }

static int iniInt(const wchar_t* k, int def) { return _wtoi(iniGet(k, std::to_wstring(def).c_str()).c_str()); }
static FILETIME g_iniTime{};
static FILETIME iniStamp() {
    WIN32_FILE_ATTRIBUTE_DATA d{}; GetFileAttributesExW(g_ini.c_str(), GetFileExInfoStandard, &d); return d.ftLastWriteTime;
}
static void saveConfig() {
    iniSet(L"theme", THEMES[g_theme].key);
    iniSet(L"palette", PALETTES[g_cfg.palette].name);
    iniSet(L"barPos", std::to_wstring(g_cfg.barPos)); iniSet(L"barSize", std::to_wstring(g_cfg.barSize));
    iniSet(L"barOpacity", std::to_wstring(g_cfg.barAlpha));
    iniSet(L"dockPos", std::to_wstring(g_cfg.dockPos)); iniSet(L"dockSize", std::to_wstring(g_cfg.dockSize));
    iniSet(L"dockAutohide", g_cfg.dockAutohide ? L"1" : L"0"); iniSet(L"cpuWidget", g_cfg.cpuWidget ? L"1" : L"0");
    iniSet(L"seconds", g_cfg.seconds ? L"1" : L"0"); iniSet(L"syncDark", g_cfg.syncDark ? L"1" : L"0");
    iniSet(L"workspaceKeys", g_cfg.workspaceKeys ? L"1" : L"0");
    iniSet(L"iconStyle", std::to_wstring(g_cfg.iconStyle));
    iniSet(L"barActivities", std::to_wstring(g_cfg.actStyle)); iniSet(L"barActivitiesText", g_cfg.actText);
    iniSet(L"barClockWeekday", g_cfg.clkWeekday ? L"1" : L"0"); iniSet(L"barClockDate", g_cfg.clkDate ? L"1" : L"0");
    iniSet(L"barClockBold", g_cfg.clkBold ? L"1" : L"0"); iniSet(L"barClock24", std::to_wstring(g_cfg.clk24));
    iniSet(L"barGlass", g_cfg.barGlass ? L"1" : L"0");
    iniSet(L"font", g_cfg.font); iniSet(L"fontSize", std::to_wstring(g_cfg.fontSize));
    iniSet(L"meterCpu", g_cfg.mCpu ? L"1" : L"0"); iniSet(L"meterRam", g_cfg.mRam ? L"1" : L"0"); iniSet(L"meterDisk", g_cfg.mDisk ? L"1" : L"0");
    iniSet(L"meterStyle", std::to_wstring(g_cfg.meterStyle));
    iniSet(L"dockStyle", std::to_wstring(g_cfg.dockStyle)); iniSet(L"liveWallpaper", std::to_wstring(g_cfg.liveWall));
    iniSet(L"barBatteryPercent", g_cfg.batPct ? L"1" : L"0"); iniSet(L"barFloating", g_cfg.floating ? L"1" : L"0");
    { wchar_t b[16]; swprintf(b, 16, L"%06X", (unsigned)(g_cfg.barColor & 0xFFFFFF)); iniSet(L"barColor", g_cfg.barColor ? b : L""); }
    iniSet(L"barLeft", g_cfg.zoneL); iniSet(L"barCenter", g_cfg.zoneC); iniSet(L"barRight", g_cfg.zoneR);
    { wchar_t b[16]; swprintf(b, 16, L"%08X", (unsigned)g_cfg.tint); iniSet(L"iconTint", b); }
    g_iniTime = iniStamp();
}

// ------------------------------------------------------------------ keyboard shortcuts ([Keys] in settings.ini)
// Format:  Super+Return=wt.exe   Super+Shift+F=explorer.exe   Super+Q=@close
// Built-in actions: @close @launcher @lock @files @terminal @browser @minimize
struct Binding { UINT vk; bool shift, ctrl, alt; wstring cmd; wstring label; };
static vector<Binding> g_binds;
static UINT keyFromName(wstring n) {
    n = [&] { wstring s = n; for (auto& c : s) c = (wchar_t)towlower(c); return s; }();
    if (n.size() == 1) return (UINT)towupper(n[0]);
    static const std::pair<const wchar_t*, UINT> k[] = {
        {L"return", VK_RETURN}, {L"enter", VK_RETURN}, {L"space", VK_SPACE}, {L"tab", VK_TAB}, {L"escape", VK_ESCAPE},
        {L"backspace", VK_BACK}, {L"left", VK_LEFT}, {L"right", VK_RIGHT}, {L"up", VK_UP}, {L"down", VK_DOWN},
        {L"delete", VK_DELETE}, {L"home", VK_HOME}, {L"end", VK_END} };
    for (auto& p : k) if (n == p.first) return p.second;
    if (n[0] == L'f' && n.size() <= 3) { int f = _wtoi(n.c_str() + 1); if (f >= 1 && f <= 24) return VK_F1 + f - 1; }
    return 0;
}
static void loadKeys() {
    g_binds.clear();
    wchar_t buf[8192];
    DWORD n = GetPrivateProfileSectionW(L"Keys", buf, 8192, g_ini.c_str());
    if (n == 0) {
        WritePrivateProfileStringW(L"Keys", L"Super+Return", L"@terminal", g_ini.c_str());
        WritePrivateProfileStringW(L"Keys", L"Super+Q", L"@close", g_ini.c_str());
        WritePrivateProfileStringW(L"Keys", L"Super+F", L"@files", g_ini.c_str());
        WritePrivateProfileStringW(L"Keys", L"Super+W", L"@browser", g_ini.c_str());
        WritePrivateProfileStringW(L"Keys", L"Super+Shift+Return", L"@launcher", g_ini.c_str());
        n = GetPrivateProfileSectionW(L"Keys", buf, 8192, g_ini.c_str());
    }
    if (iniGet(L"keysV6", L"").empty()) {
        WritePrivateProfileStringW(L"Keys", L"Super+Shift+W", L"@carousel", g_ini.c_str());
        iniSet(L"keysV6", L"1");
        n = GetPrivateProfileSectionW(L"Keys", buf, 8192, g_ini.c_str());
    }
    if (iniGet(L"keysV5", L"").empty()) {
        WritePrivateProfileStringW(L"Keys", L"Super+F1", L"@center", g_ini.c_str());
        iniSet(L"keysV5", L"1");
        n = GetPrivateProfileSectionW(L"Keys", buf, 8192, g_ini.c_str());
    }
    if (iniGet(L"keysV4", L"").empty()) {
        WritePrivateProfileStringW(L"Keys", L"Super+T", L"@tile", g_ini.c_str());
        WritePrivateProfileStringW(L"Keys", L"Super+Shift+P", L"@promote", g_ini.c_str());
        for (int k = 1; k <= 3; k++) WritePrivateProfileStringW(L"Keys", (L"Super+Alt+" + std::to_wstring(k)).c_str(), (L"@workspace" + std::to_wstring(k)).c_str(), g_ini.c_str());
        iniSet(L"keysV4", L"1");
        n = GetPrivateProfileSectionW(L"Keys", buf, 8192, g_ini.c_str());
    }
    if (iniGet(L"keysV3", L"").empty()) {
        WritePrivateProfileStringW(L"Keys", L"Super+Shift+E", L"@session", g_ini.c_str());
        iniSet(L"keysV3", L"1");
        n = GetPrivateProfileSectionW(L"Keys", buf, 8192, g_ini.c_str());
    }
    if (iniGet(L"keysV2", L"").empty()) {      // shortcuts added in v3
        WritePrivateProfileStringW(L"Keys", L"Super+Shift+W", L"@carousel", g_ini.c_str());
        WritePrivateProfileStringW(L"Keys", L"Super+Shift+N", L"@nextwall", g_ini.c_str());
        iniSet(L"keysV2", L"1");
        n = GetPrivateProfileSectionW(L"Keys", buf, 8192, g_ini.c_str());
    }
    for (wchar_t* p = buf; *p; p += wcslen(p) + 1) {
        wstring line = p; size_t eq = line.find(L'='); if (eq == wstring::npos) continue;
        wstring combo = line.substr(0, eq), cmd = line.substr(eq + 1);
        Binding b{ 0, false, false, false, cmd, combo };
        bool super = false; size_t s = 0;
        while (true) {
            size_t plus = combo.find(L'+', s);
            wstring part = combo.substr(s, plus == wstring::npos ? wstring::npos : plus - s);
            wstring lp = part; for (auto& c : lp) c = (wchar_t)towlower(c);
            if (lp == L"super" || lp == L"win" || lp == L"meta") super = true;
            else if (lp == L"shift") b.shift = true; else if (lp == L"ctrl") b.ctrl = true; else if (lp == L"alt") b.alt = true;
            else b.vk = keyFromName(part);
            if (plus == wstring::npos) break; s = plus + 1;
        }
        if (super && b.vk) g_binds.push_back(b);
    }
}

static wstring lower(wstring s) { for (auto& c : s) c = (wchar_t)towlower(c); return s; }
static wstring fileName(const wstring& p) { size_t i = p.find_last_of(L"\\/"); return i == wstring::npos ? p : p.substr(i + 1); }
static wstring expand(const wstring& s) { wchar_t b[MAX_PATH * 2]; ExpandEnvironmentStringsW(s.c_str(), b, MAX_PATH * 2); return b; }
static bool exists(const wstring& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }

// ------------------------------------------------------------------ icons (alpha preserved, cached)
static std::map<wstring, Bitmap*> g_icons;
static Bitmap* fromHBITMAP(HBITMAP hb) {
    BITMAP bm{}; if (!GetObject(hb, sizeof bm, &bm)) return nullptr;
    int w = bm.bmWidth, h = abs(bm.bmHeight);
    vector<DWORD> px(w * h);
    BITMAPINFO bi{}; bi.bmiHeader = { sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB };
    HDC dc = GetDC(nullptr); GetDIBits(dc, hb, 0, h, px.data(), &bi, DIB_RGB_COLORS); ReleaseDC(nullptr, dc);
    bool anyAlpha = false; for (DWORD p : px) if (p >> 24) { anyAlpha = true; break; }
    auto* b = new Bitmap(w, h, PixelFormat32bppPARGB);
    BitmapData d; Rect r(0, 0, w, h);
    if (b->LockBits(&r, ImageLockModeWrite, PixelFormat32bppPARGB, &d) == Ok) {
        for (int y = 0; y < h; y++) {
            DWORD* row = (DWORD*)((BYTE*)d.Scan0 + y * d.Stride);
            for (int x = 0; x < w; x++) row[x] = anyAlpha ? px[y * w + x] : (px[y * w + x] | 0xFF000000);
        }
        b->UnlockBits(&d);
    }
    return b;
}
static Bitmap* loadIconRaw(const wstring& src, int size) {
    wstring k = src + L"#" + std::to_wstring(size);
    auto it = g_icons.find(k); if (it != g_icons.end()) return it->second;
    Bitmap* out = nullptr;
    IShellItemImageFactory* f = nullptr;
    if (SUCCEEDED(SHCreateItemFromParsingName(src.c_str(), nullptr, IID_PPV_ARGS(&f)))) {
        HBITMAP hb = nullptr; SIZE sz{ size, size };
        if (SUCCEEDED(f->GetImage(sz, SIIGBF_ICONONLY, &hb)) || SUCCEEDED(f->GetImage(sz, SIIGBF_RESIZETOFIT, &hb))) {
            out = fromHBITMAP(hb); DeleteObject(hb);
        }
        f->Release();
    }
    g_icons[k] = out; return out;
}
// macOS-style icon appearance: Default, Dark, Clear, Tinted
static ARGB T_accent();
static ARGB g_wallTint = 0xFF7A9CC6;    // icon tint picked from the wallpaper (g_cfg.tint == 1 means "follow the wallpaper")
static ARGB tintColor() { return g_cfg.tint == 1 ? g_wallTint : g_cfg.tint ? g_cfg.tint : T_accent(); }
static Bitmap* styleIcon(Bitmap* src) {
    int w = src->GetWidth(), h = src->GetHeight();
    auto* out = new Bitmap(w, h, PixelFormat32bppPARGB);
    BitmapData a, b; Rect r(0, 0, w, h);
    src->LockBits(&r, ImageLockModeRead, PixelFormat32bppARGB, &a);
    out->LockBits(&r, ImageLockModeWrite, PixelFormat32bppPARGB, &b);
    ARGB tc = tintColor(); float tr = ((tc >> 16) & 255) / 255.f, tg = ((tc >> 8) & 255) / 255.f, tb = (tc & 255) / 255.f;
    for (int y = 0; y < h; y++) {
        DWORD* sp = (DWORD*)((BYTE*)a.Scan0 + y * a.Stride); DWORD* dp = (DWORD*)((BYTE*)b.Scan0 + y * b.Stride);
        for (int x = 0; x < w; x++) {
            DWORD p = sp[x]; float A = (p >> 24) / 255.f;
            if (A <= 0) { dp[x] = 0; continue; }
            float R = ((p >> 16) & 255) / 255.f, G = ((p >> 8) & 255) / 255.f, B = (p & 255) / 255.f;
            float L = 0.299f * R + 0.587f * G + 0.114f * B;
            float mx = std::max(R, std::max(G, B)), mn = std::min(R, std::min(G, B)), sat = mx - mn;
            switch (g_cfg.iconStyle) {
            case 1:   // Dark: light, colorless areas (icon backgrounds) turn dark; colored parts stay and glow a little
                if (L > 0.62f && sat < 0.18f) { float v = 0.13f + (1 - L) * 0.35f; R = G = B = v; }
                else { R = std::min(1.f, R * 1.08f); G = std::min(1.f, G * 1.08f); B = std::min(1.f, B * 1.08f); }
                break;
            case 2: { // Clear: frosted, colorless glass
                float v = 0.55f + L * 0.45f; R = G = B = v; A *= 0.82f; break; }
            case 3: { // Tinted: brightness of the icon painted in one color
                float t = 0.25f + 0.95f * L;
                R = std::min(1.f, tr * t + std::max(0.f, L - 0.8f) * 1.5f);
                G = std::min(1.f, tg * t + std::max(0.f, L - 0.8f) * 1.5f);
                B = std::min(1.f, tb * t + std::max(0.f, L - 0.8f) * 1.5f);
                break; }
            }
            BYTE a8 = (BYTE)(A * 255);
            dp[x] = ((DWORD)a8 << 24) | ((DWORD)(R * A * 255) << 16) | ((DWORD)(G * A * 255) << 8) | (DWORD)(B * A * 255);
        }
    }
    src->UnlockBits(&a); out->UnlockBits(&b);
    return out;
}
static std::map<wstring, Bitmap*> g_styled;
static void clearStyledIcons() { for (auto& kv : g_styled) delete kv.second; g_styled.clear(); }
static Bitmap* loadIcon(const wstring& src, int size) {
    Bitmap* raw = loadIconRaw(src, size);
    if (!raw || g_cfg.iconStyle == 0) return raw;
    wstring k = src + L"#" + std::to_wstring(size);
    auto it = g_styled.find(k); if (it != g_styled.end()) return it->second;
    return g_styled[k] = styleIcon(raw);
}

// ------------------------------------------------------------------ layered surface
struct Surface {
    int w = 0, h = 0; HDC dc = nullptr; HBITMAP bmp = nullptr, old = nullptr; void* bits = nullptr; Bitmap* gb = nullptr;
    Graphics* begin(int W, int H) {
        if (W != w || H != h) {
            free_();
            w = W; h = H;
            BITMAPINFO bi{}; bi.bmiHeader = { sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB };
            dc = CreateCompatibleDC(nullptr);
            bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
            old = (HBITMAP)SelectObject(dc, bmp);
            gb = new Bitmap(w, h, w * 4, PixelFormat32bppPARGB, (BYTE*)bits);
        }
        auto* g = new Graphics(gb);
        g->Clear(Color(0, 0, 0, 0));
        g->SetSmoothingMode(SmoothingModeAntiAlias);
        g->SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        g->SetInterpolationMode(InterpolationModeHighQualityBicubic);
        g->SetPixelOffsetMode(PixelOffsetModeHalf);
        return g;
    }
    void present(HWND hwnd, int x, int y, BYTE alpha = 255) {
        POINT dst{ x, y }, src{ 0, 0 }; SIZE sz{ w, h };
        BLENDFUNCTION bf{ AC_SRC_OVER, 0, alpha, AC_SRC_ALPHA };
        UpdateLayeredWindow(hwnd, nullptr, &dst, &sz, dc, &src, 0, &bf, ULW_ALPHA);
    }
    void free_() { delete gb; gb = nullptr; if (dc) { SelectObject(dc, old); DeleteObject(bmp); DeleteDC(dc); dc = nullptr; } }
};

static const wchar_t* g_uiFace = L"Segoe UI";   // font used by the bar, menus, launcher and notifications
static float g_fontScale = 1.0f;
static wstring g_monoFace;
static const wchar_t* monoFace() {      // JetBrains Mono / Cascadia Mono / Consolas, whichever is installed
    if (g_monoFace.empty()) { for (const wchar_t* f : { L"JetBrains Mono", L"Cascadia Mono", L"Cascadia Code", L"Consolas" }) { FontFamily ff(f); if (ff.IsAvailable()) { g_monoFace = f; break; } }
                              if (g_monoFace.empty()) g_monoFace = L"Courier New"; }
    return g_monoFace.c_str();
}
static void roundRect(GraphicsPath& p, REAL x, REAL y, REAL w, REAL h, REAL r) {
    if (r <= 0) { p.AddRectangle(RectF(x, y, w, h)); return; }
    REAL d = r * 2; p.AddArc(x, y, d, d, 180, 90); p.AddArc(x + w - d, y, d, d, 270, 90);
    p.AddArc(x + w - d, y + h - d, d, d, 0, 90); p.AddArc(x, y + h - d, d, d, 90, 90); p.CloseFigure();
}
static void fillRound(Graphics* g, ARGB c, REAL x, REAL y, REAL w, REAL h, REAL r) {
    GraphicsPath p; roundRect(p, x, y, w, h, r); SolidBrush b{ Color(c) }; g->FillPath(&b, &p);
}
// many look fonts (pixel, mono) have only Latin letters: pick a Windows font that has the script, so song names never show boxes
static const wchar_t* fallbackFace(const wstring& s) {
    for (wchar_t c : s) {
        if ((c >= 0x3040 && c <= 0x30FF) || (c >= 0x4E00 && c <= 0x9FFF)) return L"Yu Gothic UI";
        if (c >= 0xAC00 && c <= 0xD7AF) return L"Malgun Gothic";
        if (c >= 0x0E00 && c <= 0x0E7F) return L"Leelawadee UI";
        if (c >= 0x0900 && c <= 0x0DFF) return L"Nirmala UI";
        if ((c >= 0x0370 && c <= 0x06FF) || (c >= 0xFB1D && c <= 0xFEFF)) return L"Segoe UI";   // Greek, Cyrillic, Hebrew, Arabic
    }
    return nullptr;
}
static void text(Graphics* g, const wstring& s, REAL x, REAL y, REAL w, REAL h, REAL size, ARGB c,
                 StringAlignment al = StringAlignmentNear, int style = FontStyleRegular, const wchar_t* face = nullptr) {
    const wchar_t* fb = face ? nullptr : fallbackFace(s);
    FontFamily ff(face ? face : fb ? fb : g_uiFace);
    if (!face) size *= g_fontScale; Font f(&ff, size, style, UnitPixel);
    StringFormat sf; sf.SetAlignment(al); sf.SetLineAlignment(StringAlignmentCenter);
    sf.SetTrimming(StringTrimmingEllipsisCharacter); sf.SetFormatFlags(StringFormatFlagsNoWrap);
    SolidBrush b{ Color(c) }; g->DrawString(s.c_str(), -1, &f, RectF(x, y, w, h), &sf, &b);
}
static void glyph(Graphics* g, wchar_t ch, REAL x, REAL y, REAL w, REAL h, REAL size, ARGB c) {
    text(g, wstring(1, ch), x, y, w, h, size, c, StringAlignmentCenter, FontStyleRegular, g_iconFont.c_str());
}
static void distroMark(Graphics* g, REAL cx, REAL cy, REAL r) {
    SolidBrush b{ Color(T().accent) }; g->FillEllipse(&b, cx - r, cy - r, r * 2, r * 2);
    text(g, T().mark, cx - r, cy - r, r * 2, r * 2, r * 1.15f, 0xFFFFFFFF, StringAlignmentCenter, FontStyleBold);
}

// ------------------------------------------------------------------ windows of other apps
struct AppWin { HWND h; wstring title, exe; };
static wstring exeOf(HWND h) {
    DWORD pid = 0; GetWindowThreadProcessId(h, &pid);
    HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    wstring r; if (p) { wchar_t b[MAX_PATH]; DWORD n = MAX_PATH; if (QueryFullProcessImageNameW(p, 0, b, &n)) r = b; CloseHandle(p); }
    return r;
}
static bool isAppWindow(HWND h) {
    if (!IsWindowVisible(h)) return false;
    LONG ex = GetWindowLongW(h, GWL_EXSTYLE);
    if (ex & WS_EX_TOOLWINDOW) return false;
    if (GetWindow(h, GW_OWNER) && !(ex & WS_EX_APPWINDOW)) return false;
    if (GetWindowTextLengthW(h) == 0) return false;
    int cloaked = 0; DwmGetWindowAttribute(h, DWMWA_CLOAKED, &cloaked, sizeof cloaked); if (cloaked) return false;
    DWORD pid; GetWindowThreadProcessId(h, &pid); if (pid == GetCurrentProcessId()) return false;
    wchar_t cls[64]; GetClassNameW(h, cls, 64);
    if (!wcscmp(cls, L"Progman") || !wcscmp(cls, L"WorkerW") || !wcscmp(cls, L"Shell_TrayWnd")) return false;
    return true;
}
static vector<AppWin> listWindows() {
    vector<AppWin> v;
    EnumWindows([](HWND h, LPARAM lp) -> BOOL {
        if (isAppWindow(h)) {
            wchar_t t[256]; GetWindowTextW(h, t, 256);
            ((vector<AppWin>*)lp)->push_back({ h, t, exeOf(h) });
        }
        return TRUE;
    }, (LPARAM)&v);
    return v;
}
static void activate(HWND h) {
    if (IsIconic(h)) ShowWindow(h, SW_RESTORE);
    SwitchToThisWindow(h, TRUE);
    SetForegroundWindow(h);
}
static HWND rootFg() { HWND f = GetForegroundWindow(); return f ? GetAncestor(f, GA_ROOTOWNER) : nullptr; }

// ------------------------------------------------------------------ launching
static void launch(const wstring& target, const wstring& args = L"") {
    if (target.rfind(L"shell:", 0) == 0)
        ShellExecuteW(nullptr, L"open", L"explorer.exe", target.c_str(), nullptr, SW_SHOWNORMAL);
    else
        ShellExecuteW(nullptr, L"open", target.c_str(), args.empty() ? nullptr : args.c_str(), nullptr, SW_SHOWNORMAL);
}
static void sendKeys(std::initializer_list<WORD> vks) {
    vector<INPUT> in;
    for (WORD k : vks) { INPUT i{}; i.type = INPUT_KEYBOARD; i.ki.wVk = k; in.push_back(i); }
    for (auto it = vks.end(); it != vks.begin();) { --it; INPUT i{}; i.type = INPUT_KEYBOARD; i.ki.wVk = *it; i.ki.dwFlags = KEYEVENTF_KEYUP; in.push_back(i); }
    SendInput((UINT)in.size(), in.data(), sizeof(INPUT));
}

// ------------------------------------------------------------------ installed apps (same list as Start)
struct App { wstring name, parse; };
static vector<App> g_apps;
static void loadApps() {
    g_apps.clear();
    IShellItem* folder = nullptr;
    if (FAILED(SHGetKnownFolderItem(FOLDERID_AppsFolder, KF_FLAG_DEFAULT, nullptr, IID_PPV_ARGS(&folder)))) return;
    IEnumShellItems* en = nullptr;
    if (SUCCEEDED(folder->BindToHandler(nullptr, BHID_EnumItems, IID_PPV_ARGS(&en)))) {
        IShellItem* it;
        while (en->Next(1, &it, nullptr) == S_OK) {
            PWSTR n = nullptr, p = nullptr;
            if (SUCCEEDED(it->GetDisplayName(SIGDN_NORMALDISPLAY, &n)) && SUCCEEDED(it->GetDisplayName(SIGDN_PARENTRELATIVEPARSING, &p))) {
                wstring ln = lower(n);
                if (ln.find(L"uninstall") == wstring::npos && ln.find(L"readme") == wstring::npos && ln.find(L"desinstal") == wstring::npos)
                    g_apps.push_back({ n, p });
            }
            CoTaskMemFree(n); CoTaskMemFree(p); it->Release();
        }
        en->Release();
    }
    folder->Release();
    std::sort(g_apps.begin(), g_apps.end(), [](const App& a, const App& b) { return lower(a.name) < lower(b.name); });
}
static wstring appTarget(const App& a) { return L"shell:AppsFolder\\" + a.parse; }

// ------------------------------------------------------------------ dock model
struct Pin { wstring name, target, icon; };   // icon = path or shell: item used for the picture and running-match
static vector<Pin> g_pins;
static void savePins() {
    iniSet(L"pins", std::to_wstring(g_pins.size()));
    for (size_t i = 0; i < g_pins.size(); i++)
        iniSet((L"pin" + std::to_wstring(i)).c_str(), g_pins[i].name + L"|" + g_pins[i].target + L"|" + g_pins[i].icon);
}
static void loadPins() {
    g_pins.clear();
    int n = _wtoi(iniGet(L"pins", L"-1").c_str());
    if (n < 0) {
        wstring win = expand(L"%WINDIR%");
        wstring edge = expand(L"%ProgramFiles(x86)%\\Microsoft\\Edge\\Application\\msedge.exe");
        wstring wt = expand(L"%LOCALAPPDATA%\\Microsoft\\WindowsApps\\wt.exe");
        if (exists(edge)) g_pins.push_back({ L"Web Browser", edge, edge });
        g_pins.push_back({ L"Files", win + L"\\explorer.exe", win + L"\\explorer.exe" });
        if (exists(wt)) g_pins.push_back({ L"Terminal", wt, L"shell:AppsFolder\\Microsoft.WindowsTerminal_8wekyb3d8bbwe!App" });
        else g_pins.push_back({ L"Terminal", win + L"\\System32\\cmd.exe", win + L"\\System32\\cmd.exe" });
        g_pins.push_back({ L"Text Editor", win + L"\\notepad.exe", win + L"\\notepad.exe" });
        g_pins.push_back({ L"Settings", L"ms-settings:", win + L"\\ImmersiveControlPanel\\SystemSettings.exe" });
        savePins(); return;
    }
    for (int i = 0; i < n; i++) {
        wstring s = iniGet((L"pin" + std::to_wstring(i)).c_str(), L"");
        size_t a = s.find(L'|'), b = s.find(L'|', a + 1);
        if (a != wstring::npos && b != wstring::npos) g_pins.push_back({ s.substr(0, a), s.substr(a + 1, b - a - 1), s.substr(b + 1) });
    }
}
static wstring matchKey(const wstring& pathOrItem) {
    wstring f = lower(fileName(pathOrItem));
    if (f.size() > 4 && f.substr(f.size() - 4) == L".exe") return f;
    if (lower(pathOrItem).find(L"windowsterminal") != wstring::npos) return L"windowsterminal.exe";
    if (f.find(L"systemsettings") != wstring::npos || lower(pathOrItem) == L"ms-settings:") return L"systemsettings.exe";
    return L"";
}
struct DockItem { wstring name, target, icon, key; vector<HWND> wins; bool pinned; int pinIdx; RectF rc; };
static vector<DockItem> buildDock(const vector<AppWin>& wins) {
    vector<DockItem> items;
    for (size_t i = 0; i < g_pins.size(); i++) {
        auto& p = g_pins[i];
        items.push_back({ p.name, p.target, p.icon, matchKey(p.icon.empty() ? p.target : p.icon), {}, true, (int)i, {} });
    }
    for (auto& w : wins) {
        wstring k = lower(fileName(w.exe));
        if (k == L"applicationframehost.exe") k = L"uwp:" + w.title;
        auto it = std::find_if(items.begin(), items.end(), [&](DockItem& d) { return !d.key.empty() && d.key == k; });
        if (it != items.end()) it->wins.push_back(w.h);
        else items.push_back({ w.title, w.exe, w.exe, k, { w.h }, false, -1, {} });
    }
    return items;
}

// ------------------------------------------------------------------ tooltip window
static Surface g_tipS;
static void showTip(const wstring& s, int x, int y, bool rightOf) {
    if (s.empty()) { ShowWindow(g_tip, SW_HIDE); return; }
    int w = S((int)s.size() * 7 + 26), h = S(28);
    Graphics* g = g_tipS.begin(w, h);
    fillRound(g, 0xEE1E1E1E, 0.5f, 0.5f, (REAL)w - 1, (REAL)h - 1, (REAL)S(8));
    text(g, s, 0, 0, (REAL)w, (REAL)h, (REAL)S(13), 0xFFFFFFFF, StringAlignmentCenter);
    delete g;
    g_tipS.present(g_tip, rightOf ? x : x - w / 2, rightOf ? y - h / 2 : y - h);
    ShowWindow(g_tip, SW_SHOWNOACTIVATE);
}

// ------------------------------------------------------------------ app bars (reserve screen space)
static RECT g_mon;
static void appbarSet(HWND h, UINT edge, RECT r) {
    APPBARDATA a{ sizeof a }; a.hWnd = h; a.uEdge = edge; a.rc = r;
    SHAppBarMessage(ABM_QUERYPOS, &a);
    int th = r.bottom - r.top, tw = r.right - r.left;
    if (edge == ABE_TOP) a.rc.bottom = a.rc.top + th;
    if (edge == ABE_BOTTOM) a.rc.top = a.rc.bottom - th;
    if (edge == ABE_LEFT) a.rc.right = a.rc.left + tw;
    if (edge == ABE_RIGHT) a.rc.left = a.rc.right - tw;
    SHAppBarMessage(ABM_SETPOS, &a);
}
static void appbarNew(HWND h) { APPBARDATA a{ sizeof a }; a.hWnd = h; a.uCallbackMessage = WM_APPBAR; SHAppBarMessage(ABM_NEW, &a); }
static void appbarRemove(HWND h) { APPBARDATA a{ sizeof a }; a.hWnd = h; SHAppBarMessage(ABM_REMOVE, &a); }

// ------------------------------------------------------------------ Windows taskbar hide/restore
static LPARAM g_oldTaskbarState = -1;
static void saveTaskbarState(LPARAM st);
static void hideTaskbar(bool hide) {
    HWND tray = FindWindowW(L"Shell_TrayWnd", nullptr);
    if (tray) {
        APPBARDATA a{ sizeof a }; a.hWnd = tray;
        if (hide) {
            if (g_oldTaskbarState == -1) { g_oldTaskbarState = SHAppBarMessage(ABM_GETSTATE, &a); saveTaskbarState(g_oldTaskbarState); }
            a.lParam = ABS_AUTOHIDE; SHAppBarMessage(ABM_SETSTATE, &a);
        } else if (g_oldTaskbarState != -1) {
            a.lParam = g_oldTaskbarState; SHAppBarMessage(ABM_SETSTATE, &a);
        }
        ShowWindow(tray, hide ? SW_HIDE : SW_SHOW);
    }
    HWND sec = nullptr;
    while ((sec = FindWindowExW(nullptr, sec, L"Shell_SecondaryTrayWnd", nullptr))) ShowWindow(sec, hide ? SW_HIDE : SW_SHOW);
}

// ------------------------------------------------------------------ panel (top bar / bottom panel)
static Surface g_panelS;
static int g_panelH;
static int g_panelHover = -1;
struct PanelHit { RectF rc; int kind; HWND win; };   // kind: 1 launcher, 2 clock, 3 status, 10 task
static vector<PanelHit> g_panelHits;
static vector<AppWin> g_wins;

static wstring timeStr(const wchar_t* fmt) {
    SYSTEMTIME st; GetLocalTime(&st); wchar_t b[64];
    GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, g_cfg.seconds ? 0 : TIME_NOSECONDS, &st, fmt, b, 64); return b;
}
static wstring dateStr(const wchar_t* fmt) {
    SYSTEMTIME st; GetLocalTime(&st); wchar_t b[64];
    GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, 0, &st, fmt, b, 64, nullptr); return b;
}
static double g_cpu = 0; static ULONGLONG g_lastIdle = 0, g_lastTotal = 0;
// ------------------------------------------------------------------ live system info for the bar: network, volume, music
static double g_netDown = 0, g_netUp = 0;            // bits per second
static void sampleNet() {
    static ULONG64 lastIn = 0, lastOut = 0; static DWORD lastT = 0;
    MIB_IF_TABLE2* t = nullptr; if (GetIfTable2(&t) != NO_ERROR) return;
    ULONG64 in = 0, out = 0;
    for (ULONG i = 0; i < t->NumEntries; i++) {
        auto& r = t->Table[i];
        if (r.OperStatus != IfOperStatusUp || r.Type == IF_TYPE_SOFTWARE_LOOPBACK || !r.InterfaceAndOperStatusFlags.HardwareInterface) continue;
        in += r.InOctets; out += r.OutOctets;
    }
    FreeMibTable(t);
    DWORD now = GetTickCount();
    if (lastT && now > lastT && in >= lastIn && out >= lastOut) {
        double sec = (now - lastT) / 1000.0;
        g_netDown = (in - lastIn) * 8 / sec; g_netUp = (out - lastOut) * 8 / sec;
    }
    lastIn = in; lastOut = out; lastT = now;
}
static wstring rateStr(double bps) {
    wchar_t b[32];
    if (bps >= 1e6) swprintf(b, 32, L"%.1f Mbps", bps / 1e6); else swprintf(b, 32, L"%.1f Kbps", bps / 1e3);
    return b;
}
static IAudioEndpointVolume* g_vol; static IAudioMeterInformation* g_meter;
static void audioInit() {
    if (g_vol) return;
    IMMDeviceEnumerator* en = nullptr; IMMDevice* dev = nullptr;
    if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&en))) &&
        SUCCEEDED(en->GetDefaultAudioEndpoint(eRender, eConsole, &dev))) {
        dev->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, nullptr, (void**)&g_vol);
        dev->Activate(__uuidof(IAudioMeterInformation), CLSCTX_ALL, nullptr, (void**)&g_meter);
    }
    if (dev) dev->Release(); if (en) en->Release();
}
static void audioReset() { if (g_vol) g_vol->Release(); if (g_meter) g_meter->Release(); g_vol = nullptr; g_meter = nullptr; }
static int volumePercent(bool* muted) {
    audioInit(); float v = 0; BOOL m = FALSE;
    if (!g_vol || FAILED(g_vol->GetMasterVolumeLevelScalar(&v))) { audioReset(); return -1; }
    g_vol->GetMute(&m); if (muted) *muted = m; return (int)(v * 100 + 0.5f);
}
static void volumeStep(int delta) { audioInit(); if (!g_vol) return; float v = 0; g_vol->GetMasterVolumeLevelScalar(&v);
    g_vol->SetMasterVolumeLevelScalar(std::max(0.f, std::min(1.f, v + delta / 100.f)), nullptr); }
static void volumeMute() { audioInit(); if (!g_vol) return; BOOL m = FALSE; g_vol->GetMute(&m); g_vol->SetMute(!m, nullptr); }
static float audioPeak() { audioInit(); float p = 0; if (g_meter && FAILED(g_meter->GetPeakValue(&p))) { audioReset(); return 0; } return p; }
// "Now playing": read from the player's window title (Spotify, YouTube / YouTube Music in a browser, VLC, foobar2000)
struct NowPlay { wstring song, artist, exe, aumid; HWND h = nullptr; bool paused = false; bool smtc = false; };
static NowPlay g_np;
// ---- Windows media session (the same info as the Windows volume flyout): works with every player and has the album cover.
// Called through raw WinRT vtables so it builds with MinGW (no C++/WinRT headers needed).
static CRITICAL_SECTION g_smtcLock; static NowPlay g_smtcNow; static Bitmap* g_smtcCover; static bool g_smtcOk; static int g_smtcGen;
// album covers are big (often 1000+ px): scale once per size and keep it, instead of resizing every frame
static std::map<int, Bitmap*> g_coverCache; static int g_coverGen = -1;
static Bitmap* g_fileCover; static int g_fileGen; static bool g_coverFromFile;   // cover read from a music file (old Windows Media Player)
static Bitmap* coverScaled(int px) {        // call with g_smtcLock held
    Bitmap* srcB = g_coverFromFile ? g_fileCover : g_smtcCover; int gen = g_coverFromFile ? 1000000 + g_fileGen : g_smtcGen;
    if (g_coverGen != gen) { for (auto& kv : g_coverCache) delete kv.second; g_coverCache.clear(); g_coverGen = gen; }
    if (!srcB || px <= 0) return nullptr;
    Bitmap*& b = g_coverCache[px];
    if (!b) {
        b = new Bitmap(px, px, PixelFormat32bppPARGB); Graphics g(b);
        g.SetInterpolationMode(InterpolationModeHighQualityBicubic); g.SetPixelOffsetMode(PixelOffsetModeHalf);
        int sw = srcB->GetWidth(), sh = srcB->GetHeight(), side = std::min(sw, sh);     // centre square crop
        g.DrawImage(srcB, Rect(0, 0, px, px), (sw - side) / 2, (sh - side) / 2, side, side, UnitPixel);
    }
    return b;
}
static Bitmap* curCover(const struct NowPlay& np);
static bool wmpFile(struct NowPlay& n);
typedef void* WTHSTR;
static HRESULT (WINAPI* pRoInit)(int); static HRESULT (WINAPI* pRoFactory)(WTHSTR, REFIID, void**);
static HRESULT (WINAPI* pStrCreate)(const wchar_t*, UINT32, WTHSTR*); static const wchar_t* (WINAPI* pStrRaw)(WTHSTR, UINT32*); static HRESULT (WINAPI* pStrDel)(WTHSTR);
static HRESULT (WINAPI* pStreamOverRA)(IUnknown*, REFIID, void**);
template <class... A> static HRESULT vcall(void* o, int i, A... a) { return ((HRESULT(STDMETHODCALLTYPE*)(void*, A...))(*(void***)o)[i])(o, a...); }
static void vrel(void* o) { if (o) ((IUnknown*)o)->Release(); }
static wstring hstr(WTHSTR h) { if (!h) return L""; UINT32 n = 0; const wchar_t* r = pStrRaw(h, &n); wstring s(r ? r : L"", n); pStrDel(h); return s; }
static void* awaitOp(void* op, DWORD ms = 4000) {          // IAsyncOperation<T>: poll IAsyncInfo, then GetResults
    if (!op) return nullptr;
    static const GUID IID_AsyncInfo = { 0x00000036, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
    void* info = nullptr; void* res = nullptr;
    if (SUCCEEDED(((IUnknown*)op)->QueryInterface(IID_AsyncInfo, &info))) {
        int st = 0; DWORD t0 = GetTickCount();
        while (SUCCEEDED(vcall(info, 7, &st)) && st == 0 && GetTickCount() - t0 < ms) Sleep(10);
        if (st == 1) vcall(op, 8, &res);
        vrel(info);
    }
    vrel(op); return res;
}
static void awaitDone(void* op, DWORD ms = 4000) {     // for IAsyncOperation<enum>: wait, ignore the value, never Release() it
    if (!op) return;
    static const GUID IID_AsyncInfo2 = { 0x00000036, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
    void* info = nullptr;
    if (SUCCEEDED(((IUnknown*)op)->QueryInterface(IID_AsyncInfo2, &info))) {
        int st = 0; DWORD t0 = GetTickCount();
        while (SUCCEEDED(vcall(info, 7, &st)) && st == 0 && GetTickCount() - t0 < ms) Sleep(10);
        vrel(info);
    }
    vrel(op);
}
static DWORD WINAPI smtcThread(void*) {
    HMODULE cb = LoadLibraryW(L"combase.dll"), sh = LoadLibraryW(L"shcore.dll");
    if (!cb) return 0;
    pRoInit = (decltype(pRoInit))GetProcAddress(cb, "RoInitialize"); pRoFactory = (decltype(pRoFactory))GetProcAddress(cb, "RoGetActivationFactory");
    pStrCreate = (decltype(pStrCreate))GetProcAddress(cb, "WindowsCreateString"); pStrRaw = (decltype(pStrRaw))GetProcAddress(cb, "WindowsGetStringRawBuffer");
    pStrDel = (decltype(pStrDel))GetProcAddress(cb, "WindowsDeleteString");
    if (sh) pStreamOverRA = (decltype(pStreamOverRA))GetProcAddress(sh, "CreateStreamOverRandomAccessStream");
    if (!pRoInit || !pRoFactory || !pStrCreate || !pStrRaw || !pStrDel) return 0;
    pRoInit(1);   // multithreaded
    static const GUID IID_Statics = { 0x2050C4EE, 0x11A0, 0x57DE, { 0xAE, 0xD7, 0xC9, 0x7C, 0x70, 0x33, 0x82, 0x45 } };
    const wchar_t* cls = L"Windows.Media.Control.GlobalSystemMediaTransportControlsSessionManager";
    WTHSTR hc = nullptr; pStrCreate(cls, (UINT32)wcslen(cls), &hc);
    void* statics = nullptr; HRESULT hr = pRoFactory(hc, IID_Statics, &statics); pStrDel(hc);
    if (FAILED(hr) || !statics) return 0;
    void* op = nullptr; vcall(statics, 6, &op);              // RequestAsync
    void* mgr = awaitOp(op); vrel(statics);
    if (!mgr) return 0;
    g_smtcOk = true;
    wstring lastKey;
    for (;;) {
        NowPlay n; n.smtc = true; Bitmap* cover = nullptr; bool newCover = false;
        void* ses = nullptr;
        if (SUCCEEDED(vcall(mgr, 6, &ses)) && ses) {           // GetCurrentSession
            WTHSTR app = nullptr; vcall(ses, 6, &app); n.exe = hstr(app); n.aumid = n.exe;   // SourceAppUserModelId, e.g. "Spotify.exe" or "Chrome"
            void* pb = nullptr; if (SUCCEEDED(vcall(ses, 9, &pb)) && pb) { int st = 0; vcall(pb, 7, &st); n.paused = st != 4; vrel(pb); }
            void* pop = nullptr; vcall(ses, 7, &pop);           // TryGetMediaPropertiesAsync
            if (void* props = awaitOp(pop)) {
                WTHSTR t = nullptr, a = nullptr; vcall(props, 6, &t); vcall(props, 9, &a);    // Title, Artist
                n.song = hstr(t); n.artist = hstr(a);
                wstring key = n.exe + L"|" + n.song + L"|" + n.artist;
                if (key != lastKey) {                             // new song: fetch the album cover once
                    lastKey = key; newCover = true;
                    void* ref = nullptr;
                    if (SUCCEEDED(vcall(props, 15, &ref)) && ref && pStreamOverRA) {   // Thumbnail
                        void* rop = nullptr; vcall(ref, 6, &rop);   // OpenReadAsync
                        if (void* ras = awaitOp(rop)) {
                            IStream* is = nullptr;
                            if (SUCCEEDED(pStreamOverRA((IUnknown*)ras, IID_IStream, (void**)&is)) && is) {
                                Bitmap src(is);
                                if (src.GetLastStatus() == Ok && src.GetWidth() > 0) {   // copy, so it doesn't depend on the stream
                                    cover = new Bitmap(src.GetWidth(), src.GetHeight(), PixelFormat32bppPARGB);
                                    Graphics cg(cover); cg.DrawImage(&src, 0, 0, src.GetWidth(), src.GetHeight());
                                }
                                is->Release();
                            }
                            vrel(ras);
                        }
                    }
                    vrel(ref);
                }
                vrel(props);
            }
            vrel(ses);
        } else lastKey.clear();
        EnterCriticalSection(&g_smtcLock);
        g_smtcNow = n;
        if (newCover || n.song.empty()) { delete g_smtcCover; g_smtcCover = cover; g_smtcGen++; }
        LeaveCriticalSection(&g_smtcLock);
        Sleep(1000);
    }
}
static void startSmtc() { static bool on = false; if (on) return; on = true; InitializeCriticalSection(&g_smtcLock); CloseHandle(CreateThread(nullptr, 0, smtcThread, nullptr, 0, nullptr)); }
// find the player's window so "Open" and the icon work: match the app id ("Spotify.exe", "Chrome", "MSEdge") to a window's exe
static HWND playerWindow(const wstring& aumid, wstring* exeOut) {
    wstring id = lower(aumid); size_t bang = id.find(L'!'); if (bang != wstring::npos) id = id.substr(0, bang);
    if (id.size() > 4 && id.substr(id.size() - 4) == L".exe") id = id.substr(0, id.size() - 4);
    size_t dot = id.find_last_of(L"._"); wstring tail = dot == wstring::npos ? id : id.substr(dot + 1);
    for (auto& w : g_wins) { wstring e = lower(fileName(w.exe)); e = e.substr(0, e.size() > 4 ? e.size() - 4 : e.size());
        if (!e.empty() && (e == id || e == tail || id.find(e) != wstring::npos)) { if (exeOut) *exeOut = w.exe; return w.h; } }
    return nullptr;
}
static bool endsCut(wstring& t, const wchar_t* suf) { wstring sf = suf; size_t p = t.rfind(sf); if (p == wstring::npos) return false; t = t.substr(0, p); return true; }
static NowPlay nowPlayingInfo() {
    startSmtc();
    if (g_smtcOk) {
        EnterCriticalSection(&g_smtcLock); NowPlay n = g_smtcNow; LeaveCriticalSection(&g_smtcLock);
        if (!n.song.empty()) {
            wstring ex; n.h = playerWindow(n.exe, &ex); if (!ex.empty()) n.exe = ex;
            if (n.artist.empty()) {      // YouTube etc. often send no artist: show the player's name instead
                wstring a = n.aumid; size_t b = a.find(L'!'); if (b != wstring::npos) a = a.substr(b + 1);
                size_t d = a.find_last_of(L"\\/."); if (d != wstring::npos && lower(a.substr(d)) == L".exe") { a = a.substr(0, d); d = a.find_last_of(L"\\/"); if (d != wstring::npos) a = a.substr(d + 1); }
                else if (d != wstring::npos) a = a.substr(d + 1);
                wstring la = lower(a);
                n.artist = la == L"msedge" ? L"Microsoft Edge" : la == L"chrome" ? L"Google Chrome" : la.find(L"firefox") != wstring::npos ? L"Firefox" :
                           la == L"zunemusic" ? L"Media Player" : a;
                if (!n.artist.empty()) n.artist[0] = (wchar_t)towupper(n.artist[0]);
            }
            return n; }
    }
    for (auto& w : g_wins) {
        wstring e = lower(fileName(w.exe)), t = w.title;
        NowPlay n; n.exe = w.exe; n.h = w.h;
        if (e == L"spotify.exe") {
            size_t d = t.find(L" - ");
            if (d != wstring::npos) { n.artist = t.substr(0, d); n.song = t.substr(d + 3); g_np = n; return n; }
            if (g_np.h == w.h && !g_np.song.empty()) { NowPlay p = g_np; p.paused = true; return p; }   // paused: title becomes "Spotify"
            continue;
        }
        bool browser = e == L"chrome.exe" || e == L"msedge.exe" || e == L"firefox.exe" || e == L"brave.exe" || e == L"opera.exe" || e == L"vivaldi.exe";
        if (browser) {
            size_t ym = t.find(L" - YouTube Music"), yt = t.find(L" - YouTube");   // works for every browser and "and 2 more pages" tabs
            if (ym != wstring::npos) { n.artist = L"YouTube Music"; t = t.substr(0, ym); }
            else if (yt != wstring::npos) { n.artist = L"YouTube"; t = t.substr(0, yt); }
            else continue;
            if (!t.empty() && t[0] == L'(') { size_t c = t.find(L") "); if (c != wstring::npos && c < 6) t = t.substr(c + 2); }   // "(3) Song" unread counter
            if (t.empty() || t == L"YouTube" || t == L"YouTube Music") continue;
            n.song = t; return n;
        }
        if (e == L"vlc.exe" && endsCut(t, L" - VLC media player")) { n.song = t; n.artist = L"VLC"; return n; }
        if (e == L"wmplayer.exe" && wmpFile(n)) return n;     // old Windows Media Player doesn't report to Windows
        if (e == L"foobar2000.exe" && endsCut(t, L" [foobar2000]")) {
            size_t d = t.find(L" - "); if (d != wstring::npos) { n.artist = t.substr(0, d); n.song = t.substr(d + 3); } else n.song = t;
            return n;
        }
    }
    return {};
}
#include <propvarutil.h>
static Bitmap* curCover(const NowPlay& np) { g_coverFromFile = !np.smtc; return np.smtc ? g_smtcCover : g_fileCover; }
static bool wmpFile(NowPlay& n) {
    static wstring lastPath, title, artist; static FILETIME lastWrite{};
    wchar_t path[1024] = L""; DWORD sz = sizeof path;
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\MediaPlayer\\Player\\RecentFileList", L"File0", RRF_RT_REG_SZ, nullptr, path, &sz) != ERROR_SUCCESS || !path[0]) return false;
    if (lastPath != path) {
        lastPath = path; title.clear(); artist.clear();
        IShellItem2* it = nullptr;
        if (SUCCEEDED(SHCreateItemFromParsingName(path, nullptr, IID_PPV_ARGS(&it)))) {
            static const PROPERTYKEY kTitle = { { 0xF29F85E0, 0x4FF9, 0x1068, { 0xAB, 0x91, 0x08, 0x00, 0x2B, 0x27, 0xB3, 0xD9 } }, 2 };
            static const PROPERTYKEY kArtist = { { 0x56A3372E, 0xCE9C, 0x11D2, { 0x9F, 0x0E, 0x00, 0x60, 0x97, 0xC6, 0x86, 0xF6 } }, 2 };
            PROPVARIANT pv; PropVariantInit(&pv);
            if (SUCCEEDED(it->GetProperty(kTitle, &pv))) { if (pv.vt == VT_LPWSTR && pv.pwszVal) title = pv.pwszVal; PropVariantClear(&pv); }
            if (SUCCEEDED(it->GetProperty(kArtist, &pv))) {
                if (pv.vt == VT_LPWSTR && pv.pwszVal) artist = pv.pwszVal;
                else if (pv.vt == (VT_VECTOR | VT_LPWSTR) && pv.calpwstr.cElems) artist = pv.calpwstr.pElems[0];
                PropVariantClear(&pv); }
            IShellItemImageFactory* f = nullptr; HBITMAP hb = nullptr;      // album art embedded in the file (or folder.jpg)
            Bitmap* cover = nullptr;
            if (SUCCEEDED(it->QueryInterface(IID_PPV_ARGS(&f)))) {
                if (SUCCEEDED(f->GetImage({ 300, 300 }, SIIGBF_THUMBNAILONLY, &hb)) && hb) { Bitmap* tmp = Bitmap::FromHBITMAP(hb, nullptr);
                    if (tmp && tmp->GetLastStatus() == Ok) { cover = new Bitmap(tmp->GetWidth(), tmp->GetHeight(), PixelFormat32bppPARGB); Graphics cg(cover); cg.DrawImage(tmp, 0, 0, tmp->GetWidth(), tmp->GetHeight()); }
                    delete tmp; DeleteObject(hb); }
                f->Release();
            }
            EnterCriticalSection(&g_smtcLock); delete g_fileCover; g_fileCover = cover; g_fileGen++; LeaveCriticalSection(&g_smtcLock);
            it->Release();
        }
        if (title.empty()) { wstring fn = fileName(path); size_t d = fn.rfind(L'.'); title = d == wstring::npos ? fn : fn.substr(0, d); }
    }
    n.song = title; n.artist = artist.empty() ? L"Windows Media Player" : artist;
    return true;
}
static wstring nowPlaying() { NowPlay n = nowPlayingInfo(); if (n.song.empty()) return L"\x266A Not playing"; return (n.paused ? L"\x23F8 " : L"") + n.song + (n.artist.empty() ? L"" : L" \x2022 " + n.artist); }
// Workspaces = Windows virtual desktops. Windows has no public API for the current desktop's number,
// so Wintux counts the switches it makes itself (Ctrl+Alt+Arrows, Super+1..9, clicking the numbers).
static int g_ws = 1;
static void switchWorkspace(int target) {
    int n = std::max(1, std::min(9, iniInt(L"workspaces", 3)));
    target = std::max(1, std::min(n, target));
    int d = target - g_ws; if (!d) return;
    vector<INPUT> in;
    auto key = [&](WORD vk, bool up) { INPUT i{}; i.type = INPUT_KEYBOARD; i.ki.wVk = vk; i.ki.dwFlags = (up ? KEYEVENTF_KEYUP : 0) |
        ((vk == VK_LEFT || vk == VK_RIGHT || vk == VK_LWIN) ? KEYEVENTF_EXTENDEDKEY : 0); in.push_back(i); };
    WORD arrow = d > 0 ? VK_RIGHT : VK_LEFT;
    key(VK_LCONTROL, false); key(VK_LWIN, false);
    for (int k = 0; k < abs(d); k++) { key(arrow, false); key(arrow, true); }
    key(VK_LWIN, true); key(VK_LCONTROL, true);
    SendInput((UINT)in.size(), in.data(), sizeof(INPUT));
    g_ws = target;
}

static void sampleCpu() {
    FILETIME i, k, u; if (!GetSystemTimes(&i, &k, &u)) return;
    auto q = [](FILETIME f) { return ((ULONGLONG)f.dwHighDateTime << 32) | f.dwLowDateTime; };
    ULONGLONG idle = q(i), total = q(k) + q(u);
    if (g_lastTotal && total > g_lastTotal) g_cpu = 100.0 * (1.0 - (double)(idle - g_lastIdle) / (double)(total - g_lastTotal));
    g_lastIdle = idle; g_lastTotal = total;
}
static ARGB g_barFg = 0xFFFFFFFF;   // dark text on light bars, white otherwise
// System monitor in the bar: CPU, RAM and Disk (C:), as bars, numbers, or both
static double diskPercent() {
    static double cached = -1; static DWORD last = 0;
    if (cached < 0 || GetTickCount() - last > 10000) {
        ULARGE_INTEGER freeB, total, totalFree;
        if (GetDiskFreeSpaceExW(L"C:\\", &freeB, &total, &totalFree) && total.QuadPart) cached = 100.0 * (1.0 - (double)totalFree.QuadPart / total.QuadPart);
        last = GetTickCount();
    }
    return std::max(0.0, cached);
}
static int meterCount() { return (g_cfg.mCpu ? 1 : 0) + (g_cfg.mRam ? 1 : 0) + (g_cfg.mDisk ? 1 : 0); }
static REAL meterWidth() { int each = g_cfg.meterStyle == 0 ? 76 : g_cfg.meterStyle == 1 ? 72 : 106; return (REAL)S(each * meterCount() + 6); }
static REAL drawMeters(Graphics* g, REAL right, REAL h) {
    MEMORYSTATUSEX ms{ sizeof ms }; GlobalMemoryStatusEx(&ms);
    REAL w = meterWidth(), x = right - w, mx = x;
    ARGB dim = (g_barFg & 0x00FFFFFF) | 0xCC000000;
    auto meter = [&](const wchar_t* lbl, double v) {
        v = std::min(100.0, std::max(0.0, v));
        // turns orange then red when it gets busy
        ARGB col = v > 90 ? 0xFFE5484D : v > 75 ? 0xFFF5A524 : T().accent;
        REAL lw = (REAL)S(lbl[0] == L'D' ? 36 : 32);
        text(g, lbl, mx, 0, lw, h, (REAL)S(11), dim);
        REAL cx = mx + lw;
        if (g_cfg.meterStyle != 1) {
            REAL by = h / 2 - S(3), bw = (REAL)S(36);
            fillRound(g, (g_barFg & 0x00FFFFFF) | 0x40000000, cx, by, bw, (REAL)S(6), (REAL)S(3));
            fillRound(g, col, cx, by, std::max((REAL)S(6), bw * (REAL)v / 100), (REAL)S(6), (REAL)S(3));
            cx += bw + S(4);
        }
        if (g_cfg.meterStyle != 0) text(g, std::to_wstring((int)(v + 0.5)) + L"%", cx, 0, (REAL)S(34), h, (REAL)S(12), v > 75 ? col : g_barFg);
        mx += (REAL)S(g_cfg.meterStyle == 0 ? 76 : g_cfg.meterStyle == 1 ? 72 : 106);
    };
    if (g_cfg.mCpu) meter(L"CPU", g_cpu);
    if (g_cfg.mRam) meter(L"RAM", (double)ms.dwMemoryLoad);
    if (g_cfg.mDisk) meter(L"DISK", diskPercent());
    return x;
}
static REAL drawStatus(Graphics* g, REAL right, REAL h, int hoverIdx, bool withMeters = true) {
    SYSTEM_POWER_STATUS ps{}; GetSystemPowerStatus(&ps);
    bool battery = ps.BatteryFlag != 128 && ps.BatteryFlag != 255 && ps.BatteryLifePercent <= 100;
    bool showPct = battery && g_cfg.batPct;
    wstring pct = showPct ? std::to_wstring(ps.BatteryLifePercent) + L"%" : L"";
    REAL w = (REAL)S(showPct ? 118 : battery ? 96 : 74), x = right - w;
    if (hoverIdx == (int)g_panelHits.size()) fillRound(g, 0x30FFFFFF, x, (REAL)S(3), w, h - S(6), (h - S(6)) / 2);
    REAL gx = x + S(10);
    glyph(g, 0xE701, gx, 0, (REAL)S(18), h, (REAL)S(14), g_barFg); gx += S(22);
    glyph(g, 0xE767, gx, 0, (REAL)S(18), h, (REAL)S(14), g_barFg); gx += S(22);
    if (battery) { glyph(g, ps.ACLineStatus == 1 ? 0xE83E : 0xE83F, gx, 0, (REAL)S(18), h, (REAL)S(14), g_barFg); gx += S(20);
                   if (showPct) text(g, pct, gx, 0, (REAL)S(40), h, (REAL)S(12), g_barFg); }
    else glyph(g, 0xE7E8, gx, 0, (REAL)S(18), h, (REAL)S(14), g_barFg);
    g_panelHits.push_back({ RectF(x, 0, w, h), 3, nullptr });
    if (g_cfg.cpuWidget && withMeters) x = drawMeters(g, x - S(8), h);
    return x;
}
static void paintVBar();
static void applyFontScale() { g_fontScale = g_cfg.fontSize == 0 ? 0.88f : g_cfg.fontSize == 2 ? 1.15f : 1.0f; }
static Bitmap* logoBitmap();
static void paintPanel() {
    if (T().vbar) { paintVBar(); return; }
    int fullW = g_mon.right - g_mon.left, fullH = g_panelH;
    int m = g_cfg.floating ? S(6) : 0;
    Graphics* g = g_panelS.begin(fullW, fullH);
    g_panelHits.clear();
    int W = fullW - 2 * m, H = fullH - 2 * m;
    GraphicsPath fpath;
    if (m) {   // floating bar (like Plasma 6's floating panel): rounded, with a gap around it
        roundRect(fpath, (REAL)m, (REAL)m, (REAL)W, (REAL)H, (REAL)H / 2.f * (T().kdeMenu ? 0.45f : 1.f));
        SolidBrush bg{ Color(T().bar) }; g->FillPath(&bg, &fpath);
        Pen edge(Color(0x22FFFFFF), 1); g->DrawPath(&edge, &fpath);
        g->SetClip(&fpath); g->TranslateTransform((REAL)m, (REAL)m);
    } else { SolidBrush bg{ Color(T().bar) }; g->FillRectangle(&bg, 0, 0, W, H); }
    HWND fg = rootFg();
    { ARGB b = T().bar; int lum = (((b >> 16) & 255) * 299 + ((b >> 8) & 255) * 587 + (b & 255) * 114) / 1000;
      g_barFg = (lum > 150 && (b >> 24) > 0x70) ? 0xFF1D1D1F : 0xFFFFFFFF; }
    if (!T().kdeMenu) {
        // GNOME-style top bar built from three zones (left / centre / right) set in settings.ini or the menu
        auto split = [](const wstring& z) { vector<wstring> v; size_t a = 0;
            while (a <= z.size()) { size_t b = z.find(L',', a); wstring t = z.substr(a, b == wstring::npos ? wstring::npos : b - a);
                while (!t.empty() && t[0] == L' ') t.erase(0, 1); while (!t.empty() && t.back() == L' ') t.pop_back();
                if (!t.empty()) v.push_back(lower(t)); if (b == wstring::npos) break; a = b + 1; } return v; };
        bool isl = T().islands;
        g_uiFace = isl && g_cfg.font.empty() ? monoFace() : (g_cfg.font.empty() ? L"Segoe UI" : g_cfg.font.c_str());
        ARGB fgc = isl ? 0xFFD4D0F0 : g_barFg;
        REAL fs = (REAL)S(isl ? 13 : 14);
        auto measure = [&](const wstring& str, REAL size, int style) {
            const wchar_t* fb = fallbackFace(str); FontFamily ff(fb ? fb : g_uiFace); Font f(&ff, size, style, UnitPixel); RectF out;
            g->MeasureString(str.c_str(), -1, &f, PointF(0, 0), &out); return out.Width; };
        int act = g_cfg.actStyle ? g_cfg.actStyle : (T().activitiesText ? 1 : 3);
        auto clockText = [&]() {
            SYSTEMTIME st; GetLocalTime(&st); wchar_t d[64] = L"", t[64] = L"";
            wstring df = wstring(g_cfg.clkWeekday ? L"ddd" : L"") + (g_cfg.clkWeekday && g_cfg.clkDate ? L" " : L"") + (g_cfg.clkDate ? L"d MMM" : L"");
            if (!df.empty()) GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, 0, &st, df.c_str(), d, 64, nullptr);
            if (g_cfg.clk24 < 0) GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, g_cfg.seconds ? 0 : TIME_NOSECONDS, &st, nullptr, t, 64);
            else GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, 0, &st, g_cfg.clk24 ? (g_cfg.seconds ? L"HH:mm:ss" : L"HH:mm") : (g_cfg.seconds ? L"h:mm:ss tt" : L"h:mm tt"), t, 64);
            if (isl && !df.empty()) { GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, 0, &st, (wstring(g_cfg.clkWeekday ? L"ddd, " : L"") + L"d MMM").c_str(), d, 64, nullptr); return wstring(d) + L" " + t; }
            return df.empty() ? wstring(t) : wstring(d) + L"   " + t; };
        auto appName = [&]() -> wstring {
            for (auto& w : g_wins) if (w.h == fg) { wstring t = w.title; size_t dash = t.rfind(L" - "); return dash != wstring::npos && dash + 3 < t.size() ? t.substr(dash + 3) : t; }
            return L""; };
        REAL pad = (REAL)S(4), ph = (REAL)H - S(6);
        auto width = [&](const wstring& id) -> REAL {
            if (id == L"activities") return act == 4 ? 0 : act == 1 ? measure(g_cfg.actText, (REAL)S(14), FontStyleBold) + S(24) : act == 2 ? (REAL)S(40) :
                (REAL)(S(24) + (std::max(1, std::min(9, iniInt(L"workspaces", 3))) - 1) * S(14) + S(24));
            if (id == L"appname") { wstring n = appName(); return n.empty() ? 0 : std::min((REAL)S(260), measure(n, (REAL)S(14), FontStyleBold) + S(36)); }
            if (id == L"clock") return measure(clockText(), fs, g_cfg.clkBold ? FontStyleBold : FontStyleRegular) + S(28);
            if (id == L"meters") return g_cfg.cpuWidget && meterCount() ? meterWidth() + S(8) : 0;
            if (id == L"status") { SYSTEM_POWER_STATUS ps{}; GetSystemPowerStatus(&ps); bool bat = ps.BatteryFlag != 128 && ps.BatteryFlag != 255 && ps.BatteryLifePercent <= 100;
                                   return (REAL)S(bat && g_cfg.batPct ? 118 : bat ? 96 : 74); }
            if (id == L"power") return (REAL)S(40);
            if (id == L"search") return (REAL)S(40);
            if (id == L"workspaces") return (REAL)S(26) * std::max(1, std::min(9, iniInt(L"workspaces", 3))) + S(4);
            if (id == L"title") { wstring n = appName(); return n.empty() ? 0 : std::min((REAL)S(280), measure(n, fs, FontStyleRegular) + S(40)); }
            if (id == L"visualizer") return (REAL)S(10 * 5 + 8);
            if (id == L"nowplaying") { wstring n = nowPlaying(); return n.empty() ? 0 : std::min((REAL)S(340), measure(n, fs, FontStyleRegular) + S(16) + (iniInt(L"npIcon", 1) ? S(24) : 0)); }
            if (id == L"net") return measure(L"\x2193 " + rateStr(g_netDown) + L" \x2191 " + rateStr(g_netUp), fs, FontStyleRegular) + S(16);
            if (id == L"volume") return measure(L"100%", fs, FontStyleRegular) + S(40);
            if (id == L"wifi") return (REAL)S(30);
            if (id == L"battery") { SYSTEM_POWER_STATUS ps{}; GetSystemPowerStatus(&ps); bool bat = ps.BatteryFlag != 128 && ps.BatteryFlag != 255 && ps.BatteryLifePercent <= 100;
                                    return bat ? measure(L"100%", fs, FontStyleRegular) + S(38) : 0; }
            return 0; };
        auto pill = [&](int idx, REAL x, REAL w) { if (g_panelHover == idx) fillRound(g, 0x30FFFFFF, x, (REAL)S(3), w, ph, ph / 2); };
        auto draw = [&](const wstring& id, REAL x, REAL w) {
            if (w <= 0) return;
            int idx = (int)g_panelHits.size();
            if (id == L"activities") {
                pill(idx, x, w);
                if (act == 1) text(g, g_cfg.actText, x, 0, w, (REAL)H, (REAL)S(14), g_barFg, StringAlignmentCenter, FontStyleBold);
                else if (act == 2) { if (Bitmap* lb = logoBitmap()) { g->SetInterpolationMode(InterpolationModeNearestNeighbor); g->DrawImage(lb, x + (w - S(24)) / 2, (H - S(24)) / 2.f, (REAL)S(24), (REAL)S(24)); g->SetInterpolationMode(InterpolationModeHighQualityBicubic); } }
                else {      // GNOME-style workspace dots = Windows virtual desktops: wide pill is the one you're on
                    int n = std::max(1, std::min(9, iniInt(L"workspaces", 3))); REAL cy = H / 2.f, bx = x + S(12);
                    for (int k = 1; k <= n; k++) {
                        bool cur = k == g_ws; REAL dw = (REAL)(cur ? S(24) : S(8));
                        RectF hr(bx - S(3), 0, dw + S(6), (REAL)H);
                        bool hv = g_panelHover == (int)g_panelHits.size();
                        fillRound(g, cur ? g_barFg : hv ? (g_barFg & 0x00FFFFFF) | 0xDD000000 : (g_barFg & 0x00FFFFFF) | 0x77000000, bx, cy - S(4), dw, (REAL)S(8), (REAL)S(4));
                        g_panelHits.push_back({ hr, cur ? 11 : 7, cur ? nullptr : (HWND)(INT_PTR)k });
                        bx += dw + S(6);
                    }
                }
                if (act != 3) g_panelHits.push_back({ RectF(x, 0, w, (REAL)H), 1, nullptr });
            } else if (id == L"appname") {
                pill(idx, x, w);
                text(g, appName(), x + S(12), 0, w - S(30), (REAL)H, (REAL)S(14), g_barFg, StringAlignmentNear, FontStyleBold);
                text(g, L"\x25BE", x + w - S(20), 0, (REAL)S(14), (REAL)H, (REAL)S(11), (g_barFg & 0x00FFFFFF) | 0xCC000000, StringAlignmentCenter);
                g_panelHits.push_back({ RectF(x, 0, w, (REAL)H), 5, fg });
            } else if (id == L"clock") {
                pill(idx, x, w);
                text(g, clockText(), x, 0, w, (REAL)H, fs, fgc, StringAlignmentCenter, g_cfg.clkBold ? FontStyleBold : FontStyleRegular);
                g_panelHits.push_back({ RectF(x, 0, w, (REAL)H), 2, nullptr });
            } else if (id == L"meters") { pill(idx, x, w); drawMeters(g, x + w - S(4), (REAL)H); g_panelHits.push_back({ RectF(x, 0, w, (REAL)H), 9, nullptr }); }
            else if (id == L"status") { drawStatus(g, x + w, (REAL)H, g_panelHover, false); }
            else if (id == L"power") { pill(idx, x, w); glyph(g, 0xE7E8, x, 0, w, (REAL)H, (REAL)S(14), g_barFg); g_panelHits.push_back({ RectF(x, 0, w, (REAL)H), 4, nullptr }); }
            else if (id == L"search") { pill(idx, x, w); glyph(g, 0xE721, x, 0, w, (REAL)H, (REAL)S(14), g_barFg); g_panelHits.push_back({ RectF(x, 0, w, (REAL)H), 1, nullptr }); }
            else if (id == L"workspaces") {
                int n = std::max(1, std::min(9, iniInt(L"workspaces", 3)));
                for (int k = 1; k <= n; k++) {
                    REAL bx = x + S(2) + (k - 1) * S(26); int hi = (int)g_panelHits.size();
                    if (k == g_ws) fillRound(g, isl ? 0xFF4A4862 : 0x40FFFFFF, bx, (REAL)S(5), (REAL)S(24), (REAL)H - S(10), (REAL)S(6));
                    else if (g_panelHover == hi) fillRound(g, 0x26FFFFFF, bx, (REAL)S(5), (REAL)S(24), (REAL)H - S(10), (REAL)S(6));
                    text(g, std::to_wstring(k), bx, 0, (REAL)S(24), (REAL)H, fs, k == g_ws ? fgc : (fgc & 0x00FFFFFF) | 0xA0000000, StringAlignmentCenter);
                    g_panelHits.push_back({ RectF(bx, 0, (REAL)S(24), (REAL)H), 7, (HWND)(INT_PTR)k });
                }
            } else if (id == L"title") {
                pill(idx, x, w);
                if (fg) { wstring e = exeOf(fg); if (Bitmap* ic = loadIcon(e, S(20))) g->DrawImage(ic, x + S(8), (H - S(16)) / 2.f, (REAL)S(16), (REAL)S(16)); }
                text(g, appName(), x + S(30), 0, w - S(34), (REAL)H, fs, fgc);
                g_panelHits.push_back({ RectF(x, 0, w, (REAL)H), 5, fg });
            } else if (id == L"visualizer") {
                // music bars that move with the real sound level of your speakers
                static float lv[10] = {}; float peak = audioPeak();
                for (int k = 0; k < 10; k++) {
                    float target = peak > 0.002f ? std::min(1.f, peak * (0.55f + 0.9f * (float)((rand() % 100) / 100.0))) : 0.f;
                    lv[k] += (target - lv[k]) * 0.45f;
                    REAL bh = std::max((REAL)S(2), (REAL)(H * 0.6f) * lv[k]);
                    SolidBrush bb{ Color(fgc) }; g->FillRectangle(&bb, x + S(4) + k * S(5), H / 2.f + (REAL)(H * 0.3f) - bh, (REAL)S(3), bh);
                }
            } else if (id == L"nowplaying") {
                pill(idx, x, w); REAL tx = x + S(8);
                if (iniInt(L"npIcon", 1)) { NowPlay np = nowPlayingInfo(); RectF cr(x + S(8), (H - S(18)) / 2.f, (REAL)S(18), (REAL)S(18));
                    EnterCriticalSection(&g_smtcLock); bool drawn = false;
                    if (curCover(np)) { GraphicsPath cp; roundRect(cp, cr.X, cr.Y, cr.Width, cr.Height, (REAL)S(4)); g->SetClip(&cp); if (Bitmap* cb = coverScaled((int)cr.Width)) g->DrawImage(cb, cr.X, cr.Y); g->ResetClip(); drawn = true; }
                    LeaveCriticalSection(&g_smtcLock);
                    if (!drawn) { if (Bitmap* ic = loadIcon(np.exe, S(20))) g->DrawImage(ic, cr); }
                    tx += S(24); }
                text(g, nowPlaying(), tx, 0, x + w - tx - S(4), (REAL)H, fs, fgc);
                g_panelHits.push_back({ RectF(x, 0, w, (REAL)H), 8, nullptr });
            } else if (id == L"net") {
                text(g, L"\x2193 " + rateStr(g_netDown) + L" \x2191 " + rateStr(g_netUp), x + S(8), 0, w - S(8), (REAL)H, fs, fgc);
            } else if (id == L"volume") {
                bool mute = false; int v = volumePercent(&mute);
                pill(idx, x, w);
                glyph(g, mute || v == 0 ? 0xE74F : v < 34 ? 0xE993 : v < 67 ? 0xE994 : 0xE995, x + S(6), 0, (REAL)S(20), (REAL)H, (REAL)S(13), fgc);
                text(g, v < 0 ? L"--" : std::to_wstring(v) + L"%", x + S(30), 0, w - S(30), (REAL)H, fs, fgc);
                g_panelHits.push_back({ RectF(x, 0, w, (REAL)H), 6, nullptr });
            } else if (id == L"wifi") {
                pill(idx, x, w); glyph(g, 0xE701, x, 0, w, (REAL)H, (REAL)S(13), fgc); g_panelHits.push_back({ RectF(x, 0, w, (REAL)H), 3, nullptr });
            } else if (id == L"battery") {
                SYSTEM_POWER_STATUS ps{}; GetSystemPowerStatus(&ps);
                pill(idx, x, w);
                glyph(g, ps.ACLineStatus == 1 ? 0xE83E : 0xE83F, x + S(6), 0, (REAL)S(20), (REAL)H, (REAL)S(13), fgc);
                text(g, std::to_wstring(ps.BatteryLifePercent) + L"%", x + S(30), 0, w - S(30), (REAL)H, fs, fgc);
                g_panelHits.push_back({ RectF(x, 0, w, (REAL)H), 3, nullptr });
            }
        };
        auto L = split(g_cfg.zoneL), C = split(g_cfg.zoneC), Rz = split(g_cfg.zoneR);
        // lay out each zone; in "islands" style each zone sits in its own rounded island and items get "|" separators
        REAL gap = (REAL)S(isl ? 18 : 2);
        auto layout = [&](const vector<wstring>& ids, int align) {
            vector<std::pair<wstring, REAL>> items; REAL total = 0;
            for (auto& id : ids) { REAL w = width(id); if (w > 0) { items.push_back({ id, w }); total += w; } }
            if (items.empty()) return;
            total += gap * (items.size() - 1);
            REAL ipad = isl ? (REAL)S(10) : 0;
            REAL x0 = align == 0 ? pad + ipad : align == 1 ? (W - total) / 2 : (REAL)W - pad - ipad - total;
            if (isl) fillRound(g, 0xFF2A2A3A, x0 - ipad, (REAL)S(3), total + ipad * 2, (REAL)H - S(6), (REAL)S(9));
            REAL x = x0;
            for (size_t i = 0; i < items.size(); i++) {
                draw(items[i].first, x, items[i].second); x += items[i].second;
                if (i + 1 < items.size()) { if (isl) text(g, L"|", x, 0, gap, (REAL)H, fs, 0x80D4D0F0, StringAlignmentCenter); x += gap; }
            }
        };
        layout(L, 0); layout(C, 1); layout(Rz, 2);
        g_uiFace = g_cfg.font.empty() ? L"Segoe UI" : g_cfg.font.c_str();
    applyFontScale();
    } else {
        // KDE Plasma: launcher, task manager, tray, clock
        REAL bw = (REAL)H;
        if (g_panelHover == 0) { SolidBrush hb{ Color(0x26FFFFFF) }; g->FillRectangle(&hb, 0.f, 0.f, bw, (REAL)H); }
        distroMark(g, bw / 2, H / 2.f, (REAL)S(14));
        g_panelHits.push_back({ RectF(0, 0, bw, (REAL)H), 1, nullptr });
        REAL x = bw + S(4), maxX = (REAL)W - S(240) - (g_cfg.cpuWidget ? meterWidth() : 0);
        REAL tw = std::min((REAL)S(200), g_wins.empty() ? 0 : (maxX - x) / (REAL)g_wins.size());
        for (auto& w : g_wins) {
            if (x + tw > maxX + 1) break;
            int idx = (int)g_panelHits.size();
            bool on = w.h == fg && !IsIconic(w.h);
            if (on) { SolidBrush b{ Color(0x1AFFFFFF) }; g->FillRectangle(&b, x, 0.f, tw, (REAL)H); }
            if (g_panelHover == idx) { SolidBrush b{ Color(0x22FFFFFF) }; g->FillRectangle(&b, x, 0.f, tw, (REAL)H); }
            SolidBrush line{ Color(on ? T().accent : 0x00000000) }; g->FillRectangle(&line, x, (REAL)H - S(3), tw, (REAL)S(3));
            if (!on) { SolidBrush l2{ Color(0x55FFFFFF) }; g->FillRectangle(&l2, x + tw / 2 - S(8), (REAL)H - S(2), (REAL)S(16), (REAL)S(2)); }
            if (Bitmap* ic = loadIcon(w.exe, S(24))) g->DrawImage(ic, x + S(8), (H - S(22)) / 2.f, (REAL)S(22), (REAL)S(22));
            text(g, w.title, x + S(36), 0, tw - S(42), (REAL)H, (REAL)S(13), IsIconic(w.h) ? 0xAAFFFFFF : 0xFFFCFCFC);
            g_panelHits.push_back({ RectF(x, 0, tw, (REAL)H), 10, w.h });
            x += tw + S(2);
        }
        REAL cw = (REAL)S(92);
        drawStatus(g, (REAL)W - cw, (REAL)H, g_panelHover);
        int idx = (int)g_panelHits.size();
        if (g_panelHover == idx) { SolidBrush hb{ Color(0x22FFFFFF) }; g->FillRectangle(&hb, (REAL)W - cw, 0.f, cw, (REAL)H); }
        text(g, timeStr(nullptr), (REAL)W - cw, 0, cw, H / 2.f + S(4), (REAL)S(13), 0xFFFFFFFF, StringAlignmentCenter);
        text(g, dateStr(nullptr), (REAL)W - cw, H / 2.f - S(4), cw, H / 2.f, (REAL)S(11), 0xCCFFFFFF, StringAlignmentCenter);
        g_panelHits.push_back({ RectF((REAL)W - cw, 0, cw, (REAL)H), 2, nullptr });
    }
    delete g;
    for (auto& hh : g_panelHits) { hh.rc.X += m; hh.rc.Y += m; }
    g_panelS.present(g_panel, g_mon.left, T().vbar ? g_mon.top : T().barTop ? g_mon.top : g_mon.bottom - fullH);
}

// Caelestia-style vertical bar: launcher, windows as "workspace" pills, status, vertical clock, power
static void paintVBar() {
    int W = g_panelH, H = g_mon.bottom - g_mon.top;
    Graphics* g = g_panelS.begin(W, H);
    g_panelHits.clear();
    SolidBrush bg{ Color(T().bar) }; g->FillRectangle(&bg, 0, 0, W, H);
    ARGB acc = T().accent, on = 0xFF1D1B20;
    ARGB cont = (T().bar & 0x00FFFFFF) | 0xFF000000;
    // tonal container colour: accent mixed into the bar colour
    auto mix = [](ARGB a, ARGB b, float t) { auto ch = [&](int sh) { return (ARGB)(((a >> sh) & 255) * (1 - t) + ((b >> sh) & 255) * t) << sh; }; return 0xFF000000 | ch(16) | ch(8) | ch(0); };
    ARGB tonal = mix(cont, acc, 0.16f);
    REAL cx = W / 2.f, y = (REAL)S(10), cell = (REAL)W - S(12);
    // launcher button
    int idx = (int)g_panelHits.size();
    fillRound(g, g_panelHover == idx ? mix(cont, acc, 0.3f) : tonal, (REAL)S(6), y, cell, cell, cell / 2);
    text(g, T().mark, (REAL)S(6), y, cell, cell, (REAL)S(17), acc, StringAlignmentCenter, FontStyleBold);
    g_panelHits.push_back({ RectF((REAL)S(6), y, cell, cell), 1, nullptr }); y += cell + S(12);
    // open windows, Hyprland workspace style: a tonal track with an accent pill for the focused one
    HWND fg = rootFg();
    int n = std::min<int>((int)g_wins.size(), std::max(1, (H / 2 - (int)y) / S(38)));
    if (n > 0) {
        REAL trackH = n * (REAL)S(38) + S(6);
        fillRound(g, tonal, (REAL)S(6), y, cell, trackH, cell / 2);
        for (int i = 0; i < n; i++) {
            auto& w = g_wins[i]; REAL iy = y + S(3) + i * S(38);
            int hi = (int)g_panelHits.size();
            bool focused = w.h == fg && !IsIconic(w.h);
            if (focused) fillRound(g, acc, (REAL)S(9), iy, cell - S(6), (REAL)S(38), (cell - S(6)) / 2);
            else if (g_panelHover == hi) fillRound(g, 0x30FFFFFF, (REAL)S(9), iy, cell - S(6), (REAL)S(38), (cell - S(6)) / 2);
            if (Bitmap* ic = loadIcon(w.exe, S(24))) g->DrawImage(ic, cx - S(11), iy + S(8), (REAL)S(22), (REAL)S(22));
            g_panelHits.push_back({ RectF((REAL)S(6), iy, cell, (REAL)S(38)), 10, w.h });
        }
    }
    // bottom: status, clock, power
    REAL by = (REAL)H - S(10) - cell;
    idx = (int)g_panelHits.size();
    fillRound(g, g_panelHover == idx ? 0xFFF2B8B5 : mix(cont, 0xFFF2B8B5, 0.25f), (REAL)S(6), by, cell, cell, cell / 2);
    glyph(g, 0xE7E8, (REAL)S(6), by, cell, cell, (REAL)S(15), g_panelHover == idx ? on : 0xFFF2B8B5);
    g_panelHits.push_back({ RectF((REAL)S(6), by, cell, cell), 4, nullptr });
    by -= S(64) + S(8);
    idx = (int)g_panelHits.size();
    fillRound(g, g_panelHover == idx ? mix(cont, acc, 0.3f) : tonal, (REAL)S(6), by, cell, (REAL)S(64), cell / 2);
    SYSTEMTIME st; GetLocalTime(&st);
    wchar_t hh[4], mm[4]; swprintf(hh, 4, L"%02d", st.wHour); swprintf(mm, 4, L"%02d", st.wMinute);
    text(g, hh, (REAL)S(6), by + S(6), cell, (REAL)S(26), (REAL)S(16), acc, StringAlignmentCenter, FontStyleBold);
    text(g, mm, (REAL)S(6), by + S(32), cell, (REAL)S(26), (REAL)S(16), acc, StringAlignmentCenter, FontStyleBold);
    g_panelHits.push_back({ RectF((REAL)S(6), by, cell, (REAL)S(64)), 2, nullptr });
    SYSTEM_POWER_STATUS ps{}; GetSystemPowerStatus(&ps);
    bool battery = ps.BatteryFlag != 128 && ps.BatteryFlag != 255 && ps.BatteryLifePercent <= 100;
    REAL sh = (REAL)S(battery ? 110 : 76); by -= sh + S(8);
    idx = (int)g_panelHits.size();
    fillRound(g, g_panelHover == idx ? mix(cont, acc, 0.3f) : tonal, (REAL)S(6), by, cell, sh, cell / 2);
    REAL gy = by + S(6);
    glyph(g, 0xE701, (REAL)S(6), gy, cell, (REAL)S(30), (REAL)S(15), 0xFFE6E0E9); gy += S(32);
    glyph(g, 0xE767, (REAL)S(6), gy, cell, (REAL)S(30), (REAL)S(15), 0xFFE6E0E9); gy += S(32);
    if (battery) text(g, std::to_wstring(ps.BatteryLifePercent), (REAL)S(6), gy, cell, (REAL)S(30), (REAL)S(12), 0xFFE6E0E9, StringAlignmentCenter, FontStyleBold);
    g_panelHits.push_back({ RectF((REAL)S(6), by, cell, sh), 3, nullptr });
    if (g_cfg.cpuWidget) {
        MEMORYSTATUSEX ms{ sizeof ms }; GlobalMemoryStatusEx(&ms);
        by -= S(84);
        fillRound(g, tonal, (REAL)S(6), by, cell, (REAL)S(76), cell / 2);
        auto vmeter = [&](REAL x, double v) {
            fillRound(g, 0x40FFFFFF, x, by + S(10), (REAL)S(6), (REAL)S(56), (REAL)S(3));
            REAL hgt = (REAL)S(56) * (REAL)std::max(0.08, std::min(1.0, v / 100));
            fillRound(g, acc, x, by + S(10) + S(56) - hgt, (REAL)S(6), hgt, (REAL)S(3));
        };
        vmeter(cx - S(9), g_cpu); vmeter(cx + S(3), (double)ms.dwMemoryLoad);
    }
    delete g;
    g_panelS.present(g_panel, g_mon.left, g_mon.top);
}

// ------------------------------------------------------------------ dock
static Surface g_dockS;
static vector<DockItem> g_dockItems;
static int g_dockHover = -1;
static RECT g_dockRc;
static bool g_dockHidden = false;
static float g_dockSlide = 0, g_dockSlideFrom = 0; static DWORD g_dockSlideT0;   // 0 shown, 1 hidden (slid below the screen)
static HWND g_pvWnd; static Bitmap* logoBitmap();
// the "show apps" button: 0 rounded dots, 1 round dots, 2 four squares, 3 Windows flag, 4 Wintux penguin, 5 accent circle, 6 plus
static void drawGridIcon(Graphics* g, REAL x, REAL y, REAL cell, int style, bool hover) {
    ARGB acc = g_eff.accent | 0xFF000000; REAL cx = x + cell / 2, cy = y + cell / 2, u = cell / 44.f * S(1);
    if (hover) { SolidBrush hb{ Color(0x22FFFFFF) }; GraphicsPath hp; roundRect(hp, x + S(3), y + S(3), cell - S(6), cell - S(6), (REAL)S(10)); g->FillPath(&hb, &hp); }
    SolidBrush w{ Color(0xFFFFFFFF) };
    if (style == 2 || style == 3) {
        const ARGB fl[] = { 0xFFF25022, 0xFF7FBA00, 0xFF00A4EF, 0xFFFFB900 };
        REAL s = 10 * u, gp = 2.5f * u;
        for (int k = 0; k < 4; k++) { SolidBrush b{ Color(style == 3 ? fl[k] : 0xFFFFFFFF) }; GraphicsPath p; roundRect(p, cx - s - gp / 2 + (k % 2) * (s + gp), cy - s - gp / 2 + (k / 2) * (s + gp), s, s, style == 3 ? 1.f : 3 * u); g->FillPath(&b, &p); }
    } else if (style == 4) { if (Bitmap* lb = logoBitmap()) g->DrawImage(lb, cx - 15 * u, cy - 15 * u, 30 * u, 30 * u); }
    else if (style == 5) { SolidBrush b{ Color(acc) }; g->FillEllipse(&b, cx - 15 * u, cy - 15 * u, 30 * u, 30 * u);
        for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) { SolidBrush d{ Color(0xFF111111) }; g->FillEllipse(&d, cx - 7 * u + c * 6 * u - 1.6f * u, cy - 7 * u + r * 6 * u - 1.6f * u, 3.2f * u, 3.2f * u); } }
    else if (style == 6) { SolidBrush b{ Color(0x33FFFFFF) }; g->FillEllipse(&b, cx - 15 * u, cy - 15 * u, 30 * u, 30 * u);
        g->FillRectangle(&w, cx - 8 * u, cy - 1.3f * u, 16 * u, 2.6f * u); g->FillRectangle(&w, cx - 1.3f * u, cy - 8 * u, 2.6f * u, 16 * u); }
    else { REAL s = 7 * u, gap = 5 * u, ox = cx - (s * 3 + gap * 2) / 2, oy = cy - (s * 3 + gap * 2) / 2;
        for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) {
            if (style == 1) g->FillEllipse(&w, ox + c * (s + gap), oy + r * (s + gap), s, s);
            else { GraphicsPath p; roundRect(p, ox + c * (s + gap), oy + r * (s + gap), s, s, 2 * u); g->FillPath(&w, &p); } } }
}
static void pvHover(int item); static void hidePreview(); static void wallFadeBegin(); static void wallFadeEnd();
static const int GRID_IDX = 100000, NP_IDX = 100001;
static int g_dockTab;          // width of the song tab (glass + song style), 0 when hidden
struct NowPlay; static wstring nowPlaying();

static int dockCell() { return S((int)(54 * sizeF(g_cfg.dockSize))); }
static int dockThick() { return dockCell() + S(10); }
// ---- dock looks ("skins") for the bottom dock: classic macOS and Windows taskbars
// 0 Look default | 1 macOS Big Sur | 2 macOS Leopard (3D glass shelf) | 3 macOS Tiger (pinstripes) | 4 macOS Yosemite
// 5 Windows 7 Aero | 6 Windows XP Luna | 7 Windows 95 | 8 Windows 11
static RectF g_gridRc; static float g_magX = -1, g_magAmt = 0, g_magTarget = 0;
static int dockSkin() { return T().dock_ == DOCK_BOTTOM ? std::max(0, std::min(8, iniInt(L"dockSkin", 0))) : 0; }
static bool skinMac(int k) { return k >= 1 && k <= 4; }
static bool skinWin(int k) { return k >= 5; }
static bool skinMagnify() { int k = dockSkin(); return skinMac(k) && iniInt(L"dockMagnify", 1) != 0; }
static int skinBarH() { int k = dockSkin(); return k == 7 ? S(34) : k == 6 ? S(36) : S(44); }
static void bevel(Graphics* g, RectF r, bool sunken) {       // Windows 95 3D edge
    Pen w(Color(sunken ? 0xFF000000 : 0xFFFFFFFF), 1), d(Color(sunken ? 0xFFFFFFFF : 0xFF000000), 1), m(Color(0xFF808080), 1);
    g->DrawLine(&w, r.X, r.Y, r.X + r.Width - 1, r.Y); g->DrawLine(&w, r.X, r.Y, r.X, r.Y + r.Height - 1);
    g->DrawLine(&d, r.X, r.Y + r.Height - 1, r.X + r.Width - 1, r.Y + r.Height - 1); g->DrawLine(&d, r.X + r.Width - 1, r.Y, r.X + r.Width - 1, r.Y + r.Height - 1);
    if (!sunken) { g->DrawLine(&m, r.X + 1, r.Y + r.Height - 2, r.X + r.Width - 2, r.Y + r.Height - 2); g->DrawLine(&m, r.X + r.Width - 2, r.Y + 1, r.X + r.Width - 2, r.Y + r.Height - 2); }
}
static void winFlag(Graphics* g, REAL cx, REAL cy, REAL s, bool mono, ARGB monoC = 0xFFFFFFFF) {
    const ARGB fl[] = { 0xFFF25022, 0xFF7FBA00, 0xFF00A4EF, 0xFFFFB900 }; REAL q = s / 2 - s * 0.04f;
    for (int k = 0; k < 4; k++) { SolidBrush b{ Color(mono ? monoC : fl[k]) }; g->FillRectangle(&b, cx - s / 2 + (k % 2) * (s / 2 + s * 0.04f), cy - s / 2 + (k / 2) * (s / 2 + s * 0.04f), q, q); }
}
static wstring trayClock(bool date) {
    SYSTEMTIME st; GetLocalTime(&st); wchar_t t[32], d[32];
    GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, TIME_NOSECONDS, &st, nullptr, t, 32);
    if (!date) return t;
    GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, DATE_SHORTDATE, &st, nullptr, d, 32, nullptr);
    return wstring(t) + L"\n" + d;
}
// size of the dock window for a skin
static void skinGeometry(int count, int bottom) {
    int k = dockSkin(), cell = dockCell();
    if (skinWin(k)) { int h = skinBarH(); g_dockRc = { g_mon.left, bottom - h, g_mon.right, bottom }; return; }
    int n = count + 1, base = n * cell + S(40), magH = skinMagnify() ? (int)(cell * 0.75f) : 0;
    int w = base + (skinMagnify() ? cell * 2 : 0), h = cell + S(18) + magH + (k == 2 ? S(10) : 0);
    int x = g_mon.left + (g_mon.right - g_mon.left - w) / 2, b = bottom - (k == 2 ? 0 : S(6));
    g_dockRc = { x, b - h, x + w, b };
}
static void paintDockSkin(Graphics* g, int W, int H) {
    int k = dockSkin(), cell = dockCell(); HWND fg = rootFg(); ARGB acc = T().accent | 0xFF000000;
    int pinnedCount = 0; for (auto& d : g_dockItems) if (d.pinned) pinnedCount++;
    int n = (int)g_dockItems.size();
    if (skinMac(k)) {
        // icon sizes: macOS magnification, a smooth bump around the mouse
        REAL gap = (REAL)S(4), sepW = (pinnedCount < n && pinnedCount > 0) ? (REAL)S(14) : 0;
        vector<REAL> base(n + 1), sc(n + 1, 1.f);
        REAL bw = (n + 1) * cell + n * gap + sepW, bx = (W - bw) / 2, px = bx;
        for (int i = 0; i <= n; i++) { if (i == pinnedCount && sepW > 0) px += sepW; base[i] = px + cell / 2.f; px += cell + gap; }
        if (skinMagnify() && g_magAmt > 0.001f && g_magX >= 0) for (int i = 0; i <= n; i++) {
            REAL d = (g_magX - base[i]) / (cell * 1.25f); sc[i] = 1 + 0.65f * g_magAmt * expf(-d * d); }
        REAL tw = sepW + n * gap; for (int i = 0; i <= n; i++) tw += cell * sc[i];
        REAL x0 = (W - tw) / 2;
        // keep the icon under the mouse under the mouse (like macOS), not the whole row centered
        if (skinMagnify() && g_magAmt > 0.001f && g_magX >= 0) {
            REAL shift = 0, acc2 = (W - bw) / 2, accM = x0;
            for (int i = 0; i <= n; i++) { if (i == pinnedCount && sepW > 0) { acc2 += sepW; accM += sepW; }
                REAL c0 = acc2 + cell / 2.f, c1 = accM + cell * sc[i] / 2;
                if (fabsf(g_magX - c0) <= (cell + gap) / 2) { shift = (g_magX - c0) * (1 - sc[i]) * 0.5f + (c0 - c1) * 0.0f; }
                acc2 += cell + gap; accM += cell * sc[i] + gap; }
            x0 += shift;
        }
        REAL iconBottom = (REAL)H - S(k == 2 ? 20 : 10), shelfTop = iconBottom - cell - S(8);
        REAL L = x0 - S(10), R = x0 + tw + S(10);
        if (k == 1) {          // Big Sur: dark frosted rounded slab
            GraphicsPath p; roundRect(p, L, shelfTop, R - L, (REAL)H - shelfTop - 1, (REAL)S(18));
            LinearGradientBrush lg(PointF(0, shelfTop), PointF(0, (REAL)H), Color(0x7A3A3A40), Color(0x8C26262A)); g->FillPath(&lg, &p);
            Pen rim(Color(0x55FFFFFF), 1.f); g->DrawPath(&rim, &p);
        } else if (k == 2) {   // Leopard: glass shelf in perspective
            REAL st = (REAL)H - S(28);
            PointF pts[4] = { PointF(L + S(14), st), PointF(R - S(14), st), PointF(R + S(16), (REAL)H - S(6)), PointF(L - S(16), (REAL)H - S(6)) };
            GraphicsPath p; p.AddPolygon(pts, 4);
            LinearGradientBrush lg(PointF(0, st), PointF(0, (REAL)H), Color(0xC8F4F6FA), Color(0x8CB8C0CC)); g->FillPath(&lg, &p);
            Pen top(Color(0xFFFFFFFF), 1.5f); g->DrawLine(&top, pts[0], pts[1]);
            SolidBrush front{ Color(0xB0606872) }; g->FillRectangle(&front, L - S(16), (REAL)H - S(6), R - L + S(32), (REAL)S(4));
            Pen edge(Color(0x60FFFFFF), 1.f); g->DrawPolygon(&edge, pts, 4);
        } else if (k == 3) {   // Tiger: white translucent with pinstripes
            GraphicsPath p; roundRect(p, L, shelfTop, R - L, (REAL)H - shelfTop - 1, (REAL)S(8));
            SolidBrush b{ Color(0xB4EEEEF0) }; g->FillPath(&b, &p);
            Region rg(&p); g->SetClip(&rg); Pen ps(Color(0x14000000), 1.f);
            for (REAL y = shelfTop; y < H; y += 2) g->DrawLine(&ps, L, y, R, y);
            g->ResetClip(); Pen rim(Color(0xB0FFFFFF), 1.2f); g->DrawPath(&rim, &p);
        } else {               // Yosemite: flat light translucent
            GraphicsPath p; roundRect(p, L, shelfTop, R - L, (REAL)H - shelfTop - 1, (REAL)S(6));
            SolidBrush b{ Color(0x9AE6E6EA) }; g->FillPath(&b, &p); Pen rim(Color(0x80FFFFFF), 1.f); g->DrawPath(&rim, &p);
        }
        REAL x = x0;
        for (int i = 0; i <= n; i++) {
            if (i == pinnedCount && sepW > 0) {
                Pen sp(Color(k == 1 ? 0x50FFFFFF : 0x60000000), 1.f);
                if (k == 2) { Pen sp2(Color(0x90FFFFFF), 1.f); g->DrawLine(&sp2, x + sepW / 2, iconBottom - cell * 0.6f, x + sepW / 2, (REAL)H - S(8)); }
                else g->DrawLine(&sp, x + sepW / 2, shelfTop + S(8), x + sepW / 2, (REAL)H - S(8));
                x += sepW;
            }
            REAL sz = cell * sc[i], isz = sz * 0.86f; RectF rc(x, iconBottom - sz, sz, sz);
            bool hv = (i < n ? g_dockHover == i : g_dockHover == GRID_IDX);
            if (i < n) {
                DockItem& d = g_dockItems[i]; d.rc = rc;
                Bitmap* ic = loadIcon(d.icon, S(64));
                if (ic) {
                    g->SetInterpolationMode(InterpolationModeHighQualityBicubic);
                    g->DrawImage(ic, rc.X + (sz - isz) / 2, rc.Y + (sz - isz) / 2, isz, isz);
                    if (k == 2) {   // reflection on the glass shelf
                        ColorMatrix cm = { 1,0,0,0,0, 0,1,0,0,0, 0,0,1,0,0, 0,0,0,0.22f,0, 0,0,0,0,1 }; ImageAttributes ia; ia.SetColorMatrix(&cm);
                        RectF rr(rc.X + (sz - isz) / 2, rc.Y + (sz - isz) / 2 + isz, isz, isz * 0.45f);
                        g->DrawImage(ic, rr, 0, (REAL)ic->GetHeight(), (REAL)ic->GetWidth(), -(REAL)ic->GetHeight() * 0.45f, UnitPixel, &ia);
                    }
                } else fillRound(g, acc, rc.X + (sz - isz) / 2, rc.Y + (sz - isz) / 2, isz, isz, isz * 0.22f);
                if (hv && !skinMagnify()) fillRound(g, 0x22FFFFFF, rc.X, rc.Y, rc.Width, rc.Height, (REAL)S(10));
                if (!d.wins.empty()) {
                    REAL cx = rc.X + sz / 2, dy = (REAL)H - S(k == 2 ? 10 : 5);
                    if (k == 2) { GraphicsPath gp; gp.AddEllipse(cx - S(7), dy - S(5), (REAL)S(14), (REAL)S(10)); PathGradientBrush pg(&gp);
                        pg.SetCenterColor(Color(0xFFBFE9FF)); Color tr(0x0060C8FF); int c1 = 1; pg.SetSurroundColors(&tr, &c1); g->FillPath(&pg, &gp); }
                    else if (k == 3) { PointF t[3] = { PointF(cx - S(4), dy + S(3)), PointF(cx + S(4), dy + S(3)), PointF(cx, dy - S(3)) }; SolidBrush tb{ Color(0xFF202020) }; g->FillPolygon(&tb, t, 3); }
                    else { SolidBrush db{ Color(k == 1 ? 0xDDFFFFFF : 0xFF333338) }; g->FillEllipse(&db, cx - S(2), dy - S(2), (REAL)S(4), (REAL)S(4)); }
                }
            } else { g_gridRc = rc; drawGridIcon(g, rc.X, rc.Y, sz, iniInt(L"gridStyle", 0), hv && !skinMagnify()); }
            x += sz + gap;
        }
        return;
    }
    // ---------------- Windows taskbars (full width, Start button on the left, clock on the right)
    REAL Hf = (REAL)H; int iconSz = k == 7 ? S(16) : S(24);
    if (k == 5) { LinearGradientBrush lg(PointF(0, 0), PointF(0, Hf), Color(0xD8263A50), Color(0xF0101820)); g->FillRectangle(&lg, 0.f, 0.f, (REAL)W, Hf);
        Pen hl(Color(0x70FFFFFF), 1.f); g->DrawLine(&hl, 0.f, 0.5f, (REAL)W, 0.5f); SolidBrush sh{ Color(0x18FFFFFF) }; g->FillRectangle(&sh, 0.f, 1.f, (REAL)W, Hf * 0.45f); }
    else if (k == 6) { LinearGradientBrush lg(PointF(0, 0), PointF(0, Hf), Color(0xFF3A80F3), Color(0xFF1F4FC4)); g->FillRectangle(&lg, 0.f, 0.f, (REAL)W, Hf);
        Pen hl(Color(0xFF6CA8FF), 1.f); g->DrawLine(&hl, 0.f, 0.5f, (REAL)W, 0.5f); }
    else if (k == 7) { SolidBrush b{ Color(0xFFC0C0C0) }; g->FillRectangle(&b, 0.f, 0.f, (REAL)W, Hf); Pen w(Color(0xFFFFFFFF), 1.f); g->DrawLine(&w, 0.f, 1.f, (REAL)W, 1.f); }
    else { SolidBrush b{ Color(0xEE1F1F22) }; g->FillRectangle(&b, 0.f, 0.f, (REAL)W, Hf); Pen hl(Color(0x22FFFFFF), 1.f); g->DrawLine(&hl, 0.f, 0.5f, (REAL)W, 0.5f); }
    // tray clock
    REAL trayW = (REAL)(k == 7 ? S(70) : k == 6 ? S(96) : S(90));
    RectF tray((REAL)W - trayW, 0, trayW, Hf);
    if (k == 6) { LinearGradientBrush tb(PointF(tray.X, 0), PointF(tray.X, Hf), Color(0xFF16A2F5), Color(0xFF0E7FDB)); g->FillRectangle(&tb, tray); Pen e(Color(0xFF0A5CC0), 1.f); g->DrawLine(&e, tray.X, 0.f, tray.X, Hf); }
    if (k == 7) { RectF t(tray.X + S(2), (REAL)S(4), trayW - S(6), Hf - S(8)); bevel(g, t, true); text(g, trayClock(false), t.X, t.Y, t.Width, t.Height, (REAL)S(11), 0xFF000000, StringAlignmentCenter); }
    else { StringFormat sf; sf.SetAlignment(StringAlignmentCenter); sf.SetLineAlignment(StringAlignmentCenter); FontFamily ff(L"Segoe UI"); Font f(&ff, (REAL)S(11), FontStyleRegular, UnitPixel); SolidBrush tb{ Color(0xFFFFFFFF) };
        g->DrawString(trayClock(k != 6).c_str(), -1, &f, tray, &sf, &tb); }
    // Start button
    REAL x = 0; RectF sr;
    bool shv = g_dockHover == GRID_IDX;
    if (k == 5) { REAL r = Hf * 0.46f; sr = RectF(S(6), Hf / 2 - r, r * 2, r * 2);
        GraphicsPath op; op.AddEllipse(sr); PathGradientBrush pg(&op); pg.SetCenterPoint(PointF(sr.X + r, sr.Y + r * 1.3f));
        pg.SetCenterColor(Color(shv ? 0xFF7FD0FF : 0xFF3FA6F0)); Color sc0(0xFF0B3C82); int c1 = 1; pg.SetSurroundColors(&sc0, &c1); g->FillPath(&pg, &op);
        SolidBrush gl{ Color(0x55FFFFFF) }; g->FillEllipse(&gl, sr.X + r * 0.25f, sr.Y + r * 0.12f, r * 1.5f, r * 0.8f);
        winFlag(g, sr.X + r, sr.Y + r, r * 0.9f, false); x = sr.X + sr.Width + S(10); }
    else if (k == 6) { sr = RectF(0, 0, (REAL)S(100), Hf);
        GraphicsPath sp; sp.AddLine(0.f, 0.f, sr.Width - S(14), 0.f); sp.AddArc(sr.Width - S(28), 0.f, (REAL)S(28), Hf, 270, 180); sp.AddLine(sr.Width - S(14), Hf, 0.f, Hf); sp.CloseFigure();
        LinearGradientBrush lg(PointF(0, 0), PointF(0, Hf), Color(shv ? 0xFF5CC25C : 0xFF3FAA3F), Color(0xFF2A7F2A)); g->FillPath(&lg, &sp);
        winFlag(g, (REAL)S(20), Hf / 2, (REAL)S(18), false);
        FontFamily ff(L"Trebuchet MS"); Font f(&ff, (REAL)S(17), FontStyleBoldItalic, UnitPixel); SolidBrush wb{ Color(0xFFFFFFFF) };
        g->DrawString(L"start", -1, &f, PointF((REAL)S(34), Hf / 2 - S(12)), &wb); x = sr.Width + S(8); }
    else if (k == 7) { sr = RectF((REAL)S(2), (REAL)S(3), (REAL)S(58), Hf - S(6)); SolidBrush b{ Color(0xFFC0C0C0) }; g->FillRectangle(&b, sr); bevel(g, sr, shv);
        winFlag(g, sr.X + S(12), sr.Y + sr.Height / 2, (REAL)S(13), false);
        text(g, L"Start", sr.X + S(20), sr.Y, sr.Width - S(22), sr.Height, (REAL)S(12), 0xFF000000, StringAlignmentNear, FontStyleBold); x = sr.X + sr.Width + S(6); }
    // Windows 11 centers everything; the others go left to right
    REAL slot = (REAL)(k == 7 ? S(150) : k == 6 ? S(150) : k == 5 ? S(54) : S(44));
    if (k == 8) { REAL total = (n + 1) * slot; x = (W - total) / 2; sr = RectF(x, (REAL)S(4), slot, Hf - S(8));
        if (shv) fillRound(g, 0x18FFFFFF, sr.X, sr.Y, sr.Width, sr.Height, (REAL)S(5)); winFlag(g, sr.X + slot / 2, Hf / 2, (REAL)S(20), false, 0); 
        { const ARGB bl = 0xFF4CC2FF; winFlag(g, sr.X + slot / 2, Hf / 2, (REAL)S(20), true, bl); } x += slot; }
    g_gridRc = sr;
    for (int i = 0; i < n; i++) {
        DockItem& d = g_dockItems[i];
        bool focused = false; for (HWND hh : d.wins) if (hh == fg) focused = true;
        bool hv = g_dockHover == i, run = !d.wins.empty();
        RectF rc(x, (REAL)S(3), slot - S(3), Hf - S(6));
        if (k == 5) { if (run || hv) { GraphicsPath bp; roundRect(bp, rc.X, rc.Y, rc.Width, rc.Height, (REAL)S(4));
                LinearGradientBrush lg(PointF(0, rc.Y), PointF(0, rc.Y + rc.Height), Color(focused ? 0x60FFFFFF : hv ? 0x48FFFFFF : 0x26FFFFFF), Color(0x10FFFFFF)); g->FillPath(&lg, &bp);
                Pen bpen(Color(0x70FFFFFF), 1.f); g->DrawPath(&bpen, &bp);
                if (hv) { GraphicsPath gp; gp.AddEllipse(rc.X, rc.Y + rc.Height * 0.4f, rc.Width, rc.Height); PathGradientBrush pg(&gp); pg.SetCenterColor(Color((acc & 0x00FFFFFF) | 0x90000000)); Color t0(0); int c1 = 1; pg.SetSurroundColors(&t0, &c1); g->FillPath(&pg, &gp); } } }
        else if (k == 6) { if (run) { GraphicsPath bp; roundRect(bp, rc.X, rc.Y + S(1), rc.Width, rc.Height - S(2), (REAL)S(3));
                SolidBrush b{ Color(focused ? 0xFF1E52B7 : hv ? 0xFF5394F7 : 0xFF3C81F3) }; g->FillPath(&b, &bp); Pen bpen(Color(0x4D000000), 1.f); g->DrawPath(&bpen, &bp); }
            else if (hv) fillRound(g, 0x30FFFFFF, rc.X, rc.Y, rc.Width, rc.Height, (REAL)S(3)); }
        else if (k == 7) { if (run) { SolidBrush b{ Color(focused ? 0xFFE0E0E0 : 0xFFC0C0C0) }; g->FillRectangle(&b, rc); bevel(g, rc, focused); }
            else if (hv) bevel(g, rc, false); }
        else { if (hv || focused) fillRound(g, hv ? 0x1EFFFFFF : 0x12FFFFFF, rc.X, rc.Y, rc.Width, rc.Height, (REAL)S(5));
            if (run) fillRound(g, focused ? acc : 0xFF9A9A9A, rc.X + rc.Width / 2 - (focused ? S(8) : S(3)), rc.Y + rc.Height - S(3), (REAL)(focused ? S(16) : S(6)), (REAL)S(3), (REAL)S(1.5)); }
        bool labels = k == 6 || k == 7;
        REAL ix = labels ? rc.X + S(6) : rc.X + (rc.Width - iconSz) / 2, iy = rc.Y + (rc.Height - iconSz) / 2;
        if (Bitmap* ic = loadIcon(d.icon, S(32))) { g->SetInterpolationMode(InterpolationModeHighQualityBicubic); g->DrawImage(ic, ix, iy, (REAL)iconSz, (REAL)iconSz); }
        if (labels) {
            wstring t = d.name; if (run) { wchar_t buf[200]; GetWindowTextW(d.wins.front(), buf, 200); if (buf[0]) t = buf; }
            text(g, t, ix + iconSz + S(5), rc.Y, rc.Width - iconSz - S(14), rc.Height, (REAL)S(k == 7 ? 11 : 12), k == 7 ? 0xFF000000 : 0xFFFFFFFF, StringAlignmentNear, k == 7 && focused ? FontStyleBold : FontStyleRegular);
        }
        d.rc = rc; x += slot;
    }
}
static void dockGeometry(int count) {
    int cell = dockCell(), pad = S(8);
    int top = g_mon.top + (T().barTop && !T().vbar ? g_panelH : 0), bottom = g_mon.bottom - (T().barTop || T().vbar ? 0 : g_panelH);
    int lx = g_mon.left + (T().vbar ? g_panelH : 0);
    if (T().dock_ == DOCK_LEFT) g_dockRc = { lx, top, lx + dockThick(), bottom };
    else if (T().dock_ == DOCK_RIGHT) g_dockRc = { g_mon.right - dockThick(), top, g_mon.right, bottom };
    else if (dockSkin()) { g_dockTab = 0; skinGeometry(count, bottom); }
    else {
        g_dockTab = 0;
        if (g_cfg.dockStyle == 6) g_dockTab = S(230);
        int w = pad * 2 + cell * (count + 1) + S(10) + g_dockTab, h = cell + S(14);
        int x = g_mon.left + (g_mon.right - g_mon.left - w) / 2;
        g_dockRc = { x, bottom - h - S(8), x + w, bottom - S(8) };
    }
}
static void presentDock() {
    if (T().dock_ == DOCK_BOTTOM && g_dockSlide > 0)
        g_dockS.present(g_dock, g_dockRc.left, g_dockRc.top + (int)(g_dockSlide * (g_mon.bottom - g_dockRc.top + S(4))), (BYTE)(255 * (1 - g_dockSlide * 0.7f)));
    else g_dockS.present(g_dock, g_dockRc.left, g_dockRc.top);
}
static void paintDock() {
    if (!g_dock) return;
    dockGeometry((int)g_dockItems.size());
    int W = g_dockRc.right - g_dockRc.left, H = g_dockRc.bottom - g_dockRc.top;
    Graphics* g = g_dockS.begin(W, H);
    bool left = vertDock(); bool onRight = T().dock_ == DOCK_RIGHT;
    if (dockSkin()) { paintDockSkin(g, W, H); delete g; presentDock(); return; }
    // ---- dock styles; the music ones react to the real sound level of your speakers
    int ds = g_cfg.dockStyle;
    float peak = (ds >= 1 && ds <= 4) || ds == 6 ? audioPeak() : 0.f;
    static float sm = 0; sm += (peak - sm) * 0.35f;
    ARGB acc = T().accent;
    auto withA = [](ARGB c, int a) { return (c & 0x00FFFFFF) | ((ARGB)std::max(0, std::min(255, a)) << 24); };
    REAL R0 = left ? 0 : (REAL)S(22);
    GraphicsPath shape; roundRect(shape, 0.5f, 0.5f, (REAL)W - 1, (REAL)H - 1, R0);
    if (ds == 6) {      // frosted glass: light tint, top shine and a bright rim (Windows blurs what's behind)
        LinearGradientBrush lg(PointF(0, 0), PointF(0, (REAL)H), Color(0x46FFFFFF), Color(0x1EFFFFFF)); g->FillPath(&lg, &shape);
        SolidBrush dim{ Color(0x30101018) }; g->FillPath(&dim, &shape);
        Pen rim(Color(0x70FFFFFF), 1.2f); g->DrawPath(&rim, &shape);
        GraphicsPath shine; roundRect(shine, (REAL)S(6), 1.5f, (REAL)W - S(12), (REAL)H * 0.45f, R0 * 0.8f);
        LinearGradientBrush sb(PointF(0, 0), PointF(0, (REAL)H * 0.45f), Color(0x26FFFFFF), Color(0x00FFFFFF)); g->FillPath(&sb, &shine);
    } else if (ds != 5) {
        ARGB bg = T().dock;
        if (ds == 4) bg = withA(T().dock, (int)((bg >> 24) * (0.75f + 0.25f * sm)));
        SolidBrush b{ Color(bg) }; g->FillPath(&b, &shape);
        if (ds == 4) {   // bass pulse: accent glow that breathes with the music
            for (int k = 0; k < 4; k++) { Pen gp(Color(withA(acc, (int)(40 + 160 * sm) / (k + 1))), (REAL)S(2 + k * 2)); g->DrawPath(&gp, &shape); }
        } else { Pen pen(Color(0x30FFFFFF), 1); g->DrawPath(&pen, &shape); }
    }
    Region clip(&shape); g->SetClip(&clip);
    REAL L = (REAL)(left ? H : W), Sd = (REAL)(left ? W : H);     // long side / short side
    auto rect = [&](REAL along, REAL across, REAL len, REAL thick, ARGB c) {   // draws in dock coordinates, rotated for vertical docks
        SolidBrush br{ Color(c) };
        if (left) g->FillRectangle(&br, across, along, thick, len); else g->FillRectangle(&br, along, Sd - across - thick, len, thick);
    };
    if (ds == 1) {      // music bars behind the icons
        static float lv[48] = {}; int n = std::min(48, (int)(L / S(9)));
        for (int i = 0; i < n; i++) {
            float t = sm > 0.004f ? std::min(1.f, sm * (0.4f + 1.2f * (float)((rand() % 100) / 100.0)) * (1.2f - fabsf(i - n / 2.f) / n)) : 0.03f;
            lv[i] += (t - lv[i]) * 0.5f;
            REAL h = std::max((REAL)S(2), Sd * 0.55f * lv[i]);
            rect(S(4) + i * (L - S(8)) / n, 0, (L - S(8)) / n - S(2), h, withA(acc, 35 + (int)(80 * lv[i])));
        }
    } else if (ds == 2) {   // neon wave across the dock
        static float ph = 0; ph += 0.18f;
        for (int layer = 3; layer >= 0; layer--) {
            GraphicsPath wave; PointF prev;
            for (int i = 0; i <= 64; i++) {
                REAL a = i * L / 64, amp = Sd * (0.06f + 0.32f * sm) * (0.6f + 0.4f * sinf(i * 0.21f + ph * 0.7f));
                REAL v = Sd / 2 + amp * sinf(i * 0.35f + ph);
                PointF pt = left ? PointF(v, a) : PointF(a, v);
                if (i) wave.AddLine(prev, pt); prev = pt;
            }
            Pen pn(Color(withA(layer ? acc : 0xFFFFFFFF, layer ? 50 / layer : 220)), (REAL)S(layer ? 2 + layer * 3 : 2)); g->DrawPath(&pn, &wave);
        }
    } else if (ds == 3) {   // VU peaks: LED segments with peak hold, green -> yellow -> red
        static float hold[48] = {}, lv[48] = {}; int n = std::min(48, (int)(L / S(10))), segs = 8;
        for (int i = 0; i < n; i++) {
            float t = sm > 0.004f ? std::min(1.f, sm * (0.5f + (float)((rand() % 100) / 100.0))) : 0.f;
            lv[i] += (t - lv[i]) * 0.55f; hold[i] = std::max(hold[i] - 0.02f, lv[i]);
            int on = (int)(lv[i] * segs + 0.5f), pk = (int)(hold[i] * segs);
            for (int k = 0; k < segs; k++) {
                ARGB c = k < segs * 0.6 ? 0xFF3FD66B : k < segs * 0.85 ? 0xFFF5C542 : 0xFFE5484D;
                int a = k < on ? 200 : k == pk && pk > 0 ? 230 : 22;
                rect(S(5) + i * (L - S(10)) / n, S(3) + k * (Sd * 0.42f / segs), (L - S(10)) / n - S(2), Sd * 0.42f / segs - S(1), withA(c, a));
            }
        }
    }
    if (ds == 6) {      // thin music line along the bottom edge
        static float lv[64] = {}; int n = std::min(64, (int)(L / S(7)));
        for (int i = 0; i < n; i++) {
            float t = sm > 0.004f ? std::min(1.f, sm * (0.4f + 1.2f * (float)((rand() % 100) / 100.0))) : 0.f;
            lv[i] += (t - lv[i]) * 0.5f;
            rect(S(10) + i * (L - S(20)) / n, S(2), (L - S(20)) / n - S(2), std::max((REAL)S(1), (REAL)S(7) * lv[i]), withA(acc, 110 + (int)(140 * lv[i])));
        }
    }
    g->ResetClip();
    HWND fg = rootFg();
    int cell = dockCell(); REAL icon = cell * 0.78f;
    REAL pos = (REAL)S(left ? 6 : 8); REAL vx = (REAL)(dockThick() - cell) / 2;
    if (g_dockTab && !left) {          // song tab: cover, title, artist; click for the controls card
        RectF tr(pos, (REAL)S(7), (REAL)g_dockTab - S(10), (REAL)cell);
        fillRound(g, g_dockHover == NP_IDX ? 0x34FFFFFF : 0x1CFFFFFF, tr.X, tr.Y, tr.Width, tr.Height, (REAL)S(12));
        NowPlay np = nowPlayingInfo(); REAL cs = tr.Height - S(10);
        RectF cr(tr.X + S(5), tr.Y + S(5), cs, cs);
        EnterCriticalSection(&g_smtcLock); bool drawn = false;
        if (curCover(np) && !np.song.empty()) { GraphicsPath cp; roundRect(cp, cr.X, cr.Y, cs, cs, (REAL)S(8)); g->SetClip(&cp); if (Bitmap* cb = coverScaled((int)cs)) g->DrawImage(cb, cr.X, cr.Y); g->ResetClip(); drawn = true; }
        LeaveCriticalSection(&g_smtcLock);
        if (!drawn) { fillRound(g, withA(acc, 200), cr.X, cr.Y, cs, cs, (REAL)S(8)); glyph(g, 0xE8D6, cr.X, cr.Y, cs, cs, (REAL)S(16), 0xFFFFFFFF); }
        REAL tx = cr.X + cs + S(8), tw = tr.X + tr.Width - tx - S(6);
        text(g, np.song.empty() ? L"Not playing" : (np.paused ? L"\x23F8 " : L"") + np.song, tx, tr.Y + S(6), tw, tr.Height / 2 - S(4), (REAL)S(12), 0xFFFFFFFF, StringAlignmentNear, FontStyleBold);
        text(g, np.song.empty() ? L"Play something" : np.artist, tx, tr.Y + tr.Height / 2, tw, tr.Height / 2 - S(6), (REAL)S(11), 0xBBFFFFFF);
        pos += g_dockTab;
    }
    auto drawItem = [&](int i, DockItem* d, REAL x, REAL y) {
        RectF rc(x, y, (REAL)cell, (REAL)cell);
        if (g_dockHover == i) fillRound(g, 0x30FFFFFF, rc.X + S(2), rc.Y + S(2), rc.Width - S(4), rc.Height - S(4), (REAL)S(12));
        if (d) {
            bool focused = false; for (HWND h : d->wins) if (h == fg) focused = true;
            if (focused) fillRound(g, 0x22FFFFFF, rc.X + S(2), rc.Y + S(2), rc.Width - S(4), rc.Height - S(4), (REAL)S(12));
            if (Bitmap* ic = loadIcon(d->icon, S(48))) g->DrawImage(ic, x + (cell - icon) / 2, y + (cell - icon) / 2, icon, icon);
            else fillRound(g, T().accent, x + (cell - icon) / 2, y + (cell - icon) / 2, icon, icon, (REAL)S(10));
            SolidBrush dot{ Color(left ? T().accent : 0xFFFFFFFF) };
            int n = std::min<int>((int)d->wins.size(), 3);
            for (int k = 0; k < n; k++) {
                REAL off = (k - (n - 1) / 2.f) * S(7);
                if (left) g->FillEllipse(&dot, onRight ? (REAL)W - S(6) : (REAL)S(1), y + cell / 2.f - S(2.5) + off, (REAL)S(5), (REAL)S(5));
                else g->FillEllipse(&dot, x + cell / 2.f - S(2.5) + off, y + cell - S(2), (REAL)S(5), (REAL)S(5));
            }
            d->rc = rc;
        } else drawGridIcon(g, x, y, (REAL)cell, iniInt(L"gridStyle", 0), g_dockHover == GRID_IDX);
    };
    int pinnedCount = 0; for (auto& d : g_dockItems) if (d.pinned) pinnedCount++;
    for (size_t i = 0; i < g_dockItems.size(); i++) {
        if ((int)i == pinnedCount && pinnedCount < (int)g_dockItems.size() && !left) {
            SolidBrush sep{ Color(0x40FFFFFF) }; g->FillRectangle(&sep, pos + S(2), (REAL)S(16), (REAL)S(1), (REAL)H - S(32)); pos += S(5);
        }
        if (left) { drawItem((int)i, &g_dockItems[i], vx, pos); pos += cell + S(2); }
        else { drawItem((int)i, &g_dockItems[i], pos, (REAL)S(7)); pos += cell; }
    }
    if (left) drawItem(GRID_IDX, nullptr, vx, (REAL)H - cell - S(8));
    else { SolidBrush sep{ Color(0x40FFFFFF) }; g->FillRectangle(&sep, pos + S(4), (REAL)S(16), (REAL)S(1), (REAL)H - S(32)); drawItem(GRID_IDX, nullptr, pos + S(10), (REAL)S(7)); }
    g_gridRc = RectF(0, 0, 0, 0);
    delete g;
    presentDock();
}
static int dockHit(int x, int y) {
    int cell = dockCell();
    bool left = vertDock();
    int H = g_dockRc.bottom - g_dockRc.top, W = g_dockRc.right - g_dockRc.left;
    if (dockSkin()) { if (g_gridRc.Contains((REAL)x, (REAL)y)) return GRID_IDX;
        for (size_t i = 0; i < g_dockItems.size(); i++) if (g_dockItems[i].rc.Contains((REAL)x, (REAL)y)) return (int)i;
        return -1; }
    if (left ? (y >= H - cell - S(8)) : (x >= W - cell - S(10))) return GRID_IDX;
    if (g_dockTab && !left && x >= S(8) && x < S(8) + g_dockTab) return NP_IDX;
    for (size_t i = 0; i < g_dockItems.size(); i++) if (g_dockItems[i].rc.Contains((REAL)x, (REAL)y)) return (int)i;
    return -1;
}

// ------------------------------------------------------------------ fast file search (Alt+Space)
// In-memory index of your own folders, built in the background. No admin rights, Windows Search is left alone.
struct FileEntry { wstring path, lname; bool dir; };
static vector<FileEntry> g_files;
static SRWLOCK g_filesLock = SRWLOCK_INIT;
static volatile LONG g_indexing = 0;
static void indexDir(const wstring& dir, vector<FileEntry>& out, int depth) {
    if (depth > 12 || out.size() > 400000) return;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileExW((dir + L"\\*").c_str(), FindExInfoBasic, &fd, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        const wchar_t* n = fd.cFileName;
        if (!wcscmp(n, L".") || !wcscmp(n, L"..") || !wcscmp(n, L".git")) continue;
        if (fd.dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM | FILE_ATTRIBUTE_REPARSE_POINT)) continue;
        wstring ln = n; for (auto& c : ln) c = (wchar_t)towlower(c);
        bool isDir = fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY;
        if (isDir && (ln == L"node_modules" || ln == L"appdata" || ln == L"__pycache__" || ln == L"$recycle.bin")) continue;
        wstring full = dir + L"\\" + n;
        out.push_back({ full, ln, isDir });
        if (isDir) indexDir(full, out, depth + 1);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}
static DWORD WINAPI indexThread(LPVOID) {
    vector<FileEntry> v; v.reserve(100000);
    wchar_t* home = nullptr; SHGetKnownFolderPath(FOLDERID_Profile, 0, nullptr, &home);
    wstring root = home ? home : L""; CoTaskMemFree(home);
    if (!root.empty()) indexDir(root, v, 0);
    wstring extra = iniGet(L"searchFolders", L"");          // more folders, separated by ;
    for (size_t a = 0; a < extra.size();) { size_t b = extra.find(L';', a); wstring f = expand(extra.substr(a, b == wstring::npos ? wstring::npos : b - a));
        if (!f.empty()) indexDir(f, v, 0); if (b == wstring::npos) break; a = b + 1; }
    AcquireSRWLockExclusive(&g_filesLock); g_files.swap(v); ReleaseSRWLockExclusive(&g_filesLock);
    InterlockedExchange(&g_indexing, 0);
    return 0;
}
static void startIndex() {
    if (InterlockedCompareExchange(&g_indexing, 1, 0) != 0) return;
    HANDLE t = CreateThread(nullptr, 0, indexThread, nullptr, 0, nullptr); if (t) { SetThreadPriority(t, THREAD_PRIORITY_BELOW_NORMAL); CloseHandle(t); }
}
static size_t indexedCount() { AcquireSRWLockShared(&g_filesLock); size_t n = g_files.size(); ReleaseSRWLockShared(&g_filesLock); return n; }

// ------------------------------------------------------------------ launcher (GNOME grid / KDE menu)
static Surface g_lnS;
static wstring g_query;
static int g_lnSel = 0, g_lnScroll = 0, g_lnHover = -1;
static vector<int> g_filtered;       // >= 0: app index, < 0: -(file result + 1)
static vector<FileEntry> g_fileHits;
static double g_searchMs = 0;
static RECT g_lnRc;
struct LnHit { RectF rc; int app; };
static vector<LnHit> g_lnHits;

static void filterApps() {
    g_filtered.clear();
    wstring q = lower(g_query);
    for (size_t i = 0; i < g_apps.size(); i++) if (q.empty() || lower(g_apps[i].name).find(q) != wstring::npos) g_filtered.push_back((int)i);
    if (!q.empty()) std::stable_sort(g_filtered.begin(), g_filtered.end(), [&](int a, int b) {
        return (lower(g_apps[a].name).rfind(q, 0) == 0) > (lower(g_apps[b].name).rfind(q, 0) == 0); });
    g_fileHits.clear();
    if (q.size() >= 2) {
        LARGE_INTEGER f, t0, t1; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t0);
        vector<const FileEntry*> pre, mid;
        AcquireSRWLockShared(&g_filesLock);
        for (auto& e : g_files) {
            size_t pos = e.lname.find(q);
            if (pos == wstring::npos) continue;
            if (pos == 0) { if (pre.size() < 40) pre.push_back(&e); } else if (mid.size() < 40) mid.push_back(&e);
            if (pre.size() >= 40) break;
        }
        for (auto* e : pre) if (g_fileHits.size() < 40) g_fileHits.push_back(*e);
        for (auto* e : mid) if (g_fileHits.size() < 40) g_fileHits.push_back(*e);
        ReleaseSRWLockShared(&g_filesLock);
        QueryPerformanceCounter(&t1); g_searchMs = (t1.QuadPart - t0.QuadPart) * 1000.0 / f.QuadPart;
        if (g_filtered.size() > 8 && !g_fileHits.empty()) g_filtered.resize(8);
        for (size_t i = 0; i < g_fileHits.size(); i++) g_filtered.push_back(-(int)i - 1);
    }
    g_lnSel = 0; g_lnScroll = 0;
}
static void drawResultRow(Graphics* g, int i, RectF rc, bool roundy) {
    REAL r = (REAL)S(roundy ? 12 : 4);
    if (i == g_lnSel || i == g_lnHover) {
        fillRound(g, (T().accent & 0x00FFFFFF) | (i == g_lnSel ? 0x55000000 : 0x30000000), rc.X, rc.Y, rc.Width, rc.Height, r);
        if (i == g_lnSel && !roundy) { GraphicsPath p; roundRect(p, rc.X, rc.Y, rc.Width, rc.Height, r); Pen pn(Color(T().accent), 1); g->DrawPath(&pn, &p); }
    }
    int v = g_filtered[i];
    if (v >= 0) {
        const App& a = g_apps[v];
        if (Bitmap* ic = loadIcon(appTarget(a), S(32))) g->DrawImage(ic, rc.X + S(8), rc.Y + (rc.Height - S(30)) / 2, (REAL)S(30), (REAL)S(30));
        text(g, a.name, rc.X + S(50), rc.Y, rc.Width - S(56), rc.Height, (REAL)S(14), 0xFFFCFCFC);
    } else {
        const FileEntry& f = g_fileHits[-v - 1];
        if (Bitmap* ic = loadIconRaw(f.path, S(32))) g->DrawImage(ic, rc.X + S(8), rc.Y + (rc.Height - S(30)) / 2, (REAL)S(30), (REAL)S(30));
        size_t sl = f.path.find_last_of(L'\\');
        text(g, f.path.substr(sl + 1), rc.X + S(50), rc.Y + S(2), rc.Width - S(56), rc.Height / 2, (REAL)S(13), 0xFFFCFCFC);
        text(g, f.path.substr(0, sl), rc.X + S(50), rc.Y + rc.Height / 2 - S(2), rc.Width - S(56), rc.Height / 2, (REAL)S(11), 0x88FFFFFF);
    }
}
static int firstFileRow() { for (size_t i = 0; i < g_filtered.size(); i++) if (g_filtered[i] < 0) return (int)i; return -1; }
static void drawSectionLabels(Graphics* g, int i, RectF rc) {
    int ff = firstFileRow();
    if (i == 0 && g_filtered[0] >= 0 && ff >= 0) text(g, L"Applications", rc.X + S(8), rc.Y - S(20), rc.Width, (REAL)S(18), (REAL)S(11), 0x99FFFFFF, StringAlignmentNear, FontStyleBold);
    if (i == ff) {
        wchar_t b[96]; swprintf(b, 96, L"Files  \x2022  %.1f ms in %zu items", g_searchMs, indexedCount());
        text(g, b, rc.X + S(8), rc.Y - S(20), rc.Width, (REAL)S(18), (REAL)S(11), 0x99FFFFFF, StringAlignmentNear, FontStyleBold);
    }
}
static DWORD g_lnAnimT0; static bool g_lnAnim;
static void lnPresent() {
    float t = g_lnAnim ? std::min(1.f, (GetTickCount() - g_lnAnimT0) / 220.f) : 1.f, e = 1 - (1 - t) * (1 - t) * (1 - t);
    bool full = g_lnRc.right - g_lnRc.left >= g_mon.right - g_mon.left;
    int dy = full ? 0 : (int)((1 - e) * S(26)) * ((lnKde() && T().barTop && !(g_dock && T().dock_ == DOCK_BOTTOM && !T().kdeMenu)) ? -1 : 1);
    g_lnS.present(g_launcher, g_lnRc.left, g_lnRc.top + dy, (BYTE)(255 * e));
    if (t >= 1 && g_lnAnim) { g_lnAnim = false; KillTimer(g_launcher, 77); }
}
static void paintLauncher() {
    int W = g_lnRc.right - g_lnRc.left, H = g_lnRc.bottom - g_lnRc.top;
    Graphics* g = g_lnS.begin(W, H);
    g_lnHits.clear();
    if (!lnKde() && !T().vbar) {
        // GNOME overview: dim + search pill + grid
        SolidBrush bg{ Color(0xC8101010) }; g->FillRectangle(&bg, 0, 0, W, H);
        REAL sw = (REAL)S(380), sx = (W - sw) / 2, sy = (REAL)((T().barTop ? g_panelH : 0) + S(28));
        fillRound(g, 0x30FFFFFF, sx, sy, sw, (REAL)S(38), (REAL)S(19));
        glyph(g, 0xE721, sx + S(8), sy, (REAL)S(28), (REAL)S(38), (REAL)S(14), 0xCCFFFFFF);
        text(g, g_query.empty() ? L"Type to search" : g_query + L"|", sx + S(38), sy, sw - S(50), (REAL)S(38), (REAL)S(15), g_query.empty() ? 0x99FFFFFF : 0xFFFFFFFF);
        int cellW = S(136), cellH = S(132), leftReserve = T().dock_ == DOCK_LEFT ? dockThick() : 0, rightReserve = T().dock_ == DOCK_RIGHT ? dockThick() : 0;
        int areaTop = (int)sy + S(70), areaBottom = H - (T().dock_ == DOCK_BOTTOM ? dockCell() + S(46) : S(30)) - (T().barTop ? 0 : g_panelH);
        int cols = std::max(1, (W - leftReserve - rightReserve - S(120)) / cellW), rows = std::max(1, (areaBottom - areaTop) / cellH);
        if (firstFileRow() >= 0) {        // GNOME search results: a list of apps then files
            int lw = std::min(S(720), W - S(80)); REAL lx = (W - lw) / 2.f;
            int rowH = S(46), sep = S(24), rowsMax = (areaBottom - areaTop) / rowH - 1;
            if (g_lnSel < g_lnScroll) g_lnScroll = g_lnSel;
            if (g_lnSel >= g_lnScroll + rowsMax) g_lnScroll = g_lnSel - rowsMax + 1;
            g_lnScroll = std::max(0, std::min(g_lnScroll, std::max(0, (int)g_filtered.size() - rowsMax)));
            REAL y = (REAL)areaTop - S(30) + sep;
            for (int i = g_lnScroll; i < (int)g_filtered.size() && i < g_lnScroll + rowsMax; i++) {
                if (i == firstFileRow() && i != g_lnScroll) y += sep;
                RectF rc(lx, y, (REAL)lw, (REAL)rowH - S(4));
                drawSectionLabels(g, i, rc); drawResultRow(g, i, rc, true); g_lnHits.push_back({ rc, i }); y += rowH;
            }
            delete g; lnPresent(); return;
        }
        int perPage = cols * rows;
        g_lnScroll = std::max(0, std::min(g_lnScroll, ((int)g_filtered.size() - 1) / std::max(1, perPage)));
        int start = g_lnScroll * perPage;
        static int lastPage = -1; static DWORD pageT0; static int pageDir;
        if (g_lnAnimT0 != 0 && GetTickCount() - g_lnAnimT0 < 30) { pageT0 = g_lnAnimT0; pageDir = 0; lastPage = g_lnScroll; }
        if (g_lnScroll != lastPage) { pageDir = g_lnScroll > lastPage ? 1 : -1; lastPage = g_lnScroll; pageT0 = GetTickCount(); }
        bool anyAnim = false;
        REAL ox = leftReserve + (W - leftReserve - rightReserve - cols * cellW) / 2.f;
        for (int i = start; i < (int)g_filtered.size() && i < start + perPage; i++) {
            int k = i - start, c = k % cols, r = k / cols;
            float t = iniInt(L"animations", 1) ? ((int)(GetTickCount() - pageT0) - (pageDir ? c * 14 : (r * 22 + c * 8))) / 300.f : 1.f, e = t <= 0 ? 0.f : t >= 1 ? 1.f : 1 - (1 - t) * (1 - t) * (1 - t);
            if (e < 1) anyAnim = true;
            if (e <= 0) continue;
            REAL offX = pageDir ? pageDir * (1 - e) * S(90) : 0, offY = pageDir ? 0 : (1 - e) * S(26);
            RectF rc(ox + c * cellW + offX, (REAL)areaTop + r * cellH + offY, (REAL)cellW, (REAL)cellH);
            if (i == g_lnSel || g_lnHover == i) fillRound(g, i == g_lnSel ? 0x38FFFFFF : 0x22FFFFFF, rc.X + S(6), rc.Y + S(4), rc.Width - S(12), rc.Height - S(8), (REAL)S(16));
            if (g_filtered[i] < 0) continue;
            const App& a = g_apps[g_filtered[i]];
            if (Bitmap* ic = loadIcon(appTarget(a), S(64))) {
                REAL sz = S(64) * (0.75f + 0.25f * e);
                if (e < 1) { ColorMatrix cm = { 1,0,0,0,0, 0,1,0,0,0, 0,0,1,0,0, 0,0,0,e,0, 0,0,0,0,1 }; ImageAttributes ia; ia.SetColorMatrix(&cm);
                    g->DrawImage(ic, RectF(rc.X + (cellW - sz) / 2.f, rc.Y + S(14) + (S(64) - sz) / 2, sz, sz), 0, 0, (REAL)ic->GetWidth(), (REAL)ic->GetHeight(), UnitPixel, &ia); }
                else g->DrawImage(ic, rc.X + (cellW - S(64)) / 2.f, rc.Y + S(14), (REAL)S(64), (REAL)S(64));
            }
            text(g, a.name, rc.X + S(8), rc.Y + S(84), rc.Width - S(16), (REAL)S(36), (REAL)S(13), (ARGB)(255 * e) << 24 | 0xFFFFFF, StringAlignmentCenter);
            g_lnHits.push_back({ rc, i });
        }
        if (anyAnim) SetTimer(g_launcher, 78, 15, nullptr); else KillTimer(g_launcher, 78);
        int pages = ((int)g_filtered.size() + perPage - 1) / std::max(1, perPage);
        if (pages > 1) {
            REAL dx = W / 2.f - pages * S(8);
            for (int p = 0; p < pages; p++) { SolidBrush d{ Color(p == g_lnScroll ? 0xFFFFFFFF : 0x66FFFFFF) }; g->FillEllipse(&d, dx + p * S(16), (REAL)areaBottom + S(6), (REAL)S(8), (REAL)S(8)); }
        }
        if (g_filtered.empty()) text(g, L"No results", 0, (REAL)areaTop, (REAL)W, (REAL)S(60), (REAL)S(18), 0x99FFFFFF, StringAlignmentCenter);
    } else {
        // KDE Kickoff-style menu
        if (T().vbar) {   // drawer that grows out of the bottom edge
            fillRound(g, (T().bar & 0x00FFFFFF) | 0xF8000000, 0.5f, 0.5f, (REAL)W - 1, (REAL)H + S(40), (REAL)S(28));
        } else {
            fillRound(g, 0xF7202326, 0.5f, 0.5f, (REAL)W - 1, (REAL)H - 1, (REAL)S(8));
            GraphicsPath bp; roundRect(bp, 0.5f, 0.5f, (REAL)W - 1, (REAL)H - 1, (REAL)S(8)); Pen bpen(Color(0x30FFFFFF), 1); g->DrawPath(&bpen, &bp);
        }
        distroMark(g, (REAL)S(28), (REAL)S(30), (REAL)S(14));
        fillRound(g, 0xFF1B1E20, (REAL)S(52), (REAL)S(12), (REAL)W - S(64), (REAL)S(36), (REAL)S(4));
        GraphicsPath sp; roundRect(sp, (REAL)S(52), (REAL)S(12), (REAL)W - S(64), (REAL)S(36), (REAL)S(4)); Pen spen(Color(T().accent), 1.5f); g->DrawPath(&spen, &sp);
        text(g, g_query.empty() ? L"Search\x2026" : g_query + L"|", (REAL)S(62), (REAL)S(12), (REAL)W - S(80), (REAL)S(36), (REAL)S(14), g_query.empty() ? 0x88FFFFFF : 0xFFFFFFFF);
        SolidBrush ln{ Color(0x18FFFFFF) }; g->FillRectangle(&ln, 0, S(60), W, 1);
        int rowH = S(44), top = S(66), bottom = H - S(52), rows = (bottom - top) / rowH;
        if (g_lnSel < g_lnScroll) g_lnScroll = g_lnSel;
        if (g_lnSel >= g_lnScroll + rows) g_lnScroll = g_lnSel - rows + 1;
        g_lnScroll = std::max(0, std::min(g_lnScroll, std::max(0, (int)g_filtered.size() - rows)));
        for (int i = g_lnScroll; i < (int)g_filtered.size() && i < g_lnScroll + rows; i++) {
            RectF rc((REAL)S(6), (REAL)top + (i - g_lnScroll) * rowH, (REAL)W - S(12), (REAL)rowH - S(2));
            drawResultRow(g, i, rc, T().vbar);
            if (i == firstFileRow()) { SolidBrush sepb{ Color(0x30FFFFFF) }; g->FillRectangle(&sepb, rc.X + S(8), rc.Y - S(1), rc.Width - S(16), (REAL)S(1)); }
            g_lnHits.push_back({ rc, i });
        }
        g->FillRectangle(&ln, 0, H - S(48), W, 1);
        const wchar_t* lbl[3] = { L"Sleep", L"Restart", L"Shut Down" }; wchar_t gl[3] = { 0xE708, 0xE777, 0xE7E8 };
        REAL bx = (REAL)W - S(6);
        for (int k = 2; k >= 0; k--) {
            REAL bw = (REAL)S(k == 2 ? 112 : 92); bx -= bw;
            RectF rc(bx, (REAL)H - S(44), bw, (REAL)S(38));
            if (g_lnHover == -10 - k) fillRound(g, 0x26FFFFFF, rc.X, rc.Y, rc.Width, rc.Height, (REAL)S(4));
            glyph(g, gl[k], rc.X + S(4), rc.Y, (REAL)S(24), rc.Height, (REAL)S(13), 0xFFFFFFFF);
            text(g, lbl[k], rc.X + S(28), rc.Y, rc.Width - S(30), rc.Height, (REAL)S(13), 0xFFFFFFFF);
            g_lnHits.push_back({ rc, -10 - k });
            bx -= S(4);
        }
    }
    delete g;
    lnPresent();
}
static void forceForeground(HWND h) {
    DWORD fgT = GetWindowThreadProcessId(GetForegroundWindow(), nullptr), me = GetCurrentThreadId();
    if (fgT != me) AttachThreadInput(me, fgT, TRUE);
    SetForegroundWindow(h); SetFocus(h);
    if (fgT != me) AttachThreadInput(me, fgT, FALSE);
}
static void hideLauncher() { if (IsWindowVisible(g_launcher)) { ShowWindow(g_launcher, SW_HIDE); if (g_dock) paintDock(); } }
static void showLauncher() {
    if (IsWindowVisible(g_launcher)) { hideLauncher(); return; }
    if (g_apps.empty()) loadApps();
    g_query.clear(); filterApps(); g_lnHover = -1;
    g_lnAnim = iniInt(L"animations", 1) != 0; g_lnAnimT0 = GetTickCount();
    { int ss = iniInt(L"startStyle", 0); g_lnCompact = ss == 2 ? true : ss == 1 ? false : T().kdeMenu; }
    if (T().vbar) { int w = S(560), h = S(560), x = g_mon.left + ((g_mon.right - g_mon.left) - w) / 2 + g_panelH / 2;
                    g_lnRc = { x, g_mon.bottom - h, x + w, g_mon.bottom }; }
    else if (lnKde() && !T().kdeMenu && g_dock && T().dock_ == DOCK_BOTTOM) {   // Start menu above the dock, centered like Windows 11
        int w = S(460), h = S(580), x = g_mon.left + ((g_mon.right - g_mon.left) - w) / 2, b = g_dockRc.top - S(10);
        g_lnRc = { x, b - h, x + w, b }; }
    else if (lnKde() && T().barTop) g_lnRc = { g_mon.left + S(4), g_mon.top + g_panelH + S(4), g_mon.left + S(4) + S(440), g_mon.top + g_panelH + S(564) };
    else if (lnKde()) g_lnRc = { g_mon.left + S(4), g_mon.bottom - g_panelH - S(560), g_mon.left + S(4) + S(440), g_mon.bottom - g_panelH - S(4) };
    else g_lnRc = g_mon;
    paintLauncher();
    ShowWindow(g_launcher, SW_SHOW);
    if (g_lnAnim) SetTimer(g_launcher, 77, 12, nullptr);
    SetWindowPos(g_launcher, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
    if (g_dock && T().dock_ == DOCK_BOTTOM) { ShowWindow(g_dock, SW_SHOWNOACTIVATE); g_dockHidden = false; g_dockSlide = 0; KillTimer(g_root, 6); SetWindowPos(g_dock, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); }
    if (g_panel) SetWindowPos(g_panel, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    forceForeground(g_launcher);
}
static void launchSelected(int idx) {
    if (idx < 0 || idx >= (int)g_filtered.size()) return;
    hideLauncher();
    int v = g_filtered[idx];
    if (v >= 0) launch(appTarget(g_apps[v]));
    else ShellExecuteW(nullptr, L"open", g_fileHits[-v - 1].path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}
static void revealSelected(int idx) {     // Ctrl+Enter / right-click: show the file in its folder
    if (idx < 0 || idx >= (int)g_filtered.size() || g_filtered[idx] >= 0) return;
    hideLauncher();
    ShellExecuteW(nullptr, L"open", L"explorer.exe", (L"/select,\"" + g_fileHits[-g_filtered[idx] - 1].path + L"\"").c_str(), nullptr, SW_SHOWNORMAL);
}

// ------------------------------------------------------------------ wallpaper per look
static bool pngClsid(CLSID* out) {
    UINT n = 0, sz = 0; GetImageEncodersSize(&n, &sz); vector<BYTE> buf(sz);
    auto* enc = (ImageCodecInfo*)buf.data(); GetImageEncoders(n, sz, enc);
    for (UINT i = 0; i < n; i++) if (!wcscmp(enc[i].MimeType, L"image/png")) { *out = enc[i].Clsid; return true; }
    return false;
}
static void wallColors(int pal, ARGB& A, ARGB& B, ARGB& G) {
    Theme t = THEMES[g_theme]; A = t.wallA; B = t.wallB; G = t.wallGlow;
    if (pal > 0) { A = PALETTES[pal].wallA; B = PALETTES[pal].wallB; G = PALETTES[pal].glow; }
}
static void drawWall(Graphics* g, REAL x, REAL y, REAL W, REAL H, int pal) {
    ARGB A, B, G; wallColors(pal, A, B, G);
    LinearGradientBrush lg(PointF(x, y), PointF(x + W / 3, y + H), Color(A), Color(B)); g->FillRectangle(&lg, x, y, W, H);
    GraphicsPath glow; glow.AddEllipse(x + W * 0.25f, y + H * 0.55f, W, H);
    PathGradientBrush pg(&glow); pg.SetCenterColor(Color(G)); Color edge(0); int one = 1; pg.SetSurroundColors(&edge, &one);
    Region clip(RectF(x, y, W, H)); g->SetClip(&clip); g->FillPath(&pg, &glow); g->ResetClip();
}
static wstring makeWallpaperFile(int pal) {
    int W = GetSystemMetrics(SM_CXSCREEN), H = GetSystemMetrics(SM_CYSCREEN);
    Bitmap bmp(W, H, PixelFormat32bppARGB); Graphics g(&bmp);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    drawWall(&g, 0, 0, (REAL)W, (REAL)H, pal);
    wstring path = g_dir + L"\\wallpaper-" + THEMES[g_theme].key + L"-" + std::to_wstring(pal) + L".png";
    CLSID c; if (pngClsid(&c) && bmp.Save(path.c_str(), &c, nullptr) == Ok) return path;
    return L"";
}

// ------------------------------------------------------------------ notifications (animated banners)
// GNOME looks: banner drops from the top center. KDE look: popup slides up at the bottom right.
// Click to dismiss, hover to keep it open.
struct Note { HWND h = nullptr; Surface s; wstring title, body; DWORD born = 0, outAt = 0; float y = -1; bool hover = false, leaving = false; DWORD holdLeft = 4500, lastTick = 0; };
static vector<Note*> g_notes;
static Bitmap* g_logoBmp;
static Bitmap* logoBitmap() {
    if (g_logoBmp) return g_logoBmp;
    HICON ic = (HICON)LoadImageW(g_inst, MAKEINTRESOURCEW(1), IMAGE_ICON, 64, 64, 0);
    if (ic) { ICONINFO ii{}; if (GetIconInfo(ic, &ii)) { g_logoBmp = fromHBITMAP(ii.hbmColor); DeleteObject(ii.hbmColor); DeleteObject(ii.hbmMask); } DestroyIcon(ic); }
    return g_logoBmp;
}
static float easeOutBack(float t) { float c = 1.4f; t -= 1; return 1 + (c + 1) * t * t * t + c * t * t; }
static float easeOut(float t) { t = 1 - t; return 1 - t * t * t; }
static LRESULT CALLBACK NoteProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    Note* n = nullptr; for (auto* x : g_notes) if (x->h == h) n = x;
    if (n) switch (m) {
    case WM_MOUSEMOVE: if (!n->hover) { n->hover = true; TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE, h, 0 }; TrackMouseEvent(&t); } return 0;
    case WM_MOUSELEAVE: n->hover = false; return 0;
    case WM_LBUTTONUP: if (!n->leaving) { n->leaving = true; n->outAt = GetTickCount(); } return 0;
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    }
    return DefWindowProcW(h, m, w, l);
}
static void paintNote(Note* n, int W, int H) {
    Graphics* g = n->s.begin(W, H);
    bool kde = T().kdeMenu;
    REAL r = (REAL)S(kde ? 6 : 14);
    fillRound(g, kde ? 0xF7202326 : 0xF5262626, 0.5f, 0.5f, (REAL)W - 1, (REAL)H - 1, r);
    GraphicsPath p; roundRect(p, 0.5f, 0.5f, (REAL)W - 1, (REAL)H - 1, r); Pen pen(Color(0x28FFFFFF), 1); g->DrawPath(&pen, &p);
    if (Bitmap* lb = logoBitmap()) { g->SetInterpolationMode(InterpolationModeNearestNeighbor); g->DrawImage(lb, (REAL)S(14), (H - S(44)) / 2.f, (REAL)S(44), (REAL)S(44)); g->SetInterpolationMode(InterpolationModeHighQualityBicubic); }
    text(g, n->title, (REAL)S(70), (REAL)S(12), (REAL)W - S(104), (REAL)S(24), (REAL)S(14), 0xFFFFFFFF, StringAlignmentNear, FontStyleBold);
    text(g, n->body, (REAL)S(70), (REAL)S(36), (REAL)W - S(84), (REAL)S(36), (REAL)S(13), 0xCCFFFFFF);
    if (n->hover) { fillRound(g, 0x30FFFFFF, (REAL)W - S(32), (REAL)S(8), (REAL)S(24), (REAL)S(24), (REAL)S(12)); }
    text(g, L"\x2715", (REAL)W - S(32), (REAL)S(8), (REAL)S(24), (REAL)S(24), (REAL)S(11), 0xCCFFFFFF, StringAlignmentCenter);
    // time-left bar in the accent color
    REAL frac = n->leaving ? 0 : std::max(0.f, std::min(1.f, n->holdLeft / 4500.f));
    fillRound(g, T().accent, r, (REAL)H - S(4), ((REAL)W - 2 * r) * frac, (REAL)S(3), (REAL)S(1.5));
    delete g;
}
static void animateNotes() {
    DWORD now = GetTickCount();
    int W = S(380), H = S(86), gap = S(10);
    bool kde = T().kdeMenu;
    int x0 = (kde || T().vbar) ? g_mon.right - W - S(12) : g_mon.left + (g_mon.right - g_mon.left - W) / 2;
    if (kde && T().dock_ == DOCK_RIGHT) x0 -= dockThick();
    int slot = 0;
    for (size_t i = g_notes.size(); i-- > 0;) {
        Note* n = g_notes[i];
        DWORD dt = now - n->lastTick; n->lastTick = now;
        if (!n->hover && !n->leaving) { n->holdLeft = dt >= n->holdLeft ? 0 : n->holdLeft - dt; if (!n->holdLeft) { n->leaving = true; n->outAt = now; } }
        int target = T().vbar ? g_mon.top + S(12) + slot * (H + gap) : T().barTop ? g_mon.top + g_panelH + S(10) + slot * (H + gap)
                                : g_mon.bottom - g_panelH - S(12) - H - slot * (H + gap);
        if (n->y < 0) n->y = (float)target;
        n->y += (target - n->y) * 0.22f;                                 // smooth reflow when others leave
        float in = std::min(1.f, (now - n->born) / 320.f);
        float out = n->leaving ? std::min(1.f, (now - n->outAt) / 260.f) : 0.f;
        int dy = (int)((1 - easeOutBack(in)) * (T().barTop ? -S(40) : S(40)));
        int dx = (int)(easeOut(out) * S(kde || T().vbar ? 140 : 0)) + (T().vbar ? (int)((1 - easeOut(in)) * S(120)) : 0);
        if (T().vbar) dy = 0;
        dy += (int)(easeOut(out) * (kde ? 0 : (T().barTop ? -S(30) : S(30))));
        BYTE alpha = (BYTE)(255 * std::min(1.f, in * 1.6f) * (1 - out));
        paintNote(n, W, H);
        n->s.present(n->h, x0 + dx, (int)n->y + dy, alpha);
        if (out >= 1) { DestroyWindow(n->h); n->s.free_(); delete n; g_notes.erase(g_notes.begin() + i); continue; }
        slot++;
    }
    if (g_notes.empty()) KillTimer(g_root, 2);
}
struct LoggedNote { wstring title, body; SYSTEMTIME at; };
static std::deque<LoggedNote> g_noteLog;      // shown in the calendar panel, newest first
static void notify(const wstring& title, const wstring& body) {
    { LoggedNote ln{ title, body, {} }; GetLocalTime(&ln.at); g_noteLog.push_front(ln); if (g_noteLog.size() > 30) g_noteLog.pop_back(); }
    if (iniInt(L"dnd", 0)) return;      // Do not disturb (quick settings)
    static bool reg = false;
    if (!reg) { WNDCLASSW wc{}; wc.lpfnWndProc = NoteProc; wc.hInstance = g_inst; wc.lpszClassName = L"WintuxNote"; wc.hCursor = LoadCursor(nullptr, IDC_HAND); RegisterClassW(&wc); reg = true; }
    while (g_notes.size() >= 3) { auto* o = g_notes.front(); DestroyWindow(o->h); o->s.free_(); delete o; g_notes.erase(g_notes.begin()); }
    Note* n = new Note; n->title = title; n->body = body; n->born = n->lastTick = GetTickCount();
    n->h = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_NOACTIVATE, L"WintuxNote", L"", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, g_inst, nullptr);
    g_notes.push_back(n);
    // older banners move down/up to make room
    animateNotes();
    ShowWindow(n->h, SW_SHOWNOACTIVATE);
    SetTimer(g_root, 2, 15, nullptr);

}

// ------------------------------------------------------------------ wallpapers: picker, next, set
static wstring currentWallpaper() { wchar_t b[MAX_PATH] = {}; SystemParametersInfoW(SPI_GETDESKWALLPAPER, MAX_PATH, b, 0); return b; }
static void setWallpaper(const wstring& path, const wstring& label) {
    if (path.empty()) return;
    wallFadeBegin();
    BOOL okW = SystemParametersInfoW(SPI_SETDESKWALLPAPER, 0, (void*)path.c_str(), SPIF_UPDATEINIFILE | SPIF_SENDCHANGE);
    wallFadeEnd();
    if (okW) {
        notify(L"Wallpaper changed", label);
        if (g_cfg.palette == PAL_MATERIAL) PostMessageW(g_root, WM_APP + 9, 0, 0);   // recolour from the new picture
    }
}
// ------------------------------------------------------------------ Material You: colours from the wallpaper
static void rgb2hsl(float r, float g, float b, float& h, float& s, float& l) {
    float mx = std::max(r, std::max(g, b)), mn = std::min(r, std::min(g, b)); l = (mx + mn) / 2;
    if (mx == mn) { h = s = 0; return; }
    float d = mx - mn; s = l > 0.5f ? d / (2 - mx - mn) : d / (mx + mn);
    if (mx == r) h = (g - b) / d + (g < b ? 6 : 0); else if (mx == g) h = (b - r) / d + 2; else h = (r - g) / d + 4;
    h /= 6;
}
static ARGB hsl2argb(float h, float s, float l, BYTE a = 255) {
    auto f = [&](float n) { float k = fmodf(n + h * 12, 12), A = s * std::min(l, 1 - l);
        return (BYTE)std::max(0.f, std::min(255.f, 255 * (l - A * std::max(-1.f, std::min(std::min(k - 3, 9 - k), 1.f))))); };
    return ((ARGB)a << 24) | ((ARGB)f(0) << 16) | ((ARGB)f(8) << 8) | f(4);
}
static wstring g_materialFrom, g_wallTintFrom;
static bool wallHue(const wstring& path, float& hue, float& sat);
static bool wallTintFromWallpaper() {         // icons take the wallpaper's main color
    wstring path = currentWallpaper(); float h, sa;
    if (path.empty() || !wallHue(path, h, sa)) return false;
    g_wallTint = hsl2argb(h, std::min(0.75f, std::max(0.40f, sa)), 0.58f);
    g_wallTintFrom = path; return true;
}
static bool wallHue(const wstring& path, float& hueOut, float& satOut) {
    Bitmap src(path.c_str()); if (src.GetLastStatus() != Ok) return false;
    Bitmap small(64, 36, PixelFormat32bppARGB);
    { Graphics g(&small); g.SetInterpolationMode(InterpolationModeHighQualityBilinear); g.DrawImage(&src, 0, 0, 64, 36); }
    float weight[36] = {}, sumS[36] = {};
    for (int y = 0; y < 36; y++) for (int x = 0; x < 64; x++) {
        Color c; small.GetPixel(x, y, &c);
        float h, sa, l; rgb2hsl(c.GetR() / 255.f, c.GetG() / 255.f, c.GetB() / 255.f, h, sa, l);
        if (l < 0.08f || l > 0.95f) continue;
        float w = sa * (1 - fabsf(l - 0.5f) * 1.4f); if (w <= 0) continue;
        int b = std::min(35, (int)(h * 36)); weight[b] += w; sumS[b] += sa * w;
    }
    int best = 0; for (int i = 1; i < 36; i++) if (weight[i] > weight[best]) best = i;
    hueOut = (best + 0.5f) / 36.f; satOut = weight[best] > 0 ? sumS[best] / weight[best] : 0.4f;
    if (weight[best] < 0.5f) { hueOut = 0.6f; satOut = 0.15f; }      // grey wallpaper: soft blue-grey icons
    return true;
}
static bool materialFromWallpaper() {
    wstring path = currentWallpaper();
    if (path.empty()) return false;
    Bitmap src(path.c_str()); if (src.GetLastStatus() != Ok) return false;
    Bitmap small(64, 36, PixelFormat32bppARGB);
    { Graphics g(&small); g.SetInterpolationMode(InterpolationModeHighQualityBilinear); g.DrawImage(&src, 0, 0, 64, 36); }
    // hue histogram weighted by colourfulness, like Material Color Utilities' "score"
    float weight[36] = {}, sumS[36] = {};
    for (int y = 0; y < 36; y++) for (int x = 0; x < 64; x++) {
        Color c; small.GetPixel(x, y, &c);
        float h, sa, l; rgb2hsl(c.GetR() / 255.f, c.GetG() / 255.f, c.GetB() / 255.f, h, sa, l);
        if (l < 0.08f || l > 0.95f) continue;
        float w = sa * (1 - fabsf(l - 0.5f) * 1.4f); if (w <= 0) continue;
        int b = std::min(35, (int)(h * 36)); weight[b] += w; sumS[b] += sa * w;
    }
    int best = 0; for (int i = 1; i < 36; i++) if (weight[i] > weight[best]) best = i;
    float hue = (best + 0.5f) / 36.f, sat = weight[best] > 0 ? sumS[best] / weight[best] : 0.4f;
    if (weight[best] < 0.5f) { hue = 0.72f; sat = 0.35f; }          // nearly grey wallpaper: neutral violet like Material's default
    Palette& m = PALETTES[PAL_MATERIAL];
    m.accent = hsl2argb(hue, std::min(0.85f, std::max(0.45f, sat)), 0.78f);      // primary, tone 80
    m.bar    = hsl2argb(hue, 0.20f, 0.075f);                                     // surface, tone 6
    m.dock   = hsl2argb(hue, 0.20f, 0.12f, 0xD8);
    m.wallA  = hsl2argb(hue, 0.25f, 0.10f); m.wallB = hsl2argb(hue, 0.45f, 0.28f); m.glow = m.accent;
    g_materialFrom = path;
    return true;
}
// ------------------------------------------------------------------ session menu (Caelestia style, right edge)
static HWND g_sessWnd; static Surface g_sessS; static int g_sessHover = -1; static RECT g_sessRc;
static const wchar_t* SESS_LBL[5] = { L"Lock", L"Sleep", L"Sign out", L"Restart", L"Shut down" };
static const wchar_t SESS_GL[5] = { 0xE72E, 0xE708, 0xF3B1, 0xE777, 0xE7E8 };
static void paintSession() {
    int W = g_sessRc.right - g_sessRc.left, H = g_sessRc.bottom - g_sessRc.top;
    Graphics* g = g_sessS.begin(W, H);
    fillRound(g, (T().bar & 0x00FFFFFF) | 0xF5000000, 0.5f, 0.5f, (REAL)W + S(40), (REAL)H - 1, (REAL)S(28));
    REAL cell = (REAL)W - S(24);
    for (int i = 0; i < 5; i++) {
        REAL y = S(12) + i * (cell + S(10));
        bool hv = g_sessHover == i;
        fillRound(g, hv ? T().accent : 0x26FFFFFF, (REAL)S(12), y, cell, cell, (REAL)S(hv ? 26 : 18));
        glyph(g, SESS_GL[i], (REAL)S(12), y, cell, cell * 0.8f, (REAL)S(22), hv ? 0xFF1D1B20 : 0xFFE6E0E9);
        text(g, SESS_LBL[i], (REAL)S(12), y + cell * 0.55f, cell, cell * 0.4f, (REAL)S(11), hv ? 0xFF1D1B20 : 0xCCE6E0E9, StringAlignmentCenter);
    }
    delete g;
    g_sessS.present(g_sessWnd, g_sessRc.left, g_sessRc.top);
}
static LRESULT CALLBACK SessProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_ACTIVATE: if (LOWORD(w) == WA_INACTIVE) ShowWindow(h, SW_HIDE); return 0;
    case WM_KEYDOWN: if (w == VK_ESCAPE) ShowWindow(h, SW_HIDE); return 0;
    case WM_MOUSEMOVE: {
        int W = g_sessRc.right - g_sessRc.left; REAL cell = (REAL)W - S(24);
        int y = GET_Y_LPARAM(l) - S(12), i = (int)(y / (cell + S(10)));
        int hit = (y >= 0 && i < 5 && fmodf((REAL)y, cell + S(10)) < cell) ? i : -1;
        if (hit != g_sessHover) { g_sessHover = hit; paintSession(); }
        return 0; }
    case WM_LBUTTONUP: {
        int i = g_sessHover; ShowWindow(h, SW_HIDE);
        if (i == 0) LockWorkStation();
        else if (i == 1) SetSuspendState(FALSE, FALSE, FALSE);
        else if (i == 2) ExitWindowsEx(EWX_LOGOFF, 0);
        else if (i == 3) ShellExecuteW(nullptr, L"open", L"shutdown.exe", L"/r /t 0", nullptr, SW_HIDE);
        else if (i == 4) ShellExecuteW(nullptr, L"open", L"shutdown.exe", L"/s /t 0", nullptr, SW_HIDE);
        return 0; }
    }
    return DefWindowProcW(h, m, w, l);
}
static void forceForeground(HWND h);
static void showSession() {
    if (!g_sessWnd) {
        WNDCLASSW wc{}; wc.lpfnWndProc = SessProc; wc.hInstance = g_inst; wc.lpszClassName = L"WintuxSession"; wc.hCursor = LoadCursor(nullptr, IDC_HAND);
        RegisterClassW(&wc);
        g_sessWnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED, L"WintuxSession", L"Session", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, g_inst, nullptr);
    }
    int W = S(104), H = S(12) * 2 + 5 * (W - S(24)) + 4 * S(10);
    g_sessRc = { g_mon.right - W, g_mon.top + ((g_mon.bottom - g_mon.top) - H) / 2, g_mon.right, 0 }; g_sessRc.bottom = g_sessRc.top + H;
    g_sessHover = -1; paintSession();
    ShowWindow(g_sessWnd, SW_SHOW); forceForeground(g_sessWnd);
}

static void applyWallpaper() { setWallpaper(makeWallpaperFile(g_cfg.palette), g_cfg.palette ? PALETTES[g_cfg.palette].name : THEMES[g_theme].name); }

struct WallItem { int kind; wstring path; int pal; RectF rc; };   // kind 0 file, 1 generated, 2 browse
static vector<WallItem> g_walls;
static HWND g_wallWnd;
static Surface g_wallS;
static int g_wallScroll = 0, g_wallHover = -1;
static RECT g_wallRc;
static bool g_browsing = false;
static std::map<wstring, Bitmap*> g_thumbs;
static Bitmap* thumb(const wstring& path, int w, int h) {
    auto it = g_thumbs.find(path); if (it != g_thumbs.end()) return it->second;
    Bitmap* out = nullptr; IShellItemImageFactory* f = nullptr;
    if (SUCCEEDED(SHCreateItemFromParsingName(path.c_str(), nullptr, IID_PPV_ARGS(&f)))) {
        HBITMAP hb = nullptr; SIZE sz{ w, h };
        if (SUCCEEDED(f->GetImage(sz, SIIGBF_RESIZETOFIT | SIIGBF_BIGGERSIZEOK, &hb))) { out = fromHBITMAP(hb); DeleteObject(hb); }
        f->Release();
    }
    g_thumbs[path] = out; return out;
}
static void scanImages(const wstring& dir, vector<wstring>& out, int depth) {
    WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        wstring n = fd.cFileName; if (n == L"." || n == L"..") continue;
        wstring full = dir + L"\\" + n;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { if (depth > 0) scanImages(full, out, depth - 1); continue; }
        wstring ln = lower(n);
        auto ends = [&](const wchar_t* e) { size_t L = wcslen(e); return ln.size() > L && ln.compare(ln.size() - L, L, e) == 0; };
        if ((ends(L".jpg") || ends(L".jpeg") || ends(L".png") || ends(L".bmp") || ends(L".webp")) && fd.nFileSizeLow + fd.nFileSizeHigh > 0 && out.size() < 120)
            out.push_back(full);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}
static vector<wstring> wallpaperFiles() {
    vector<wstring> v;
    wstring extra = iniGet(L"wallpaperFolder", L"");
    if (!extra.empty()) scanImages(expand(extra), v, 1);
    scanImages(expand(L"%USERPROFILE%\\Pictures\\Wallpapers"), v, 1);
    scanImages(expand(L"%USERPROFILE%\\Pictures"), v, 0);
    scanImages(expand(L"%WINDIR%\\Web\\Wallpaper"), v, 1);
    std::sort(v.begin(), v.end()); v.erase(std::unique(v.begin(), v.end()), v.end());
    return v;
}
static void nextWallpaper() {
    auto files = wallpaperFiles(); if (files.empty()) { applyWallpaper(); return; }
    wstring cur = lower(currentWallpaper()); size_t i = 0;
    for (size_t k = 0; k < files.size(); k++) if (lower(files[k]) == cur) { i = k + 1; break; }
    wstring p = files[i % files.size()];
    setWallpaper(p, fileName(p));
}
static void paintWallPicker() {
    int W = g_wallRc.right - g_wallRc.left, H = g_wallRc.bottom - g_wallRc.top;
    Graphics* g = g_wallS.begin(W, H);
    bool kde = T().kdeMenu; REAL r = (REAL)S(kde ? 8 : 18);
    fillRound(g, 0xF5222222, 0.5f, 0.5f, (REAL)W - 1, (REAL)H - 1, r);
    GraphicsPath bp; roundRect(bp, 0.5f, 0.5f, (REAL)W - 1, (REAL)H - 1, r); Pen bpen(Color(0x30FFFFFF), 1); g->DrawPath(&bpen, &bp);
    text(g, L"Wallpapers", (REAL)S(24), (REAL)S(14), (REAL)S(300), (REAL)S(32), (REAL)S(20), 0xFFFFFFFF, StringAlignmentNear, FontStyleBold);
    text(g, L"Click to apply \x2022 scroll for more \x2022 Esc to close", (REAL)S(24), (REAL)S(44), (REAL)W - S(48), (REAL)S(20), (REAL)S(12), 0x99FFFFFF);
    if (g_wallHover == -2) fillRound(g, 0x30FFFFFF, (REAL)W - S(44), (REAL)S(16), (REAL)S(28), (REAL)S(28), (REAL)S(14));
    text(g, L"\x2715", (REAL)W - S(44), (REAL)S(16), (REAL)S(28), (REAL)S(28), (REAL)S(13), 0xDDFFFFFF, StringAlignmentCenter);
    int cols = 4, pad = S(24), gap = S(14), top = S(76);
    REAL tw = (REAL)(W - pad * 2 - gap * (cols - 1)) / cols, th = tw * 9 / 16, ch = th + S(28);
    int rowsVisible = std::max(1, (int)((H - top - S(12)) / ch));
    int rows = ((int)g_walls.size() + cols - 1) / cols;
    g_wallScroll = std::max(0, std::min(g_wallScroll, std::max(0, rows - rowsVisible)));
    wstring cur = lower(currentWallpaper());
    for (auto& it : g_walls) it.rc = RectF(0, 0, 0, 0);
    for (int i = g_wallScroll * cols; i < (int)g_walls.size() && i < (g_wallScroll + rowsVisible) * cols; i++) {
        int k = i - g_wallScroll * cols;
        REAL x = pad + (k % cols) * (tw + gap), y = top + (k / cols) * ch;
        WallItem& it = g_walls[i]; it.rc = RectF(x, y, tw, ch);
        GraphicsPath clip; roundRect(clip, x, y, tw, th, (REAL)S(10));
        g->SetClip(&clip);
        wstring label;
        if (it.kind == 3) {          // preview tile for the pixel city
            LinearGradientBrush sky(PointF(x, y), PointF(x, y + th), Color(0xFF5E5C7A), Color(0xFF8A86A8)); g->FillRectangle(&sky, x, y, tw, th);
            SolidBrush b1{ Color(0xFF4E4C68) }, b2{ Color(0xFF34334A) }, lit{ Color(0xFFC9C3F0) };
            for (int k = 0; k < 14; k++) { REAL bw = tw / 14, bh = th * (0.25f + 0.35f * ((k * 37 % 11) / 11.f)); g->FillRectangle(k % 2 ? &b1 : &b2, x + k * bw, y + th * 0.78f - bh, bw - 1, bh);
                for (int q = 0; q < 3; q++) g->FillRectangle(&lit, x + k * bw + 3 + q * 4, y + th * 0.78f - bh + 6 + (k * q % 5) * 5, 2.f, 2.f); }
            SolidBrush water{ Color(0xFF2A2A3C) }; g->FillRectangle(&water, x, y + th * 0.78f, tw, th * 0.22f);
            label = L"Pixel rain city (new every time)";
        } else if (it.kind == 1) { drawWall(g, x, y, tw, th, it.pal); label = it.pal ? PALETTES[it.pal].name : THEMES[g_theme].name; }
        else if (it.kind == 0) {
            SolidBrush bg{ Color(0xFF333333) }; g->FillRectangle(&bg, x, y, tw, th);
            if (Bitmap* b = thumb(it.path, S(320), S(180))) {
                REAL bw = (REAL)b->GetWidth(), bh = (REAL)b->GetHeight(), sc = std::max(tw / bw, th / bh);
                g->DrawImage(b, x + (tw - bw * sc) / 2, y + (th - bh * sc) / 2, bw * sc, bh * sc);
            }
            label = fileName(it.path);
        } else {
            SolidBrush bg{ Color(0xFF2C2C2C) }; g->FillRectangle(&bg, x, y, tw, th);
            text(g, L"+", x, y - S(10), tw, th, (REAL)S(40), 0xCCFFFFFF, StringAlignmentCenter);
            text(g, L"Choose a picture\x2026", x, y + th / 2 + S(4), tw, (REAL)S(24), (REAL)S(13), 0xCCFFFFFF, StringAlignmentCenter);
            label = L"Browse";
        }
        if (g_wallHover == i) { SolidBrush hv{ Color(0x22FFFFFF) }; g->FillRectangle(&hv, x, y, tw, th); }
        g->ResetClip();
        bool on = it.kind == 0 && lower(it.path) == cur;
        if (on || g_wallHover == i) { GraphicsPath o; roundRect(o, x - S(3), y - S(3), tw + S(6), th + S(6), (REAL)S(12)); Pen pn(Color(on ? T().accent : 0x80FFFFFF), (REAL)S(on ? 3 : 2)); g->DrawPath(&pn, &o); }
        text(g, label, x, y + th + S(4), tw, (REAL)S(22), (REAL)S(12), 0xDDFFFFFF, StringAlignmentCenter);
    }
    delete g;
    g_wallS.present(g_wallWnd, g_wallRc.left, g_wallRc.top);
}
static void closeWallPicker() { if (g_wallWnd) ShowWindow(g_wallWnd, SW_HIDE); }
static void forceForeground(HWND h);
static void chooseFile() {
    wchar_t file[MAX_PATH] = {};
    OPENFILENAMEW of{ sizeof of }; of.hwndOwner = g_wallWnd; of.lpstrFile = file; of.nMaxFile = MAX_PATH;
    of.lpstrFilter = L"Pictures\0*.jpg;*.jpeg;*.png;*.bmp;*.webp\0All files\0*.*\0";
    of.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    g_browsing = true; BOOL ok = GetOpenFileNameW(&of); g_browsing = false;
    if (ok) { closeWallPicker(); setWallpaper(file, fileName(file)); }
}
static LRESULT CALLBACK WallProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_ACTIVATE: if (LOWORD(w) == WA_INACTIVE && !g_browsing) closeWallPicker(); return 0;
    case WM_KEYDOWN: if (w == VK_ESCAPE) closeWallPicker(); return 0;
    case WM_MOUSEWHEEL: g_wallScroll += GET_WHEEL_DELTA_WPARAM(w) > 0 ? -1 : 1; if (g_wallScroll < 0) g_wallScroll = 0; paintWallPicker(); return 0;
    case WM_MOUSEMOVE: {
        int x = GET_X_LPARAM(l), y = GET_Y_LPARAM(l), hit = -1, W = g_wallRc.right - g_wallRc.left;
        if (x > W - S(48) && y < S(48)) hit = -2;
        for (size_t i = 0; i < g_walls.size(); i++) if (g_walls[i].rc.Contains((REAL)x, (REAL)y)) hit = (int)i;
        if (hit != g_wallHover) { g_wallHover = hit; paintWallPicker(); }
        return 0; }
    case WM_LBUTTONUP: {
        if (g_wallHover == -2) { closeWallPicker(); return 0; }
        if (g_wallHover < 0 || g_wallHover >= (int)g_walls.size()) return 0;
        WallItem it = g_walls[g_wallHover];
        if (it.kind == 2) { chooseFile(); return 0; }
        if (it.kind == 3) setWallpaper(makePixelWallpaper(), L"Pixel rain city");
        else if (it.kind == 1) setWallpaper(makeWallpaperFile(it.pal), it.pal ? PALETTES[it.pal].name : THEMES[g_theme].name);
        else setWallpaper(it.path, fileName(it.path));
        paintWallPicker();
        return 0; }
    }
    return DefWindowProcW(h, m, w, l);
}
// ------------------------------------------------------------------ wallpaper carousel: slanted picture tiles across the screen,
// the chosen one large in the middle, color dots to filter by color, type to search. Arrows / wheel to move, Enter to apply.
struct CarItem { wstring path; int hueBin; };      // hueBin: 0 red 1 orange 2 yellow 3 green 4 teal 5 blue 6 purple 7 pink 8 gray
static vector<CarItem> g_car; static vector<int> g_carView; static HWND g_carWnd; static Surface g_carS;
static float g_carPos = 0; static int g_carSel = 0, g_carColor = -1, g_carHover = -1; static wstring g_carQuery; static RECT g_carRc;
static const ARGB CAR_DOTS[9] = { 0xFFE5484D, 0xFFF5853F, 0xFFF5D90A, 0xFF46A758, 0xFF12A594, 0xFF3E63DD, 0xFF8E4EC6, 0xFFE93D82, 0xFF8B8D98 };
static int hueBinOf(Bitmap* b) {
    if (!b) return 8;
    float wsum[9] = {}; int W = b->GetWidth(), H = b->GetHeight();
    for (int y = 0; y < H; y += std::max(1, H / 24)) for (int x = 0; x < W; x += std::max(1, W / 40)) {
        Color c; b->GetPixel(x, y, &c); float hh, ss, ll; rgb2hsl(c.GetR() / 255.f, c.GetG() / 255.f, c.GetB() / 255.f, hh, ss, ll);
        if (ss < 0.18f || ll < 0.1f || ll > 0.92f) { wsum[8] += 0.35f; continue; }
        float deg = hh * 360; int bin = deg < 15 || deg >= 345 ? 0 : deg < 40 ? 1 : deg < 65 ? 2 : deg < 160 ? 3 : deg < 190 ? 4 : deg < 250 ? 5 : deg < 290 ? 6 : 7;
        wsum[bin] += ss;
    }
    int best = 8; for (int i = 0; i < 9; i++) if (wsum[i] > wsum[best]) best = i; return best;
}
static void carFilter() {
    g_carView.clear(); wstring q = lower(g_carQuery);
    for (size_t i = 0; i < g_car.size(); i++) {
        if (g_carColor >= 0 && g_car[i].hueBin != g_carColor) continue;
        if (!q.empty() && lower(fileName(g_car[i].path)).find(q) == wstring::npos) continue;
        g_carView.push_back((int)i);
    }
    g_carSel = std::max(0, std::min(g_carSel, (int)g_carView.size() - 1));
}
static void paintCarousel() {
    int W = g_carRc.right - g_carRc.left, H = g_carRc.bottom - g_carRc.top;
    Graphics* g = g_carS.begin(W, H);
    SolidBrush dim{ Color(0x88000000) }; g->FillRectangle(&dim, 0, 0, W, H);
    // top pill: search + color dots
    REAL pw = (REAL)S(640), px = (W - pw) / 2, py = (REAL)S(18), ph = (REAL)S(40);
    fillRound(g, 0xF0202024, px, py, pw, ph, ph / 2);
    glyph(g, 0xE721, px + S(10), py, (REAL)S(24), ph, (REAL)S(13), 0xCCFFFFFF);
    text(g, g_carQuery.empty() ? L"Type to search wallpapers\x2026" : g_carQuery + L"|", px + S(38), py, (REAL)S(230), ph, (REAL)S(13), g_carQuery.empty() ? 0x88FFFFFF : 0xFFFFFFFF);
    for (int i = 0; i < 9; i++) {
        REAL dx = px + S(290) + i * S(28), dy = py + ph / 2 - S(8);
        if (g_carColor == i) { Pen ring(Color(0xFFFFFFFF), 2); g->DrawEllipse(&ring, dx - S(3), dy - S(3), (REAL)S(22), (REAL)S(22)); }
        SolidBrush d{ Color(CAR_DOTS[i]) }; g->FillEllipse(&d, dx, dy, (REAL)S(16), (REAL)S(16));
    }
    text(g, std::to_wstring(g_carView.size()) + L" pictures", px + pw - S(100), py, (REAL)S(90), ph, (REAL)S(12), 0x99FFFFFF, StringAlignmentFar);
    // slanted tiles
    REAL th = H * 0.62f, ty = (H - th) / 2 + S(22), tw = th * 0.62f, big = th * 1.25f, skew = th * 0.22f, gap = (REAL)S(10);
    REAL cx = W / 2.f;
    for (int vi = 0; vi < (int)g_carView.size(); vi++) {
        float d = vi - g_carPos;                       // distance from the middle (animated)
        if (fabsf(d) > 7) continue;
        REAL w = fabsf(d) < 1 ? tw + (big - tw) * (1 - fabsf(d)) : tw;
        REAL x;
        if (fabsf(d) < 1) x = cx - w / 2 + d * (big / 2 + gap + tw / 2);
        else if (d > 0) x = cx + big / 2 + gap + (d - 1) * (tw + gap);
        else x = cx - big / 2 - gap - tw + (d + 1) * (tw + gap);
        GraphicsPath par; PointF pts[4] = { PointF(x + skew, ty), PointF(x + w + skew, ty), PointF(x + w - skew, ty + th), PointF(x - skew, ty + th) };
        par.AddPolygon(pts, 4);
        g->SetClip(&par);
        const CarItem& it = g_car[g_carView[vi]];
        if (it.path.empty()) { SolidBrush b{ Color(0xFF2A2A30) }; g->FillPath(&b, &par); text(g, L"+  Choose a picture\x2026", x - skew, ty, w + skew * 2, th, (REAL)S(14), 0xDDFFFFFF, StringAlignmentCenter); }
        else if (Bitmap* b = thumb(it.path, S(420), S(260))) {
            REAL bw = (REAL)b->GetWidth(), bh = (REAL)b->GetHeight(), sc = std::max((w + skew * 2) / bw, th / bh);
            g->DrawImage(b, x - skew + (w + skew * 2 - bw * sc) / 2, ty + (th - bh * sc) / 2, bw * sc, bh * sc);
        } else { SolidBrush bb{ Color(0xFF333338) }; g->FillPath(&bb, &par); }
        if (fabsf(d) > 0.5f) { SolidBrush shade{ Color((BYTE)std::min(150.f, 60 + 25 * fabsf(d)), 0, 0, 0) }; g->FillPath(&shade, &par); }
        g->ResetClip();
        if (vi == g_carSel) { Pen pn(Color(T().accent), (REAL)S(3)); g->DrawPath(&pn, &par); }
    }
    if (!g_carView.empty() && !g_car[g_carView[g_carSel]].path.empty())
        text(g, fileName(g_car[g_carView[g_carSel]].path), 0, ty + th + S(10), (REAL)W, (REAL)S(26), (REAL)S(14), 0xFFFFFFFF, StringAlignmentCenter, FontStyleBold);
    text(g, L"\x2190 \x2192 move   \x2022   Enter apply   \x2022   Esc close", 0, (REAL)H - S(34), (REAL)W, (REAL)S(24), (REAL)S(12), 0x99FFFFFF, StringAlignmentCenter);
    delete g;
    g_carS.present(g_carWnd, g_carRc.left, g_carRc.top);
}
static void carApply() {
    if (g_carView.empty()) return;
    const CarItem& it = g_car[g_carView[g_carSel]];
    if (it.path.empty()) { ShowWindow(g_carWnd, SW_HIDE); chooseFile(); return; }
    setWallpaper(it.path, fileName(it.path));
}
static LRESULT CALLBACK CarProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_ACTIVATE: if (LOWORD(w) == WA_INACTIVE && !g_browsing) { ShowWindow(h, SW_HIDE); KillTimer(h, 1); } return 0;
    case WM_TIMER: {   // smooth slide toward the selected tile
        float d = g_carSel - g_carPos; if (fabsf(d) < 0.01f) { g_carPos = (float)g_carSel; KillTimer(h, 1); } else g_carPos += d * 0.25f;
        paintCarousel(); return 0; }
    case WM_KEYDOWN:
        if (w == VK_ESCAPE) { if (!g_carQuery.empty()) { g_carQuery.clear(); carFilter(); } else { ShowWindow(h, SW_HIDE); return 0; } }
        else if (w == VK_RIGHT) g_carSel = std::min((int)g_carView.size() - 1, g_carSel + 1);
        else if (w == VK_LEFT) g_carSel = std::max(0, g_carSel - 1);
        else if (w == VK_RETURN) { carApply(); return 0; }
        else return 0;
        SetTimer(h, 1, 15, nullptr); paintCarousel(); return 0;
    case WM_CHAR:
        if (w == 8) { if (!g_carQuery.empty()) g_carQuery.pop_back(); } else if (w >= 32) g_carQuery += (wchar_t)w; else return 0;
        g_carSel = 0; g_carPos = 0; carFilter(); paintCarousel(); return 0;
    case WM_MOUSEWHEEL:
        g_carSel = std::max(0, std::min((int)g_carView.size() - 1, g_carSel + (GET_WHEEL_DELTA_WPARAM(w) > 0 ? -1 : 1)));
        SetTimer(h, 1, 15, nullptr); return 0;
    case WM_LBUTTONUP: {
        int x = GET_X_LPARAM(l), y = GET_Y_LPARAM(l), W = g_carRc.right - g_carRc.left;
        REAL pw = (REAL)S(640), px = (W - pw) / 2, py = (REAL)S(18);
        if (y >= py && y <= py + S(40)) {       // color dots
            for (int i = 0; i < 9; i++) { REAL dx = px + S(290) + i * S(28); if (x >= dx - S(4) && x <= dx + S(20)) { g_carColor = g_carColor == i ? -1 : i; g_carSel = 0; g_carPos = 0; carFilter(); paintCarousel(); } }
            return 0;
        }
        if (abs(x - W / 2) < S(160)) carApply();               // click the big one to apply
        else { g_carSel = std::max(0, std::min((int)g_carView.size() - 1, g_carSel + (x > W / 2 ? 1 : -1))); SetTimer(h, 1, 15, nullptr); }
        return 0; }
    case WM_RBUTTONUP: ShowWindow(h, SW_HIDE); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static void showWallCarousel() {
    if (!g_carWnd) {
        WNDCLASSW wc{}; wc.lpfnWndProc = CarProc; wc.hInstance = g_inst; wc.lpszClassName = L"WintuxCarousel"; wc.hCursor = LoadCursor(nullptr, IDC_HAND); RegisterClassW(&wc);
        g_carWnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED, L"WintuxCarousel", L"Wallpapers", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, g_inst, nullptr);
    }
    g_car.clear(); g_car.push_back({ L"", 8 });
    wstring cur = lower(currentWallpaper()); int curIdx = 0;
    for (auto& f : wallpaperFiles()) {
        Bitmap* t = thumb(f, S(420), S(260));
        if (lower(f) == cur) curIdx = (int)g_car.size();
        g_car.push_back({ f, hueBinOf(t) });
    }
    g_carQuery.clear(); g_carColor = -1; carFilter();
    g_carSel = std::min(curIdx, (int)g_carView.size() - 1); g_carPos = (float)g_carSel;
    int H = (int)((g_mon.bottom - g_mon.top) * 0.5f);
    g_carRc = { g_mon.left, g_mon.top + ((g_mon.bottom - g_mon.top) - H) / 2, g_mon.right, 0 }; g_carRc.bottom = g_carRc.top + H;
    paintCarousel(); ShowWindow(g_carWnd, SW_SHOW); forceForeground(g_carWnd);
}

static void showWallPicker() {
    if (iniInt(L"wallpaperCarousel", 1)) { showWallCarousel(); return; }
    if (!g_wallWnd) {
        WNDCLASSW wc{}; wc.lpfnWndProc = WallProc; wc.hInstance = g_inst; wc.lpszClassName = L"WintuxWallpapers"; wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
        RegisterClassW(&wc);
        g_wallWnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED, L"WintuxWallpapers", L"Wallpapers", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, g_inst, nullptr);
    }
    g_walls.clear();
    g_walls.push_back({ 2, L"", 0, {} });
    g_walls.push_back({ 3, L"", 0, {} });
    for (int p = 0; p < NPALETTES; p++) if (p != PAL_MATERIAL) g_walls.push_back({ 1, L"", p, {} });
    for (auto& f : wallpaperFiles()) g_walls.push_back({ 0, f, 0, {} });
    int W = std::min((int)(g_mon.right - g_mon.left) - S(80), S(1000)), H = std::min((int)(g_mon.bottom - g_mon.top) - S(120), S(660));
    g_wallRc = { g_mon.left + ((g_mon.right - g_mon.left) - W) / 2, g_mon.top + ((g_mon.bottom - g_mon.top) - H) / 2, 0, 0 };
    g_wallRc.right = g_wallRc.left + W; g_wallRc.bottom = g_wallRc.top + H;
    g_wallScroll = 0; g_wallHover = -1;
    paintWallPicker();
    ShowWindow(g_wallWnd, SW_SHOW);
    forceForeground(g_wallWnd);
}

// ------------------------------------------------------------------ shell lifecycle
static void buildShell();
static void teardownShell();
static void loadConfig();
static void refresh() {
    FILETIME ft = iniStamp();
    if (CompareFileTime(&ft, &g_iniTime) != 0) {          // settings.ini edited by hand: apply live
        g_iniTime = ft; loadConfig(); clearStyledIcons(); teardownShell(); buildShell(); notify(L"Settings reloaded", L"settings.ini was changed and applied."); return;
    }
    sampleCpu();
    sampleNet();
    { static DWORD lastIdx = GetTickCount(); if (GetTickCount() - lastIdx > 15 * 60 * 1000) { lastIdx = GetTickCount(); startIndex(); } }
    if (g_cfg.palette == PAL_MATERIAL || g_cfg.tint == 1) {         // wallpaper changed (in Wintux or Windows Settings)
        static DWORD lastCheck = 0;
        if (GetTickCount() - lastCheck > 3000) { lastCheck = GetTickCount(); wstring cw = lower(currentWallpaper());
            if ((g_cfg.palette == PAL_MATERIAL && cw != lower(g_materialFrom)) || (g_cfg.tint == 1 && cw != lower(g_wallTintFrom))) PostMessageW(g_root, WM_APP + 9, 0, 0); }
    }
    {   static int lastAC = -1; static bool lowWarned = false;
        SYSTEM_POWER_STATUS ps{}; GetSystemPowerStatus(&ps);
        bool hasBat = ps.BatteryFlag != 128 && ps.BatteryFlag != 255 && ps.BatteryLifePercent <= 100;
        if (hasBat) {
            if (lastAC != -1 && lastAC != ps.ACLineStatus && ps.ACLineStatus <= 1)
                notify(ps.ACLineStatus ? L"Charger connected" : L"On battery", L"Battery at " + std::to_wstring(ps.BatteryLifePercent) + L"%");
            if (!ps.ACLineStatus && ps.BatteryLifePercent <= 15 && !lowWarned) { notify(L"Battery low", std::to_wstring(ps.BatteryLifePercent) + L"% left \x2014 plug in soon"); lowWarned = true; }
            if (ps.BatteryLifePercent > 20) lowWarned = false;
            lastAC = ps.ACLineStatus;
        }
    }
    g_wins = listWindows();
    retile(false);
    if (g_panel) paintPanel();
    if (g_dock) {
        g_dockItems = buildDock(g_wins);
        // bottom dock hides when the active window covers it (like Dash to Dock "intellihide")
        if (T().dock_ == DOCK_BOTTOM && g_cfg.dockAutohide && !IsWindowVisible(g_launcher)) {
            dockGeometry((int)g_dockItems.size());
            HWND fg = rootFg(); RECT r{}, x{}; bool cover = false;
            POINT cur; GetCursorPos(&cur);
            bool mouseNear = cur.y >= g_mon.bottom - S(4) || (PtInRect(&g_dockRc, cur) && !g_dockHidden);
            if (fg && fg != g_dock && fg != g_panel && isAppWindow(fg) && !IsIconic(fg) && GetWindowRect(fg, &r)) cover = IntersectRect(&x, &r, &g_dockRc);
            bool hide = cover && !mouseNear;
            if (hide != g_dockHidden) {
                g_dockHidden = hide; g_dockSlideFrom = g_dockSlide; g_dockSlideT0 = GetTickCount();
                if (!hide) ShowWindow(g_dock, SW_SHOWNOACTIVATE);
                if (iniInt(L"animations", 1)) SetTimer(g_root, 6, 15, nullptr);
                else { g_dockSlide = hide ? 1.f : 0.f; ShowWindow(g_dock, hide ? SW_HIDE : SW_SHOWNOACTIVATE); if (!hide) paintDock(); }
            }
        }
        if (!g_dockHidden) paintDock();
    }
    HWND tray = FindWindowW(L"Shell_TrayWnd", nullptr);
    if (tray && IsWindowVisible(tray)) hideTaskbar(true);
}

static void syncWindowsDark() {
    if (!g_cfg.syncDark) return;
    HKEY k;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", 0, KEY_SET_VALUE, &k) == ERROR_SUCCESS) {
        DWORD zero = 0;
        RegSetValueExW(k, L"AppsUseLightTheme", 0, REG_DWORD, (BYTE*)&zero, 4);
        RegSetValueExW(k, L"SystemUsesLightTheme", 0, REG_DWORD, (BYTE*)&zero, 4);
        RegCloseKey(k);
        SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, 0, (LPARAM)L"ImmersiveColorSet", SMTO_ABORTIFHUNG, 200, nullptr);
    }
}
static void showAbout(HWND owner) {
    PROCESS_MEMORY_COUNTERS pmc{ sizeof pmc }; GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof pmc);
    wchar_t extra[256]; swprintf(extra, 256, L"\n\nMemory in use: %.0f MB \x2022 files indexed for search: %zu", pmc.WorkingSetSize / 1048576.0, indexedCount());
    static wstring body;
    MSGBOXPARAMSW mb{ sizeof mb }; mb.hwndOwner = owner; mb.hInstance = g_inst; mb.lpszIcon = MAKEINTRESOURCEW(1);
    mb.lpszCaption = L"About Wintux"; mb.dwStyle = MB_USERICON | MB_OK;
    mb.lpszText = L"Wintux\nLinux desktop looks on top of Windows 11.\n\n"
                  L"Looks: Ubuntu, Arch + KDE Plasma, Arch + GNOME, Fedora\n"
                  L"Color schemes: Nord, Catppuccin, Gruvbox, Dracula, Tokyo Night\n\n"
                  L"Win key: app launcher \x2022 Ctrl+Alt+\x2190/\x2192: workspaces\n"
                  L"Alt+Space: search apps and files\n"
                  L"Ctrl+Alt+Shift+F12: quit";
    body = wstring(mb.lpszText) + extra; mb.lpszText = body.c_str();
    MessageBoxIndirectW(&mb);
}
// ------------------------------------------------------------------ tiling windows (komorebi-style "dwindle" BSP)
static bool g_tiling = false;
static vector<HWND> g_tileOrder;
static bool tileable(HWND h) {
    if (!isAppWindow(h) || IsIconic(h)) return false;
    LONG st = GetWindowLongW(h, GWL_STYLE);
    if (!(st & WS_THICKFRAME)) return false;                    // fixed-size dialogs stay floating
    HMONITOR m = MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), pm = MonitorFromPoint({ g_mon.left, g_mon.top }, MONITOR_DEFAULTTOPRIMARY);
    if (m != pm) return false;
    wstring e = lower(fileName(exeOf(h))), ign = L"," + lower(iniGet(L"tileIgnore", L"taskmgr.exe,systemsettings.exe")) + L",";
    if (ign.find(L"," + e + L",") != wstring::npos) return false;
    return true;
}
static void placeWindow(HWND h, RECT r) {
    if (IsZoomed(h)) ShowWindow(h, SW_RESTORE);
    RECT wr, fr; GetWindowRect(h, &wr);
    if (FAILED(DwmGetWindowAttribute(h, DWMWA_EXTENDED_FRAME_BOUNDS, &fr, sizeof fr))) fr = wr;
    int l = fr.left - wr.left, t = fr.top - wr.top, rr = wr.right - fr.right, b = wr.bottom - fr.bottom;   // invisible resize borders
    SetWindowPos(h, nullptr, r.left - l, r.top - t, (r.right - r.left) + l + rr, (r.bottom - r.top) + t + b, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
}
static bool retile(bool force) {
    if (!g_tiling) return false;
    vector<HWND> now; for (auto& w : g_wins) if (tileable(w.h)) now.push_back(w.h);
    vector<HWND> order;
    for (HWND h : g_tileOrder) if (std::find(now.begin(), now.end(), h) != now.end()) order.push_back(h);   // keep known windows in place
    for (HWND h : now) if (std::find(order.begin(), order.end(), h) == order.end()) order.push_back(h);       // new ones go last
    if (!force && order == g_tileOrder) return false;
    g_tileOrder = order;
    RECT wa; SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int gap = S(std::max(0, std::min(40, iniInt(L"tileGap", 10))));
    RECT r = { wa.left + gap, wa.top + gap, wa.right - gap, wa.bottom - gap };
    for (size_t i = 0; i < order.size(); i++) {
        if (i + 1 == order.size()) { placeWindow(order[i], r); break; }
        RECT a = r, b = r;
        if (i % 2 == 0) { int mid = (r.left + r.right) / 2; a.right = mid - gap / 2; b.left = mid + gap - gap / 2; }   // split left | right
        else { int mid = (r.top + r.bottom) / 2; a.bottom = mid - gap / 2; b.top = mid + gap - gap / 2; }            // split top / bottom
        placeWindow(order[i], a); r = b;
    }
    return true;
}
static void notify(const wstring& title, const wstring& body);
static void toggleTiling() {
    g_tiling = !g_tiling; iniSet(L"tiling", g_tiling ? L"1" : L"0"); g_iniTime = iniStamp();
    g_tileOrder.clear();
    if (g_tiling) { g_wins = listWindows(); retile(true); }
    notify(g_tiling ? L"Tiling on" : L"Tiling off", g_tiling ? L"Windows are arranged side by side. Super+T turns it off." : L"Windows float freely again.");
}
static void swapWithMaster() {   // Super+Enter-style "promote": focused window becomes the big one
    HWND f = rootFg(); auto it = std::find(g_tileOrder.begin(), g_tileOrder.end(), f);
    if (!g_tiling || it == g_tileOrder.end() || it == g_tileOrder.begin()) return;
    std::iter_swap(g_tileOrder.begin(), it); retile(true);
}

// ------------------------------------------------------------------ pixel-art rainy city wallpaper (generated, every one is different)
static wstring makePixelWallpaper() {
    int W = GetSystemMetrics(SM_CXSCREEN), H = GetSystemMetrics(SM_CYSCREEN), P = std::max(4, W / 400);   // P = size of one "pixel"
    int w = W / P + 1, h = H / P + 1;
    Bitmap small(w, h, PixelFormat32bppARGB);
    { Graphics g(&small); g.SetSmoothingMode(SmoothingModeNone);
      LinearGradientBrush sky(Point(0, 0), Point(0, h), Color(0xFF5E5C7A), Color(0xFF8A86A8)); g.FillRectangle(&sky, 0, 0, w, h);
      unsigned seed = GetTickCount(); auto rnd = [&](int n) { seed = seed * 1103515245 + 12345; return (int)((seed >> 16) % (unsigned)n); };
      ARGB layers[3] = { 0xFF6E6B8C, 0xFF4E4C68, 0xFF34334A };
      for (int L = 0; L < 3; L++) {
          SolidBrush b{ Color(layers[L]) }; int x = -rnd(6);
          while (x < w) {
              int bw = 6 + rnd(10 + L * 4), bh = h / 6 + rnd(h / 3) + L * h / 14, top = h * 3 / 4 - bh;
              g.FillRectangle(&b, x, top, bw, h);
              if (rnd(3) == 0) g.FillRectangle(&b, x + bw / 2, top - 3 - rnd(4), 1, 4 + rnd(4));             // antenna
              SolidBrush lit{ Color(L == 2 ? 0xFFC9C3F0 : 0xFFA9A4CF) };
              for (int yy = top + 2; yy < h * 3 / 4 - 1; yy += 3) for (int xx = x + 1; xx < x + bw - 1; xx += 2)
                  if (rnd(7) == 0) g.FillRectangle(&lit, xx, yy, 1, 1);                                          // lit windows
              x += bw + rnd(3);
          }
      }
      SolidBrush water{ Color(0xFF2A2A3C) }; g.FillRectangle(&water, 0, h * 3 / 4, w, h);
      SolidBrush refl{ Color(0x60C9C3F0) };
      for (int k = 0; k < w / 3; k++) { int xx = rnd(w), yy = h * 3 / 4 + 2 + rnd(h / 5); g.FillRectangle(&refl, xx, yy, 1, 2 + rnd(3)); }
      Pen rain(Color(0x55E6E3FF), 1);
      for (int k = 0; k < w * h / 220; k++) { int xx = rnd(w + 20) - 10, yy = rnd(h); int len = 3 + rnd(4); g.DrawLine(&rain, xx, yy, xx - len / 2, yy + len); }
      SolidBrush sill{ Color(0xFF1E1E2A) }; g.FillRectangle(&sill, 0, h - h / 12, w, h);
    }
    Bitmap big(W, H, PixelFormat32bppARGB);
    { Graphics g(&big); g.SetInterpolationMode(InterpolationModeNearestNeighbor); g.SetPixelOffsetMode(PixelOffsetModeHalf);
      g.DrawImage(&small, Rect(0, 0, w * P, h * P), 0, 0, w, h, UnitPixel); }
    wstring path = g_dir + L"\\wallpaper-pixel-rain.png";
    CLSID c; if (pngClsid(&c) && big.Save(path.c_str(), &c, nullptr) == Ok) return path;
    return L"";
}

// ------------------------------------------------------------------ live wallpaper: particles drawn behind the desktop icons
// Uses the same trick as wallpaper apps: a window placed inside the desktop's WorkerW layer. Pauses when a window fills the screen.
struct Particle { float x, y, vx, vy, size, rot, vr, phase; };
static HWND g_liveWnd; static vector<Particle> g_parts; static Bitmap* g_liveBg; static wstring g_liveBgPath;
static HDC g_liveDC; static HBITMAP g_liveBmp, g_liveOld; static void* g_liveBits; static int g_liveW, g_liveH;
static float frand() { return (float)rand() / RAND_MAX; }
static void spawn(Particle& p, bool anywhere) {
    int k = g_cfg.liveWall; p.x = frand() * g_liveW; p.y = anywhere ? frand() * g_liveH : -20.f; p.phase = frand() * 6.28f; p.rot = frand() * 360; p.vr = (frand() - 0.5f) * 3;
    if (k == 1) { p.size = 1.5f + frand() * 3.5f; p.vy = 0.5f + p.size * 0.25f; p.vx = 0; }
    else if (k == 2) { p.size = 5 + frand() * 6; p.vy = 0.8f + frand() * 0.9f; p.vx = 0.6f + frand() * 0.8f; }
    else if (k == 3) { p.size = 10 + frand() * 18; p.vy = 14 + frand() * 8; p.vx = -2.5f; }
    else if (k == 4) { p.size = 2 + frand() * 2.5f; p.vy = (frand() - 0.5f) * 0.6f; p.vx = (frand() - 0.5f) * 0.6f; if (!anywhere) p.y = frand() * g_liveH; }
    else { p.size = 0.8f + frand() * 1.8f; p.vy = 0; p.vx = 0; p.y = frand() * g_liveH * 0.7f; }
}
static void liveFrame() {
    if (!g_liveWnd) return;
    HWND f = GetForegroundWindow(); RECT r;
    if (f && f != g_liveWnd && isAppWindow(f) && (IsZoomed(f) || (GetWindowRect(f, &r) && r.left <= g_mon.left && r.top <= g_mon.top && r.right >= g_mon.right && r.bottom >= g_mon.bottom))) return;   // save power
    wstring wp = currentWallpaper();
    if (wp != g_liveBgPath) { delete g_liveBg; g_liveBg = nullptr; g_liveBgPath = wp;
        Bitmap src(wp.c_str()); if (src.GetLastStatus() == Ok) { g_liveBg = new Bitmap(g_liveW, g_liveH, PixelFormat32bppPARGB); Graphics bg(g_liveBg);
            REAL sw = (REAL)src.GetWidth(), sh = (REAL)src.GetHeight(), sc = std::max(g_liveW / sw, g_liveH / sh);
            bg.SetInterpolationMode(InterpolationModeHighQualityBicubic); bg.DrawImage(&src, (g_liveW - sw * sc) / 2, (g_liveH - sh * sc) / 2, sw * sc, sh * sc); } }
    Bitmap buf(g_liveW, g_liveH, g_liveW * 4, PixelFormat32bppPARGB, (BYTE*)g_liveBits);
    Graphics g(&buf); g.SetSmoothingMode(SmoothingModeAntiAlias);
    if (g_liveBg) g.DrawImage(g_liveBg, 0, 0); else g.Clear(Color(T().wallA));
    static float t = 0; t += 0.033f;
    int k = g_cfg.liveWall;
    for (auto& p : g_parts) {
        if (k == 1) p.x += sinf(t + p.phase) * 0.6f;
        if (k == 2) p.x += sinf(t * 1.3f + p.phase) * 0.8f;
        if (k == 4) { p.vx += (frand() - 0.5f) * 0.08f; p.vy += (frand() - 0.5f) * 0.08f; p.vx *= 0.98f; p.vy *= 0.98f; }
        p.x += p.vx; p.y += p.vy; p.rot += p.vr;
        if (p.y > g_liveH + 30 || p.x > g_liveW + 40 || p.x < -40 || (k == 4 && (p.y < -20))) spawn(p, false);
        if (k == 1) { SolidBrush b{ Color((BYTE)(150 + p.size * 20), 255, 255, 255) }; g.FillEllipse(&b, p.x, p.y, p.size * 2, p.size * 2); }
        else if (k == 2) {   // sakura petal
            GraphicsState st = g.Save(); g.TranslateTransform(p.x, p.y); g.RotateTransform(p.rot);
            SolidBrush b{ Color(215, 255, 183, 197) }; g.FillEllipse(&b, -p.size, -p.size * 0.55f, p.size * 2, p.size * 1.1f);
            SolidBrush c{ Color(150, 255, 140, 165) }; g.FillEllipse(&c, -p.size * 0.3f, -p.size * 0.2f, p.size * 0.6f, p.size * 0.4f);
            g.Restore(st);
        } else if (k == 3) { Pen pn(Color(90, 210, 225, 255), 1.2f); g.DrawLine(&pn, p.x, p.y, p.x - p.size * 0.15f, p.y + p.size); }
        else if (k == 4) {   // firefly glow
            BYTE a = (BYTE)(120 + 120 * sinf(t * 2.2f + p.phase));
            GraphicsPath gp; gp.AddEllipse(p.x - p.size * 4, p.y - p.size * 4, p.size * 8, p.size * 8);
            PathGradientBrush pg(&gp); pg.SetCenterColor(Color(a, 230, 255, 140)); Color edge(0, 230, 255, 140); int one = 1; pg.SetSurroundColors(&edge, &one);
            g.FillPath(&pg, &gp);
        } else {             // twinkling stars
            BYTE a = (BYTE)(110 + 140 * (0.5f + 0.5f * sinf(t * 1.7f + p.phase * 3)));
            SolidBrush b{ Color(a, 255, 255, 255) }; g.FillEllipse(&b, p.x, p.y, p.size * 2, p.size * 2);
        }
    }
    if (k == 5) {    // an occasional shooting star
        static float sx = -1, sy, sl; if (sx < 0 && rand() % 260 == 0) { sx = frand() * g_liveW * 0.7f; sy = frand() * g_liveH * 0.3f; sl = 0; }
        if (sx >= 0) { sl += 0.04f; LinearGradientBrush lb(PointF(sx, sy), PointF(sx + 140, sy + 60), Color(0, 255, 255, 255), Color(230, 255, 255, 255));
            Pen pn(&lb, 2); g.DrawLine(&pn, sx, sy, sx + 140, sy + 60); sx += 22; sy += 9.5f; if (sl > 1) sx = -1; }
    }
    HDC dc = GetDC(g_liveWnd); BitBlt(dc, 0, 0, g_liveW, g_liveH, g_liveDC, 0, 0, SRCCOPY); ReleaseDC(g_liveWnd, dc);
}
static void stopLiveWallpaper() {
    if (g_liveWnd) { KillTimer(g_root, 4); DestroyWindow(g_liveWnd); g_liveWnd = nullptr; }
    if (g_liveDC) { SelectObject(g_liveDC, g_liveOld); DeleteObject(g_liveBmp); DeleteDC(g_liveDC); g_liveDC = nullptr; }
    delete g_liveBg; g_liveBg = nullptr; g_liveBgPath.clear(); g_parts.clear();
    InvalidateRect(nullptr, nullptr, TRUE);
}
static HWND desktopLayer() {
    HWND progman = FindWindowW(L"Progman", nullptr); if (!progman) return nullptr;
    SendMessageTimeoutW(progman, 0x052C, 0, 0, SMTO_NORMAL, 1000, nullptr);   // asks Explorer to create the WorkerW layer
    HWND worker = nullptr;
    EnumWindows([](HWND top, LPARAM lp) -> BOOL {
        if (FindWindowExW(top, nullptr, L"SHELLDLL_DefView", nullptr)) { *(HWND*)lp = FindWindowExW(nullptr, top, L"WorkerW", nullptr); }
        return TRUE; }, (LPARAM)&worker);
    if (!worker) worker = FindWindowExW(progman, nullptr, L"WorkerW", nullptr);   // newer Windows 11 builds
    return worker;
}
static void startLiveWallpaper() {
    stopLiveWallpaper();
    if (!g_cfg.liveWall) return;
    HWND layer = desktopLayer();
    if (!layer) { notify(L"Live wallpaper", L"This Windows build doesn't let Wintux draw behind the desktop icons."); g_cfg.liveWall = 0; return; }
    static bool reg = false;
    if (!reg) { WNDCLASSW wc{}; wc.lpfnWndProc = DefWindowProcW; wc.hInstance = g_inst; wc.lpszClassName = L"WintuxLive"; RegisterClassW(&wc); reg = true; }
    g_liveW = g_mon.right - g_mon.left; g_liveH = g_mon.bottom - g_mon.top;
    POINT o{ g_mon.left, g_mon.top }; ScreenToClient(layer, &o);
    g_liveWnd = CreateWindowExW(0, L"WintuxLive", L"", WS_CHILD | WS_VISIBLE, o.x, o.y, g_liveW, g_liveH, layer, nullptr, g_inst, nullptr);
    if (!g_liveWnd) { notify(L"Live wallpaper", L"Couldn't start the live wallpaper."); return; }
    BITMAPINFO bi{}; bi.bmiHeader = { sizeof(BITMAPINFOHEADER), g_liveW, -g_liveH, 1, 32, BI_RGB };
    g_liveDC = CreateCompatibleDC(nullptr); g_liveBmp = CreateDIBSection(g_liveDC, &bi, DIB_RGB_COLORS, &g_liveBits, nullptr, 0); g_liveOld = (HBITMAP)SelectObject(g_liveDC, g_liveBmp);
    int counts[] = { 0, 220, 70, 260, 45, 260 };
    g_parts.resize(counts[g_cfg.liveWall] * g_liveW / 1920);
    for (auto& p : g_parts) spawn(p, true);
    SetTimer(g_root, 4, 33, nullptr);   // ~30 frames per second
}

static void toggleCalendar(RECT bar, int clockX);
static void showSplash(int style);
static void bootLogoGuide();
static void showQuick(RECT bar, int cx);
static void startOverlay();
static void pvHover(int item);
static void hidePreview();
static void wallFadeBegin();
static void wallFadeEnd();
static void showNowPlaying(RECT bar, int x);
static void showSettings();
static bool isAutostart();
static void setAutostart(bool on);
static void themeMenu(HWND owner, POINT pt, int forced = 0) {   // forced: run a menu command directly (used by Wintux Center)
    HMENU m = CreatePopupMenu();
    auto sub = [](HMENU parent, const wchar_t* name) { HMENU h = CreatePopupMenu(); AppendMenuW(parent, MF_POPUP, (UINT_PTR)h, name); return h; };
    auto item = [](HMENU h, UINT id, const wchar_t* t, bool checked) { AppendMenuW(h, MF_STRING | (checked ? MF_CHECKED : 0), id, t); };
    item(m, 601, L"Wintux Settings\x2026", false);
    item(m, 600, L"Wintux Center (help and tour)\x2026", false);
    item(m, 610, L"Start Wintux when Windows starts", isAutostart());
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    HMENU looks = sub(m, L"Look");
    for (int i = 0; i < NTHEMES; i++) item(looks, 100 + i, THEMES[i].name, i == g_theme);
    HMENU pal = sub(m, L"Color scheme");
    for (int i = 0; i < NPALETTES; i++) item(pal, 110 + i, PALETTES[i].name, i == g_cfg.palette);
    HMENU panel = sub(m, L"Panel");
    item(panel, 120, L"Position: look default", g_cfg.barPos == 0); item(panel, 121, L"Position: top", g_cfg.barPos == 1); item(panel, 122, L"Position: bottom", g_cfg.barPos == 2);
    AppendMenuW(panel, MF_SEPARATOR, 0, nullptr);
    item(panel, 125, L"Size: compact", g_cfg.barSize == 0); item(panel, 126, L"Size: normal", g_cfg.barSize == 1); item(panel, 127, L"Size: large", g_cfg.barSize == 2);
    AppendMenuW(panel, MF_SEPARATOR, 0, nullptr);
    const int alphas[] = { 100, 90, 75, 60 };
    for (int i = 0; i < 4; i++) item(panel, 130 + i, (L"Opacity: " + std::to_wstring(alphas[i]) + L"%").c_str(), g_cfg.barAlpha == alphas[i]);
    AppendMenuW(panel, MF_SEPARATOR, 0, nullptr);
    item(panel, 135, L"CPU and RAM meters", g_cfg.cpuWidget); item(panel, 136, L"Show seconds", g_cfg.seconds);
    item(panel, 260, L"Floating (rounded, with a gap)", g_cfg.floating);
    item(panel, 261, L"Battery percentage", g_cfg.batPct);
    AppendMenuW(panel, MF_SEPARATOR, 0, nullptr);
    item(panel, 262, L"Bar color: look's color", g_cfg.barColor == 0);
    static const std::pair<const wchar_t*, ARGB> barCols[] = { {L"Bar color: black", 0xFF000000}, {L"Bar color: graphite", 0xFF2B2B2F}, {L"Bar color: white", 0xFFF2F2F2},
        {L"Bar color: green", 0xFF1F7A4D}, {L"Bar color: blue", 0xFF1E5BB8}, {L"Bar color: teal", 0xFF0F766E}, {L"Bar color: purple", 0xFF6B2FA3},
        {L"Bar color: pink", 0xFFB3245C}, {L"Bar color: red", 0xFFA52A2A}, {L"Bar color: orange", 0xFFC2561A} };
    bool knownCol = g_cfg.barColor == 0;
    for (int i = 0; i < 10; i++) { bool on = g_cfg.barColor == barCols[i].second; knownCol |= on; item(panel, 300 + i, barCols[i].first, on); }
    item(panel, 310, L"Bar color: accent", g_cfg.barColor == (T().accent | 0xFF000000) && !knownCol);
    item(panel, 263, L"Bar color: custom\x2026", !knownCol);
    item(panel, 264, L"Glass (blur behind the bar)", g_cfg.barGlass);
    HMENU tb = sub(m, L"Top bar items");
    const wchar_t* acts[] = { L"Activities: look default", L"Activities: text", L"Activities: Wintux logo", L"Activities: workspace dots", L"Activities: hidden" };
    for (int i = 0; i < 5; i++) item(tb, 270 + i, acts[i], g_cfg.actStyle == i);
    AppendMenuW(tb, MF_SEPARATOR, 0, nullptr);
    auto inZone = [](const wstring& z, const wchar_t* id) { return (L"," + lower(z) + L",").find(L"," + wstring(id) + L",") != wstring::npos; };
    item(tb, 280, L"Clock: left", inZone(g_cfg.zoneL, L"clock")); item(tb, 281, L"Clock: center", inZone(g_cfg.zoneC, L"clock")); item(tb, 282, L"Clock: right", inZone(g_cfg.zoneR, L"clock"));
    item(tb, 283, L"Clock: weekday", g_cfg.clkWeekday); item(tb, 284, L"Clock: date", g_cfg.clkDate);
    item(tb, 285, L"Clock: 24-hour", g_cfg.clk24 == 1); item(tb, 286, L"Clock: 12-hour", g_cfg.clk24 == 0); item(tb, 287, L"Clock: like Windows", g_cfg.clk24 < 0);
    item(tb, 288, L"Clock: bold", g_cfg.clkBold);
    AppendMenuW(tb, MF_SEPARATOR, 0, nullptr);
    item(tb, 290, L"Show app name", inZone(g_cfg.zoneL + L"," + g_cfg.zoneC + L"," + g_cfg.zoneR, L"appname"));
    item(tb, 291, L"Show search button", inZone(g_cfg.zoneL + L"," + g_cfg.zoneC + L"," + g_cfg.zoneR, L"search"));
    item(tb, 292, L"Show power button", inZone(g_cfg.zoneL + L"," + g_cfg.zoneC + L"," + g_cfg.zoneR, L"power"));
    AppendMenuW(tb, MF_SEPARATOR, 0, nullptr);
    HMENU fm = sub(m, L"Font");
    static vector<wstring> fonts;
    if (fonts.empty()) for (const wchar_t* f : { L"Segoe UI Variable Display", L"Segoe UI", L"Bahnschrift", L"Inter", L"Ubuntu", L"Cantarell", L"Noto Sans", L"Roboto",
                                                 L"JetBrains Mono", L"Cascadia Mono", L"Consolas", L"Fira Code", L"Arial", L"Verdana", L"Trebuchet MS", L"Georgia", L"Comic Sans MS" }) {
        FontFamily ff(f); if (ff.IsAvailable()) fonts.push_back(f); }    // only fonts installed on this PC
    item(fm, 400, L"Look's font", g_cfg.font.empty());
    bool knownFont = g_cfg.font.empty();
    for (size_t i = 0; i < fonts.size() && i < 40; i++) { bool on = g_cfg.font == fonts[i]; knownFont |= on; item(fm, 401 + (UINT)i, fonts[i].c_str(), on); }
    item(fm, 399, L"Any font on this PC\x2026", !knownFont);
    AppendMenuW(fm, MF_SEPARATOR, 0, nullptr);
    item(fm, 450, L"Size: small", g_cfg.fontSize == 0); item(fm, 451, L"Size: normal", g_cfg.fontSize == 1); item(fm, 452, L"Size: large", g_cfg.fontSize == 2);
    HMENU mm = sub(tb, L"System monitor (CPU, RAM, Disk)");
    item(mm, 460, L"Show in the bar", g_cfg.cpuWidget);
    AppendMenuW(mm, MF_SEPARATOR, 0, nullptr);
    item(mm, 461, L"CPU", g_cfg.mCpu); item(mm, 462, L"RAM", g_cfg.mRam); item(mm, 463, L"Disk (C:)", g_cfg.mDisk);
    AppendMenuW(mm, MF_SEPARATOR, 0, nullptr);
    item(mm, 465, L"Style: bars", g_cfg.meterStyle == 0); item(mm, 466, L"Style: numbers", g_cfg.meterStyle == 1); item(mm, 467, L"Style: bars + numbers", g_cfg.meterStyle == 2);
    item(mm, 468, L"Open Task Manager when clicked", false);
    item(tb, 295, L"Reset top bar layout", false);
    item(tb, 296, L"Edit layout in settings.ini\x2026", false);
    HMENU ist = sub(m, L"Icon style");
    const wchar_t* isn[] = { L"Default", L"Dark", L"Clear", L"Tinted" };
    for (int i = 0; i < 4; i++) item(ist, 170 + i, isn[i], g_cfg.iconStyle == i);
    AppendMenuW(ist, MF_SEPARATOR, 0, nullptr);
    static const std::pair<const wchar_t*, ARGB> tints[] = { {L"Tint: accent color", 0}, {L"Tint: red", 0xFFFF453A}, {L"Tint: orange", 0xFFFF9F0A},
        {L"Tint: yellow", 0xFFFFD60A}, {L"Tint: green", 0xFF32D74B}, {L"Tint: mint", 0xFF63E6E2}, {L"Tint: blue", 0xFF0A84FF},
        {L"Tint: purple", 0xFFBF5AF2}, {L"Tint: pink", 0xFFFF375F}, {L"Tint: graphite", 0xFF98989D} };
    bool known = false;
    for (int i = 0; i < 10; i++) { bool on = g_cfg.tint == tints[i].second; known |= on; item(ist, 180 + i, tints[i].first, on); }
    item(ist, 178, L"Tint: from wallpaper", g_cfg.tint == 1); known |= g_cfg.tint == 1;
    item(ist, 179, L"Tint: custom color\x2026", !known);
    HMENU dock = sub(m, L"Dock");
    const wchar_t* dp[] = { L"Position: look default", L"Hidden", L"Left", L"Bottom", L"Right" };
    for (int i = 0; i < 5; i++) item(dock, 140 + i, dp[i], g_cfg.dockPos == i);
    AppendMenuW(dock, MF_SEPARATOR, 0, nullptr);
    item(dock, 145, L"Icons: small", g_cfg.dockSize == 0); item(dock, 146, L"Icons: normal", g_cfg.dockSize == 1); item(dock, 147, L"Icons: large", g_cfg.dockSize == 2);
    AppendMenuW(dock, MF_SEPARATOR, 0, nullptr);
    item(dock, 148, L"Hide when a window covers it", g_cfg.dockAutohide);
    AppendMenuW(dock, MF_SEPARATOR, 0, nullptr);
    const wchar_t* dstyles[] = { L"Style: glass", L"Style: music bars (reacts to sound)", L"Style: neon wave (reacts to sound)", L"Style: VU peaks (reacts to sound)", L"Style: bass pulse (reacts to sound)", L"Style: invisible (icons only)", L"Style: frosted glass + song tab" };
    for (int i = 0; i < 7; i++) item(dock, 480 + i, dstyles[i], g_cfg.dockStyle == i);
    HMENU lw = sub(m, L"Live wallpaper");
    const wchar_t* lws[] = { L"Off", L"Snow", L"Sakura petals", L"Rain", L"Fireflies", L"Twinkling stars" };
    for (int i = 0; i < 6; i++) item(lw, 490 + i, lws[i], g_cfg.liveWall == i);
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    item(m, 150, L"Change wallpaper\x2026", false);
    item(m, 154, L"Next wallpaper", false);
    item(m, 158, L"Wallpaper carousel (Super+Shift+W)", false);
    item(m, 155, L"Send a test notification", false);
    item(m, 151, L"Make Windows apps dark too", g_cfg.syncDark);
    item(m, 153, L"Ctrl+Alt+\x2190/\x2192 switches workspaces", g_cfg.workspaceKeys);
    item(m, 152, L"Edit keyboard shortcuts\x2026", false);
    item(m, 156, L"Tiling windows (Super+T)", g_tiling);
    item(m, 157, L"Pixel rain wallpaper", false);
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    item(m, 201, L"Show Applications", false); item(m, 202, L"Task Manager", false); item(m, 203, L"Windows Settings", false);
    item(m, 204, L"About Wintux", false);
    item(m, 205, L"Power and session\x2026", false);
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    item(m, 299, L"Quit Wintux (restore Windows taskbar)", false);
    if (!forced) SetForegroundWindow(owner);
    int cmd = forced ? forced : TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, owner, nullptr);
    DestroyMenu(m);
    bool rebuild = true;
    if (cmd >= 100 && cmd < 100 + NTHEMES) {
        bool wasIsl = THEMES[g_theme].islands; g_theme = cmd - 100;
        if (THEMES[g_theme].islands) {        // the rice's bar: workspaces + window | clock + music | network, volume, battery
            g_cfg.zoneL = L"workspaces,title"; g_cfg.zoneC = L"clock,visualizer,nowplaying"; g_cfg.zoneR = L"wifi,net,volume,battery";
            g_cfg.clk24 = 1; g_cfg.clkBold = false; g_cfg.clkWeekday = true; g_cfg.clkDate = true;
            if (!g_tiling) toggleTiling();
            PostMessageW(g_root, WM_APP + 10, 0, 0);       // offer the pixel wallpaper
        } else if (wasIsl) {
            g_cfg.zoneL = L"activities,appname"; g_cfg.zoneC = L"clock"; g_cfg.zoneR = L"meters,status"; g_cfg.clkBold = true; g_cfg.clk24 = -1;
            if (g_tiling) toggleTiling();
        }
    }
    else if (cmd == 610) { bool on = !isAutostart(); setAutostart(on); rebuild = false;
        notify(on ? L"Wintux starts with Windows" : L"Wintux won't start with Windows", on ? L"It will open by itself when you sign in." : L"Open Wintux.exe yourself when you want it."); }
    else if (cmd == 601) { rebuild = false; showSettings(); }
    else if (cmd == 158) { rebuild = false; showWallCarousel(); }
    else if (cmd >= 640 && cmd <= 644) { iniSet(L"pvStyle", std::to_wstring(cmd - 640)); g_iniTime = iniStamp(); rebuild = false; }
    else if (cmd >= 650 && cmd <= 653) { iniSet(L"btnStyle", std::to_wstring(cmd - 650)); g_iniTime = iniStamp(); rebuild = false; }
    else if (cmd >= 700 && cmd <= 704) { iniSet(L"splashStyle", std::to_wstring(cmd - 700)); g_iniTime = iniStamp(); rebuild = false; if (cmd > 700) showSplash(cmd - 700); }
    else if (cmd == 706) { rebuild = false; bootLogoGuide(); }
    else if (cmd == 705) { rebuild = false; showSplash(std::max(1, iniInt(L"splashStyle", 1))); }
    else if (cmd == 657) { iniSet(L"btnAllApps", iniInt(L"btnAllApps", 1) ? L"0" : L"1"); g_iniTime = iniStamp(); rebuild = false; }
    else if (cmd >= 660 && cmd <= 662) { iniSet(L"startStyle", std::to_wstring(cmd - 660)); g_iniTime = iniStamp(); rebuild = false; }
    else if (cmd >= 680 && cmd <= 688) { iniSet(L"dockSkin", std::to_wstring(cmd - 680)); g_iniTime = iniStamp(); }
    else if (cmd == 689) { iniSet(L"dockMagnify", iniInt(L"dockMagnify", 1) ? L"0" : L"1"); g_iniTime = iniStamp(); rebuild = false; }
    else if (cmd >= 670 && cmd <= 676) { iniSet(L"gridStyle", std::to_wstring(cmd - 670)); g_iniTime = iniStamp(); rebuild = false; if (g_dock) paintDock(); }
    else if (cmd == 655 || cmd == 656) { iniSet(L"btnLeft", cmd == 655 ? L"1" : L"0"); g_iniTime = iniStamp(); rebuild = false; }
    else if (cmd == 620) { iniSet(L"npIcon", iniInt(L"npIcon", 1) ? L"0" : L"1"); g_iniTime = iniStamp(); }
    else if (cmd >= 630 && cmd <= 633) { iniSet(L"workspaces", std::to_wstring(cmd - 627)); g_iniTime = iniStamp(); }
    else if (cmd >= 110 && cmd < 110 + NPALETTES) { g_cfg.palette = cmd - 110; if (g_cfg.palette == PAL_MATERIAL) materialFromWallpaper(); }
    else if (cmd >= 120 && cmd <= 122) g_cfg.barPos = cmd - 120;
    else if (cmd >= 125 && cmd <= 127) g_cfg.barSize = cmd - 125;
    else if (cmd >= 130 && cmd <= 133) g_cfg.barAlpha = alphas[cmd - 130];
    else if (cmd == 135) g_cfg.cpuWidget = !g_cfg.cpuWidget;
    else if (cmd == 136) g_cfg.seconds = !g_cfg.seconds;
    else if (cmd == 260) g_cfg.floating = !g_cfg.floating;
    else if (cmd == 261) g_cfg.batPct = !g_cfg.batPct;
    else if (cmd == 262) g_cfg.barColor = 0;
    else if (cmd >= 300 && cmd <= 309) g_cfg.barColor = barCols[cmd - 300].second;
    else if (cmd == 310) g_cfg.barColor = THEMES[g_theme].accent | 0xFF000000;
    else if (cmd == 264) g_cfg.barGlass = !g_cfg.barGlass;
    else if (cmd == 263) {
        static COLORREF custom[16]; ARGB cur = g_cfg.barColor ? g_cfg.barColor : T().bar;
        CHOOSECOLORW cc{ sizeof cc }; cc.hwndOwner = owner; cc.lpCustColors = custom; cc.Flags = CC_FULLOPEN | CC_RGBINIT;
        cc.rgbResult = RGB((cur >> 16) & 255, (cur >> 8) & 255, cur & 255);
        if (ChooseColorW(&cc)) g_cfg.barColor = 0xFF000000 | (GetRValue(cc.rgbResult) << 16) | (GetGValue(cc.rgbResult) << 8) | GetBValue(cc.rgbResult); else cmd = 0;
    }
    else if (cmd >= 270 && cmd <= 274) g_cfg.actStyle = cmd - 270;
    else if (cmd >= 280 && cmd <= 282 || cmd >= 290 && cmd <= 292) {
        const wchar_t* id = cmd <= 282 ? L"clock" : cmd == 290 ? L"appname" : cmd == 291 ? L"search" : L"power";
        auto removeFrom = [&](wstring& z) { vector<wstring> keep; size_t a = 0; bool had = false;
            while (a <= z.size()) { size_t b = z.find(L',', a); wstring t = z.substr(a, b == wstring::npos ? wstring::npos : b - a);
                if (lower(t) == id) had = true; else if (!t.empty()) keep.push_back(t); if (b == wstring::npos) break; a = b + 1; }
            z.clear(); for (auto& k : keep) z += (z.empty() ? L"" : L",") + k; return had; };
        bool had = removeFrom(g_cfg.zoneL); had |= removeFrom(g_cfg.zoneC); had |= removeFrom(g_cfg.zoneR);
        auto add = [&](wstring& z, bool front) { z = front ? (wstring(id) + (z.empty() ? L"" : L",") + z) : (z + (z.empty() ? L"" : L",") + id); };
        if (cmd == 280) add(g_cfg.zoneL, false); else if (cmd == 281) add(g_cfg.zoneC, false); else if (cmd == 282) add(g_cfg.zoneR, true);
        else if (!had) { if (cmd == 290) add(g_cfg.zoneL, false); else if (cmd == 291) add(g_cfg.zoneL, true); else add(g_cfg.zoneR, false); }
    }
    else if (cmd == 283) g_cfg.clkWeekday = !g_cfg.clkWeekday;
    else if (cmd == 284) g_cfg.clkDate = !g_cfg.clkDate;
    else if (cmd == 285) g_cfg.clk24 = 1; else if (cmd == 286) g_cfg.clk24 = 0; else if (cmd == 287) g_cfg.clk24 = -1;
    else if (cmd == 288) g_cfg.clkBold = !g_cfg.clkBold;
    else if (cmd == 400) g_cfg.font.clear();
    else if (cmd >= 401 && cmd < 441) g_cfg.font = fonts[cmd - 401];
    else if (cmd == 399) {
        LOGFONTW lf{}; wcsncpy(lf.lfFaceName, g_uiFace, LF_FACESIZE - 1); lf.lfHeight = -16;
        CHOOSEFONTW cf{ sizeof cf }; cf.hwndOwner = owner; cf.lpLogFont = &lf; cf.Flags = CF_SCREENFONTS | CF_INITTOLOGFONTSTRUCT | CF_NOSTYLESEL | CF_NOSIZESEL;
        if (ChooseFontW(&cf)) g_cfg.font = lf.lfFaceName; else cmd = 0;
    }
    else if (cmd >= 450 && cmd <= 452) g_cfg.fontSize = cmd - 450;
    else if (cmd == 460) g_cfg.cpuWidget = !g_cfg.cpuWidget;
    else if (cmd == 461) { g_cfg.mCpu = !g_cfg.mCpu; g_cfg.cpuWidget = true; }
    else if (cmd == 462) { g_cfg.mRam = !g_cfg.mRam; g_cfg.cpuWidget = true; }
    else if (cmd == 463) { g_cfg.mDisk = !g_cfg.mDisk; g_cfg.cpuWidget = true; }
    else if (cmd >= 465 && cmd <= 467) { g_cfg.meterStyle = cmd - 465; g_cfg.cpuWidget = true; }
    else if (cmd == 468) { launch(L"taskmgr.exe"); cmd = 0; }
    else if (cmd == 295) { g_cfg.zoneL = L"activities,appname"; g_cfg.zoneC = L"clock"; g_cfg.zoneR = L"meters,status"; g_cfg.actStyle = 0; g_cfg.floating = false; g_cfg.barColor = 0; }
    else if (cmd == 296) { launch(L"notepad.exe", L"\"" + g_ini + L"\""); cmd = 0; }
    else if (cmd >= 140 && cmd <= 144) g_cfg.dockPos = cmd - 140;
    else if (cmd >= 145 && cmd <= 147) g_cfg.dockSize = cmd - 145;
    else if (cmd == 148) g_cfg.dockAutohide = !g_cfg.dockAutohide;
    else if (cmd >= 480 && cmd <= 486) { g_cfg.dockStyle = cmd - 480; if (T().dock_ == DOCK_NONE && g_cfg.dockStyle) g_cfg.dockPos = 3; }
    else if (cmd >= 490 && cmd <= 495) { g_cfg.liveWall = cmd - 490; saveConfig(); startLiveWallpaper(); cmd = 0; }
    else if (cmd == 151) { g_cfg.syncDark = !g_cfg.syncDark; syncWindowsDark(); }
    else if (cmd == 153) g_cfg.workspaceKeys = !g_cfg.workspaceKeys;
    else if (cmd >= 170 && cmd <= 173) { g_cfg.iconStyle = cmd - 170; clearStyledIcons(); }
    else if (cmd == 178) { g_cfg.tint = 1; g_cfg.iconStyle = 3; wallTintFromWallpaper(); clearStyledIcons(); }
    else if (cmd >= 180 && cmd <= 189) { g_cfg.tint = tints[cmd - 180].second; g_cfg.iconStyle = 3; clearStyledIcons(); }
    else if (cmd == 179) {
        static COLORREF custom[16];
        ARGB cur = tintColor();
        CHOOSECOLORW cc{ sizeof cc }; cc.hwndOwner = owner; cc.lpCustColors = custom; cc.Flags = CC_FULLOPEN | CC_RGBINIT;
        cc.rgbResult = RGB((cur >> 16) & 255, (cur >> 8) & 255, cur & 255);
        if (ChooseColorW(&cc)) { g_cfg.tint = 0xFF000000 | (GetRValue(cc.rgbResult) << 16) | (GetGValue(cc.rgbResult) << 8) | GetBValue(cc.rgbResult); g_cfg.iconStyle = 3; clearStyledIcons(); }
        else cmd = 0;
    }
    else {
        rebuild = false;
        if (cmd == 150) showWallPicker();
        else if (cmd == 154) nextWallpaper();
        else if (cmd == 155) notify(L"Hello from Wintux", L"Notifications slide in, pause on hover, click to dismiss.");
        else if (cmd == 152) launch(L"notepad.exe", L"\"" + g_ini + L"\"");
        else if (cmd == 156) toggleTiling();
        else if (cmd == 157) setWallpaper(makePixelWallpaper(), L"Pixel rain city");
        else if (cmd == 201) showLauncher();
        else if (cmd == 202) launch(L"taskmgr.exe");
        else if (cmd == 203) launch(L"ms-settings:");
        else if (cmd == 204) showAbout(owner);
        else if (cmd == 600) PostMessageW(g_root, WM_APP + 11, 0, 0);
        else if (cmd == 205) showSession();
        else if (cmd == 299) PostQuitMessage(0);
    }
    if (rebuild && cmd) { g_uiFace = g_cfg.font.empty() ? L"Segoe UI" : g_cfg.font.c_str(); applyFontScale(); saveConfig(); clearStyledIcons(); teardownShell(); buildShell();
        notify(L"Appearance updated", wstring(THEMES[g_theme].name) + L" \x2022 " + PALETTES[g_cfg.palette].name); }
}

// ------------------------------------------------------------------ Wintux Center: explains every feature, with buttons to try it
struct CBtn { const wchar_t* label; int cmd; int group; int value; };   // group/value: used to show which option is active
struct CPage { wchar_t glyph; const wchar_t* name; const wchar_t* title; const wchar_t* text; vector<CBtn> btns; };
static vector<CPage> g_pages;
static HWND g_centerWnd; static Surface g_centerS; static int g_cPage = 0, g_cHover = -1; static RECT g_cRc;
struct CHit { RectF rc; int kind, val; };    // kind 0 sidebar page, 1 button (val = cmd), 2 close, 3 next page
static vector<CHit> g_cHits;
static void buildPages() {
    if (!g_pages.empty()) return;
    g_pages = {
        { 0xE80F, L"Welcome", L"Welcome to Wintux",
          L"Wintux gives Windows the look and feel of Linux desktops like Ubuntu, Arch, Fedora and Hyprland. Your apps and files stay exactly the same: only the "
          L"taskbar, the app menu and the desktop change.\n\nThis Center explains every part. Pick a topic on the left, read a short explanation, and click a button to try it. "
          L"Nothing here can break Windows: quitting Wintux always brings your normal taskbar back.",
          { {L"Start the tour \x2192", -1, 0, 0}, {L"Open Wintux Settings", 601, 0, 0}, {L"Start Wintux with Windows", 610, 0, 0}, {L"Open the app menu", 201, 0, 0}, {L"Send a test notification", 155, 0, 0} } },
        { 0xE771, L"Looks", L"Pick a look",
          L"A look changes the whole desktop at once: where the bar is, the dock, the app menu, the colors and the wallpaper. "
          L"You can still change every detail afterwards.\n\nUbuntu: bar on top, dock on the left.  KDE: one panel at the bottom with a start menu.  "
          L"GNOME and Fedora: bar on top, dock at the bottom.  Caelestia: a slim bar on the left.  Pixel Rain: a tiling setup with a monospace bar.",
          { {L"Ubuntu", 100, 1, 0}, {L"Arch + KDE Plasma", 101, 1, 1}, {L"Arch + GNOME", 102, 1, 2}, {L"Fedora", 103, 1, 3}, {L"Caelestia", 104, 1, 4}, {L"Pixel Rain", 105, 1, 5} } },
        { 0xE790, L"Colors", L"Colors and icons",
          L"A color scheme repaints the bar, dock and accents. \"From wallpaper\" picks the colors from your wallpaper automatically, like Android's Material You.\n\n"
          L"Icon styles work like on a Mac: Dark makes light icons dark, Clear makes them glassy, Tinted paints every icon in one color.",
          { {L"Look's colors", 110, 2, 0}, {L"Nord", 111, 2, 1}, {L"Catppuccin", 112, 2, 2}, {L"Gruvbox", 113, 2, 3}, {L"Dracula", 114, 2, 4}, {L"Tokyo Night", 115, 2, 5}, {L"From wallpaper", 116, 2, 6},
            {L"Icons: default", 170, 3, 0}, {L"Icons: dark", 171, 3, 1}, {L"Icons: clear", 172, 3, 2}, {L"Icons: tinted", 173, 3, 3} } },
        { 0xE8A0, L"Top bar", L"The top bar",
          L"The bar shows the Activities button, the window you're using, the clock and your status icons. Click the clock for your calendar and notifications, "
          L"and click the status icons for Wi-Fi, sound and battery.\n\nYou can make it float, turn it into glass, change its font, add the CPU / RAM / Disk monitor, "
          L"and move the clock. For the full layout, edit the bar in settings.ini.",
          { {L"Floating bar", 260, 0, 0}, {L"Glass (blur)", 264, 0, 0}, {L"CPU / RAM / Disk monitor", 460, 0, 0}, {L"Choose a font", 399, 0, 0},
            {L"Clock left", 280, 0, 0}, {L"Clock center", 281, 0, 0}, {L"Clock right", 282, 0, 0}, {L"Custom bar color", 263, 0, 0}, {L"Edit layout", 296, 0, 0} } },
        { 0xE8FC, L"Dock", L"The dock",
          L"The dock holds your favorite apps. A dot under an icon means the app is open. Click to open or switch, click again to minimize, middle-click for a new window, "
          L"and right-click for more (like adding or removing favorites).\n\nThe music styles move with the sound coming from your speakers.",
          { {L"Left", 142, 4, 2}, {L"Bottom", 143, 4, 3}, {L"Right", 144, 4, 4}, {L"Hidden", 141, 4, 1},
            {L"Glass", 480, 5, 0}, {L"Music bars", 481, 5, 1}, {L"Neon wave", 482, 5, 2}, {L"VU peaks", 483, 5, 3}, {L"Bass pulse", 484, 5, 4}, {L"Invisible", 485, 5, 5} } },
        { 0xEB9F, L"Wallpaper", L"Wallpapers",
          L"Pick a picture from your PC or one Wintux makes for each look. The pixel rain city is drawn fresh every time.\n\nLive wallpapers add moving snow, petals, "
          L"rain, fireflies or stars behind your desktop icons. They pause by themselves when a window fills the screen, so games and videos don't slow down.",
          { {L"Change wallpaper", 150, 0, 0}, {L"Next wallpaper", 154, 0, 0}, {L"Pixel rain city", 157, 0, 0},
            {L"Live: off", 490, 6, 0}, {L"Snow", 491, 6, 1}, {L"Sakura", 492, 6, 2}, {L"Rain", 493, 6, 3}, {L"Fireflies", 494, 6, 4}, {L"Stars", 495, 6, 5} } },
        { 0xE737, L"Windows", L"Windows and workspaces",
          L"Tiling puts your windows side by side automatically, with no overlapping: the first one takes the left half and the others share the rest.\n\n"
          L"Workspaces are separate desktops (Windows calls them virtual desktops). Switch with Ctrl+Alt+Left/Right or Super+Alt+1, 2, 3.",
          { {L"Tiling on / off", 156, 7, 0}, {L"Make this window the big one", -2, 0, 0} } },
        { 0xE721, L"Search & keys", L"Search and keyboard shortcuts",
          L"Super = the Windows key.\n\nSuper (tap): open your apps     Alt+Space: search apps and files\nSuper+Enter: terminal     Super+Q: close window     Super+F: files\n"
          L"Super+T: tiling     Super+Shift+W: wallpapers     Super+Shift+E: power menu\nCtrl+Alt+Left/Right: switch workspace\n\n"
          L"You can change these or add your own in settings.ini, under [Keys].",
          { {L"Search now", 201, 0, 0}, {L"Edit shortcuts", 152, 0, 0} } },
        { 0xE897, L"Help", L"Help and safety",
          L"To quit Wintux, right-click the bar and choose Quit, or press Ctrl+Alt+Shift+F12. Your normal Windows taskbar comes back right away.\n\n"
          L"If Wintux ever crashes, a small guard brings the taskbar back for you. You can also run \"Wintux.exe --restore\".\n\n"
          L"All your choices are saved in %APPDATA%\\Wintux\\settings.ini.",
          { {L"About Wintux", 204, 0, 0}, {L"Open settings.ini", 152, 0, 0}, {L"Quit Wintux", 299, 0, 0} } },
    };
}
static bool cActive(const CBtn& b) {
    switch (b.group) {
    case 1: return g_theme == b.value;
    case 2: return g_cfg.palette == b.value;
    case 3: return g_cfg.iconStyle == b.value;
    case 4: return (g_cfg.dockPos ? g_cfg.dockPos : (THEMES[g_theme].dock_ == DOCK_LEFT ? 2 : THEMES[g_theme].dock_ == DOCK_BOTTOM ? 3 : THEMES[g_theme].dock_ == DOCK_RIGHT ? 4 : 1)) == b.value;
    case 5: return g_cfg.dockStyle == b.value;
    case 6: return g_cfg.liveWall == b.value;
    case 7: return g_tiling;
    }
    return false;
}
static void textWrap(Graphics* g, const wstring& s, RectF rc, REAL size, ARGB c) {
    FontFamily ff(g_uiFace); Font f(&ff, size * g_fontScale, FontStyleRegular, UnitPixel);
    StringFormat sf; SolidBrush b{ Color(c) }; g->DrawString(s.c_str(), -1, &f, rc, &sf, &b);
}
static void paintCenter() {
    buildPages();
    int W = g_cRc.right - g_cRc.left, H = g_cRc.bottom - g_cRc.top;
    Graphics* g = g_centerS.begin(W, H);
    g_cHits.clear();
    ARGB acc = T().accent;
    fillRound(g, 0xFA1E1E22, 0.5f, 0.5f, (REAL)W - 1, (REAL)H - 1, (REAL)S(16));
    GraphicsPath edge; roundRect(edge, 0.5f, 0.5f, (REAL)W - 1, (REAL)H - 1, (REAL)S(16)); Pen ep(Color(0x30FFFFFF), 1); g->DrawPath(&ep, &edge);
    // sidebar
    REAL sw = (REAL)S(210);
    fillRound(g, 0xFF26262C, (REAL)S(8), (REAL)S(8), sw - S(8), (REAL)H - S(16), (REAL)S(12));
    if (Bitmap* lb = logoBitmap()) { g->SetInterpolationMode(InterpolationModeNearestNeighbor); g->DrawImage(lb, (REAL)S(22), (REAL)S(20), (REAL)S(34), (REAL)S(34)); g->SetInterpolationMode(InterpolationModeHighQualityBicubic); }
    text(g, L"Wintux Center", (REAL)S(64), (REAL)S(18), sw - S(64), (REAL)S(22), (REAL)S(15), 0xFFFFFFFF, StringAlignmentNear, FontStyleBold);
    text(g, L"Help and settings", (REAL)S(64), (REAL)S(38), sw - S(64), (REAL)S(18), (REAL)S(11), 0x99FFFFFF);
    for (size_t i = 0; i < g_pages.size(); i++) {
        RectF rc((REAL)S(16), (REAL)S(70) + i * S(42), sw - S(24), (REAL)S(36));
        bool on = (int)i == g_cPage, hv = g_cHover == (int)g_cHits.size();
        if (on) fillRound(g, (acc & 0x00FFFFFF) | 0x40000000, rc.X, rc.Y, rc.Width, rc.Height, (REAL)S(9));
        else if (hv) fillRound(g, 0x18FFFFFF, rc.X, rc.Y, rc.Width, rc.Height, (REAL)S(9));
        glyph(g, g_pages[i].glyph, rc.X + S(6), rc.Y, (REAL)S(24), rc.Height, (REAL)S(14), on ? acc : 0xCCFFFFFF);
        text(g, g_pages[i].name, rc.X + S(38), rc.Y, rc.Width - S(40), rc.Height, (REAL)S(13), on ? 0xFFFFFFFF : 0xDDFFFFFF, StringAlignmentNear, on ? FontStyleBold : FontStyleRegular);
        g_cHits.push_back({ rc, 0, (int)i });
    }
    // close button
    RectF xr((REAL)W - S(46), (REAL)S(14), (REAL)S(30), (REAL)S(30));
    if (g_cHover == (int)g_cHits.size()) fillRound(g, 0xFFE5484D, xr.X, xr.Y, xr.Width, xr.Height, (REAL)S(15));
    text(g, L"\x2715", xr.X, xr.Y, xr.Width, xr.Height, (REAL)S(12), 0xFFFFFFFF, StringAlignmentCenter);
    g_cHits.push_back({ xr, 2, 0 });
    // page
    const CPage& pg = g_pages[g_cPage];
    REAL cx = sw + S(28), cw = (REAL)W - cx - S(28);
    text(g, wstring(L"Step ") + std::to_wstring(g_cPage + 1) + L" of " + std::to_wstring(g_pages.size()), cx, (REAL)S(22), cw, (REAL)S(18), (REAL)S(11), (acc & 0x00FFFFFF) | 0xDD000000, StringAlignmentNear, FontStyleBold);
    text(g, pg.title, cx, (REAL)S(40), cw - S(30), (REAL)S(36), (REAL)S(24), 0xFFFFFFFF, StringAlignmentNear, FontStyleBold);
    textWrap(g, pg.text, RectF(cx, (REAL)S(86), cw, (REAL)S(190)), (REAL)S(14), 0xDDFFFFFF);
    // buttons (wrap into rows)
    REAL bx = cx, by = (REAL)S(290), bh = (REAL)S(36);
    FontFamily ff(g_uiFace); Font bf(&ff, (REAL)S(13) * g_fontScale, FontStyleRegular, UnitPixel);
    for (auto& b : pg.btns) {
        RectF m; g->MeasureString(b.label, -1, &bf, PointF(0, 0), &m);
        REAL w = m.Width + S(30);
        if (bx + w > cx + cw) { bx = cx; by += bh + S(10); }
        RectF rc(bx, by, w, bh);
        bool act = cActive(b), hv = g_cHover == (int)g_cHits.size(), primary = b.cmd == -1;
        fillRound(g, primary || act ? acc : hv ? 0x30FFFFFF : 0x1CFFFFFF, rc.X, rc.Y, rc.Width, rc.Height, bh / 2);
        if (hv && (primary || act)) fillRound(g, 0x25FFFFFF, rc.X, rc.Y, rc.Width, rc.Height, bh / 2);
        text(g, b.label, rc.X, rc.Y, rc.Width, rc.Height, (REAL)S(13), primary || act ? 0xFF111111 : 0xFFFFFFFF, StringAlignmentCenter, act ? FontStyleBold : FontStyleRegular);
        g_cHits.push_back({ rc, 1, b.cmd });
        bx += w + S(10);
    }
    // footer: back / next
    REAL fy = (REAL)H - S(58);
    SolidBrush line{ Color(0x18FFFFFF) }; g->FillRectangle(&line, cx, fy - S(10), cw, (REAL)S(1));
    if (g_cPage > 0) {
        RectF rb(cx, fy, (REAL)S(110), (REAL)S(38));
        fillRound(g, g_cHover == (int)g_cHits.size() ? 0x30FFFFFF : 0x1CFFFFFF, rb.X, rb.Y, rb.Width, rb.Height, (REAL)S(19));
        text(g, L"\x2190 Back", rb.X, rb.Y, rb.Width, rb.Height, (REAL)S(13), 0xFFFFFFFF, StringAlignmentCenter);
        g_cHits.push_back({ rb, 3, g_cPage - 1 });
    }
    bool last = g_cPage + 1 >= (int)g_pages.size();
    RectF rn(cx + cw - S(150), fy, (REAL)S(150), (REAL)S(38));
    fillRound(g, acc, rn.X, rn.Y, rn.Width, rn.Height, (REAL)S(19));
    if (g_cHover == (int)g_cHits.size()) fillRound(g, 0x25FFFFFF, rn.X, rn.Y, rn.Width, rn.Height, (REAL)S(19));
    text(g, last ? L"Done" : (wstring(L"Next: ") + g_pages[g_cPage + 1].name).c_str(), rn.X, rn.Y, rn.Width, rn.Height, (REAL)S(13), 0xFF111111, StringAlignmentCenter, FontStyleBold);
    g_cHits.push_back({ rn, last ? 2 : 3, g_cPage + 1 });
    delete g;
    g_centerS.present(g_centerWnd, g_cRc.left, g_cRc.top);
}
static LRESULT CALLBACK CenterProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_KEYDOWN:
        if (w == VK_ESCAPE) ShowWindow(h, SW_HIDE);
        else if (w == VK_DOWN || w == VK_RIGHT) { g_cPage = std::min((int)g_pages.size() - 1, g_cPage + 1); paintCenter(); }
        else if (w == VK_UP || w == VK_LEFT) { g_cPage = std::max(0, g_cPage - 1); paintCenter(); }
        return 0;
    case WM_MOUSEMOVE: {
        TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE, h, 0 }; TrackMouseEvent(&t);
        int x = GET_X_LPARAM(l), y = GET_Y_LPARAM(l), hit = -1;
        for (size_t i = 0; i < g_cHits.size(); i++) if (g_cHits[i].rc.Contains((REAL)x, (REAL)y)) hit = (int)i;
        if (hit != g_cHover) { g_cHover = hit; paintCenter(); }
        return 0; }
    case WM_MOUSELEAVE: g_cHover = -1; paintCenter(); return 0;
    case WM_LBUTTONDOWN: {   // drag the window by its empty top area
        int x = GET_X_LPARAM(l), y = GET_Y_LPARAM(l); bool onHit = false;
        for (auto& c : g_cHits) if (c.rc.Contains((REAL)x, (REAL)y)) onHit = true;
        if (!onHit && y < S(80)) { ReleaseCapture(); SendMessageW(h, WM_NCLBUTTONDOWN, HTCAPTION, 0); }
        return 0; }
    case WM_MOVE: { RECT r; GetWindowRect(h, &r); int W = g_cRc.right - g_cRc.left, H = g_cRc.bottom - g_cRc.top; g_cRc = { r.left, r.top, r.left + W, r.top + H }; return 0; }
    case WM_LBUTTONUP: {
        if (g_cHover < 0 || g_cHover >= (int)g_cHits.size()) return 0;
        CHit c = g_cHits[g_cHover];
        if (c.kind == 0 || c.kind == 3) { g_cPage = c.val; paintCenter(); }
        else if (c.kind == 2) ShowWindow(h, SW_HIDE);
        else if (c.val == -1) { g_cPage = 1; paintCenter(); }
        else if (c.val == -2) swapWithMaster();
        else {
            POINT pt; GetCursorPos(&pt);
            if (c.val == 201) ShowWindow(h, SW_HIDE);
            themeMenu(h, pt, c.val);
            if (IsWindowVisible(h)) { paintCenter(); SetWindowPos(h, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE); }
        }
        return 0; }
    }
    return DefWindowProcW(h, m, w, l);
}
static void showCenter(int page = -1) {
    if (!g_centerWnd) {
        WNDCLASSW wc{}; wc.lpfnWndProc = CenterProc; wc.hInstance = g_inst; wc.lpszClassName = L"WintuxCenter"; wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
        wc.hIcon = LoadIconW(g_inst, MAKEINTRESOURCEW(1)); RegisterClassW(&wc);
        g_centerWnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_APPWINDOW, L"WintuxCenter", L"Wintux Center", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, g_inst, nullptr);
        int W = S(900), H = S(590);
        g_cRc = { g_mon.left + ((g_mon.right - g_mon.left) - W) / 2, g_mon.top + ((g_mon.bottom - g_mon.top) - H) / 2, 0, 0 };
        g_cRc.right = g_cRc.left + W; g_cRc.bottom = g_cRc.top + H;
    }
    if (page >= 0) g_cPage = page;
    paintCenter();
    ShowWindow(g_centerWnd, SW_SHOW);
    forceForeground(g_centerWnd);
}

static LRESULT CALLBACK PanelProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_MOUSEMOVE: {
        TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE, h, 0 }; TrackMouseEvent(&t);
        int x = GET_X_LPARAM(l), y = GET_Y_LPARAM(l), hit = -1;
        for (size_t i = 0; i < g_panelHits.size(); i++) if (g_panelHits[i].rc.Contains((REAL)x, (REAL)y)) hit = (int)i;
        if (hit != g_panelHover) { g_panelHover = hit; paintPanel(); }
        return 0; }
    case WM_MOUSELEAVE: g_panelHover = -1; paintPanel(); return 0;
    case WM_MOUSEWHEEL: {      // scroll over the volume to change it, over the workspaces to switch
        POINT pt{ GET_X_LPARAM(l), GET_Y_LPARAM(l) }; ScreenToClient(h, &pt);
        for (auto& p : g_panelHits) if (p.rc.Contains((REAL)pt.x, (REAL)pt.y)) {
            int d = GET_WHEEL_DELTA_WPARAM(w) > 0 ? 1 : -1;
            if (p.kind == 6) { volumeStep(2 * d); paintPanel(); }
            else if (p.kind == 7) { switchWorkspace(g_ws - d); paintPanel(); }
            break;
        }
        return 0; }
    case WM_LBUTTONUP: {
        int x = GET_X_LPARAM(l), y = GET_Y_LPARAM(l);
        for (auto& p : g_panelHits) if (p.rc.Contains((REAL)x, (REAL)y)) {
            if (p.kind == 1) showLauncher();
            else if (p.kind == 2) { RECT wr; GetWindowRect(h, &wr); toggleCalendar(wr, (int)(p.rc.X + p.rc.Width / 2)); }   // calendar + notifications
            else if (p.kind == 3 || p.kind == 6) { RECT wr; GetWindowRect(h, &wr); showQuick(wr, T().vbar ? (int)(p.rc.Y + p.rc.Height / 2) : (int)(p.rc.X + p.rc.Width / 2)); }   // Wintux quick settings
            else if (p.kind == 4) showSession();
            else if (p.kind == 9) launch(L"taskmgr.exe");
            else if (p.kind == 7) { switchWorkspace((int)(INT_PTR)p.win); paintPanel(); }
            else if (p.kind == 11) sendKeys({ VK_LWIN, VK_TAB });     // Task View: all virtual desktops
            else if (p.kind == 8) { RECT wr; GetWindowRect(h, &wr); showNowPlaying(wr, (int)(p.rc.X + p.rc.Width / 2)); }   // song card with controls
            else if (p.kind == 5 && p.win) {       // app menu: like GNOME's old app menu
                HMENU mnu = CreatePopupMenu(); AppendMenuW(mnu, MF_STRING, 1, L"New Window"); AppendMenuW(mnu, MF_STRING, 2, L"Minimize");
                AppendMenuW(mnu, MF_STRING, 3, IsZoomed(p.win) ? L"Restore" : L"Maximize"); AppendMenuW(mnu, MF_SEPARATOR, 0, nullptr); AppendMenuW(mnu, MF_STRING, 4, L"Quit");
                POINT pt; GetCursorPos(&pt); SetForegroundWindow(h);
                int c = TrackPopupMenu(mnu, TPM_RETURNCMD, pt.x, pt.y, 0, h, nullptr); DestroyMenu(mnu);
                if (c == 1) { wstring e = exeOf(p.win); if (!e.empty()) launch(e); }
                else if (c == 2) ShowWindow(p.win, SW_MINIMIZE);
                else if (c == 3) { ShowWindow(p.win, IsZoomed(p.win) ? SW_RESTORE : SW_MAXIMIZE); activate(p.win); }
                else if (c == 4) PostMessageW(p.win, WM_CLOSE, 0, 0);
            }
            else if (p.kind == 10) { if (p.win == rootFg() && !IsIconic(p.win)) ShowWindow(p.win, SW_MINIMIZE); else activate(p.win); }
            break;
        }
        refresh(); return 0; }
    case WM_MBUTTONUP: {
        int x = GET_X_LPARAM(l), y = GET_Y_LPARAM(l);
        for (auto& p : g_panelHits) if (p.kind == 10 && p.rc.Contains((REAL)x, (REAL)y)) PostMessageW(p.win, WM_CLOSE, 0, 0);
        return 0; }
    case WM_RBUTTONUP: { POINT pt; GetCursorPos(&pt); themeMenu(h, pt); return 0; }
    case WM_APPBAR:
        if (w == ABN_POSCHANGED && T().vbar) { RECT r = g_mon; r.right = r.left + g_panelH; appbarSet(h, ABE_LEFT, r); }
        else if (w == ABN_POSCHANGED) { RECT r = g_mon; if (T().barTop) r.bottom = r.top + g_panelH; else r.top = r.bottom - g_panelH; appbarSet(h, T().barTop ? ABE_TOP : ABE_BOTTOM, r); }
        return 0;
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    }
    return DefWindowProcW(h, m, w, l);
}

static LRESULT CALLBACK DockProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_TIMER:
        if (w == 21) { g_magAmt += (g_magTarget - g_magAmt) * 0.22f; if (fabsf(g_magTarget - g_magAmt) < 0.01f) { g_magAmt = g_magTarget; KillTimer(h, 21); } paintDock(); }
        return 0;
    case WM_MOUSEMOVE: {
        TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE, h, 0 }; TrackMouseEvent(&t);
        if (skinMagnify()) { g_magX = (REAL)GET_X_LPARAM(l); g_magTarget = GET_Y_LPARAM(l) > (g_dockRc.bottom - g_dockRc.top) - dockCell() - S(30) ? 1.f : 0.f;
            if (g_magAmt != g_magTarget) SetTimer(h, 21, 15, nullptr); paintDock(); }
        int hit = dockHit(GET_X_LPARAM(l), GET_Y_LPARAM(l));
        if (hit != g_dockHover) {
            g_dockHover = hit; paintDock();
            pvHover(hit);
            if (g_pvWnd && IsWindowVisible(g_pvWnd)) showTip(L"", 0, 0, false);
            else if (hit < 0 || hit == NP_IDX) showTip(L"", 0, 0, false);
            else {
                wstring name = hit == GRID_IDX ? L"Show Applications" : g_dockItems[hit].name;
                int cell = dockCell();
                if (vertDock()) {
                    int cy = hit == GRID_IDX ? g_dockRc.bottom - cell / 2 - S(8) : g_dockRc.top + (int)g_dockItems[hit].rc.Y + cell / 2;
                    if (T().dock_ == DOCK_RIGHT) showTip(name, g_dockRc.left - S(8) - S((int)name.size() * 7 + 26), cy, true);
                    else showTip(name, g_dockRc.right + S(8), cy, true);
                } else {
                    RectF rr = hit == GRID_IDX ? g_gridRc : g_dockItems[hit].rc;
                    int cx = rr.Width > 0 ? g_dockRc.left + (int)(rr.X + rr.Width / 2) : (hit == GRID_IDX ? g_dockRc.right - cell / 2 - S(10) : g_dockRc.left + (int)g_dockItems[hit].rc.X + cell / 2);
                    int ty = dockSkin() ? g_dockRc.top + (int)rr.Y - S(skinMagnify() ? 30 : 6) : g_dockRc.top - S(6);
                    if (skinWin(dockSkin())) ty = g_dockRc.top - S(6);
                    showTip(name, cx, ty, false);
                }
            }
        }
        return 0; }
    case WM_MOUSELEAVE: g_dockHover = -1; showTip(L"", 0, 0, false); if (skinMagnify()) { g_magTarget = 0; SetTimer(h, 21, 15, nullptr); } paintDock(); return 0;
    case WM_LBUTTONUP: {
        int hit = dockHit(GET_X_LPARAM(l), GET_Y_LPARAM(l));
        showTip(L"", 0, 0, false); hidePreview();
        if (hit == GRID_IDX) { showLauncher(); return 0; }
        if (hit == NP_IDX) { showNowPlaying(g_dockRc, S(8) + g_dockTab / 2); return 0; }
        if (hit < 0) return 0;
        hideLauncher();
        auto& d = g_dockItems[hit];
        if (d.wins.empty()) launch(d.target);
        else {
            HWND fg = rootFg(); bool focused = std::find(d.wins.begin(), d.wins.end(), fg) != d.wins.end();
            if (focused && d.wins.size() == 1) ShowWindow(fg, SW_MINIMIZE);
            else if (focused) { activate(d.wins.back()); }           // cycle through this app's windows
            else activate(d.wins.front());
        }
        refresh(); return 0; }
    case WM_MBUTTONUP: { int hit = dockHit(GET_X_LPARAM(l), GET_Y_LPARAM(l)); if (hit >= 0 && hit != GRID_IDX && hit != NP_IDX) launch(g_dockItems[hit].target); return 0; }
    case WM_RBUTTONUP: {
        int hit = dockHit(GET_X_LPARAM(l), GET_Y_LPARAM(l));
        POINT pt; GetCursorPos(&pt);
        if (hit < 0 || hit == GRID_IDX || hit == NP_IDX) { themeMenu(h, pt); return 0; }
        showTip(L"", 0, 0, false);
        DockItem d = g_dockItems[hit];
        HMENU mnu = CreatePopupMenu();
        for (size_t i = 0; i < d.wins.size() && i < 10; i++) { wchar_t t[128]; GetWindowTextW(d.wins[i], t, 128); AppendMenuW(mnu, MF_STRING, 10 + i, t); }
        if (!d.wins.empty()) AppendMenuW(mnu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(mnu, MF_STRING, 1, L"New Window");
        AppendMenuW(mnu, MF_STRING, 2, d.pinned ? L"Remove from Favorites" : L"Add to Favorites");
        if (!d.wins.empty()) AppendMenuW(mnu, MF_STRING, 3, d.wins.size() > 1 ? L"Quit All Windows" : L"Quit");
        SetForegroundWindow(h);
        int c = TrackPopupMenu(mnu, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, h, nullptr);
        DestroyMenu(mnu);
        if (c >= 10) activate(d.wins[c - 10]);
        else if (c == 1) launch(d.target);
        else if (c == 2) {
            if (d.pinned) g_pins.erase(g_pins.begin() + d.pinIdx);
            else g_pins.push_back({ d.name.size() > 40 ? fileName(d.target) : d.name, d.target, d.icon });
            savePins();
        } else if (c == 3) for (HWND x : d.wins) PostMessageW(x, WM_CLOSE, 0, 0);
        refresh(); return 0; }
    case WM_APPBAR:
        if (w == ABN_POSCHANGED && vertDock()) appbarSet(h, T().dock_ == DOCK_LEFT ? ABE_LEFT : ABE_RIGHT, g_dockRc);
        return 0;
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    }
    return DefWindowProcW(h, m, w, l);
}

static LRESULT CALLBACK LauncherProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_TIMER: if (w == 77) lnPresent(); else if (w == 78) paintLauncher(); return 0;
    case WM_ACTIVATE: if (LOWORD(w) == WA_INACTIVE) { HWND other = (HWND)l; if (other != g_dock && other != g_panel) hideLauncher(); } return 0;
    case WM_CHAR:
        if (w == 8) { if (!g_query.empty()) g_query.pop_back(); }
        else if (w >= 32) g_query += (wchar_t)w;
        else return 0;
        filterApps(); paintLauncher(); return 0;
    case WM_KEYDOWN: {
        int cols = 1;
        bool rows1 = listMode() || firstFileRow() >= 0;
        if (!rows1) cols = std::max(1, (int)(g_lnRc.right - g_lnRc.left - (vertDock() ? dockThick() : 0) - S(120)) / S(136));
        int n = (int)g_filtered.size();
        if (w == VK_ESCAPE) { if (!g_query.empty()) { g_query.clear(); filterApps(); paintLauncher(); } else hideLauncher(); }
        else if (w == VK_RETURN && (GetKeyState(VK_CONTROL) & 0x8000)) revealSelected(g_lnSel);
        else if (w == VK_RETURN) launchSelected(g_lnSel);
        else if (w == VK_RIGHT && !rows1) g_lnSel = std::min(n - 1, g_lnSel + 1);
        else if (w == VK_LEFT && !rows1) g_lnSel = std::max(0, g_lnSel - 1);
        else if (w == VK_DOWN) g_lnSel = std::min(n - 1, g_lnSel + cols);
        else if (w == VK_UP) g_lnSel = std::max(0, g_lnSel - cols);
        else if (w == VK_NEXT) g_lnScroll++;
        else if (w == VK_PRIOR) g_lnScroll = std::max(0, g_lnScroll - 1);
        else return 0;
        if (!rows1 && (w == VK_LEFT || w == VK_RIGHT || w == VK_UP || w == VK_DOWN)) {
            int perPage = (int)g_lnHits.size(); if (perPage > 0) {
                int rows = std::max(1, ((int)(g_lnRc.bottom - g_lnRc.top) - g_panelH - S(28 + 70) - (T().dock_ == DOCK_BOTTOM ? dockCell() + S(46) : S(30))) / S(132));
                g_lnScroll = g_lnSel / std::max(1, cols * rows);
            }
        }
        paintLauncher(); return 0; }
    case WM_MOUSEWHEEL: {
        int d = GET_WHEEL_DELTA_WPARAM(w) > 0 ? -1 : 1;
        g_lnScroll = std::max(0, g_lnScroll + (listMode() ? d * 3 : d));
        if (listMode()) g_lnSel = std::max(0, std::min((int)g_filtered.size() - 1, g_lnSel + d * 3));
        paintLauncher(); return 0; }
    case WM_MOUSEMOVE: {
        int x = GET_X_LPARAM(l), y = GET_Y_LPARAM(l), hit = -1;
        for (auto& hh : g_lnHits) if (hh.rc.Contains((REAL)x, (REAL)y)) hit = hh.app;
        if (hit != g_lnHover) { g_lnHover = hit; paintLauncher(); }
        return 0; }
    case WM_LBUTTONUP: {
        int x = GET_X_LPARAM(l), y = GET_Y_LPARAM(l);
        for (auto& hh : g_lnHits) if (hh.rc.Contains((REAL)x, (REAL)y)) {
            if (hh.app == -10) { hideLauncher(); SetSuspendState(FALSE, FALSE, FALSE); }
            else if (hh.app == -11) { hideLauncher(); launch(L"shutdown.exe", L"/r /t 0"); }
            else if (hh.app == -12) { hideLauncher(); launch(L"shutdown.exe", L"/s /t 0"); }
            else launchSelected(hh.app);
            return 0;
        }
        if (!listMode()) hideLauncher();
        return 0; }
    case WM_RBUTTONUP: {
        int x = GET_X_LPARAM(l), y = GET_Y_LPARAM(l);
        for (auto& hh : g_lnHits) if (hh.app >= 0 && hh.rc.Contains((REAL)x, (REAL)y) && g_filtered[hh.app] < 0) {
            HMENU mnu = CreatePopupMenu();
            AppendMenuW(mnu, MF_STRING, 1, L"Open"); AppendMenuW(mnu, MF_STRING, 2, L"Show in folder"); AppendMenuW(mnu, MF_STRING, 3, L"Copy path");
            POINT pt; GetCursorPos(&pt);
            int c = TrackPopupMenu(mnu, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, h, nullptr);
            DestroyMenu(mnu);
            if (c == 1) launchSelected(hh.app);
            if (c == 2) revealSelected(hh.app);
            if (c == 3 && OpenClipboard(h)) {
                const wstring& p = g_fileHits[-g_filtered[hh.app] - 1].path;
                HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, (p.size() + 1) * 2);
                if (mem) { memcpy(GlobalLock(mem), p.c_str(), (p.size() + 1) * 2); GlobalUnlock(mem); EmptyClipboard(); SetClipboardData(CF_UNICODETEXT, mem); }
                CloseClipboard();
            }
            return 0;
        }
        for (auto& hh : g_lnHits) if (hh.app >= 0 && hh.rc.Contains((REAL)x, (REAL)y)) {
            const App& a = g_apps[g_filtered[hh.app]];
            HMENU mnu = CreatePopupMenu();
            AppendMenuW(mnu, MF_STRING, 1, L"Open"); AppendMenuW(mnu, MF_STRING, 2, L"Add to Favorites (dock)");
            POINT pt; GetCursorPos(&pt);
            int c = TrackPopupMenu(mnu, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, h, nullptr);
            DestroyMenu(mnu);
            if (c == 1) launchSelected(hh.app);
            if (c == 2) { g_pins.push_back({ a.name, appTarget(a), appTarget(a) }); savePins(); refresh(); }
            return 0;
        }
        return 0; }
    }
    return DefWindowProcW(h, m, w, l);
}

// ------------------------------------------------------------------ Win key opens the launcher
static HHOOK g_kbHook;
static bool g_winDown = false, g_winCombo = false, g_needMask = false;
#define WM_RUNBIND (WM_APP + 3)
static bool down_(int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; }
static void sendRaw(vector<std::pair<WORD, bool>> keys) {      // (vk, up)
    vector<INPUT> in;
    for (auto& k : keys) { INPUT i{}; i.type = INPUT_KEYBOARD; i.ki.wVk = k.first; if (k.second) i.ki.dwFlags = KEYEVENTF_KEYUP;
        if (k.first == VK_LEFT || k.first == VK_RIGHT || k.first == VK_LWIN) i.ki.dwFlags |= KEYEVENTF_EXTENDEDKEY; in.push_back(i); }
    SendInput((UINT)in.size(), in.data(), sizeof(INPUT));
}
static LRESULT CALLBACK KbProc(int code, WPARAM w, LPARAM l) {
    if (code == HC_ACTION) {
        auto* k = (KBDLLHOOKSTRUCT*)l;
        if (!(k->flags & LLKHF_INJECTED)) {
            bool down = w == WM_KEYDOWN || w == WM_SYSKEYDOWN, isWin = k->vkCode == VK_LWIN || k->vkCode == VK_RWIN;
            bool isMod = k->vkCode == VK_SHIFT || k->vkCode == VK_LSHIFT || k->vkCode == VK_RSHIFT || k->vkCode == VK_CONTROL ||
                         k->vkCode == VK_LCONTROL || k->vkCode == VK_RCONTROL || k->vkCode == VK_MENU || k->vkCode == VK_LMENU || k->vkCode == VK_RMENU;
            if (isWin && down) { if (!g_winDown) { g_winDown = true; g_winCombo = false; g_needMask = false; } }
            else if (isWin && !down) {
                bool alone = g_winDown && !g_winCombo; g_winDown = false;
                if (alone || g_needMask) {
                    // swallow this Win-up, send a masking key then the Win-up so Start never opens
                    INPUT in[3]{};
                    in[0].type = in[1].type = in[2].type = INPUT_KEYBOARD;
                    in[0].ki.wVk = 0xFF; in[1].ki.wVk = 0xFF; in[1].ki.dwFlags = KEYEVENTF_KEYUP;
                    in[2].ki.wVk = (WORD)k->vkCode; in[2].ki.dwFlags = KEYEVENTF_KEYUP;
                    SendInput(3, in, sizeof(INPUT));
                    if (alone) PostMessageW(g_panel, WM_LAUNCHER, 0, 0);
                    return 1;
                }
            } else if (down && g_winDown && !isMod) {
                g_winCombo = true;
                bool sh = down_(VK_SHIFT), ct = down_(VK_CONTROL), al = down_(VK_MENU);
                for (size_t i = 0; i < g_binds.size(); i++) {
                    auto& b = g_binds[i];
                    if (b.vk == k->vkCode && b.shift == sh && b.ctrl == ct && b.alt == al) {
                        g_needMask = true;
                        PostMessageW(g_panel, WM_RUNBIND, (WPARAM)i, 0);
                        return 1;
                    }
                }
            } else if (down && !g_winDown && k->vkCode == VK_SPACE && (k->flags & LLKHF_ALTDOWN) && !down_(VK_CONTROL) && !down_(VK_SHIFT) && iniInt(L"altSpaceSearch", 1)) {
                PostMessageW(g_panel, WM_LAUNCHER, 1, 0);       // Alt+Space: search apps and files
                return 1;
            } else if (down && !g_winDown && g_cfg.workspaceKeys && (k->vkCode == VK_LEFT || k->vkCode == VK_RIGHT) &&
                       down_(VK_CONTROL) && down_(VK_MENU) && !down_(VK_SHIFT)) {
                // Linux-style Ctrl+Alt+Left/Right -> Windows virtual desktops (Ctrl+Win+Left/Right)
                WORD arrow = (WORD)k->vkCode;
                sendRaw({ {VK_MENU, true}, {VK_LWIN, false}, {arrow, false}, {arrow, true}, {VK_LWIN, true} });
                g_ws = std::max(1, std::min(9, g_ws + (arrow == VK_RIGHT ? 1 : -1)));
                return 1;
            }
        }
    }
    return CallNextHookEx(g_kbHook, code, w, l);
}
static void runBinding(size_t i) {
    if (i >= g_binds.size()) return;
    wstring c = g_binds[i].cmd;
    HWND fg = rootFg();
    wstring win = expand(L"%WINDIR%");
    if (c == L"@close") { if (fg && isAppWindow(fg)) PostMessageW(fg, WM_CLOSE, 0, 0); }
    else if (c == L"@minimize") { if (fg && isAppWindow(fg)) ShowWindow(fg, SW_MINIMIZE); }
    else if (c == L"@launcher") showLauncher();
    else if (c == L"@lock") LockWorkStation();
    else if (c == L"@wallpaper") showWallPicker();
    else if (c == L"@carousel") showWallCarousel();
    else if (c == L"@nextwall") nextWallpaper();
    else if (c == L"@session") showSession();
    else if (c == L"@tile") toggleTiling();
    else if (c == L"@center") showCenter();
    else if (c == L"@promote") swapWithMaster();
    else if (c.rfind(L"@workspace", 0) == 0) switchWorkspace(_wtoi(c.c_str() + 10));
    else if (c == L"@files") launch(win + L"\\explorer.exe");
    else if (c == L"@browser") launch(L"about:blank");
    else if (c == L"@terminal") {
        wstring wt = expand(L"%LOCALAPPDATA%\\Microsoft\\WindowsApps\\wt.exe");
        launch(exists(wt) ? wt : win + L"\\System32\\cmd.exe");
    } else {
        size_t sp = c.find(L' ');
        if (c[0] == L'"') { size_t q = c.find(L'"', 1); launch(c.substr(1, q - 1), q + 1 < c.size() ? c.substr(q + 1) : L""); }
        else if (sp != wstring::npos && c.rfind(L"shell:", 0) != 0) launch(c.substr(0, sp), c.substr(sp + 1));
        else launch(c);
    }
}

// ------------------------------------------------------------------ build / teardown
static HWND makeWin(const wchar_t* cls, WNDPROC proc, DWORD ex) {
    WNDCLASSW wc{}; wc.lpfnWndProc = proc; wc.hInstance = g_inst; wc.lpszClassName = cls; wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClassW(&wc);
    return CreateWindowExW(ex, cls, cls, WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, g_inst, nullptr);
}
static LRESULT CALLBACK RootProc(HWND h, UINT m, WPARAM w, LPARAM l);

static void setBlurBehind(HWND h, bool on) {
    struct ACCENT { int state, flags; DWORD color; int anim; };
    struct WCAD { int attr; void* data; SIZE_T size; };
    using SWCA = BOOL(WINAPI*)(HWND, WCAD*);
    static auto f = (SWCA)GetProcAddress(GetModuleHandleW(L"user32"), "SetWindowCompositionAttribute");
    if (!f) return;
    ACCENT a{ on ? 3 : 0, 0, 0, 0 };            // 3 = ACCENT_ENABLE_BLURBEHIND
    WCAD d{ 19, &a, sizeof a };                 // 19 = WCA_ACCENT_POLICY
    f(h, &d);
}
static void buildShell() {
    HMONITOR mon = MonitorFromPoint({ 0, 0 }, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO mi{ sizeof mi }; GetMonitorInfoW(mon, &mi); g_mon = mi.rcMonitor;
    hideTaskbar(true);
    computeTheme();
    g_panelH = S((int)((T().vbar ? 48 : T().kdeMenu ? 44 : 32) * sizeF(g_cfg.barSize))) + (g_cfg.floating && !T().vbar ? S(12) : 0);
    DWORD bar = WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_NOACTIVATE;
    g_panel = makeWin(L"WintuxPanel", PanelProc, bar);
    appbarNew(g_panel);
    RECT r = g_mon;
    if (T().vbar) { r.right = r.left + g_panelH; appbarSet(g_panel, ABE_LEFT, r); }
    else { if (T().barTop) r.bottom = r.top + g_panelH; else r.top = r.bottom - g_panelH; appbarSet(g_panel, T().barTop ? ABE_TOP : ABE_BOTTOM, r); }
    g_wins = listWindows();
    paintPanel(); ShowWindow(g_panel, SW_SHOWNOACTIVATE);
    if (g_cfg.barGlass && !T().vbar) setBlurBehind(g_panel, true);
    if (g_dock && g_cfg.dockStyle == 6) { setBlurBehind(g_dock, true);
        DWORD round = 2; DwmSetWindowAttribute(g_dock, 33, &round, sizeof round); }   // 33 = corner preference: round (Windows 11)
    if (T().dock_ != DOCK_NONE) {
        g_dock = makeWin(L"WintuxDock", DockProc, bar);
        g_dockItems = buildDock(g_wins);
        dockGeometry((int)g_dockItems.size());
        if (vertDock()) { appbarNew(g_dock); appbarSet(g_dock, T().dock_ == DOCK_LEFT ? ABE_LEFT : ABE_RIGHT, g_dockRc); }
        g_dockHidden = false; g_dockSlide = 0;
        paintDock(); ShowWindow(g_dock, SW_SHOWNOACTIVATE);
    }
    g_launcher = makeWin(L"WintuxLauncher", LauncherProc, WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED);
    g_tip = makeWin(L"WintuxTip", DefWindowProcW, WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT);
}
static void teardownShell() {
    if (g_dock) { appbarRemove(g_dock); DestroyWindow(g_dock); g_dock = nullptr; }
    if (g_panel) { appbarRemove(g_panel); DestroyWindow(g_panel); g_panel = nullptr; }
    if (g_launcher) { DestroyWindow(g_launcher); g_launcher = nullptr; }
    if (g_tip) { DestroyWindow(g_tip); g_tip = nullptr; }
}

static LRESULT CALLBACK RootProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_TASKBARCREATED) { hideTaskbar(true); return 0; }
    switch (m) {
    case WM_TIMER:
        if (w == 2) animateNotes();
        else if (w == 6) {     // dock auto-hide slide (hide: ease in, show: ease out with a tiny overshoot)
            float t = std::min(1.f, (GetTickCount() - g_dockSlideT0) / (g_dockHidden ? 260.f : 300.f));
            float e = g_dockHidden ? t * t * (3 - 2 * t) : 1 + 2.2f * powf(t - 1, 3) + 1.2f * powf(t - 1, 2);
            float target = g_dockHidden ? 1.f : 0.f;
            g_dockSlide = std::max(-0.06f, std::min(1.f, g_dockSlideFrom + (target - g_dockSlideFrom) * e));
            if (t >= 1) { g_dockSlide = target; KillTimer(h, 6); if (g_dockHidden) ShowWindow(g_dock, SW_HIDE); }
            if (g_dock && IsWindowVisible(g_dock)) paintDock();
        }
        else if (w == 4) liveFrame();
        else if (w == 3 && g_dock && !g_dockHidden && (g_cfg.dockStyle >= 1 && g_cfg.dockStyle <= 4 || g_cfg.dockStyle == 6)) { paintDock();
            if (g_panel && (L"," + g_cfg.zoneL + L"," + g_cfg.zoneC + L"," + g_cfg.zoneR + L",").find(L",visualizer,") != wstring::npos && !T().kdeMenu && !T().vbar) paintPanel(); }
        else if (w == 3) { if (g_panel && (L"," + g_cfg.zoneL + L"," + g_cfg.zoneC + L"," + g_cfg.zoneR + L",").find(L",visualizer,") != wstring::npos && !T().kdeMenu && !T().vbar) paintPanel(); }
        else refresh();
        return 0;
    case WM_APP + 11: showCenter(); return 0;
    case WM_APP + 20: showSettings(); return 0;
    case WM_APP + 30:      // GlassDesk menu opened: bring it to the front and close our dialog; if it never opens, the dialog stays
        if (g_gdShown) return 0;
        if (HWND gw = findGlassDeskWindow()) { g_gdShown = true; g_gdOpening = false; g_gdDlg = false; paintSettings();
            forceForeground(gw); SetWindowPos(gw, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW); }
        else if (w == 0) { g_gdShown = true; g_gdOpening = false; if (g_gdDlg) paintSettings(); }
        return 0;
    case WM_APP + 10:
        if (MessageBoxW(h, L"Use a pixel-art rainy city as your wallpaper too?\n(Wintux draws a new one each time.)", L"Pixel Rain", MB_YESNO | MB_ICONQUESTION | MB_TOPMOST) == IDYES)
            setWallpaper(makePixelWallpaper(), L"Pixel rain city");
        return 0;
    case WM_APP + 9:
        {   bool mat = g_cfg.palette == PAL_MATERIAL && materialFromWallpaper(), tin = g_cfg.tint == 1 && wallTintFromWallpaper();
            if (mat || tin) { clearStyledIcons(); teardownShell(); buildShell();
                if (mat) notify(L"Colors updated", L"Material You colors picked from your wallpaper."); } }
        return 0;
    case WM_HOTKEY: if (w == HOTKEY_QUIT || w == 2) PostQuitMessage(0); return 0;
    case WM_DISPLAYCHANGE: case WM_DPICHANGED: teardownShell(); buildShell(); return 0;
    case WM_SETTINGCHANGE: if (w == SPI_SETWORKAREA) return 0; break;
    case WM_ENDSESSION: if (w) { teardownShell(); hideTaskbar(false); } return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

static void loadConfig() {
    wstring tk = iniGet(L"theme", L"ubuntu");
    for (int i = 0; i < NTHEMES; i++) if (tk == THEMES[i].key) g_theme = i;
    wstring pn = iniGet(L"palette", L"");
    g_cfg.palette = 0; for (int i = 0; i < NPALETTES; i++) if (pn == PALETTES[i].name) g_cfg.palette = i;
    g_cfg.barPos = iniInt(L"barPos", 0); g_cfg.barSize = iniInt(L"barSize", 1); g_cfg.barAlpha = iniInt(L"barOpacity", 100);
    g_cfg.dockPos = std::max(0, std::min(4, iniInt(L"dockPos", 0))); g_cfg.dockSize = iniInt(L"dockSize", 1);
    g_cfg.dockAutohide = iniInt(L"dockAutohide", 1) != 0; g_cfg.cpuWidget = iniInt(L"cpuWidget", 0) != 0;
    g_cfg.seconds = iniInt(L"seconds", 0) != 0; g_cfg.syncDark = iniInt(L"syncDark", 0) != 0;
    g_cfg.workspaceKeys = iniInt(L"workspaceKeys", 1) != 0;
    g_cfg.iconStyle = std::max(0, std::min(3, iniInt(L"iconStyle", 0)));
    g_cfg.actStyle = std::max(0, std::min(4, iniInt(L"barActivities", 0))); g_cfg.actText = iniGet(L"barActivitiesText", L"Activities");
    g_cfg.clkWeekday = iniInt(L"barClockWeekday", 1) != 0; g_cfg.clkDate = iniInt(L"barClockDate", 1) != 0;
    g_cfg.clkBold = iniInt(L"barClockBold", 1) != 0; g_cfg.clk24 = iniInt(L"barClock24", -1);
    g_cfg.barGlass = iniInt(L"barGlass", 0) != 0;
    g_cfg.font = iniGet(L"font", L""); g_cfg.fontSize = std::max(0, std::min(2, iniInt(L"fontSize", 1)));
    g_cfg.mCpu = iniInt(L"meterCpu", 1) != 0; g_cfg.mRam = iniInt(L"meterRam", 1) != 0; g_cfg.mDisk = iniInt(L"meterDisk", 1) != 0;
    g_cfg.meterStyle = std::max(0, std::min(2, iniInt(L"meterStyle", 0)));
    g_cfg.dockStyle = std::max(0, std::min(6, iniInt(L"dockStyle", 0))); g_cfg.liveWall = std::max(0, std::min(5, iniInt(L"liveWallpaper", 0)));
    g_uiFace = g_cfg.font.empty() ? L"Segoe UI" : g_cfg.font.c_str();
    g_cfg.batPct = iniInt(L"barBatteryPercent", 1) != 0; g_cfg.floating = iniInt(L"barFloating", 0) != 0;
    { wstring c = iniGet(L"barColor", L""); g_cfg.barColor = c.empty() ? 0 : (0xFF000000 | (ARGB)wcstoul(c.c_str(), nullptr, 16)); }
    g_cfg.zoneL = iniGet(L"barLeft", L"activities,appname"); g_cfg.zoneC = iniGet(L"barCenter", L"clock"); g_cfg.zoneR = iniGet(L"barRight", L"meters,status");
    g_cfg.tint = (ARGB)wcstoul(iniGet(L"iconTint", L"0").c_str(), nullptr, 16);
    loadKeys();
    g_iniTime = iniStamp();
}

static void saveTaskbarState(LPARAM st) { if (!g_ini.empty()) iniSet(L"taskbarState", std::to_wstring((long long)st)); }
// Brings the Windows taskbar back. Used by the guard process when Wintux crashes or is killed,
// and by "Wintux.exe --restore" (or Ctrl+Alt+Shift+F11 while Wintux runs).
static void restoreTaskbarFromIni() {
    long long st = _wtoi64(iniGet(L"taskbarState", L"-1").c_str());
    g_oldTaskbarState = st >= 0 ? (LPARAM)st : ABS_ALWAYSONTOP;
    hideTaskbar(false);
    // free the screen space our app bars reserved
    SystemParametersInfoW(SPI_SETWORKAREA, 0, nullptr, SPIF_SENDCHANGE);
}
static LONG WINAPI crashFilter(EXCEPTION_POINTERS*) { hideTaskbar(false); return EXCEPTION_CONTINUE_SEARCH; }
static void initPaths() {
    wchar_t* appdata = nullptr; SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &appdata);
    wstring base = appdata; CoTaskMemFree(appdata);
    g_dir = base + L"\\Wintux";
    if (GetFileAttributesW(g_dir.c_str()) == INVALID_FILE_ATTRIBUTES && GetFileAttributesW((base + L"\\TuxShell").c_str()) != INVALID_FILE_ATTRIBUTES)
        MoveFileW((base + L"\\TuxShell").c_str(), g_dir.c_str());     // keep your settings from when the app was called TuxShell
    CreateDirectoryW(g_dir.c_str(), nullptr);
    g_ini = g_dir + L"\\settings.ini";
}
static int runGuard(DWORD pid) {
    HANDLE p = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!p) return 0;
    WaitForSingleObject(p, INFINITE);
    DWORD code = 0; GetExitCodeProcess(p, &code); CloseHandle(p);
    if (code != 0) {       // crashed or killed: put Windows back the way it was
        initPaths(); restoreTaskbarFromIni();
        MessageBoxW(nullptr, L"Wintux stopped unexpectedly, so the Windows taskbar was brought back.\n\nYou can start Wintux again any time.",
                    L"Wintux", MB_OK | MB_ICONINFORMATION | MB_TOPMOST);
    }
    return 0;
}
static void startGuard() {
    wchar_t exe[MAX_PATH]; GetModuleFileNameW(nullptr, exe, MAX_PATH);
    wstring cmd = L"\"" + wstring(exe) + L"\" --guard " + std::to_wstring(GetCurrentProcessId());
    STARTUPINFOW si{ sizeof si }; PROCESS_INFORMATION pi{};
    if (CreateProcessW(exe, &cmd[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW | BELOW_NORMAL_PRIORITY_CLASS, nullptr, nullptr, &si, &pi)) { CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
}

// ------------------------------------------------------------------ start with Windows (HKCU\...\Run, no admin needed)
static const wchar_t* RUNKEY = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static bool isAutostart() {
    HKEY k; if (RegOpenKeyExW(HKEY_CURRENT_USER, RUNKEY, 0, KEY_READ, &k)) return false;
    bool on = RegQueryValueExW(k, L"Wintux", nullptr, nullptr, nullptr, nullptr) == ERROR_SUCCESS; RegCloseKey(k); return on;
}
static void setAutostart(bool on) {
    HKEY k; if (RegCreateKeyExW(HKEY_CURRENT_USER, RUNKEY, 0, nullptr, 0, KEY_WRITE, nullptr, &k, nullptr)) return;
    if (on) { wchar_t exe[MAX_PATH]; GetModuleFileNameW(nullptr, exe, MAX_PATH); wstring v = L"\"" + wstring(exe) + L"\" --startup";
        RegSetValueExW(k, L"Wintux", 0, REG_SZ, (const BYTE*)v.c_str(), (DWORD)((v.size() + 1) * sizeof(wchar_t))); }
    else RegDeleteValueW(k, L"Wintux");
    RegCloseKey(k);
    iniSet(L"autostart", on ? L"1" : L"0"); g_iniTime = iniStamp();
}
// a "Wintux Settings" entry in the Start menu (so it's also in Windows search and in our app grid)
static void makeSettingsShortcut() {
    PWSTR progs = nullptr; if (FAILED(SHGetKnownFolderPath(FOLDERID_Programs, 0, nullptr, &progs))) return;
    wstring lnk = wstring(progs) + L"\\Wintux Settings.lnk"; CoTaskMemFree(progs);
    wchar_t exe[MAX_PATH]; GetModuleFileNameW(nullptr, exe, MAX_PATH);
    IShellLinkW* sl = nullptr;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, (void**)&sl))) return;
    sl->SetPath(exe); sl->SetArguments(L"--settings"); sl->SetIconLocation(exe, 0); sl->SetDescription(L"Change how Wintux looks and works");
    IPersistFile* pf = nullptr;
    if (SUCCEEDED(sl->QueryInterface(IID_IPersistFile, (void**)&pf))) { pf->Save(lnk.c_str(), TRUE); pf->Release(); }
    sl->Release();
}

// ------------------------------------------------------------------ calendar panel (click the clock), GNOME style
static HWND g_calWnd; static Surface g_calS; static RECT g_calRc; static int g_calY, g_calM, g_calHover = -1;
struct CalHit { RectF rc; int kind; };       // 0 prev month, 1 next month, 2 today, 3 clear notifications
static vector<CalHit> g_calHits; static DWORD g_calClosedAt, g_calOpenT0;
static void paintCalendar() {
    int W = g_calRc.right - g_calRc.left, H = g_calRc.bottom - g_calRc.top;
    Graphics* g = g_calS.begin(W, H); g_calHits.clear();
    ARGB acc = T().accent;
    fillRound(g, 0xF5242428, 0.5f, 0.5f, (REAL)W - 1, (REAL)H - 1, (REAL)S(16));
    GraphicsPath edge; roundRect(edge, 0.5f, 0.5f, (REAL)W - 1, (REAL)H - 1, (REAL)S(16)); Pen ep(Color(0x30FFFFFF), 1); g->DrawPath(&ep, &edge);
    // left: notifications
    REAL lw = (REAL)S(330), p = (REAL)S(18);
    if (g_noteLog.empty()) {
        glyph(g, 0xEA8F, p, (REAL)S(110), lw - p, (REAL)S(60), (REAL)S(40), 0x55FFFFFF);
        text(g, L"No Notifications", p, (REAL)S(176), lw - p, (REAL)S(24), (REAL)S(14), 0x88FFFFFF, StringAlignmentCenter);
    } else {
        REAL y = p;
        for (auto& n : g_noteLog) {
            if (y + S(64) > H - S(60)) break;
            fillRound(g, 0x14FFFFFF, p, y, lw - p, (REAL)S(58), (REAL)S(12));
            wchar_t tm[16]; swprintf(tm, 16, L"%02d:%02d", n.at.wHour, n.at.wMinute);
            text(g, n.title, p + S(14), y + S(8), lw - p - S(80), (REAL)S(20), (REAL)S(13), 0xFFFFFFFF, StringAlignmentNear, FontStyleBold);
            text(g, tm, lw - S(66), y + S(8), (REAL)S(52), (REAL)S(20), (REAL)S(11), 0x88FFFFFF, StringAlignmentFar);
            text(g, n.body, p + S(14), y + S(30), lw - p - S(28), (REAL)S(20), (REAL)S(12), 0xBBFFFFFF);
            y += S(66);
        }
    }
    RectF cl(p, (REAL)H - S(48), (REAL)S(90), (REAL)S(32));
    fillRound(g, g_calHover == (int)g_calHits.size() ? 0x30FFFFFF : 0x1CFFFFFF, cl.X, cl.Y, cl.Width, cl.Height, (REAL)S(16));
    text(g, L"Clear", cl.X, cl.Y, cl.Width, cl.Height, (REAL)S(12), 0xFFFFFFFF, StringAlignmentCenter);
    g_calHits.push_back({ cl, 3 });
    SolidBrush sep{ Color(0x18FFFFFF) }; g->FillRectangle(&sep, lw + S(14), (REAL)S(18), (REAL)S(1), (REAL)H - S(36));
    // right: today + month grid
    REAL cx = lw + S(30), cw = (REAL)W - cx - S(18);
    SYSTEMTIME now; GetLocalTime(&now);
    wchar_t day[64], date[64];
    GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, 0, &now, L"dddd", day, 64, nullptr);
    GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, 0, &now, L"d MMMM yyyy", date, 64, nullptr);
    RectF tr(cx, (REAL)S(14), cw, (REAL)S(52));
    if (g_calHover == (int)g_calHits.size()) fillRound(g, 0x14FFFFFF, tr.X, tr.Y, tr.Width, tr.Height, (REAL)S(10));
    text(g, day, cx + S(8), (REAL)S(16), cw, (REAL)S(20), (REAL)S(12), 0xBBFFFFFF, StringAlignmentNear, FontStyleBold);
    text(g, date, cx + S(8), (REAL)S(36), cw, (REAL)S(26), (REAL)S(18), 0xFFFFFFFF, StringAlignmentNear, FontStyleBold);
    g_calHits.push_back({ tr, 2 });
    SYSTEMTIME first{}; first.wYear = (WORD)g_calY; first.wMonth = (WORD)g_calM; first.wDay = 1;
    wchar_t mon[64]; GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, 0, &first, L"MMMM yyyy", mon, 64, nullptr);
    REAL my = (REAL)S(80);
    for (int k = 0; k < 2; k++) {
        RectF ar(k ? cx + cw - S(32) : cx, my, (REAL)S(32), (REAL)S(32));
        if (g_calHover == (int)g_calHits.size()) fillRound(g, 0x22FFFFFF, ar.X, ar.Y, ar.Width, ar.Height, (REAL)S(16));
        text(g, k ? L"\x203A" : L"\x2039", ar.X, ar.Y - S(2), ar.Width, ar.Height, (REAL)S(20), 0xFFFFFFFF, StringAlignmentCenter);
        g_calHits.push_back({ ar, k });
    }
    text(g, mon, cx, my, cw, (REAL)S(32), (REAL)S(14), 0xFFFFFFFF, StringAlignmentCenter, FontStyleBold);
    // weekday headers, Monday first
    const wchar_t* wd[] = { L"M", L"T", L"W", L"T", L"F", L"S", L"S" };
    REAL cell = cw / 7, gy = my + S(42);
    for (int i = 0; i < 7; i++) text(g, wd[i], cx + i * cell, gy, cell, (REAL)S(22), (REAL)S(11), 0x88FFFFFF, StringAlignmentCenter, FontStyleBold);
    // which weekday is the 1st? (Zeller via SystemTimeToFileTime round trip)
    FILETIME ft; SystemTimeToFileTime(&first, &ft); FileTimeToSystemTime(&ft, &first);
    int lead = (first.wDayOfWeek + 6) % 7;
    static const int dim[] = { 31,28,31,30,31,30,31,31,30,31,30,31 };
    int days = dim[g_calM - 1] + (g_calM == 2 && ((g_calY % 4 == 0 && g_calY % 100) || g_calY % 400 == 0));
    REAL rowH = (REAL)S(38);
    for (int d = 1; d <= days; d++) {
        int idx = lead + d - 1; REAL x = cx + (idx % 7) * cell, y = gy + S(26) + (idx / 7) * rowH;
        bool today = d == now.wDay && g_calM == now.wMonth && g_calY == now.wYear, weekend = idx % 7 >= 5;
        if (today) { SolidBrush b{ Color(acc) }; REAL r = (REAL)S(16); g->FillEllipse(&b, x + cell / 2 - r, y + rowH / 2 - r, r * 2, r * 2); }
        text(g, std::to_wstring(d), x, y, cell, rowH, (REAL)S(13), today ? 0xFF111111 : weekend ? 0x99FFFFFF : 0xEEFFFFFF, StringAlignmentCenter, today ? FontStyleBold : FontStyleRegular);
    }
    delete g;
    float e = easeOut(std::min(1.f, (GetTickCount() - g_calOpenT0) / 240.f));
    bool below = g_calRc.top < (g_mon.top + g_mon.bottom) / 2;
    g_calS.present(g_calWnd, g_calRc.left, g_calRc.top + (int)((1 - e) * S(14)) * (below ? -1 : 1), (BYTE)(255 * e));
    if (e < 1) SetTimer(g_calWnd, 9, 15, nullptr); else KillTimer(g_calWnd, 9);
}
static LRESULT CALLBACK CalProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_ACTIVATE: if (LOWORD(w) == WA_INACTIVE) { ShowWindow(h, SW_HIDE); g_calClosedAt = GetTickCount(); } return 0;
    case WM_TIMER: if (w == 9) paintCalendar(); return 0;
    case WM_KEYDOWN: if (w == VK_ESCAPE) ShowWindow(h, SW_HIDE); return 0;
    case WM_MOUSEMOVE: {
        TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE, h, 0 }; TrackMouseEvent(&t);
        int x = GET_X_LPARAM(l), y = GET_Y_LPARAM(l), hit = -1;
        for (size_t i = 0; i < g_calHits.size(); i++) if (g_calHits[i].rc.Contains((REAL)x, (REAL)y)) hit = (int)i;
        if (hit != g_calHover) { g_calHover = hit; paintCalendar(); }
        return 0; }
    case WM_MOUSELEAVE: g_calHover = -1; paintCalendar(); return 0;
    case WM_MOUSEWHEEL: { int d = GET_WHEEL_DELTA_WPARAM(w) > 0 ? -1 : 1; g_calM += d;
        if (g_calM < 1) { g_calM = 12; g_calY--; } if (g_calM > 12) { g_calM = 1; g_calY++; } paintCalendar(); return 0; }
    case WM_LBUTTONUP: {
        if (g_calHover < 0 || g_calHover >= (int)g_calHits.size()) return 0;
        int k = g_calHits[g_calHover].kind; SYSTEMTIME now; GetLocalTime(&now);
        if (k == 0) { if (--g_calM < 1) { g_calM = 12; g_calY--; } }
        else if (k == 1) { if (++g_calM > 12) { g_calM = 1; g_calY++; } }
        else if (k == 2) { g_calY = now.wYear; g_calM = now.wMonth; }
        else if (k == 3) g_noteLog.clear();
        paintCalendar(); return 0; }
    }
    return DefWindowProcW(h, m, w, l);
}
static void toggleCalendar(RECT bar, int clockX) {
    if (g_calWnd && IsWindowVisible(g_calWnd)) { ShowWindow(g_calWnd, SW_HIDE); return; }
    if (GetTickCount() - g_calClosedAt < 250) return;      // the click that closed it shouldn't reopen it
    if (!g_calWnd) {
        WNDCLASSW wc{}; wc.lpfnWndProc = CalProc; wc.hInstance = g_inst; wc.lpszClassName = L"WintuxCalendar"; wc.hCursor = LoadCursor(nullptr, IDC_ARROW); RegisterClassW(&wc);
        g_calWnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST, L"WintuxCalendar", L"Calendar", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, g_inst, nullptr);
    }
    SYSTEMTIME now; GetLocalTime(&now); g_calY = now.wYear; g_calM = now.wMonth; g_calHover = -1; g_calOpenT0 = GetTickCount();
    int W = S(680), H = S(400), gap = S(8);
    int x = bar.left + clockX - W / 2;
    x = std::max((int)g_mon.left + gap, std::min(x, (int)g_mon.right - W - gap));
    bool below = bar.top < (g_mon.top + g_mon.bottom) / 2;
    int y = below ? bar.bottom + gap : bar.top - H - gap;
    g_calRc = { x, y, x + W, y + H };
    paintCalendar();
    ShowWindow(g_calWnd, SW_SHOW); forceForeground(g_calWnd);
}

// ------------------------------------------------------------------ Wintux Settings: one window with every option as buttons
// ---- window buttons in Wintux's own windows: Windows, macOS, GNOME, KDE
static int g_pvThemeOv = -1, g_pvPalOv = -1;     // hover preview of a Look / color scheme
static int btnStyle() { return std::max(0, std::min(3, iniInt(L"btnStyle", 0))); }
static bool btnLeft() { return iniInt(L"btnLeft", 0) != 0; }
// draws minimize / maximize / close; rc[0] min, rc[1] max, rc[2] close. Returns the total width.
static REAL drawWinBtns(Graphics* g, REAL x, REAL y, int style, bool left, int hover, RectF rc[3], REAL scale = 1.f, ARGB fg = 0xFFFFFFFF, bool maxOn = false, int mask = 7) {   // mask: 1 minimize, 2 maximize, 4 close
    ARGB dim = maxOn ? fg : (fg & 0x00FFFFFF) | 0x66000000;
    auto Sx = [&](int v) { return (REAL)S(v) * scale; };
    int order[3]; if (left) { order[0] = 2; order[1] = 0; order[2] = 1; } else { order[0] = 0; order[1] = 1; order[2] = 2; }
    REAL px = x;
    for (int k = 0; k < 3; k++) {
        int b = order[k]; bool hv = hover == b;
        if (!(mask & (1 << b))) { rc[b] = RectF(0, 0, 0, 0); continue; }      // the window doesn't have this button
        if (style == 1) {          // macOS traffic lights
            const ARGB col[] = { 0xFFFEBC2E, 0xFF28C840, 0xFFFF5F57 };
            REAL d = Sx(13); RectF r(px, y + (Sx(28) - d) / 2, d, d); SolidBrush br{ Color(b == 1 && !maxOn ? 0xFF5A5A5E : col[b]) }; g->FillEllipse(&br, r);
            if (hover >= 0) text(g, b == 0 ? L"\x2212" : b == 1 ? L"+" : L"\x00D7", r.X, r.Y - Sx(1), r.Width, r.Height + Sx(1), Sx(10), 0xAA000000, StringAlignmentCenter, FontStyleBold);
            rc[b] = RectF(px - Sx(3), y, d + Sx(6), Sx(28)); px += d + Sx(8);
        } else if (style == 2) {   // GNOME / Adwaita: round grey buttons
            REAL d = Sx(24); RectF r(px, y + (Sx(28) - d) / 2, d, d);
            SolidBrush br{ Color(hv ? (b == 2 ? 0xFFE5484D : (fg & 0x00FFFFFF) | 0x40000000) : (fg & 0x00FFFFFF) | 0x22000000) }; g->FillEllipse(&br, r);
            glyph(g, b == 0 ? 0xE921 : b == 1 ? 0xE922 : 0xE8BB, r.X, r.Y, r.Width, r.Height, Sx(8), b == 1 ? dim : (hv && b == 2 ? 0xFFFFFFFF : fg));
            rc[b] = r; px += d + Sx(10);
        } else if (style == 3) {   // KDE Breeze: plain icons, close gets a round accent on hover
            REAL d = Sx(22); RectF r(px, y + (Sx(28) - d) / 2, d, d);
            if (hv) { SolidBrush br{ Color(b == 2 ? 0xFFDA4453 : 0x30FFFFFF) }; g->FillEllipse(&br, r); }
            glyph(g, b == 0 ? 0xE70D : b == 1 ? 0xE70E : 0xE8BB, r.X, r.Y, r.Width, r.Height, Sx(9), b == 1 ? dim : (hv && b == 2 ? 0xFFFFFFFF : fg));
            rc[b] = r; px += d + Sx(8);
        } else {                    // Windows 11
            RectF r(px, y, Sx(40), Sx(28));
            if (hv) fillRound(g, b == 2 ? 0xFFC42B1C : (fg & 0x00FFFFFF) | 0x20000000, r.X, r.Y, r.Width, r.Height, Sx(5));
            glyph(g, b == 0 ? 0xE921 : b == 1 ? 0xE922 : 0xE8BB, r.X, r.Y, r.Width, r.Height, Sx(9), b == 1 ? dim : (hv && b == 2 ? 0xFFFFFFFF : fg));
            rc[b] = r; px += Sx(40);
        }
    }
    return px - x;
}
static REAL winBtnsWidth(int style, REAL scale = 1.f, int mask = 7) {
    int n = (mask & 1) + ((mask >> 1) & 1) + ((mask >> 2) & 1);
    REAL one = (REAL)S(style == 1 ? 21 : style == 2 ? 34 : style == 3 ? 30 : 40);
    return (one * n - (style == 1 ? S(8) : style == 2 ? S(10) : style == 3 ? S(8) : 0)) * scale;
}
struct SOpt { wstring label; int cmd; std::function<bool()> on; };
struct SRow { wstring label; vector<SOpt> opts; int kind = 0; };   // kind 0 chips, 1 Look cards, 2 window-button cards
struct SSec { wchar_t glyph; wstring name; vector<SRow> rows; };
static vector<SSec> g_secs;
static HWND g_setWnd; static Surface g_setS; static RECT g_setRc; static int g_sSec = 0, g_sHover = -1, g_sScroll = 0, g_sMaxScroll = 0;
struct SHit { RectF rc; int kind, val; };    // kind 0 section, 1 option (val = cmd), 2 close, 3 bar item (val = zone*100+index)
static const std::pair<const wchar_t*, const wchar_t*> BAR_ITEMS[] = {
    {L"activities", L"Activities"}, {L"appname", L"App name"}, {L"title", L"Window title"}, {L"workspaces", L"Workspaces"}, {L"clock", L"Clock"},
    {L"visualizer", L"Music bars"}, {L"nowplaying", L"Now playing"}, {L"meters", L"CPU / RAM / Disk"}, {L"net", L"Network speed"},
    {L"search", L"Search"}, {L"volume", L"Volume"}, {L"wifi", L"Wi-Fi"}, {L"battery", L"Battery"}, {L"status", L"Status icons"}, {L"power", L"Power"} };
static vector<vector<wstring>> barZones() {     // 0 left, 1 center, 2 right, 3 not shown
    vector<vector<wstring>> z(4);
    const wstring* src[] = { &g_cfg.zoneL, &g_cfg.zoneC, &g_cfg.zoneR };
    for (int k = 0; k < 3; k++) { wstring t = lower(*src[k]); size_t a = 0;
        while (a <= t.size()) { size_t c = t.find(L',', a); wstring id = t.substr(a, c == wstring::npos ? wstring::npos : c - a);
            while (!id.empty() && id[0] == L' ') id.erase(0, 1); while (!id.empty() && id.back() == L' ') id.pop_back();
            if (!id.empty()) z[k].push_back(id); if (c == wstring::npos) break; a = c + 1; } }
    for (auto& it : BAR_ITEMS) { bool used = false; for (int k = 0; k < 3; k++) for (auto& i : z[k]) used |= i == it.first; if (!used) z[3].push_back(it.first); }
    return z;
}
static const wchar_t* barItemName(const wstring& id) { for (auto& it : BAR_ITEMS) if (id == it.first) return it.second; return id.c_str(); }
static wstring g_dragId; static int g_dragZone = -1; static bool g_dragging; static POINT g_dragPt, g_dragStart;
static RectF g_zoneRc[4]; static vector<RectF> g_zoneChips[4];
static vector<SHit> g_sHits;
static void buildSettings() {
    if (!g_secs.empty()) return;
    auto tog = [](const wchar_t* l, int cmd, std::function<bool()> f) { return SRow{ l, { { L"On", cmd, f }, { L"Off", cmd, [f] { return !f(); } } } }; };
    auto range = [](int base, std::initializer_list<const wchar_t*> names, std::function<int()> cur) {
        vector<SOpt> v; int i = 0; for (auto n : names) { int k = i++; v.push_back({ n, base + k, [cur, k] { return cur() == k; } }); } return v; };
    SRow looks{ L"Look", {}, 1 }; for (int i = 0; i < NTHEMES; i++) looks.opts.push_back({ THEMES[i].name, 100 + i, [i] { return g_theme == i; } });
    SRow pals{ L"Color scheme", {} }; for (int i = 0; i < NPALETTES; i++) pals.opts.push_back({ PALETTES[i].name, 110 + i, [i] { return g_cfg.palette == i; } });
    static const ARGB cols[] = { 0xFF000000, 0xFF2B2B2F, 0xFFF2F2F2, 0xFF1F7A4D, 0xFF1E5BB8, 0xFF0F766E, 0xFF6B2FA3, 0xFFB3245C, 0xFFA52A2A, 0xFFC2561A };
    static const wchar_t* coln[] = { L"Black", L"Graphite", L"White", L"Green", L"Blue", L"Teal", L"Purple", L"Pink", L"Red", L"Orange" };
    SRow barc{ L"Bar color", { { L"Look's color", 262, [] { return g_cfg.barColor == 0; } } } };
    for (int i = 0; i < 10; i++) barc.opts.push_back({ coln[i], 300 + i, [i] { return g_cfg.barColor == cols[i]; } });
    barc.opts.push_back({ L"Accent", 310, [] { return g_cfg.barColor == (THEMES[g_theme].accent | 0xFF000000); } });
    barc.opts.push_back({ L"Custom\x2026", 263, [] { return false; } });
    const int alphas[] = { 100, 90, 75, 60 };
    SRow op{ L"Bar opacity", {} }; for (int i = 0; i < 4; i++) { int a = alphas[i]; op.opts.push_back({ std::to_wstring(a) + L"%", 130 + i, [a] { return g_cfg.barAlpha == a; } }); }
    auto inAny = [](const wchar_t* id) { return [id] { return (L"," + lower(g_cfg.zoneL + L"," + g_cfg.zoneC + L"," + g_cfg.zoneR) + L",").find(L"," + wstring(id) + L",") != wstring::npos; }; };
    auto inZ = [](int z, const wchar_t* id) { return [z, id] { const wstring& s = z == 0 ? g_cfg.zoneL : z == 1 ? g_cfg.zoneC : g_cfg.zoneR; return (L"," + lower(s) + L",").find(L"," + wstring(id) + L",") != wstring::npos; }; };
    static const ARGB tints[] = { 0, 0xFFFF453A, 0xFFFF9F0A, 0xFFFFD60A, 0xFF32D74B, 0xFF63E6E2, 0xFF0A84FF, 0xFFBF5AF2, 0xFFFF375F, 0xFF98989D };
    static const wchar_t* tn[] = { L"Accent", L"Red", L"Orange", L"Yellow", L"Green", L"Mint", L"Blue", L"Purple", L"Pink", L"Graphite" };
    SRow tint{ L"Icon tint", { { L"From wallpaper", 178, [] { return g_cfg.iconStyle == 3 && g_cfg.tint == 1; } } } }; for (int i = 0; i < 10; i++) tint.opts.push_back({ tn[i], 180 + i, [i] { return g_cfg.iconStyle == 3 && g_cfg.tint == tints[i]; } });
    tint.opts.push_back({ L"Custom\x2026", 179, [] { return false; } });
    SRow fontRow{ L"Font", { { L"Look's font", 400, [] { return g_cfg.font.empty(); } } } };
    {   int i = 0; for (const wchar_t* f : { L"Segoe UI Variable Display", L"Segoe UI", L"Bahnschrift", L"Inter", L"Ubuntu", L"Cantarell", L"Noto Sans", L"Roboto",
                                             L"JetBrains Mono", L"Cascadia Mono", L"Consolas", L"Fira Code", L"Arial", L"Verdana", L"Trebuchet MS", L"Georgia", L"Comic Sans MS" }) {
            FontFamily ff(f); if (!ff.IsAvailable()) continue;      // same list and order as the menu, so the ids match
            wstring name = f; int id = 401 + i++; fontRow.opts.push_back({ name, id, [name] { return g_cfg.font == name; } }); }
        fontRow.opts.push_back({ L"Other\x2026", 399, [] { return false; } }); }
    g_secs = {
        { 0xE771, L"Appearance", { looks, pals,
            { L"Icon style", range(170, { L"Default", L"Dark", L"Clear", L"Tinted" }, [] { return g_cfg.iconStyle; }) }, tint,
            { L"Text size", range(450, { L"Small", L"Normal", L"Large" }, [] { return g_cfg.fontSize; }) },
            tog(L"Dark Windows apps", 151, [] { return g_cfg.syncDark; }),
            SRow{ L"Window buttons", range(650, { L"Windows", L"macOS", L"GNOME", L"KDE" }, [] { return btnStyle(); }), 2 },
            { L"Buttons side", { { L"Right", 656, [] { return !btnLeft(); } }, { L"Left", 655, [] { return btnLeft(); } } } },
            tog(L"Use them in all apps", 657, [] { return iniInt(L"btnAllApps", 1) != 0; }),
            SRow{ L"App menu", range(660, { L"Look default", L"Full screen", L"Start menu" }, [] { return iniInt(L"startStyle", 0); }), 4 } } },
        { 0xE8A0, L"Top bar", {
            { L"Position", range(120, { L"Look default", L"Top", L"Bottom" }, [] { return g_cfg.barPos; }) },
            { L"Size", range(125, { L"Compact", L"Normal", L"Large" }, [] { return g_cfg.barSize; }) },
            barc, op,
            tog(L"Glass blur", 264, [] { return g_cfg.barGlass; }),
            tog(L"Floating", 260, [] { return g_cfg.floating; }),
            { L"Activities button", range(270, { L"Default", L"Text", L"Logo", L"Desktops (dots)", L"Hidden" }, [] { return g_cfg.actStyle; }) },
            { L"Clock place", { { L"Left", 280, inZ(0, L"clock") }, { L"Center", 281, inZ(1, L"clock") }, { L"Right", 282, inZ(2, L"clock") } } },
            { L"Clock format", { { L"24-hour", 285, [] { return g_cfg.clk24 == 1; } }, { L"12-hour", 286, [] { return g_cfg.clk24 == 0; } }, { L"Like Windows", 287, [] { return g_cfg.clk24 < 0; } } } },
            { L"Clock shows", { { L"Weekday", 283, [] { return g_cfg.clkWeekday; } }, { L"Date", 284, [] { return g_cfg.clkDate; } }, { L"Seconds", 136, [] { return g_cfg.seconds; } }, { L"Bold", 288, [] { return g_cfg.clkBold; } } } },
            { L"Bar items", { { L"App name", 290, inAny(L"appname") }, { L"Search", 291, inAny(L"search") }, { L"Power", 292, inAny(L"power") }, { L"Battery %", 261, [] { return g_cfg.batPct; } } } },
            { L"System monitor", { { L"Show", 460, [] { return g_cfg.cpuWidget; } }, { L"CPU", 461, [] { return g_cfg.mCpu; } }, { L"RAM", 462, [] { return g_cfg.mRam; } }, { L"Disk", 463, [] { return g_cfg.mDisk; } } } },
            { L"Monitor style", range(465, { L"Bars", L"Numbers", L"Both" }, [] { return g_cfg.meterStyle; }) },
            { L"Text size", range(450, { L"Small", L"Normal", L"Large" }, [] { return g_cfg.fontSize; }) },
            { L"Workspaces", { { L"3", 630, [] { return iniInt(L"workspaces", 3) == 3; } }, { L"4", 631, [] { return iniInt(L"workspaces", 3) == 4; } },
                               { L"5", 632, [] { return iniInt(L"workspaces", 3) == 5; } }, { L"6", 633, [] { return iniInt(L"workspaces", 3) == 6; } } } },
            tog(L"Now playing picture", 620, [] { return iniInt(L"npIcon", 1) != 0; }),
            { L"Reset", { { L"Reset top bar", 295, [] { return false; } }, { L"Edit settings.ini\x2026", 296, [] { return false; } } } } } },
        { 0xE8FC, L"Dock", {
            { L"Position", range(140, { L"Look default", L"Hidden", L"Left", L"Bottom", L"Right" }, [] { return g_cfg.dockPos; }) },
            { L"Icon size", range(145, { L"Small", L"Normal", L"Large" }, [] { return g_cfg.dockSize; }) },
            tog(L"Auto-hide", 148, [] { return g_cfg.dockAutohide; }),
            { L"Style", range(480, { L"Glass", L"Music bars", L"Neon wave", L"VU peaks", L"Bass pulse", L"Invisible", L"Glass + song tab" }, [] { return g_cfg.dockStyle; }) },
            SRow{ L"Dock look", range(680, { L"Look default", L"macOS Big Sur", L"macOS Leopard", L"macOS Tiger", L"macOS Yosemite", L"Windows 7", L"Windows XP", L"Windows 95", L"Windows 11" }, [] { return iniInt(L"dockSkin", 0); }), 5 },
            tog(L"Magnify icons", 689, [] { return iniInt(L"dockMagnify", 1) != 0; }),
            SRow{ L"Apps button", range(670, { L"Dots", L"Round dots", L"Squares", L"Windows", L"Wintux", L"Circle", L"Plus" }, [] { return iniInt(L"gridStyle", 0); }), 3 },
            { L"Window previews", range(640, { L"Glass", L"Dark", L"Clear", L"Accent", L"Off" }, [] { return iniInt(L"pvStyle", 0); }) } } },
        { 0xEB9F, L"Wallpaper", {
            { L"Carousel", { { L"Open the wallpaper carousel  (Super+Shift+W)", 158, [] { return false; } } } },
            { L"Picture", { { L"Choose\x2026", 150, [] { return false; } }, { L"Next", 154, [] { return false; } }, { L"Pixel rain", 157, [] { return false; } } } },
            { L"Live wallpaper", range(490, { L"Off", L"Snow", L"Sakura", L"Rain", L"Fireflies", L"Stars" }, [] { return g_cfg.liveWall; }) } } },
        { 0xE737, L"Windows & keys", {
            tog(L"Tiling (Super+T)", 156, [] { return g_tiling; }),
            tog(L"Ctrl+Alt+arrows switch workspaces", 153, [] { return g_cfg.workspaceKeys; }),
            { L"Shortcuts", { { L"Edit keyboard shortcuts\x2026", 152, [] { return false; } } } },
            { L"Built in", { { L"Super: apps", 201, [] { return false; } }, { L"Super+Shift+W: wallpaper carousel", 158, [] { return false; } },
                             { L"Alt+Space: search", 201, [] { return false; } }, { L"Super+T: tiling", 156, [] { return false; } }, { L"Super+F1: Center", 600, [] { return false; } } } } } },
        { 0xE7F4, L"System", {
            tog(L"Start with Windows", 610, [] { return isAutostart(); }),
            { L"Startup screen", range(700, { L"Off", L"Spinning dots", L"Progress bar", L"Glow pulse", L"Pixel" }, [] { return iniInt(L"splashStyle", 1); }) },
            { L"Try it", { { L"Show the startup screen", 705, [] { return false; } } } },
            { L"Boot logo", { { L"Put the Wintux logo on the Windows boot screen\x2026", 706, [] { return false; } } } },
            { L"Notifications", { { L"Send a test", 155, [] { return false; } } } },
            { L"Help", { { L"Wintux Center and tour", 600, [] { return false; } }, { L"About Wintux", 204, [] { return false; } } } },
            { L"Quit", { { L"Quit Wintux (bring back the taskbar)", 299, [] { return false; } } } } } },
        { 0xECA5, L"Widgets", {} },      // opens the GlassDesk dialog
    };
}
static RectF g_sClip; static bool g_sClipOn;
static Bitmap* glassDeskLogo() {             // the real GlassDesk logo, built into Wintux.exe (resource 2)
    static Bitmap* bmp = nullptr; static bool tried = false;
    if (tried) return bmp; tried = true;
    HRSRC r = FindResourceW(g_inst, MAKEINTRESOURCEW(2), MAKEINTRESOURCEW(10) /*RT_RCDATA*/); if (!r) return nullptr;
    DWORD n = SizeofResource(g_inst, r); const void* data = LockResource(LoadResource(g_inst, r)); if (!data || !n) return nullptr;
    HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, n); if (!hg) return nullptr;
    memcpy(GlobalLock(hg), data, n); GlobalUnlock(hg);
    IStream* st = nullptr;
    if (SUCCEEDED(CreateStreamOnHGlobal(hg, TRUE, &st))) {
        Bitmap src(st);
        if (src.GetLastStatus() == Ok) { bmp = new Bitmap(src.GetWidth(), src.GetHeight(), PixelFormat32bppPARGB); Graphics gg(bmp); gg.DrawImage(&src, 0, 0, src.GetWidth(), src.GetHeight()); }
        st->Release();
    } else GlobalFree(hg);
    return bmp;
}
// GlassDesk listens for the named event "GlassDesk_ShowSettings_<user>" and opens its menu when it's set
static wstring gdEventName() { wchar_t u[256] = L""; DWORD n = 256; GetUserNameW(u, &n); wstring s = u; for (auto& c : s) if (c == L'\\') c = L'_'; return L"GlassDesk_ShowSettings_" + s; }
static bool gdSignal() {
    HANDLE e = OpenEventW(EVENT_MODIFY_STATE, FALSE, gdEventName().c_str());
    if (!e) return false;
    SetEvent(e); CloseHandle(e); return true;
}
static DWORD WINAPI gdWaitThread(void* started) {   // open GlassDesk's menu, then bring it to the front
    bool ok = !started;
    if (started) for (int i = 0; i < 100 && !ok; i++) { Sleep(150); ok = gdSignal(); }
    for (int i = 0; i < 20; i++) { Sleep(150); PostMessageW(g_root, WM_APP + 30, 1, 0); }
    PostMessageW(g_root, WM_APP + 30, 0, 0);       // final check
    return 0;
}
static int glassDeskApp();
static bool openGlassDeskMenu() {              // true if GlassDesk is installed (menu opened or opening)
    AllowSetForegroundWindow(ASFW_ANY);
    g_gdShown = false; gdSnapshot();
    if (gdSignal()) { CloseHandle(CreateThread(nullptr, 0, gdWaitThread, nullptr, 0, nullptr)); return true; }   // already running
    int gi = glassDeskApp(); if (gi < 0) return false;
    launch(appTarget(g_apps[gi]));
    CloseHandle(CreateThread(nullptr, 0, gdWaitThread, (void*)1, 0, nullptr));
    return true;
}
static int glassDeskApp() {                    // index in the Start menu app list, or -1 when GlassDesk isn't installed
    if (g_apps.empty()) loadApps();
    for (size_t i = 0; i < g_apps.size(); i++) if (lower(g_apps[i].name).find(L"glassdesk") != wstring::npos) return (int)i;
    return -1;
}
static void sReclip(Graphics* g) {          // restore the Settings page clip (device pixels) instead of clearing it
    if (!g_sClipOn) { g->ResetClip(); return; }
    Matrix m; g->GetTransform(&m); g->ResetTransform(); g->SetClip(g_sClip); g->SetTransform(&m);
}
// ---- premium touches for Wintux Settings: animation state, plain-language help, and a live mini desktop
static DWORD g_setOpenT0, g_secT0, g_flashT0; static int g_flashCmd = -1; static bool g_sAnimating;
static std::map<long, float> g_hovA;
static float easeO(float t) { t = std::max(0.f, std::min(1.f, t)); return 1 - (1 - t) * (1 - t) * (1 - t); }
static wstring miniClock() { wchar_t b[32]; SYSTEMTIME st; GetLocalTime(&st); GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, TIME_NOSECONDS, &st, nullptr, b, 32); return b; }
static float hovAmt(long key, bool hv) {        // each button glides into its hover color instead of snapping
    float& v = g_hovA[key]; float tgt = hv ? 1.f : 0.f; v += (tgt - v) * 0.28f;
    if (fabsf(tgt - v) > 0.01f) g_sAnimating = true; else v = tgt;
    return v;
}
static ARGB lerpC(ARGB a, ARGB b, float t) {
    auto ch = [&](int s) { int x = (a >> s) & 255, y = (b >> s) & 255; return (ARGB)(x + (y - x) * t) << s; };
    return ch(24) | ch(16) | ch(8) | ch(0);
}
static const wchar_t* SEC_HELP[] = {
    L"How Wintux looks: the Linux look, colors, icons and fonts.",
    L"The bar at the top of the screen. Drag items to move them; the preview shows the result.",
    L"The app bar at the bottom: where it sits, its size and its style.",
    L"Your background picture and moving live wallpapers.",
    L"Tiling windows, virtual desktops and keyboard shortcuts.",
    L"Startup, help, and quitting Wintux.",
    L"Widgets come from GlassDesk. If it's installed, this opens its menu." };
static const std::map<wstring, wstring> ROW_HELP = {
    { L"Look", L"The whole style at once. Point at one to preview it above, click to use it" },
    { L"Color scheme", L"Accent and background colors. Material You takes them from your wallpaper" },
    { L"Icon style", L"Like macOS: normal, dark, see-through or one color" },
    { L"Icon tint", L"The color for the Tinted icon style" },
    { L"Font", L"Used by the bar, menus and notifications" },
    { L"Text size", L"Bigger text in the bar and menus" },
    { L"Dark Windows apps", L"Switch Windows apps to dark mode with Wintux" },
    { L"Position", L"Where it sits on the screen" },
    { L"Size", L"How tall or big it is" },
    { L"Bar color", L"The bar's background color" },
    { L"Bar opacity", L"Lower = you see more of the wallpaper" },
    { L"Glass blur", L"Blur what's behind the bar, like frosted glass" },
    { L"Floating", L"A rounded bar with a gap around it" },
    { L"Activities button", L"The button at the far left. Dots = your virtual desktops" },
    { L"Clock place", L"Left, middle or right of the bar" },
    { L"Clock format", L"24-hour, 12-hour, or the same as Windows" },
    { L"Clock shows", L"Extra details next to the time" },
    { L"Bar items", L"Quick on/off for common items" },
    { L"System monitor", L"Live CPU, memory and disk use in the bar" },
    { L"Monitor style", L"Little bars, numbers, or both" },
    { L"Workspaces", L"How many virtual desktops the dots show" },
    { L"Now playing picture", L"Album cover next to the song name" },
    { L"Icon size", L"Small, normal or large dock icons" },
    { L"Auto-hide", L"Hide the dock until you move the mouse there" },
    { L"Style", L"Glass, music visualizers, or the song tab" },
    { L"Carousel", L"Browse all your wallpapers (Super+Shift+W)" },
    { L"Picture", L"Pick a file, go to the next one, or make pixel rain" },
    { L"Live wallpaper", L"Gentle animation on top of your wallpaper" },
    { L"Start with Windows", L"Open Wintux by itself when you sign in" },
    { L"Startup screen", L"The animated Wintux logo you see while Wintux starts after sign-in" },
    { L"Boot logo", L"The logo before Windows starts. Needs the free tool HackBGRT (Wintux makes the picture and shows the steps)" },
    { L"Reset", L"Go back to the Look's default bar" },
    { L"Window buttons", L"Close / minimize style in Wintux's own windows. Other apps keep their buttons" },
    { L"Buttons side", L"Put the window buttons on the left (like macOS) or right" },
    { L"Use them in all apps", L"Draws your style over every app's own buttons (apps with custom title bars keep theirs)" },
    { L"App menu", L"What opens with the Windows key: the full-screen grid or a compact Start menu" },
    { L"Dock look", L"Classic docks and taskbars. Only for a dock at the bottom of the screen" },
    { L"Magnify icons", L"macOS looks: icons grow as your mouse passes over them" },
    { L"Apps button", L"The button at the end of the dock that opens all your apps" },
    { L"Window previews", L"What the previews look like when you hover an open app in the dock" } };
// a small live copy of your desktop: real wallpaper, your bar items and your dock style
static Bitmap* g_mdWall; static wstring g_mdWallKey;
static void drawMiniDesktop(Graphics* g, RectF r, bool card = false) {
    int sT = g_theme, sP = g_cfg.palette; Theme sE = g_eff; ARGB sFg = g_barFg; bool ov = false;
    if (g_pvThemeOv >= 0) { g_theme = g_pvThemeOv; ov = true; }
    if (g_pvPalOv >= 0) { g_cfg.palette = g_pvPalOv; ov = true; }
    if (ov) { computeTheme(); ARGB b = T().bar; int lum = (int)(((b >> 16) & 255) * 0.3 + ((b >> 8) & 255) * 0.59 + (b & 255) * 0.11); g_barFg = (lum > 150 && (b >> 24) > 0x70) ? 0xFF1D1D1F : 0xFFFFFFFF; }
    ARGB acc = T().accent; REAL R = (REAL)S(card ? 8 : 12);
    GraphicsPath shape; roundRect(shape, r.X, r.Y, r.Width, r.Height, R);
    // wallpaper (cached, reloaded when the file changes)
    wchar_t wp[MAX_PATH] = {}; SystemParametersInfoW(SPI_GETDESKWALLPAPER, MAX_PATH, wp, 0);
    WIN32_FILE_ATTRIBUTE_DATA fa{}; GetFileAttributesExW(wp, GetFileExInfoStandard, &fa);
    wstring key = wstring(wp) + L"|" + std::to_wstring(fa.ftLastWriteTime.dwLowDateTime) + L"|" + std::to_wstring((int)r.Width);
    if (key != g_mdWallKey) {
        delete g_mdWall; g_mdWall = nullptr; g_mdWallKey = key;
        Bitmap src(wp);
        if (src.GetLastStatus() == Ok && src.GetWidth()) {
            int w = (int)r.Width, h = (int)r.Height; g_mdWall = new Bitmap(w, h, PixelFormat32bppPARGB);
            Graphics wg(g_mdWall); wg.SetInterpolationMode(InterpolationModeHighQualityBicubic);
            float sc = std::max((float)w / src.GetWidth(), (float)h / src.GetHeight());
            wg.DrawImage(&src, (w - src.GetWidth() * sc) / 2, (h - src.GetHeight() * sc) / 2, src.GetWidth() * sc, src.GetHeight() * sc);
        }
    }
    g->SetClip(&shape, CombineModeIntersect);
    if (card) {      // the Look's own wallpaper colors
        LinearGradientBrush lg(PointF(r.X, r.Y), PointF(r.X + r.Width, r.Y + r.Height), Color(T().wallA), Color(T().wallB)); g->FillPath(&lg, &shape);
        GraphicsPath gp; gp.AddEllipse(r.X + r.Width * 0.45f, r.Y + r.Height * 0.35f, r.Width * 0.7f, r.Height * 0.9f);
        PathGradientBrush pg(&gp); pg.SetCenterColor(Color((T().wallGlow & 0x00FFFFFF) | 0x90000000)); Color tr(0); int cnt = 1; pg.SetSurroundColors(&tr, &cnt); g->FillPath(&pg, &gp);
    }
    else if (g_mdWall) g->DrawImage(g_mdWall, r.X, r.Y);
    else { LinearGradientBrush lg(PointF(r.X, r.Y), PointF(r.X + r.Width, r.Y + r.Height), Color(acc), Color(0xFF15151A)); g->FillPath(&lg, &shape); }
    // top bar (or the vertical bar)
    ARGB bar = T().bar, fg = g_barFg; REAL bh = card ? std::max((REAL)S(7), r.Height * 0.1f) : std::max((REAL)S(14), r.Height * 0.1f);
    if (T().vbar) {
        RectF b(r.X, r.Y, bh * 1.4f, r.Height); SolidBrush bb{ Color(bar) }; g->FillRectangle(&bb, b);
        text(g, miniClock(), b.X, b.Y + S(8), b.Width, (REAL)S(14), (REAL)S(8), fg, StringAlignmentCenter);
    } else {
        bool top = T().barTop; RectF b = g_cfg.floating ? RectF(r.X + S(8), top ? r.Y + S(6) : r.Y + r.Height - bh - S(6), r.Width - S(16), bh)
                                                       : RectF(r.X, top ? r.Y : r.Y + r.Height - bh, r.Width, bh);
        if (g_cfg.floating) fillRound(g, bar, b.X, b.Y, b.Width, b.Height, bh / 2); else { SolidBrush bb{ Color(bar) }; g->FillRectangle(&bb, b); }
        auto zones = barZones();
        for (int z = 0; z < 3; z++) {
            vector<std::pair<wstring, REAL>> it; REAL tw = 0;
            for (auto& id : zones[z]) {
                wstring lbl = id == L"clock" ? miniClock() : id == L"activities" ? L"\x2022\x2022\x2022" : id == L"nowplaying" ? L"\x266A song" :
                              id == L"meters" ? L"CPU RAM" : id == L"status" ? L"\x25CF \x25CF \x25CF" : barItemName(id);
                REAL w = std::min((REAL)S(90), lbl.size() * (REAL)S(5) + S(10)); it.push_back({ lbl, w }); tw += w + S(3);
            }
            REAL x = z == 0 ? b.X + S(6) : z == 1 ? b.X + (b.Width - tw) / 2 : b.X + b.Width - tw - S(4);
            for (auto& [lbl, w0] : it) {
                REAL w = card ? w0 * 0.35f : w0;
                fillRound(g, (fg & 0x00FFFFFF) | (card ? 0x55000000 : 0x1C000000), x, b.Y + S(card ? 1 : 2), w, b.Height - S(card ? 2 : 4), (b.Height - S(card ? 2 : 4)) / 2);
                if (!card) text(g, lbl, x, b.Y, w, b.Height, (REAL)S(8), fg, StringAlignmentCenter);
                x += w + S(card ? 2 : 3);
            }
        }
    }
    // dock
    if (T().dock_ != DOCK_NONE && !g_dockItems.empty()) {
        int n = std::min<int>(card ? 5 : 8, (int)g_dockItems.size()); REAL cs = std::max((REAL)S(card ? 6 : 14), r.Height * 0.11f) * (g_cfg.dockSize == 0 ? 0.85f : g_cfg.dockSize == 2 ? 1.2f : 1.f);
        bool vert = T().dock_ != DOCK_BOTTOM; REAL len = n * (cs + S(4)) + S(8) + (g_cfg.dockStyle == 6 && !vert ? cs * 3.2f : 0), th = cs + S(8);
        RectF d = vert ? RectF(T().dock_ == DOCK_LEFT ? r.X + (T().vbar ? bh * 1.4f : 0) + S(4) : r.X + r.Width - th - S(4), r.Y + (r.Height - len) / 2, th, len)
                       : RectF(r.X + (r.Width - len) / 2, r.Y + r.Height - th - (T().barTop || T().vbar ? S(6) : bh + S(6)), len, th);
        int ds = g_cfg.dockStyle;
        if (ds == 6) { fillRound(g, 0x38FFFFFF, d.X, d.Y, d.Width, d.Height, (REAL)S(8)); GraphicsPath dp; roundRect(dp, d.X, d.Y, d.Width, d.Height, (REAL)S(8)); Pen pp(Color(0x70FFFFFF), 1); g->DrawPath(&pp, &dp); }
        else if (ds != 5) fillRound(g, T().dock, d.X, d.Y, d.Width, d.Height, (REAL)S(8));
        if (ds >= 1 && ds <= 4) for (int k = 0; k < 14; k++) { REAL hh = (REAL)S(2) + (REAL)((k * 37) % 9) * S(1); SolidBrush vb{ Color((acc & 0x00FFFFFF) | 0x90000000) };
            if (!vert) g->FillRectangle(&vb, d.X + S(4) + k * (d.Width - S(8)) / 14, d.Y + d.Height - hh - S(2), (d.Width - S(8)) / 14 - S(1), hh); }
        REAL p = vert ? d.Y + S(4) : d.X + S(4);
        if (ds == 6 && !vert) { fillRound(g, 0x22FFFFFF, p, d.Y + S(4), cs * 3, cs, (REAL)S(5)); fillRound(g, acc, p + S(2), d.Y + S(6), cs - S(4), cs - S(4), (REAL)S(4)); p += cs * 3.2f; }
        for (int i = 0; i < n; i++) {
            auto& it = g_dockItems[i]; RectF ir = vert ? RectF(d.X + S(4), p, cs, cs) : RectF(p, d.Y + S(4), cs, cs);
            if (Bitmap* ic = loadIcon(it.icon.empty() ? it.target : it.icon, S(32))) g->DrawImage(ic, ir); else fillRound(g, acc, ir.X, ir.Y, ir.Width, ir.Height, (REAL)S(4));
            p += cs + S(4);
        }
    }
    sReclip(g);
    Pen edge(Color(0x40FFFFFF), 1.f); g->DrawPath(&edge, &shape);
    if (card) { if (ov) { g_theme = sT; g_cfg.palette = sP; g_eff = sE; g_barFg = sFg; } return; }
    // a soft accent glow right after you change something
    float f = 1 - std::min(1.f, (GetTickCount() - g_flashT0) / 600.f);
    if (f > 0) { Pen glow(Color((ARGB)(f * 200) << 24 | (acc & 0x00FFFFFF)), (REAL)S(3)); g->DrawPath(&glow, &shape); g_sAnimating = true; }
    fillRound(g, 0x99000000, r.X + S(8), r.Y + r.Height - S(26), (REAL)S(92), (REAL)S(18), (REAL)S(9));
    if (ov) {
        wstring nm = g_pvThemeOv >= 0 ? wstring(THEMES[g_pvThemeOv].name) : wstring(PALETTES[g_pvPalOv].name);
        wstring lb = L"Preview: " + nm + L"  \x2022  click to use it";
        REAL lw = std::min(r.Width - S(16), (REAL)lb.size() * S(6.2) + S(20));
        fillRound(g, (acc & 0x00FFFFFF) | 0xEE000000, r.X + (r.Width - lw) / 2, r.Y + r.Height / 2 - S(14), lw, (REAL)S(28), (REAL)S(14));
        text(g, lb, r.X + (r.Width - lw) / 2, r.Y + r.Height / 2 - S(14), lw, (REAL)S(28), (REAL)S(11), 0xFF111111, StringAlignmentCenter, FontStyleBold);
        g_theme = sT; g_cfg.palette = sP; g_eff = sE; g_barFg = sFg;
    } else text(g, L"\x25CF  Live preview", r.X + S(8), r.Y + r.Height - S(26), (REAL)S(92), (REAL)S(18), (REAL)S(9), 0xFFFFFFFF, StringAlignmentCenter, FontStyleBold);
}
// ---- realistic top bar strip for the layout page: shows exactly what you put where (live while you drag)
static void drawBarStrip(Graphics* g, RectF r, const vector<vector<wstring>>& zones, const wstring& hi) {
    ARGB bar = T().bar | 0xFF000000; bar = (bar & 0x00FFFFFF) | (std::max<ARGB>(0xC0, T().bar >> 24) << 24);
    int lum = (int)(((bar >> 16) & 255) * 0.3 + ((bar >> 8) & 255) * 0.59 + (bar & 255) * 0.11); ARGB fg = lum > 150 ? 0xFF1D1D1F : 0xFFFFFFFF;
    ARGB acc = T().accent;
    if (g_mdWall) { GraphicsPath cp; roundRect(cp, r.X, r.Y, r.Width, r.Height, (REAL)S(10)); g->SetClip(&cp, CombineModeIntersect);
        g->DrawImage(g_mdWall, RectF(r.X, r.Y, r.Width, r.Height), 0, 0, (REAL)g_mdWall->GetWidth(), (REAL)S(60), UnitPixel); sReclip(g); }
    fillRound(g, bar, r.X, r.Y, r.Width, r.Height, (REAL)S(10));
    REAL fs = (REAL)S(12), H = r.Height;
    SYSTEMTIME st; GetLocalTime(&st); wchar_t dd[32]; GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, 0, &st, L"ddd d MMM", dd, 32, nullptr);
    wstring clk = wstring(dd) + L"  " + miniClock(), np = nowPlaying();
    auto width = [&](const wstring& id) -> REAL {
        if (id == L"activities") return (REAL)S(50); if (id == L"clock") return clk.size() * (REAL)S(7) + S(16);
        if (id == L"appname") return (REAL)S(70); if (id == L"title") return (REAL)S(130); if (id == L"workspaces") return (REAL)S(66);
        if (id == L"visualizer") return (REAL)S(52); if (id == L"nowplaying") return (REAL)S(170); if (id == L"meters") return (REAL)S(124);
        if (id == L"net") return (REAL)S(82); if (id == L"status") return (REAL)S(76); if (id == L"battery") return (REAL)S(54);
        return (REAL)S(30); };
    auto draw = [&](const wstring& id, REAL x, REAL w) {
        if (id == hi) { fillRound(g, (acc & 0x00FFFFFF) | 0x55000000, x - S(2), r.Y + S(3), w + S(4), H - S(6), (H - S(6)) / 2);
                        GraphicsPath hp; roundRect(hp, x - S(2), r.Y + S(3), w + S(4), H - S(6), (H - S(6)) / 2); Pen pp(Color(acc), 1.5f); g->DrawPath(&pp, &hp); }
        REAL cy = r.Y + H / 2;
        if (id == L"activities") { int n = std::max(1, std::min(5, iniInt(L"workspaces", 3))); REAL bx = x + S(6);
            for (int k = 1; k <= n; k++) { REAL dw = (REAL)(k == g_ws ? S(18) : S(6)); fillRound(g, k == g_ws ? fg : (fg & 0x00FFFFFF) | 0x77000000, bx, cy - S(3), dw, (REAL)S(6), (REAL)S(3)); bx += dw + S(4); } }
        else if (id == L"clock") text(g, clk, x, r.Y, w, H, fs, fg, StringAlignmentCenter, g_cfg.clkBold ? FontStyleBold : FontStyleRegular);
        else if (id == L"appname") text(g, L"Files \x25BE", x, r.Y, w, H, fs, fg, StringAlignmentCenter, FontStyleBold);
        else if (id == L"title") text(g, L"Document \x2014 Editor", x, r.Y, w, H, fs, (fg & 0x00FFFFFF) | 0xCC000000, StringAlignmentCenter);
        else if (id == L"workspaces") for (int k = 0; k < 3; k++) { RectF b(x + S(2) + k * S(21), cy - S(9), (REAL)S(18), (REAL)S(18));
            fillRound(g, k == g_ws - 1 ? acc : (fg & 0x00FFFFFF) | 0x22000000, b.X, b.Y, b.Width, b.Height, (REAL)S(5)); text(g, std::to_wstring(k + 1), b.X, b.Y, b.Width, b.Height, (REAL)S(10), k == g_ws - 1 ? 0xFF111111 : fg, StringAlignmentCenter); }
        else if (id == L"visualizer") for (int k = 0; k < 9; k++) { REAL bh = (REAL)S(3) + (REAL)(((k * 7 + GetTickCount() / 120) % 9)) * S(1.3); fillRound(g, fg, x + S(4) + k * S(5), cy + S(7) - bh, (REAL)S(3), bh, (REAL)S(1)); }
        else if (id == L"nowplaying") { fillRound(g, acc, x + S(4), cy - S(8), (REAL)S(16), (REAL)S(16), (REAL)S(4)); text(g, np, x + S(24), r.Y, w - S(26), H, (REAL)S(11), fg); }
        else if (id == L"meters") { const wchar_t* n[] = { L"CPU", L"RAM" }; const float v[] = { 0.3f, 0.55f };
            for (int k = 0; k < 2; k++) { REAL mx = x + S(4) + k * S(60); text(g, n[k], mx, r.Y, (REAL)S(28), H, (REAL)S(9), (fg & 0x00FFFFFF) | 0xBB000000);
                fillRound(g, (fg & 0x00FFFFFF) | 0x30000000, mx + S(26), cy - S(2), (REAL)S(28), (REAL)S(4), (REAL)S(2)); fillRound(g, acc, mx + S(26), cy - S(2), (REAL)S(28) * v[k], (REAL)S(4), (REAL)S(2)); } }
        else if (id == L"net") text(g, L"\x2193 1.2 MB/s", x, r.Y, w, H, (REAL)S(11), fg, StringAlignmentCenter);
        else if (id == L"status") { glyph(g, 0xE701, x, r.Y, (REAL)S(24), H, (REAL)S(12), fg); glyph(g, 0xE767, x + S(24), r.Y, (REAL)S(24), H, (REAL)S(12), fg); glyph(g, 0xE83F, x + S(48), r.Y, (REAL)S(24), H, (REAL)S(12), fg); }
        else if (id == L"battery") { glyph(g, 0xE83F, x, r.Y, (REAL)S(22), H, (REAL)S(12), fg); text(g, L"84%", x + S(20), r.Y, (REAL)S(32), H, (REAL)S(11), fg); }
        else { wchar_t gl = id == L"search" ? 0xE721 : id == L"power" ? 0xE7E8 : id == L"volume" ? 0xE767 : id == L"wifi" ? 0xE701 : 0xE10C; glyph(g, gl, x, r.Y, w, H, (REAL)S(12), fg); }
    };
    for (int z = 0; z < 3; z++) {
        REAL tw = 0; for (auto& id : zones[z]) tw += width(id) + S(6);
        REAL x = z == 0 ? r.X + S(10) : z == 1 ? r.X + (r.Width - tw) / 2 : r.X + r.Width - tw - S(4);
        for (auto& id : zones[z]) { REAL w = width(id); draw(id, x, w); x += w + S(6); }
    }
    if (g_dragging) g_sAnimating = true;
}
// where a dragged bar item would land: zone (0-3) and position in it
static bool dropTarget(POINT pt, int& to, int& at) {
    to = -1; for (int z = 0; z < 4; z++) if (g_zoneRc[z].Contains((REAL)pt.x, (REAL)pt.y)) to = z;
    if (to < 0) return false;
    auto zones = barZones(); at = 0;
    for (size_t i = 0; i < g_zoneChips[to].size() && i < zones[to].size(); i++) {
        if (zones[to][i] == g_dragId) continue;
        RectF c = g_zoneChips[to][i];
        if (c.Y + c.Height < pt.y || (pt.y >= c.Y && pt.y <= c.Y + c.Height && c.X + c.Width / 2 < pt.x)) at++;
    }
    return true;
}
static void paintSettings() {
    buildSettings(); g_sAnimating = false;
    int hovCmd = (g_sHover >= 0 && g_sHover < (int)g_sHits.size() && g_sHits[g_sHover].kind == 1) ? g_sHits[g_sHover].val : -1;
    int hovBtn = (g_sHover >= 0 && g_sHover < (int)g_sHits.size() && g_sHits[g_sHover].kind == 2) ? g_sHits[g_sHover].val : -1;
    int bStyle = btnStyle(); bool bLeft = btnLeft(); REAL hy = bLeft ? (REAL)S(30) : 0;
    int W = g_setRc.right - g_setRc.left, H = g_setRc.bottom - g_setRc.top, M = S(28);
    Graphics* g = g_setS.begin(W + 2 * M, H + 2 * M); g_sHits.clear();
    for (int k = 0; k < 14; k++) { REAL d = (REAL)k * M / 14.f; fillRound(g, (ARGB)(std::max(0, 14 - k) * 2) << 24, M - d, M - d + S(6), W + 2 * d, H + 2 * d, (REAL)S(16) + d); }
    g->TranslateTransform((REAL)M, (REAL)M);
    ARGB acc = T().accent;
    fillRound(g, 0xFA1E1E22, 0.5f, 0.5f, (REAL)W - 1, (REAL)H - 1, (REAL)S(16));
    GraphicsPath edge; roundRect(edge, 0.5f, 0.5f, (REAL)W - 1, (REAL)H - 1, (REAL)S(16)); Pen ep(Color(0x30FFFFFF), 1); g->DrawPath(&ep, &edge);
    REAL sw = (REAL)S(210);
    fillRound(g, 0xFF26262C, (REAL)S(8), (REAL)S(8), sw - S(8), (REAL)H - S(16), (REAL)S(12));
    if (Bitmap* lb = logoBitmap()) g->DrawImage(lb, (REAL)S(22), (REAL)S(20) + hy, (REAL)S(34), (REAL)S(34));
    text(g, L"Wintux Settings", (REAL)S(64), (REAL)S(18) + hy, sw - S(64), (REAL)S(22), (REAL)S(15), 0xFFFFFFFF, StringAlignmentNear, FontStyleBold);
    text(g, L"Changes apply right away", (REAL)S(64), (REAL)S(38) + hy, sw - S(64), (REAL)S(18), (REAL)S(11), 0x99FFFFFF);
    for (size_t i = 0; i < g_secs.size(); i++) {
        RectF rc((REAL)S(16), (REAL)S(70) + hy + i * S(42), sw - S(24), (REAL)S(36));
        bool on = (int)i == g_sSec, hv = g_sHover == (int)g_sHits.size();
        float a = hovAmt(1000 + (long)i, hv && !on);
        if (on) { fillRound(g, (acc & 0x00FFFFFF) | 0x40000000, rc.X, rc.Y, rc.Width, rc.Height, (REAL)S(9));
                  float e = easeO((GetTickCount() - g_secT0) / 260.f); fillRound(g, acc, rc.X, rc.Y + S(9), (REAL)S(3), (rc.Height - S(18)) * e, (REAL)S(2)); if (e < 1) g_sAnimating = true; }
        else if (a > 0.01f) fillRound(g, (ARGB)(a * 0x20) << 24 | 0xFFFFFF, rc.X + (1 - a) * S(4), rc.Y, rc.Width - (1 - a) * S(4), rc.Height, (REAL)S(9));
        glyph(g, g_secs[i].glyph, rc.X + S(6), rc.Y, (REAL)S(24), rc.Height, (REAL)S(14), on ? acc : 0xCCFFFFFF);
        text(g, g_secs[i].name, rc.X + S(38), rc.Y, rc.Width - S(40), rc.Height, (REAL)S(13), 0xFFFFFFFF, StringAlignmentNear, on ? FontStyleBold : FontStyleRegular);
        g_sHits.push_back({ rc, 0, (int)i });
    }
    {   REAL bw = winBtnsWidth(bStyle); RectF br[3];
        drawWinBtns(g, bLeft ? (REAL)S(18) : (REAL)W - bw - S(14), (REAL)S(12), bStyle, bLeft, hovBtn == 0 ? 2 : hovBtn == 1 ? 0 : -1, br);
        g_sHits.push_back({ br[2], 2, 0 }); g_sHits.push_back({ br[0], 2, 1 }); }
    float se = easeO((GetTickCount() - g_secT0) / 280.f); if (se < 1) g_sAnimating = true;
    REAL sdy = (1 - se) * S(18);
    REAL cx = sw + S(28), cw = (REAL)W - cx - S(28), top = (REAL)S(84);
    text(g, g_secs[g_sSec].name, cx, (REAL)S(18) + sdy * 0.5f, cw - S(40), (REAL)S(34), (REAL)S(22), lerpC(0x00FFFFFF, 0xFFFFFFFF, se), StringAlignmentNear, FontStyleBold);
    if (g_sSec < 7) text(g, SEC_HELP[g_sSec], cx, (REAL)S(52) + sdy * 0.5f, cw - S(40), (REAL)S(20), (REAL)S(12), lerpC(0x00FFFFFF, 0x99FFFFFF, se));
    g_sClip = RectF(cx - S(4) + M, top + M, cw + S(8), (REAL)H - top - S(12)); g_sClipOn = true;
    g->ResetTransform(); g->SetClip(g_sClip); g->TranslateTransform((REAL)M, (REAL)M);
    FontFamily ff(g_uiFace); Font bf(&ff, (REAL)S(12) * g_fontScale, FontStyleRegular, UnitPixel);
    REAL y = top - g_sScroll + sdy, lab = (REAL)S(190), bh = (REAL)S(30);
    if (g_sSec <= 3) {
        if (hovCmd >= 100 && hovCmd < 100 + NTHEMES && hovCmd - 100 != g_theme) g_pvThemeOv = hovCmd - 100;
        if (hovCmd >= 110 && hovCmd < 110 + NPALETTES && hovCmd - 110 != g_cfg.palette) g_pvPalOv = hovCmd - 110;
        drawMiniDesktop(g, RectF(cx, y, cw, std::min((REAL)S(200), cw * 0.33f)));
        g_pvThemeOv = g_pvPalOv = -1;
        y += std::min((REAL)S(200), cw * 0.33f) + S(18); }
    if (g_sSec == 1) {      // drag & drop layout of the top bar
        text(g, L"Layout", cx, y, cw, (REAL)S(20), (REAL)S(13), 0xFFFFFFFF, StringAlignmentNear, FontStyleBold);
        text(g, L"Drag items between Left, Center and Right. Drag to Not shown to hide one. The bar below shows the result.", cx, y + S(20), cw, (REAL)S(18), (REAL)S(11), 0x99FFFFFF);
        y += S(46);
        {   auto pz = barZones(); wstring hi;
            if (g_dragging) { int to, at; hi = g_dragId;
                if (dropTarget(g_dragPt, to, at)) { for (auto& z : pz) z.erase(std::remove(z.begin(), z.end(), g_dragId), z.end()); if (to < 3) pz[to].insert(pz[to].begin() + std::min(at, (int)pz[to].size()), g_dragId); } }
            drawBarStrip(g, RectF(cx, y, cw, (REAL)S(36)), pz, hi);
            y += S(50); }
        auto zones = barZones(); const wchar_t* zn[] = { L"Left", L"Center", L"Right", L"Not shown" };
        REAL zg = (REAL)S(10), zw = (cw - 2 * zg) / 3, ch = (REAL)S(28);
        auto layoutZone = [&](int z, REAL zx, REAL zy, REAL w, bool draw) -> REAL {
            REAL bx = zx + S(8), by = zy + S(26);
            if (draw) g_zoneChips[z].clear();
            for (size_t i = 0; i < zones[z].size(); i++) {
                const wstring& id = zones[z][i];
                RectF m; g->MeasureString(barItemName(id), -1, &bf, PointF(0, 0), &m);
                REAL cwid = std::min(w - S(16), m.Width + S(22));
                if (bx + cwid > zx + w - S(8)) { bx = zx + S(8); by += ch + S(6); }
                if (draw) {
                    RectF rc(bx, by, cwid, ch); bool me = g_dragging && id == g_dragId;
                    bool hv = !g_dragging && g_sHover == (int)g_sHits.size();
                    fillRound(g, me ? 0x10FFFFFF : z == 3 ? (hv ? 0x30FFFFFF : 0x16FFFFFF) : (hv ? ((acc & 0x00FFFFFF) | 0xFF000000) : ((acc & 0x00FFFFFF) | 0xC0000000)), rc.X, rc.Y, rc.Width, rc.Height, ch / 2);
                    text(g, barItemName(id), rc.X, rc.Y, rc.Width, rc.Height, (REAL)S(12), me ? 0x55FFFFFF : z == 3 ? 0xDDFFFFFF : 0xFF111111, StringAlignmentCenter, z == 3 ? FontStyleRegular : FontStyleBold);
                    g_sHits.push_back({ rc, 3, z * 100 + (int)i }); g_zoneChips[z].push_back(rc);
                }
                bx += cwid + S(6);
            }
            return by + ch + S(10) - zy;
        };
        REAL zh = (REAL)S(76);
        for (int z = 0; z < 3; z++) zh = std::max(zh, layoutZone(z, cx + z * (zw + zg), y, zw, false));
        for (int z = 0; z < 4; z++) {
            REAL zx = z < 3 ? cx + z * (zw + zg) : cx, zy = z < 3 ? y : y + zh + zg, w = z < 3 ? zw : cw;
            REAL h = z < 3 ? zh : std::max((REAL)S(70), layoutZone(3, cx, zy, cw, false));
            g_zoneRc[z] = RectF(zx, zy, w, h);
            bool over = g_dragging && g_zoneRc[z].Contains((REAL)g_dragPt.x, (REAL)g_dragPt.y);
            fillRound(g, over ? ((acc & 0x00FFFFFF) | 0x30000000) : 0x0EFFFFFF, zx, zy, w, h, (REAL)S(12));
            GraphicsPath zp; roundRect(zp, zx, zy, w, h, (REAL)S(12)); Pen zpen(Color(over ? acc : 0x22FFFFFF), over ? 2.f : 1.f);
            if (z == 3) zpen.SetDashStyle(DashStyleDash); g->DrawPath(&zpen, &zp);
            text(g, zn[z], zx + S(10), zy + S(4), w - S(20), (REAL)S(20), (REAL)S(11), 0x99FFFFFF, StringAlignmentNear, FontStyleBold);
            layoutZone(z, zx, zy, w, true);
        }
        y = g_zoneRc[3].Y + g_zoneRc[3].Height + S(22);
        SolidBrush line{ Color(0x10FFFFFF) }; g->FillRectangle(&line, cx, y - S(9), cw, (REAL)S(1));
    }
    for (auto& r : g_secs[g_sSec].rows) {
        REAL ry = y;
        REAL bx = cx + lab, by = y;
        if (r.kind) {      // picture cards: you see what you pick
            REAL cwid = (REAL)S(r.kind == 1 ? 152 : r.kind == 3 ? 86 : r.kind == 5 ? 128 : 136), chh = (REAL)S(r.kind == 1 ? 112 : r.kind == 3 ? 92 : r.kind == 4 ? 104 : r.kind == 5 ? 96 : 74);
            for (auto& o : r.opts) {
                if (bx + cwid > cx + cw) { bx = cx + lab; by += chh + S(10); }
                RectF rc(bx, by, cwid, chh);
                bool act = o.on && o.on(), hv = g_sHover == (int)g_sHits.size();
                float a = hovAmt(((long)(g_sSec + 90) << 20) | o.cmd, hv);
                REAL lift = a * S(3);
                RectF mr(rc.X, rc.Y - lift, rc.Width, rc.Height - S(24));
                if (a > 0.01f) fillRound(g, (ARGB)(a * 0x50) << 24, mr.X + S(2), mr.Y + S(5), mr.Width, mr.Height, (REAL)S(9));
                if (r.kind == 1) { g_pvThemeOv = o.cmd - 100; g_pvPalOv = 0; drawMiniDesktop(g, mr, true); g_pvThemeOv = g_pvPalOv = -1; }
                else if (r.kind == 3) { fillRound(g, 0xFF34343A, mr.X, mr.Y, mr.Width, mr.Height, (REAL)S(10));
                    drawGridIcon(g, mr.X + (mr.Width - S(48)) / 2, mr.Y + (mr.Height - S(48)) / 2, (REAL)S(48), o.cmd - 670, false); }
                else if (r.kind == 5) {   // little drawing of each dock look over a wallpaper strip
                    int sk = o.cmd - 680; GraphicsPath cp; roundRect(cp, mr.X, mr.Y, mr.Width, mr.Height, (REAL)S(8));
                    LinearGradientBrush wb(PointF(mr.X, mr.Y), PointF(mr.X + mr.Width, mr.Y + mr.Height), Color(T().wallA | 0xFF000000), Color(T().wallB | 0xFF000000)); g->FillPath(&wb, &cp);
                    g->SetClip(&cp, CombineModeIntersect);
                    REAL by = mr.Y + mr.Height, ic = (REAL)S(10);
                    const ARGB ics[] = { 0xFF4C8DF6, 0xFFF2B233, 0xFF34C759, 0xFFFF5F57, 0xFFAF52DE };
                    if (sk >= 5) {
                        ARGB bar = sk == 5 ? 0xE0182838 : sk == 6 ? 0xFF2D62D8 : sk == 7 ? 0xFFC0C0C0 : 0xEE1F1F22; REAL bh = (REAL)S(16);
                        SolidBrush bb{ Color(bar) }; g->FillRectangle(&bb, mr.X, by - bh, mr.Width, bh);
                        REAL sx = mr.X + S(3);
                        if (sk == 5) { SolidBrush o2{ Color(0xFF3FA6F0) }; g->FillEllipse(&o2, sx, by - bh + S(2), bh - S(4), bh - S(4)); sx += bh; }
                        else if (sk == 6) { SolidBrush gs{ Color(0xFF3FAA3F) }; g->FillRectangle(&gs, mr.X, by - bh, (REAL)S(26), bh); sx += S(28); }
                        else if (sk == 7) { RectF b2(sx, by - bh + S(2), (REAL)S(22), bh - S(4)); bevel(g, b2, false); sx += S(25); }
                        REAL cxw = sk == 8 ? mr.X + mr.Width / 2 - S(30) : sx;
                        if (sk == 8) winFlag(g, cxw, by - bh / 2, (REAL)S(8), true, 0xFF4CC2FF);
                        for (int q = 0; q < 4; q++) fillRound(g, ics[q], cxw + S(sk == 8 ? 8 : 0) + q * S(sk >= 6 && sk <= 7 ? 22 : 13), by - bh / 2 - S(4), (REAL)S(8), (REAL)S(8), (REAL)S(2));
                    } else {
                        REAL w2 = sk == 0 ? S(80) : S(74), x2 = mr.X + (mr.Width - w2) / 2, top = by - S(20);
                        if (sk == 2) { PointF pts[4] = { PointF(x2 + S(6), by - S(10)), PointF(x2 + w2 - S(6), by - S(10)), PointF(x2 + w2 + S(6), by - S(2)), PointF(x2 - S(6), by - S(2)) };
                            SolidBrush sb{ Color(0xD0EEF0F4) }; g->FillPolygon(&sb, pts, 4); }
                        else fillRound(g, sk == 0 ? T().dock | 0xC0000000 : sk == 1 ? 0xA0303036 : sk == 3 ? 0xC8EEEEF0 : 0xA8E6E6EA, x2, top, w2, (REAL)S(16), (REAL)S(sk == 1 ? 6 : sk == 4 ? 2 : 4));
                        for (int q = 0; q < 5; q++) { REAL sc2 = (sk >= 1 && sk <= 4 && q == 2) ? 1.5f : 1.f; fillRound(g, ics[q], x2 + S(6) + q * S(14) - (sc2 - 1) * S(4), by - S(16) - (sc2 - 1) * S(8) - (sk == 2 ? S(2) : 0), ic * sc2, ic * sc2, (REAL)S(3)); }
                    }
                    sReclip(g);
                }
                else if (r.kind == 4) {   // sketch of each app menu
                    fillRound(g, 0xFF2A2A2F, mr.X, mr.Y, mr.Width, mr.Height, (REAL)S(8));
                    int k = o.cmd - 660; bool full = k == 1 || (k == 0 && !T().kdeMenu && !T().vbar);
                    if (full) { fillRound(g, 0x30FFFFFF, mr.X + mr.Width * 0.3f, mr.Y + S(6), mr.Width * 0.4f, (REAL)S(6), (REAL)S(3));
                        for (int rr = 0; rr < 3; rr++) for (int c = 0; c < 5; c++) fillRound(g, (acc & 0x00FFFFFF) | 0xAA000000, mr.X + S(14) + c * (mr.Width - S(28)) / 5, mr.Y + S(18) + rr * S(14), (REAL)S(9), (REAL)S(9), (REAL)S(2)); }
                    else { RectF m2(mr.X + mr.Width * 0.25f, mr.Y + S(6), mr.Width * 0.5f, mr.Height - S(12)); fillRound(g, 0xFF3C3C44, m2.X, m2.Y, m2.Width, m2.Height, (REAL)S(5));
                        fillRound(g, 0x30FFFFFF, m2.X + S(4), m2.Y + S(4), m2.Width - S(8), (REAL)S(5), (REAL)S(2));
                        for (int rr = 0; rr < 5; rr++) { fillRound(g, (acc & 0x00FFFFFF) | 0xAA000000, m2.X + S(5), m2.Y + S(13) + rr * S(8), (REAL)S(5), (REAL)S(5), (REAL)S(1));
                            fillRound(g, 0x40FFFFFF, m2.X + S(13), m2.Y + S(14) + rr * S(8), m2.Width - S(20), (REAL)S(3), (REAL)S(1)); } }
                }
                else {
                    int st = o.cmd - 650; bool lft = btnLeft();
                    fillRound(g, 0xFF34343A, mr.X, mr.Y, mr.Width, mr.Height, (REAL)S(8));
                    fillRound(g, 0xFF2A2A2F, mr.X, mr.Y + S(30), mr.Width, mr.Height - S(30), (REAL)S(8));
                    REAL bw = winBtnsWidth(st, 0.8f); RectF dummy[3];
                    drawWinBtns(g, lft ? mr.X + S(6) : mr.X + mr.Width - bw - S(6), mr.Y + S(4), st, lft, a > 0.5f ? 2 : -1, dummy, 0.8f);
                    text(g, L"Window", lft ? mr.X + bw + S(10) : mr.X + S(10), mr.Y + S(4), (REAL)S(60), (REAL)S(22), (REAL)S(10), 0xAAFFFFFF);
                }
                GraphicsPath ap; roundRect(ap, mr.X, mr.Y, mr.Width, mr.Height, (REAL)S(8));
                Pen pen(Color(act ? acc : ((ARGB)(a * 0x90) << 24 | 0xFFFFFF)), act ? 2.5f : 1.5f); g->DrawPath(&pen, &ap);
                if (act) { SolidBrush cb{ Color(acc) }; g->FillEllipse(&cb, mr.X + mr.Width - S(20), mr.Y + mr.Height - S(20), (REAL)S(14), (REAL)S(14));
                           text(g, L"\x2713", mr.X + mr.Width - S(20), mr.Y + mr.Height - S(20), (REAL)S(14), (REAL)S(14), (REAL)S(9), 0xFF111111, StringAlignmentCenter, FontStyleBold); }
                text(g, o.label, rc.X - S(4), rc.Y + rc.Height - S(22), rc.Width + S(8), (REAL)S(20), (REAL)S(11), act ? ((acc & 0x00FFFFFF) | 0xFF000000) : 0xDDFFFFFF, StringAlignmentCenter, act ? FontStyleBold : FontStyleRegular);
                if (o.cmd == g_flashCmd) { float f = std::min(1.f, (GetTickCount() - g_flashT0) / 450.f);
                    if (f < 1) { REAL sp = easeO(f) * S(8); GraphicsPath rp; roundRect(rp, mr.X - sp, mr.Y - sp, mr.Width + sp * 2, mr.Height + sp * 2, (REAL)S(8) + sp);
                        Pen rpen(Color((ARGB)((1 - f) * 220) << 24 | (acc & 0x00FFFFFF)), (REAL)S(2)); g->DrawPath(&rpen, &rp); g_sAnimating = true; } }
                if (rc.Y + rc.Height > top && rc.Y < H - S(12)) g_sHits.push_back({ rc, 1, o.cmd });
                bx += cwid + S(10);
            }
            by += chh - bh;
        } else
        for (auto& o : r.opts) {
            RectF m; g->MeasureString(o.label.c_str(), -1, &bf, PointF(0, 0), &m);
            REAL w = m.Width + S(24);
            if (bx + w > cx + cw) { bx = cx + lab; by += bh + S(8); }
            RectF rc(bx, by, w, bh);
            bool act = o.on && o.on(), hv = g_sHover == (int)g_sHits.size();
            long oi = (long)(&o - &r.opts[0]);
            float a = hovAmt((((long)g_sSec << 20) | o.cmd) * 8 + oi, hv), sel = hovAmt((((long)(g_sSec + 50) << 20) | o.cmd) * 8 + oi, act);
            REAL grow = a * S(1);
            ARGB base = lerpC(lerpC(0x1CFFFFFF, 0x34FFFFFF, a), lerpC(acc, (acc & 0x00FFFFFF) | 0xFF000000, 1), sel);
            if (sel > 0.5f && a > 0.01f) base = lerpC(base, 0xFFFFFFFF, a * 0.18f);
            fillRound(g, base, rc.X - grow, rc.Y - grow, rc.Width + grow * 2, rc.Height + grow * 2, bh / 2 + grow);
            if (o.cmd == g_flashCmd) {     // ripple from the button you just clicked
                float f = std::min(1.f, (GetTickCount() - g_flashT0) / 450.f);
                if (f < 1) { REAL sp = easeO(f) * S(10); GraphicsPath rp; roundRect(rp, rc.X - sp, rc.Y - sp, rc.Width + sp * 2, rc.Height + sp * 2, bh / 2 + sp);
                    Pen rpen(Color((ARGB)((1 - f) * 220) << 24 | (acc & 0x00FFFFFF)), (REAL)S(2)); g->DrawPath(&rpen, &rp); g_sAnimating = true; }
            }
            text(g, o.label, rc.X, rc.Y, rc.Width, rc.Height, (REAL)S(12), lerpC(0xFFFFFFFF, 0xFF111111, sel), StringAlignmentCenter, act ? FontStyleBold : FontStyleRegular);
            if (rc.Y + rc.Height > top && rc.Y < H - S(12)) g_sHits.push_back({ rc, 1, o.cmd });
            bx += w + S(8);
        }
        auto hp = ROW_HELP.find(r.label);
        if (hp != ROW_HELP.end()) {
            text(g, r.label, cx, ry - S(2), lab - S(14), (REAL)S(18), (REAL)S(13), 0xF0FFFFFF, StringAlignmentNear, FontStyleBold);
            RectF hr(cx, ry + S(16), lab - S(18), (REAL)S(32));
            StringFormat sf; FontFamily hf(g_uiFace); Font hfont(&hf, (REAL)S(10.5) * g_fontScale, FontStyleRegular, UnitPixel); SolidBrush hb{ Color(0x88FFFFFF) };
            g->DrawString(hp->second.c_str(), -1, &hfont, hr, &sf, &hb);
            by = std::max(by, ry + S(20));
        } else text(g, r.label, cx, ry, lab - S(10), bh, (REAL)S(13), 0xDDFFFFFF, StringAlignmentNear, FontStyleBold);
        y = by + bh + S(18);
        SolidBrush line{ Color(0x10FFFFFF) }; g->FillRectangle(&line, cx, y - S(9), cw, (REAL)S(1));
    }
    g_sMaxScroll = std::max(0, (int)(y + g_sScroll - H + S(20)));
    g_sClipOn = false; g->ResetClip();
    if (g_dragging) {
        RectF m; g->MeasureString(barItemName(g_dragId), -1, &bf, PointF(0, 0), &m);
        RectF rc((REAL)g_dragPt.x - (m.Width + S(22)) / 2, (REAL)g_dragPt.y - S(14), m.Width + S(22), (REAL)S(28));
        fillRound(g, 0x60000000, rc.X + S(2), rc.Y + S(4), rc.Width, rc.Height, (REAL)S(14));
        fillRound(g, acc, rc.X, rc.Y, rc.Width, rc.Height, (REAL)S(14));
        text(g, barItemName(g_dragId), rc.X, rc.Y, rc.Width, rc.Height, (REAL)S(12), 0xFF111111, StringAlignmentCenter, FontStyleBold);
    }
    delete g;
    if (g_gdDlg) {      // dialog on top of Settings: widgets need GlassDesk
        g_sHits.clear();
        float de = easeO((GetTickCount() - g_gdT0) / 260.f); if (de < 1) g_sAnimating = true;
        GraphicsPath wp; roundRect(wp, 0.5f, 0.5f, (REAL)W - 1, (REAL)H - 1, (REAL)S(16));
        SolidBrush scrim{ Color((ARGB)(0xA8 * de) << 24) }; g->FillPath(&scrim, &wp);
        REAL dw = (REAL)S(460), dh = (REAL)S(300), dx = (W - dw) / 2, dy = (H - dh) / 2 + (1 - de) * S(24);
        g_sHits.push_back({ RectF(0, 0, (REAL)W, (REAL)H), 8, 1 });            // 0: backdrop, click = close
        fillRound(g, (ARGB)(255 * de) << 24 | 0x26262C, dx, dy, dw, dh, (REAL)S(18));
        GraphicsPath dp; roundRect(dp, dx, dy, dw, dh, (REAL)S(18)); Pen dpen(Color((ARGB)(0x40 * de) << 24 | 0xFFFFFF), 1.f); g->DrawPath(&dpen, &dp);
        // the GlassDesk logo
        REAL ix = dx + (dw - S(84)) / 2, iy = dy + S(26);
        if (Bitmap* gl = glassDeskLogo()) { g->SetInterpolationMode(InterpolationModeHighQualityBicubic); g->DrawImage(gl, ix, iy, (REAL)S(84), (REAL)S(84)); }
        bool have = glassDeskApp() >= 0;
        text(g, have ? (g_gdOpening ? L"Opening GlassDesk\x2026" : L"Widgets live in GlassDesk") : L"Get GlassDesk to use widgets", dx, iy + S(96), dw, (REAL)S(30), (REAL)S(18), 0xFFFFFFFF, StringAlignmentCenter, FontStyleBold);
        { StringFormat sf; sf.SetAlignment(StringAlignmentCenter); FontFamily hf(g_uiFace); Font f(&hf, (REAL)S(12.5) * g_fontScale, FontStyleRegular, UnitPixel); SolidBrush tb{ Color(0xBBFFFFFF) };
          if (g_gdOpening) g_sAnimating = true;    // keep repainting while we wait
          const wchar_t* msg = have ? (g_gdOpening ? L"Your widgets are in GlassDesk's menu. It opens in a moment\x2026"
                                                   : L"GlassDesk's menu didn't open. Click Open GlassDesk, or open it from its icon. If that still doesn't work, update GlassDesk to the latest version.")
                                    : L"Wintux widgets come from our free app GlassDesk: glass folders, clocks, system monitors and more on your desktop. Download it to start using widgets.";
          g->DrawString(msg, -1, &f, RectF(dx + S(34), iy + S(128), dw - S(68), (REAL)S(54)), &sf, &tb); }
        RectF b1(dx + dw / 2 - S(4) - S(180), dy + dh - S(58), (REAL)S(180), (REAL)S(38)), b2(dx + dw / 2 + S(4), dy + dh - S(58), (REAL)S(120), (REAL)S(38));
        b1.X = dx + (dw - (b1.Width + S(10) + b2.Width)) / 2; b2.X = b1.X + b1.Width + S(10);
        float h1 = hovAmt(990001, g_sHover == 2), h2 = hovAmt(990002, g_sHover == 3);
        fillRound(g, lerpC(acc | 0xFF000000, 0xFFFFFFFF, h1 * 0.18f), b1.X, b1.Y - h1 * S(1), b1.Width, b1.Height, b1.Height / 2);
        text(g, have ? L"Open GlassDesk" : L"Download GlassDesk", b1.X, b1.Y - h1 * S(1), b1.Width, b1.Height, (REAL)S(13), 0xFF111111, StringAlignmentCenter, FontStyleBold);
        fillRound(g, lerpC(0x22FFFFFF, 0x3CFFFFFF, h2), b2.X, b2.Y, b2.Width, b2.Height, b2.Height / 2);
        text(g, L"Not now", b2.X, b2.Y, b2.Width, b2.Height, (REAL)S(13), 0xFFFFFFFF, StringAlignmentCenter);
        // the mouse picks the last matching hit: 0 backdrop, 1 card (does nothing), 2 main button, 3 "Not now"
        g_sHits.push_back({ RectF(dx, dy, dw, dh), 8, 9 });
        g_sHits.push_back({ b1, 8, 0 }); g_sHits.push_back({ b2, 8, 1 });
    }
    float oe = easeO((GetTickCount() - g_setOpenT0) / 260.f); if (oe < 1) g_sAnimating = true;
    g_setS.present(g_setWnd, g_setRc.left - M, g_setRc.top - M + (int)((1 - oe) * S(22)), (BYTE)(255 * oe));
    if (g_sAnimating) SetTimer(g_setWnd, 5, 15, nullptr); else KillTimer(g_setWnd, 5);
}
static LRESULT CALLBACK SettingsProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m >= WM_MOUSEFIRST && m <= WM_MOUSELAST && m != WM_MOUSEWHEEL && m != WM_MOUSEHWHEEL) l = MAKELPARAM(GET_X_LPARAM(l) - S(28), GET_Y_LPARAM(l) - S(28));   // shadow margin
    switch (m) {
    case WM_TIMER: if (w == 5) paintSettings(); return 0;
    case WM_KEYDOWN: if (w == VK_ESCAPE) { if (g_gdDlg) { g_gdDlg = false; paintSettings(); } else ShowWindow(h, SW_HIDE); } return 0;
    case WM_MOUSEWHEEL: if (g_gdDlg) return 0; g_sScroll = std::max(0, std::min(g_sMaxScroll, g_sScroll - GET_WHEEL_DELTA_WPARAM(w) / 2)); g_sHover = -1; paintSettings(); return 0;
    case WM_MOUSEMOVE: {
        if (!g_dragId.empty()) {
            g_dragPt = { GET_X_LPARAM(l), GET_Y_LPARAM(l) };
            if (abs(g_dragPt.x - g_dragStart.x) + abs(g_dragPt.y - g_dragStart.y) > S(4)) g_dragging = true;
            if (g_dragging) paintSettings();
            return 0;
        }
        TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE, h, 0 }; TrackMouseEvent(&t);
        int x = GET_X_LPARAM(l), y = GET_Y_LPARAM(l), hit = -1;
        for (size_t i = 0; i < g_sHits.size(); i++) if (g_sHits[i].rc.Contains((REAL)x, (REAL)y)) hit = (int)i;
        if (hit != g_sHover) { g_sHover = hit; paintSettings(); }
        return 0; }
    case WM_MOUSELEAVE: g_sHover = -1; paintSettings(); return 0;
    case WM_LBUTTONDOWN: {
        int x = GET_X_LPARAM(l), y = GET_Y_LPARAM(l); bool onHit = false;
        for (auto& c : g_sHits) if (c.rc.Contains((REAL)x, (REAL)y)) {
            onHit = true;
            if (c.kind == 3) { auto z = barZones(); g_dragZone = c.val / 100; g_dragId = z[g_dragZone][c.val % 100];
                g_dragStart = g_dragPt = { x, y }; g_dragging = false; SetCapture(h); return 0; }
        }
        if (!onHit && y < S(64)) { ReleaseCapture(); SendMessageW(h, WM_NCLBUTTONDOWN, HTCAPTION, 0); }
        return 0; }
    case WM_MOVE: { if (GetTickCount() - g_setOpenT0 < 300) return 0; RECT r; GetWindowRect(h, &r); int W = g_setRc.right - g_setRc.left, H = g_setRc.bottom - g_setRc.top; g_setRc = { r.left + S(28), r.top + S(28), r.left + S(28) + W, r.top + S(28) + H }; return 0; }
    case WM_LBUTTONUP: {
        if (!g_dragId.empty()) {
            ReleaseCapture();
            POINT pt = { GET_X_LPARAM(l), GET_Y_LPARAM(l) };
            int to = -1, at = 0;
            if (g_dragging && dropTarget(pt, to, at)) {
                auto zones = barZones();
                auto& src = zones[g_dragZone]; src.erase(std::remove(src.begin(), src.end(), g_dragId), src.end());
                if (to < 3) { auto& d = zones[to]; d.insert(d.begin() + std::min(at, (int)d.size()), g_dragId); }
                auto join = [](const vector<wstring>& v) { wstring r; for (auto& i : v) r += (r.empty() ? L"" : L",") + i; return r; };
                g_cfg.zoneL = join(zones[0]); g_cfg.zoneC = join(zones[1]); g_cfg.zoneR = join(zones[2]);
                g_dragId.clear(); g_dragging = false;
                g_flashT0 = GetTickCount(); g_flashCmd = -1;
                saveConfig(); teardownShell(); buildShell();
                SetWindowPos(h, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
            }
            g_dragId.clear(); g_dragging = false; paintSettings(); return 0;
        }
        if (g_sHover < 0 || g_sHover >= (int)g_sHits.size()) return 0;
        SHit c = g_sHits[g_sHover];
        if (c.kind == 3) return 0;
        if (c.kind == 8) {
            if (c.val == 0) {
                if (glassDeskApp() >= 0) { g_gdOpening = openGlassDeskMenu(); g_gdT0 = GetTickCount() - 400; }   // stay open until its menu shows
                else { launch(L"https://github.com/Stapc-svg/GlassDesk/releases"); g_gdDlg = false; } }
            else if (c.val == 1) g_gdDlg = false;
            g_sHover = -1; paintSettings(); return 0;
        }
        if (c.kind == 0 && c.val == 6) {       // Widgets: GlassDesk installed -> open its menu, otherwise explain how to get it
            g_sHover = -1;
            if (glassDeskApp() < 0 && !gdSignal()) { showGlassDeskShowcase(); paintSettings(); return 0; }   // not installed: show what it can do
            g_gdDlg = true; g_gdT0 = GetTickCount();
            g_gdOpening = openGlassDeskMenu();
            paintSettings(); return 0; }
        if (c.kind == 0) { if (g_sSec != c.val) { g_sSec = c.val; g_sScroll = 0; g_secT0 = GetTickCount(); } paintSettings(); }
        else if (c.kind == 2) ShowWindow(h, SW_HIDE);
        else {
            POINT pt; GetCursorPos(&pt);
            if (c.val == 600) ShowWindow(h, SW_HIDE);
            g_flashCmd = c.val; g_flashT0 = GetTickCount();
            themeMenu(h, pt, c.val);
            if (IsWindowVisible(h)) { paintSettings(); SetWindowPos(h, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE); }
        }
        return 0; }
    }
    return DefWindowProcW(h, m, w, l);
}
static void showSettings() {
    if (!g_setWnd) {
        WNDCLASSW wc{}; wc.lpfnWndProc = SettingsProc; wc.hInstance = g_inst; wc.lpszClassName = L"WintuxSettings"; wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
        wc.hIcon = LoadIconW(g_inst, MAKEINTRESOURCEW(1)); RegisterClassW(&wc);
        g_setWnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_APPWINDOW, L"WintuxSettings", L"Wintux Settings", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, g_inst, nullptr);
        int W = S(1000), H = S(680);
        g_setRc = { g_mon.left + ((g_mon.right - g_mon.left) - W) / 2, g_mon.top + ((g_mon.bottom - g_mon.top) - H) / 2, 0, 0 };
        g_setRc.right = g_setRc.left + W; g_setRc.bottom = g_setRc.top + H;
    }
    if (!IsWindowVisible(g_setWnd)) { g_setOpenT0 = g_secT0 = GetTickCount(); g_hovA.clear(); }
    paintSettings();
    ShowWindow(g_setWnd, SW_SHOW);
    forceForeground(g_setWnd);
}

// ------------------------------------------------------------------ now playing card (click the song name in the bar)
static HWND g_npWnd; static Surface g_npS; static RECT g_npRc; static int g_npHover = -1; static DWORD g_npClosedAt, g_npOpenAt; static int g_npTick;
struct NpHit { RectF rc; int kind; };    // 0 previous, 1 play/pause, 2 next, 3 open the player
static vector<NpHit> g_npHits;
static void paintNowPlaying() {
    int W = g_npRc.right - g_npRc.left, H = g_npRc.bottom - g_npRc.top;
    Graphics* g = g_npS.begin(W, H); g_npHits.clear();
    ARGB acc = T().accent; NowPlay np = nowPlayingInfo();
    fillRound(g, 0xF5242428, 0.5f, 0.5f, (REAL)W - 1, (REAL)H - 1, (REAL)S(16));
    GraphicsPath edge; roundRect(edge, 0.5f, 0.5f, (REAL)W - 1, (REAL)H - 1, (REAL)S(16)); Pen ep(Color(0x30FFFFFF), 1); g->DrawPath(&ep, &edge);
    // "cover": the player's icon on an accent tile
    REAL cv = (REAL)S(112), p = (REAL)S(16);
    { LinearGradientBrush lg(PointF(p, p), PointF(p + cv, p + cv), Color(acc), Color((acc & 0x00FFFFFF) | 0x55000000));
      GraphicsPath tile; roundRect(tile, p, p, cv, cv, (REAL)S(12)); g->FillPath(&lg, &tile); }
    EnterCriticalSection(&g_smtcLock); bool hasCover = curCover(np);
    if (hasCover) { GraphicsPath cp; roundRect(cp, p, p, cv, cv, (REAL)S(12)); g->SetClip(&cp); if (Bitmap* cb = coverScaled((int)cv)) g->DrawImage(cb, p, p); g->ResetClip(); }
    LeaveCriticalSection(&g_smtcLock);
    if (hasCover) {}
    else if (!np.exe.empty() && !np.song.empty()) { if (Bitmap* ic = loadIcon(np.exe, S(64))) g->DrawImage(ic, p + (cv - S(64)) / 2, p + (cv - S(64)) / 2, (REAL)S(64), (REAL)S(64)); }
    else glyph(g, 0xE8D6, p, p, cv, cv, (REAL)S(44), 0xFFFFFFFF);
    REAL tx = p + cv + S(16), tw = (REAL)W - tx - p;
    text(g, np.song.empty() ? L"Nothing playing" : np.song, tx, p, tw, (REAL)S(24), (REAL)S(15), 0xFFFFFFFF, StringAlignmentNear, FontStyleBold);
    text(g, np.artist.empty() ? L"Play a song in Spotify, YouTube or VLC" : np.artist, tx, p + S(24), tw, (REAL)S(20), (REAL)S(12), 0xBBFFFFFF);
    if (np.paused) text(g, L"Paused", tx, p + S(44), tw, (REAL)S(18), (REAL)S(11), (acc & 0x00FFFFFF) | 0xEE000000, StringAlignmentNear, FontStyleBold);
    // live sound bars: eased toward new targets so they glide instead of jumping
    if (!np.song.empty()) { static float lv[16], tgt[16]; static int frame; float pk = np.paused ? 0.f : audioPeak();
      if (frame++ % 5 == 0) for (int k = 0; k < 16; k++) tgt[k] = std::min(1.f, pk * (0.5f + (rand() % 100) / 110.f) * (1.1f - fabsf(k - 7.5f) / 16.f));
      SolidBrush bb{ Color((acc & 0x00FFFFFF) | 0xCC000000) };
      for (int k = 0; k < 16; k++) { lv[k] += (tgt[k] - lv[k]) * 0.18f;
        REAL bh = std::max((REAL)S(2), (REAL)S(18) * lv[k]);
        fillRound(g, (acc & 0x00FFFFFF) | 0xCC000000, tx + k * S(6), p + S(64) + S(18) - bh, (REAL)S(4), bh, (REAL)S(2)); } }
    // controls
    const wchar_t gl[] = { 0xE892, (wchar_t)(np.paused || np.song.empty() ? 0xE768 : 0xE769), 0xE893 };
    REAL by = p + cv - S(34), bx = tx;
    for (int k = 0; k < 3; k++) {
        REAL sz = (REAL)(k == 1 ? S(38) : S(34)); RectF rc(bx, by - (k == 1 ? S(2) : 0), sz, sz);
        bool hv = g_npHover == (int)g_npHits.size();
        if (k == 1) { SolidBrush b{ Color(acc) }; g->FillEllipse(&b, rc); if (hv) { SolidBrush h2{ Color(0x30FFFFFF) }; g->FillEllipse(&h2, rc); } }
        else if (hv) { SolidBrush b{ Color(0x28FFFFFF) }; g->FillEllipse(&b, rc); }
        glyph(g, gl[k], rc.X, rc.Y, rc.Width, rc.Height, (REAL)S(14), k == 1 ? 0xFF111111 : 0xFFFFFFFF);
        g_npHits.push_back({ rc, k }); bx += sz + S(10);
    }
    if (np.h || !np.aumid.empty()) {
        RectF orc((REAL)W - p - S(84), by, (REAL)S(84), (REAL)S(34));
        fillRound(g, g_npHover == (int)g_npHits.size() ? 0x30FFFFFF : 0x1CFFFFFF, orc.X, orc.Y, orc.Width, orc.Height, (REAL)S(17));
        text(g, L"Open", orc.X, orc.Y, orc.Width, orc.Height, (REAL)S(12), 0xFFFFFFFF, StringAlignmentCenter);
        g_npHits.push_back({ orc, 3 });
    }
    delete g;
    float t = std::min(1.f, (GetTickCount() - g_npOpenAt) / 180.f), e = 1 - (1 - t) * (1 - t) * (1 - t);
    bool below = g_npRc.top > (g_mon.top + g_mon.bottom) / 2 ? false : true;
    g_npS.present(g_npWnd, g_npRc.left, g_npRc.top + (int)((1 - e) * S(10)) * (below ? -1 : 1), (BYTE)(255 * e));
}
static LRESULT CALLBACK NpProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_ACTIVATE: if (LOWORD(w) == WA_INACTIVE) { ShowWindow(h, SW_HIDE); KillTimer(h, 1); g_npClosedAt = GetTickCount(); } return 0;
    case WM_TIMER: if (++g_npTick % 60 == 0) g_wins = listWindows(); paintNowPlaying(); return 0;     // ~60 fps, window list once a second
    case WM_KEYDOWN: if (w == VK_ESCAPE) ShowWindow(h, SW_HIDE); else if (w == VK_SPACE) sendKeys({ VK_MEDIA_PLAY_PAUSE }); return 0;
    case WM_MOUSEMOVE: {
        TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE, h, 0 }; TrackMouseEvent(&t);
        int x = GET_X_LPARAM(l), y = GET_Y_LPARAM(l), hit = -1;
        for (size_t i = 0; i < g_npHits.size(); i++) if (g_npHits[i].rc.Contains((REAL)x, (REAL)y)) hit = (int)i;
        if (hit != g_npHover) { g_npHover = hit; paintNowPlaying(); } return 0; }
    case WM_MOUSELEAVE: g_npHover = -1; return 0;
    case WM_LBUTTONUP: {
        if (g_npHover < 0 || g_npHover >= (int)g_npHits.size()) return 0;
        int k = g_npHits[g_npHover].kind;
        if (k == 0) sendKeys({ VK_MEDIA_PREV_TRACK });
        else if (k == 1) sendKeys({ VK_MEDIA_PLAY_PAUSE });
        else if (k == 2) sendKeys({ VK_MEDIA_NEXT_TRACK });
        else if (k == 3) { NowPlay np = nowPlayingInfo(); ShowWindow(h, SW_HIDE);
            if (np.h) { if (IsIconic(np.h)) ShowWindow(np.h, SW_RESTORE); forceForeground(np.h); }
            else if (!np.aumid.empty()) launch(L"shell:AppsFolder\\" + np.aumid); }
        return 0; }
    }
    return DefWindowProcW(h, m, w, l);
}
static void showNowPlaying(RECT bar, int cx) {
    if (g_npWnd && IsWindowVisible(g_npWnd)) { ShowWindow(g_npWnd, SW_HIDE); return; }
    if (GetTickCount() - g_npClosedAt < 250) return;
    if (!g_npWnd) {
        WNDCLASSW wc{}; wc.lpfnWndProc = NpProc; wc.hInstance = g_inst; wc.lpszClassName = L"WintuxNowPlaying"; wc.hCursor = LoadCursor(nullptr, IDC_HAND); RegisterClassW(&wc);
        g_npWnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST, L"WintuxNowPlaying", L"Now playing", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, g_inst, nullptr);
    }
    int W = S(420), H = S(146), gap = S(8);
    int x = std::max((int)g_mon.left + gap, std::min((int)(bar.left + cx - W / 2), (int)g_mon.right - W - gap));
    bool below = bar.top < (g_mon.top + g_mon.bottom) / 2;
    int y = below ? bar.bottom + gap : bar.top - H - gap;
    g_npRc = { x, y, x + W, y + H };
    g_npOpenAt = GetTickCount(); g_npHover = -1; g_npTick = 0;
    paintNowPlaying(); ShowWindow(g_npWnd, SW_SHOW); forceForeground(g_npWnd);
    SetTimer(g_npWnd, 1, 16, nullptr);
}

// ------------------------------------------------------------------ dock window previews (hover an app with open windows)
static int g_pvItem = -1, g_pvPending = -1, g_pvHover = -1, g_pvAway = 0; static DWORD g_pvPendAt;
struct PvCell { HWND win; HTHUMBNAIL th; RECT cell, thumb, close; };
static vector<PvCell> g_pv;
static void pvClear() { for (auto& c : g_pv) if (c.th) DwmUnregisterThumbnail(c.th); g_pv.clear(); }
static void hidePreview() { if (g_pvWnd) { pvClear(); ShowWindow(g_pvWnd, SW_HIDE); KillTimer(g_pvWnd, 1); } g_pvItem = g_pvPending = -1; g_pvHover = -1; }
static void showPreview(int item) {
    if (item < 0 || item >= (int)g_dockItems.size() || g_dockItems[item].wins.empty()) { hidePreview(); return; }
    pvClear(); g_pvItem = item; g_pvHover = -1; g_pvAway = 0;
    auto& d = g_dockItems[item];
    int n = std::min<int>((int)d.wins.size(), 6), cw = S(232), ch = S(170), gap = S(10);
    int W = n * cw + (n + 1) * gap, H = ch + gap * 2;
    RECT ir = { g_dockRc.left + (int)d.rc.X, g_dockRc.top + (int)d.rc.Y, g_dockRc.left + (int)(d.rc.X + d.rc.Width), g_dockRc.top + (int)(d.rc.Y + d.rc.Height) };
    int x, y;
    if (T().dock_ == DOCK_LEFT) { x = g_dockRc.right + S(8); y = (ir.top + ir.bottom) / 2 - H / 2; }
    else if (T().dock_ == DOCK_RIGHT) { x = g_dockRc.left - W - S(8); y = (ir.top + ir.bottom) / 2 - H / 2; }
    else { x = (ir.left + ir.right) / 2 - W / 2; y = g_dockRc.top - H - S(10); }
    x = std::max((int)g_mon.left + S(6), std::min(x, (int)g_mon.right - W - S(6)));
    y = std::max((int)g_mon.top + S(6), std::min(y, (int)g_mon.bottom - H - S(6)));
    SetWindowPos(g_pvWnd, HWND_TOPMOST, x, y, W, H, SWP_NOACTIVATE);
    for (int i = 0; i < n; i++) {
        PvCell c{}; c.win = d.wins[i];
        c.cell = { gap + i * (cw + gap), gap, gap + i * (cw + gap) + cw, gap + ch };
        c.close = { c.cell.right - S(30), c.cell.top + S(6), c.cell.right - S(8), c.cell.top + S(28) };
        RECT area = { c.cell.left + S(8), c.cell.top + S(36), c.cell.right - S(8), c.cell.bottom - S(8) };
        if (SUCCEEDED(DwmRegisterThumbnail(g_pvWnd, c.win, &c.th))) {
            SIZE src{}; DwmQueryThumbnailSourceSize(c.th, &src);
            int aw = area.right - area.left, ah = area.bottom - area.top;
            float sc = src.cx > 0 && src.cy > 0 ? std::min((float)aw / src.cx, (float)ah / src.cy) : 1.f;
            int tw = (int)(src.cx * sc), th = (int)(src.cy * sc);
            c.thumb = { area.left + (aw - tw) / 2, area.top + (ah - th) / 2, area.left + (aw - tw) / 2 + tw, area.top + (ah - th) / 2 + th };
            DWM_THUMBNAIL_PROPERTIES p{}; p.dwFlags = DWM_TNP_RECTDESTINATION | DWM_TNP_VISIBLE | DWM_TNP_OPACITY | DWM_TNP_SOURCECLIENTAREAONLY;
            p.rcDestination = c.thumb; p.fVisible = TRUE; p.opacity = 255; p.fSourceClientAreaOnly = FALSE;
            DwmUpdateThumbnailProperties(c.th, &p);
        }
        g_pv.push_back(c);
    }
    ShowWindow(g_pvWnd, SW_SHOWNOACTIVATE);
    InvalidateRect(g_pvWnd, nullptr, FALSE);
    SetTimer(g_pvWnd, 1, 60, nullptr);
    showTip(L"", 0, 0, false);
}
static LRESULT CALLBACK PreviewProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps); RECT rc; GetClientRect(h, &rc);
        static Surface pvS; Graphics* gp = pvS.begin(rc.right, rc.bottom);
        int pst = iniInt(L"pvStyle", 0); ARGB acc = T().accent;
        {   Graphics& g = *gp;     // painted with real alpha: the window is DWM glass, so see-through parts stay see-through
          ARGB bg = pst == 1 ? 0xF51F1F23 : pst == 2 ? 0x01000000 : pst == 3 ? ((lerpC(0xFF101014, acc | 0xFF000000, 0.35f) & 0x00FFFFFF) | 0xB4000000) : 0x8C16161A;
          SolidBrush bgb{ Color(bg) }; g.FillRectangle(&bgb, 0, 0, rc.right, rc.bottom);
          if (pst != 2) { Pen rim(Color(0x40FFFFFF), 1.f); g.DrawRectangle(&rim, 0.5f, 0.5f, rc.right - 1.f, rc.bottom - 1.f); }
          for (size_t i = 0; i < g_pv.size(); i++) {
              auto& c = g_pv[i]; bool hv = (int)i == g_pvHover;
              fillRound(&g, pst == 2 ? (hv ? 0xC0202024 : 0x99101014) : hv ? 0x2EFFFFFF : 0x12FFFFFF, (REAL)c.cell.left, (REAL)c.cell.top, (REAL)(c.cell.right - c.cell.left), (REAL)(c.cell.bottom - c.cell.top), (REAL)S(10));
              wchar_t t[256]; GetWindowTextW(c.win, t, 256);
              if (Bitmap* ic = loadIcon(exeOf(c.win), S(20))) g.DrawImage(ic, (REAL)c.cell.left + S(10), (REAL)c.cell.top + S(9), (REAL)S(18), (REAL)S(18));
              text(&g, t, (REAL)c.cell.left + S(34), (REAL)c.cell.top + S(6), (REAL)(c.cell.right - c.cell.left) - S(72), (REAL)S(24), (REAL)S(12), 0xFFFFFFFF);
              if (btnStyle() == 1) { SolidBrush rb{ Color(0xFFFF5F57) }; g.FillEllipse(&rb, (REAL)c.close.left + S(4), (REAL)c.close.top + S(4), (REAL)S(14), (REAL)S(14));
                        if (hv) text(&g, L"\x00D7", (REAL)c.close.left + S(4), (REAL)c.close.top + S(3), (REAL)S(14), (REAL)S(14), (REAL)S(11), 0xAA000000, StringAlignmentCenter, FontStyleBold); }
              else if (hv) { fillRound(&g, 0xFFE5484D, (REAL)c.close.left, (REAL)c.close.top, (REAL)S(22), (REAL)S(22), (REAL)S(11));
                        text(&g, L"\x2715", (REAL)c.close.left, (REAL)c.close.top, (REAL)S(22), (REAL)S(22), (REAL)S(10), 0xFFFFFFFF, StringAlignmentCenter); }
              if (IsIconic(c.win)) text(&g, L"Minimized", (REAL)c.cell.left, (REAL)c.cell.top + S(36), (REAL)(c.cell.right - c.cell.left), (REAL)S(120), (REAL)S(12), 0x77FFFFFF, StringAlignmentCenter);
          } }
        delete gp; BitBlt(dc, 0, 0, rc.right, rc.bottom, pvS.dc, 0, 0, SRCCOPY);
        EndPaint(h, &ps); return 0; }
    case WM_MOUSEMOVE: {
        POINT p{ GET_X_LPARAM(l), GET_Y_LPARAM(l) }; int hit = -1;
        for (size_t i = 0; i < g_pv.size(); i++) if (PtInRect(&g_pv[i].cell, p)) hit = (int)i;
        if (hit != g_pvHover) { g_pvHover = hit; InvalidateRect(h, nullptr, FALSE); }
        return 0; }
    case WM_LBUTTONUP: {
        POINT p{ GET_X_LPARAM(l), GET_Y_LPARAM(l) };
        for (auto& c : g_pv) if (PtInRect(&c.cell, p)) {
            HWND win = c.win;
            if (PtInRect(&c.close, p)) { PostMessageW(win, WM_CLOSE, 0, 0); hidePreview(); }
            else { hidePreview(); activate(win); }
            return 0;
        }
        return 0; }
    case WM_TIMER: {
        POINT cp; GetCursorPos(&cp); RECT wr; GetWindowRect(h, &wr);
        bool inDock = PtInRect(&g_dockRc, cp), inMe = IsWindowVisible(h) && PtInRect(&wr, cp);
        if (g_pvPending >= 0 && !IsWindowVisible(h)) {
            if (!inDock || g_dockHover != g_pvPending) { g_pvPending = -1; KillTimer(h, 1); }
            else if (GetTickCount() - g_pvPendAt > 380) { int it = g_pvPending; g_pvPending = -1; showPreview(it); }
            return 0;
        }
        if (IsWindowVisible(h)) {
            if (inMe || inDock) g_pvAway = 0;
            if (inDock && g_dockHover >= 0 && g_dockHover < (int)g_dockItems.size() && g_dockHover != g_pvItem) {
                if (g_dockItems[g_dockHover].wins.empty()) hidePreview(); else showPreview(g_dockHover);
            } else if (!inMe && !inDock && ++g_pvAway > 4) hidePreview();
        }
        return 0; }
    }
    return DefWindowProcW(h, m, w, l);
}
static void pvHover(int item) {      // called by the dock when the mouse moves to another icon
    if (!g_pvWnd) {
        WNDCLASSW wc{}; wc.lpfnWndProc = PreviewProc; wc.hInstance = g_inst; wc.lpszClassName = L"WintuxPreview"; wc.hCursor = LoadCursor(nullptr, IDC_HAND); RegisterClassW(&wc);
        g_pvWnd = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE, L"WintuxPreview", L"", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, g_inst, nullptr);
        DWORD round = 2; DwmSetWindowAttribute(g_pvWnd, 33, &round, sizeof round);
        MARGINS mg = { -1, -1, -1, -1 }; DwmExtendFrameIntoClientArea(g_pvWnd, &mg);   // whole window = glass, so alpha shows through
    }
    if (iniInt(L"pvStyle", 0) == 4) { g_pvPending = -1; return; }     // previews turned off
    { int ps = iniInt(L"pvStyle", 0); setBlurBehind(g_pvWnd, ps == 0 || ps == 3); }
    if (IsWindowVisible(g_pvWnd)) return;    // its timer follows the mouse
    if (item < 0 || item >= (int)g_dockItems.size() || g_dockItems[item].wins.empty()) { g_pvPending = -1; return; }
    g_pvPending = item; g_pvPendAt = GetTickCount(); SetTimer(g_pvWnd, 1, 60, nullptr);
}

// ------------------------------------------------------------------ wallpaper change: the old picture fades into the new one
static HWND g_fadeWnd; static Surface g_fadeS; static DWORD g_fadeT0;
static LRESULT CALLBACK FadeProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_TIMER) {
        float t = std::min(1.f, (GetTickCount() - g_fadeT0) / 700.f), e = 1 - (1 - t) * (1 - t) * (1 - t);
        g_fadeS.present(h, g_mon.left, g_mon.top, (BYTE)(255 * (1 - e)));
        if (t >= 1) { KillTimer(h, 1); ShowWindow(h, SW_HIDE); g_fadeS.free_(); g_fadeS.w = g_fadeS.h = 0; }
        return 0;
    }
    if (m == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    return DefWindowProcW(h, m, w, l);
}
static void wallFadeBegin() {        // call before the wallpaper changes
    if (!iniInt(L"wallFade", 1)) return;
    wchar_t old[MAX_PATH] = {}; SystemParametersInfoW(SPI_GETDESKWALLPAPER, MAX_PATH, old, 0);
    if (!old[0]) return;
    Bitmap src(old); if (src.GetLastStatus() != Ok || !src.GetWidth()) return;
    if (!g_fadeWnd) {
        WNDCLASSW wc{}; wc.lpfnWndProc = FadeProc; wc.hInstance = g_inst; wc.lpszClassName = L"WintuxFade"; RegisterClassW(&wc);
        g_fadeWnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE, L"WintuxFade", L"", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, g_inst, nullptr);
    }
    int W = g_mon.right - g_mon.left, H = g_mon.bottom - g_mon.top;
    Graphics* g = g_fadeS.begin(W, H);
    float sc = std::max((float)W / src.GetWidth(), (float)H / src.GetHeight());      // "fill", like Windows does by default
    REAL dw = src.GetWidth() * sc, dh = src.GetHeight() * sc;
    g->DrawImage(&src, (W - dw) / 2, (H - dh) / 2, dw, dh); delete g;
    // sit just above the desktop, under every app window
    HWND prog = FindWindowW(L"Progman", nullptr), above = prog ? GetWindow(prog, GW_HWNDPREV) : HWND_BOTTOM;
    SetWindowPos(g_fadeWnd, above ? above : HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    g_fadeS.present(g_fadeWnd, g_mon.left, g_mon.top, 255);
    ShowWindow(g_fadeWnd, SW_SHOWNOACTIVATE);
    KillTimer(g_fadeWnd, 1);
}
static void wallFadeEnd() { if (g_fadeWnd && IsWindowVisible(g_fadeWnd)) { g_fadeT0 = GetTickCount(); SetTimer(g_fadeWnd, 1, 15, nullptr); } }

// ------------------------------------------------------------------ quick settings: Wintux's own Wi-Fi / Bluetooth / sound panel
#include <wlanapi.h>
static HWND g_qsWnd; static Surface g_qsS; static RECT g_qsRc; static int g_qsHover = -1; static DWORD g_qsOpenT0, g_qsClosedAt;
static bool g_dnd;                         // "Do not disturb": Wintux notifications stay quiet (still listed in the calendar)
static void* g_radioWifi; static void* g_radioBt; static volatile int g_wifiSt = -1, g_btSt = -1; static volatile bool g_radioBusy; static bool g_radioTried, g_radioFail;
static std::map<int, float> g_qsAnim; static bool g_qsDragVol; static float g_qsVolShown = -1;
struct QsHit { RectF rc; int id; };   // 1 wifi 2 bt 3 airplane 4 dark 5 night 6 dnd | 11 wifi> 12 bt> | 20 volume bar 21 mute | 30 settings 31 lock 32 power | 40 play/pause 41 next
static vector<QsHit> g_qsHits;
static bool winrtLoad() {
    if (pRoInit) return true;
    HMODULE cb = LoadLibraryW(L"combase.dll"); if (!cb) return false;
    pRoInit = (decltype(pRoInit))GetProcAddress(cb, "RoInitialize"); pRoFactory = (decltype(pRoFactory))GetProcAddress(cb, "RoGetActivationFactory");
    pStrCreate = (decltype(pStrCreate))GetProcAddress(cb, "WindowsCreateString"); pStrRaw = (decltype(pStrRaw))GetProcAddress(cb, "WindowsGetStringRawBuffer");
    pStrDel = (decltype(pStrDel))GetProcAddress(cb, "WindowsDeleteString");
    return pRoInit && pRoFactory && pStrCreate && pStrRaw && pStrDel;
}
// Windows.Devices.Radios: the same switches as the Windows panel uses (no admin needed)
static DWORD WINAPI radioThread(void* arg) {
    int action = (int)(INT_PTR)arg;
    if (!winrtLoad()) { g_radioFail = true; g_radioBusy = false; return 0; }
    pRoInit(1);
    if (!g_radioTried) {
        g_radioTried = true;
        static const GUID IID_RadioStatics = { 0x5FB6A12E, 0x67CB, 0x46AE, { 0xAA, 0xE9, 0x65, 0x91, 0x9F, 0x86, 0xEF, 0xF4 } };
        const wchar_t* cls = L"Windows.Devices.Radios.Radio"; WTHSTR hc = nullptr; pStrCreate(cls, (UINT32)wcslen(cls), &hc);
        void* st = nullptr; HRESULT hr = pRoFactory(hc, IID_RadioStatics, &st); pStrDel(hc);
        if (FAILED(hr) || !st) { g_radioFail = true; }
        else {
            void* op = nullptr; vcall(st, 9, &op); awaitDone(op);      // RequestAccessAsync (returns an enum)
            op = nullptr; vcall(st, 6, &op);                                                // GetRadiosAsync
            if (void* vec = awaitOp(op)) {
                UINT32 n = 0; vcall(vec, 7, &n);
                for (UINT32 i = 0; i < n; i++) { void* r = nullptr; if (FAILED(vcall(vec, 6, i, &r)) || !r) continue;
                    int kind = 0; vcall(r, 11, &kind);
                    if (kind == 1 && !g_radioWifi) g_radioWifi = r; else if (kind == 3 && !g_radioBt) g_radioBt = r; else vrel(r); }
                vrel(vec);
            } else g_radioFail = true;
            vrel(st);
        }
    }
    auto state = [](void* r) { int s = 0; if (r) vcall(r, 9, &s); return s; };     // 1 on, 2 off, 3 disabled
    auto set = [](void* r, int s) { if (!r) return; void* op = nullptr; if (SUCCEEDED(vcall(r, 6, s, &op))) awaitDone(op); };   // SetStateAsync (returns an enum)
    if (action == 1) set(g_radioWifi, state(g_radioWifi) == 1 ? 2 : 1);
    if (action == 2) set(g_radioBt, state(g_radioBt) == 1 ? 2 : 1);
    if (action == 3) { bool anyOn = state(g_radioWifi) == 1 || state(g_radioBt) == 1; set(g_radioWifi, anyOn ? 2 : 1); set(g_radioBt, anyOn ? 2 : 1); }
    g_wifiSt = g_radioWifi ? state(g_radioWifi) : -2; g_btSt = g_radioBt ? state(g_radioBt) : -2;   // -2: this PC has none
    g_radioBusy = false;
    if (g_qsWnd) PostMessageW(g_qsWnd, WM_APP + 1, 0, 0);
    return 0;
}
static void radioDo(int action) { if (g_radioBusy) return; g_radioBusy = true; CloseHandle(CreateThread(nullptr, 0, radioThread, (void*)(INT_PTR)action, 0, nullptr)); }
static wstring wifiName() {
    HANDLE wh = nullptr; DWORD ver = 0; wstring name;
    if (WlanOpenHandle(2, nullptr, &ver, &wh) != ERROR_SUCCESS) return name;
    PWLAN_INTERFACE_INFO_LIST il = nullptr;
    if (WlanEnumInterfaces(wh, nullptr, &il) == ERROR_SUCCESS) {
        for (DWORD i = 0; i < il->dwNumberOfItems && name.empty(); i++) {
            if (il->InterfaceInfo[i].isState != wlan_interface_state_connected) continue;
            PWLAN_CONNECTION_ATTRIBUTES ca = nullptr; DWORD sz = 0;
            if (WlanQueryInterface(wh, &il->InterfaceInfo[i].InterfaceGuid, wlan_intf_opcode_current_connection, nullptr, &sz, (PVOID*)&ca, nullptr) == ERROR_SUCCESS) { name = ca->strProfileName; WlanFreeMemory(ca); }
        }
        WlanFreeMemory(il);
    }
    WlanCloseHandle(wh, nullptr); return name;
}
// your Windows account picture (Settings > Accounts > Your info), shown in quick settings
#include <sddl.h>
static Bitmap* accountPicture() {
    static Bitmap* pic = nullptr; static DWORD loadedAt = 0;
    if (pic && GetTickCount() - loadedAt < 60000) return pic;     // re-check once a minute in case you change it
    loadedAt = GetTickCount();
    wstring path;
    HANDLE tok; if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &tok)) {
        BYTE buf[256]; DWORD n = 0;
        if (GetTokenInformation(tok, TokenUser, buf, sizeof buf, &n)) {
            LPWSTR sid = nullptr;
            if (ConvertSidToStringSidW(((TOKEN_USER*)buf)->User.Sid, &sid)) {
                wstring key = wstring(L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\AccountPicture\\Users\\") + sid;
                for (const wchar_t* v : { L"Image448", L"Image240", L"Image192", L"Image96" }) {
                    wchar_t val[MAX_PATH] = L""; DWORD sz = sizeof val;
                    if (RegGetValueW(HKEY_LOCAL_MACHINE, key.c_str(), v, RRF_RT_REG_SZ, nullptr, val, &sz) == ERROR_SUCCESS && GetFileAttributesW(val) != INVALID_FILE_ATTRIBUTES) { path = val; break; }
                }
                LocalFree(sid);
            }
        }
        CloseHandle(tok);
    }
    if (path.empty()) {     // no picture set: Windows' default user picture
        wchar_t pd[MAX_PATH]; GetEnvironmentVariableW(L"ProgramData", pd, MAX_PATH);
        wstring d = wstring(pd) + L"\\Microsoft\\User Account Pictures\\user-192.png";
        if (GetFileAttributesW(d.c_str()) != INVALID_FILE_ATTRIBUTES) path = d;
    }
    if (path.empty()) return pic;
    Bitmap src(path.c_str());
    if (src.GetLastStatus() != Ok || !src.GetWidth()) return pic;
    int side = std::min(src.GetWidth(), src.GetHeight()), px = 96;     // square crop, kept small
    Bitmap* b = new Bitmap(px, px, PixelFormat32bppPARGB);
    { Graphics g(b); g.SetInterpolationMode(InterpolationModeHighQualityBicubic); g.SetPixelOffsetMode(PixelOffsetModeHalf);
      g.DrawImage(&src, Rect(0, 0, px, px), (src.GetWidth() - side) / 2, (src.GetHeight() - side) / 2, side, side, UnitPixel); }
    delete pic; pic = b; return pic;
}
static bool darkModeOn() { DWORD v = 1, sz = sizeof v; RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &v, &sz); return v == 0; }
static void setDarkMode(bool dark) {
    HKEY k; if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", 0, KEY_SET_VALUE, &k)) return;
    DWORD v = dark ? 0 : 1; RegSetValueExW(k, L"AppsUseLightTheme", 0, REG_DWORD, (BYTE*)&v, 4); RegSetValueExW(k, L"SystemUsesLightTheme", 0, REG_DWORD, (BYTE*)&v, 4); RegCloseKey(k);
    DWORD_PTR r; SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, 0, (LPARAM)L"ImmersiveColorSet", SMTO_ABORTIFHUNG, 200, &r);
}
static float qsAnim(int key, float target, float speed = 0.22f) { float& v = g_qsAnim[key]; if (v == 0 && target == 0) return 0; v += (target - v) * speed; if (fabsf(target - v) < 0.01f) v = target; return v; }
static bool g_qsAnimating;
static void paintQuick() {
    int W = g_qsRc.right - g_qsRc.left, H = g_qsRc.bottom - g_qsRc.top;
    Graphics* g = g_qsS.begin(W, H); g_qsHits.clear(); g_qsAnimating = false;
    ARGB acc = T().accent | 0xFF000000; REAL p = (REAL)S(16);
    fillRound(g, 0xF2202024, 0.5f, 0.5f, (REAL)W - 1, (REAL)H - 1, (REAL)S(20));
    GraphicsPath edge; roundRect(edge, 0.5f, 0.5f, (REAL)W - 1, (REAL)H - 1, (REAL)S(20)); Pen ep(Color(0x30FFFFFF), 1); g->DrawPath(&ep, &edge);
    auto hov = [&](int id) { for (size_t i = 0; i < g_qsHits.size(); i++) if (g_qsHits[i].id == id) return false; return false; };
    (void)hov;
    int hovId = g_qsHover;
    // header: you, battery, settings / lock / power
    wchar_t user[128] = L"You"; DWORD un = 128; GetUserNameW(user, &un);
    if (Bitmap* pic = accountPicture()) {
        GraphicsPath cp; cp.AddEllipse(p, p, (REAL)S(36), (REAL)S(36)); g->SetClip(&cp);
        g->SetInterpolationMode(InterpolationModeHighQualityBicubic); g->DrawImage(pic, p, p, (REAL)S(36), (REAL)S(36)); g->ResetClip();
        Pen rp(Color(0x40FFFFFF), 1.f); g->DrawEllipse(&rp, p, p, (REAL)S(36), (REAL)S(36));
    } else { SolidBrush ab{ Color(acc) }; g->FillEllipse(&ab, p, p, (REAL)S(36), (REAL)S(36));
      wchar_t ini[2] = { (wchar_t)towupper(user[0]), 0 }; text(g, ini, p, p, (REAL)S(36), (REAL)S(36), (REAL)S(15), 0xFF111111, StringAlignmentCenter, FontStyleBold); }
    text(g, user, p + S(46), p - S(1), (REAL)S(150), (REAL)S(20), (REAL)S(13), 0xFFFFFFFF, StringAlignmentNear, FontStyleBold);
    SYSTEM_POWER_STATUS ps{}; GetSystemPowerStatus(&ps);
    bool bat = ps.BatteryFlag != 128 && ps.BatteryFlag != 255 && ps.BatteryLifePercent <= 100;
    text(g, bat ? (std::to_wstring(ps.BatteryLifePercent) + L"%" + (ps.ACLineStatus == 1 ? L" \x2022 charging" : L"")) : wstring(L"Plugged in"), p + S(46), p + S(18), (REAL)S(150), (REAL)S(18), (REAL)S(11), 0x99FFFFFF);
    const wchar_t hg[] = { 0xE713, 0xE72E, 0xE7E8 };
    for (int k = 0; k < 3; k++) {
        RectF rc((REAL)W - p - S(36) * (3 - k) - S(6) * (2 - k), p, (REAL)S(36), (REAL)S(36)); int id = 30 + k;
        float a = qsAnim(100 + id, hovId == id ? 1.f : 0.f); if (a > 0 && a < 1) g_qsAnimating = true;
        SolidBrush b{ Color(lerpC(0x1CFFFFFF, k == 2 ? 0xFFE5484D : 0x40FFFFFF, a)) }; g->FillEllipse(&b, rc);
        glyph(g, hg[k], rc.X, rc.Y, rc.Width, rc.Height, (REAL)S(14), 0xFFFFFFFF); g_qsHits.push_back({ rc, id });
    }
    // toggle tiles (GNOME-style pills: left toggles, the arrow opens the Windows page)
    wstring ssid = g_wifiSt == 1 ? wifiName() : L"";
    struct Tile { int id; wchar_t gl; const wchar_t* name; wstring sub; bool on; bool arrow; };
    bool air = g_wifiSt != 1 && g_btSt != 1 && (g_wifiSt > 0 || g_btSt > 0);
    vector<Tile> tiles = {
        { 1, 0xE701, L"Wi-Fi", g_wifiSt == -2 ? wstring(L"Not available") : g_wifiSt < 0 ? wstring(g_radioFail ? L"Open settings" : L"\x2026") : g_wifiSt == 1 ? (ssid.empty() ? wstring(L"On") : ssid) : L"Off", g_wifiSt == 1, true },
        { 2, 0xE702, L"Bluetooth", g_btSt == -2 ? wstring(L"Not available") : g_btSt < 0 ? wstring(g_radioFail ? L"Open settings" : L"\x2026") : g_btSt == 1 ? L"On" : L"Off", g_btSt == 1, true },
        { 3, 0xE709, L"Airplane mode", air ? L"On" : L"Off", air, false },
        { 4, 0xE708, L"Dark style", darkModeOn() ? L"On" : L"Off", darkModeOn(), false },
        { 5, 0xE706, L"Night light", L"Settings", false, false },
        { 6, 0xE7ED, L"Do not disturb", g_dnd ? L"On" : L"Off", g_dnd, false } };
    REAL ty = p + S(56), tw = (W - p * 2 - S(10)) / 2, th = (REAL)S(56);
    for (size_t i = 0; i < tiles.size(); i++) {
        auto& t = tiles[i]; REAL x = p + (i % 2) * (tw + S(10)), y = ty + (i / 2) * (th + S(10));
        float on = qsAnim(200 + t.id, t.on ? 1.f : 0.f, 0.2f), hv = qsAnim(300 + t.id, hovId == t.id ? 1.f : 0.f);
        if ((on > 0 && on < 1) || (hv > 0 && hv < 1)) g_qsAnimating = true;
        ARGB bg = lerpC(lerpC(0x1CFFFFFF, 0x30FFFFFF, hv), lerpC(acc, (acc & 0x00FFFFFF) | 0xFF000000, 1) , on);
        if (on > 0.5f && hv > 0) bg = lerpC(bg, 0xFFFFFFFF, hv * 0.15f);
        REAL grow = hv * S(1);
        fillRound(g, bg, x - grow, y - grow, tw + grow * 2, th + grow * 2, th / 2);
        ARGB fg = lerpC(0xFFFFFFFF, 0xFF111111, on);
        glyph(g, t.gl, x + S(10), y, (REAL)S(30), th, (REAL)S(16), fg);
        text(g, t.name, x + S(42), y + S(9), tw - S(42) - (t.arrow ? S(30) : S(6)), (REAL)S(20), (REAL)S(12), fg, StringAlignmentNear, FontStyleBold);
        text(g, t.sub, x + S(42), y + S(28), tw - S(42) - (t.arrow ? S(30) : S(6)), (REAL)S(18), (REAL)S(11), (fg & 0x00FFFFFF) | 0xAA000000);
        g_qsHits.push_back({ RectF(x, y, tw - (t.arrow ? S(32) : 0), th), t.id });
        if (t.arrow) { RectF ar(x + tw - S(32), y, (REAL)S(32), th);
            SolidBrush sep{ Color((fg & 0x00FFFFFF) | 0x30000000) }; g->FillRectangle(&sep, ar.X, y + S(14), (REAL)S(1), th - S(28));
            if (hovId == t.id + 10) fillRound(g, 0x22FFFFFF, ar.X + S(2), y + S(6), ar.Width - S(8), th - S(12), (REAL)S(10));
            text(g, L"\x203A", ar.X, y - S(2), ar.Width - S(4), th, (REAL)S(18), fg, StringAlignmentCenter); g_qsHits.push_back({ ar, t.id + 10 }); }
    }
    // volume
    REAL vy = ty + 3 * (th + S(10)) + S(6);
    audioInit(); float vol = 0; BOOL mute = FALSE; if (g_vol) { g_vol->GetMasterVolumeLevelScalar(&vol); g_vol->GetMute(&mute); }
    if (g_qsVolShown < 0 || g_qsDragVol) g_qsVolShown = vol; else { g_qsVolShown += (vol - g_qsVolShown) * 0.3f; if (fabsf(vol - g_qsVolShown) > 0.003f) g_qsAnimating = true; }
    RectF mb(p, vy, (REAL)S(36), (REAL)S(36));
    if (hovId == 21) { SolidBrush b{ Color(0x30FFFFFF) }; g->FillEllipse(&b, mb); }
    glyph(g, mute ? 0xE74F : vol < 0.33f ? 0xE993 : vol < 0.66f ? 0xE994 : 0xE995, mb.X, mb.Y, mb.Width, mb.Height, (REAL)S(15), 0xFFFFFFFF);
    g_qsHits.push_back({ mb, 21 });
    RectF tr(p + S(46), vy + S(14), (REAL)W - p * 2 - S(46) - S(40), (REAL)S(8));
    fillRound(g, 0x30FFFFFF, tr.X, tr.Y, tr.Width, tr.Height, (REAL)S(4));
    fillRound(g, mute ? 0x88FFFFFF : acc, tr.X, tr.Y, std::max((REAL)S(8), tr.Width * g_qsVolShown), tr.Height, (REAL)S(4));
    { REAL kx = tr.X + tr.Width * g_qsVolShown; float hk = qsAnim(400, hovId == 20 || g_qsDragVol ? 1.f : 0.f); if (hk > 0 && hk < 1) g_qsAnimating = true;
      REAL kr = (REAL)S(8) + hk * S(3); SolidBrush kb{ Color(0xFFFFFFFF) }; g->FillEllipse(&kb, kx - kr, tr.Y + tr.Height / 2 - kr, kr * 2, kr * 2); }
    text(g, std::to_wstring((int)(vol * 100 + 0.5f)), tr.X + tr.Width + S(6), vy, (REAL)S(34), (REAL)S(36), (REAL)S(12), 0xCCFFFFFF, StringAlignmentCenter);
    g_qsHits.push_back({ RectF(tr.X - S(8), vy, tr.Width + S(16), (REAL)S(36)), 20 });
    // now playing
    REAL my = vy + S(50);
    NowPlay np = nowPlayingInfo();
    fillRound(g, 0x14FFFFFF, p, my, (REAL)W - p * 2, (REAL)S(64), (REAL)S(14));
    RectF cr(p + S(10), my + S(10), (REAL)S(44), (REAL)S(44));
    EnterCriticalSection(&g_smtcLock); bool drawn = false;
    if (curCover(np) && !np.song.empty()) { GraphicsPath cp; roundRect(cp, cr.X, cr.Y, cr.Width, cr.Height, (REAL)S(8)); g->SetClip(&cp); if (Bitmap* cb = coverScaled((int)cr.Width)) g->DrawImage(cb, cr.X, cr.Y); g->ResetClip(); drawn = true; }
    LeaveCriticalSection(&g_smtcLock);
    if (!drawn) { fillRound(g, (acc & 0x00FFFFFF) | 0x66000000, cr.X, cr.Y, cr.Width, cr.Height, (REAL)S(8)); glyph(g, 0xE8D6, cr.X, cr.Y, cr.Width, cr.Height, (REAL)S(16), 0xFFFFFFFF); }
    text(g, np.song.empty() ? L"Nothing playing" : np.song, cr.X + S(54), my + S(12), (REAL)W - p * 2 - S(160), (REAL)S(20), (REAL)S(12), 0xFFFFFFFF, StringAlignmentNear, FontStyleBold);
    text(g, np.song.empty() ? L"Music and videos show up here" : np.artist, cr.X + S(54), my + S(32), (REAL)W - p * 2 - S(160), (REAL)S(18), (REAL)S(11), 0x99FFFFFF);
    for (int k = 0; k < 2; k++) {
        RectF b((REAL)W - p - S(10) - S(36) * (2 - k) - S(4) * (1 - k), my + S(14), (REAL)S(36), (REAL)S(36)); int id = 40 + k;
        if (k == 0) { SolidBrush bb{ Color(acc) }; g->FillEllipse(&bb, b); } else if (hovId == id) { SolidBrush bb{ Color(0x26FFFFFF) }; g->FillEllipse(&bb, b); }
        glyph(g, k == 0 ? (np.paused || np.song.empty() ? 0xE768 : 0xE769) : 0xE893, b.X, b.Y, b.Width, b.Height, (REAL)S(13), k == 0 ? 0xFF111111 : 0xFFFFFFFF);
        g_qsHits.push_back({ b, id });
    }
    delete g;
    float e = easeO((GetTickCount() - g_qsOpenT0) / 240.f); if (e < 1) g_qsAnimating = true;
    bool below = g_qsRc.top < (g_mon.top + g_mon.bottom) / 2;
    g_qsS.present(g_qsWnd, g_qsRc.left, g_qsRc.top + (int)((1 - e) * S(14)) * (below ? -1 : 1), (BYTE)(255 * e));
    if (g_qsAnimating) SetTimer(g_qsWnd, 1, 15, nullptr); else KillTimer(g_qsWnd, 1);
}
static void qsSetVol(int x) {
    REAL p = (REAL)S(16); int W = g_qsRc.right - g_qsRc.left;
    REAL tx = p + S(46), tw = (REAL)W - p * 2 - S(46) - S(40);
    float v = std::max(0.f, std::min(1.f, (x - tx) / tw));
    audioInit(); if (g_vol) { g_vol->SetMasterVolumeLevelScalar(v, nullptr); if (v > 0) g_vol->SetMute(FALSE, nullptr); }
}
static LRESULT CALLBACK QuickProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_ACTIVATE: if (LOWORD(w) == WA_INACTIVE) { ShowWindow(h, SW_HIDE); KillTimer(h, 1); KillTimer(h, 2); g_qsClosedAt = GetTickCount(); } return 0;
    case WM_APP + 1: paintQuick(); return 0;
    case WM_TIMER: paintQuick(); return 0;
    case WM_KEYDOWN: if (w == VK_ESCAPE) ShowWindow(h, SW_HIDE); return 0;
    case WM_MOUSEMOVE: {
        int x = GET_X_LPARAM(l), y = GET_Y_LPARAM(l);
        if (g_qsDragVol) { qsSetVol(x); paintQuick(); return 0; }
        TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE, h, 0 }; TrackMouseEvent(&t);
        int hit = -1; for (auto& q : g_qsHits) if (q.rc.Contains((REAL)x, (REAL)y)) hit = q.id;
        if (hit != g_qsHover) { g_qsHover = hit; paintQuick(); }
        return 0; }
    case WM_MOUSELEAVE: if (!g_qsDragVol) { g_qsHover = -1; paintQuick(); } return 0;
    case WM_MOUSEWHEEL: volumeStep(GET_WHEEL_DELTA_WPARAM(w) > 0 ? 4 : -4); paintQuick(); return 0;
    case WM_LBUTTONDOWN: if (g_qsHover == 20) { g_qsDragVol = true; SetCapture(h); qsSetVol(GET_X_LPARAM(l)); paintQuick(); } return 0;
    case WM_LBUTTONUP: {
        if (g_qsDragVol) { g_qsDragVol = false; ReleaseCapture(); paintQuick(); return 0; }
        int id = g_qsHover;
        if ((id == 1 && g_wifiSt == -2) || (id == 2 && g_btSt == -2)) { launch(id == 1 ? L"ms-settings:network" : L"ms-settings:bluetooth"); ShowWindow(h, SW_HIDE); return 0; }
        if (id == 1 || id == 2) { if (g_radioFail) launch(id == 1 ? L"ms-settings:network-wifi" : L"ms-settings:bluetooth"); else radioDo(id); }
        else if (id == 11) launch(L"ms-settings:network-wifi");
        else if (id == 12) launch(L"ms-settings:bluetooth");
        else if (id == 3) radioDo(3);
        else if (id == 4) setDarkMode(!darkModeOn());
        else if (id == 5) launch(L"ms-settings:nightlight");
        else if (id == 6) { g_dnd = !g_dnd; iniSet(L"dnd", g_dnd ? L"1" : L"0"); g_iniTime = iniStamp(); }
        else if (id == 21) volumeMute();
        else if (id == 30) { ShowWindow(h, SW_HIDE); showSettings(); return 0; }
        else if (id == 31) { ShowWindow(h, SW_HIDE); LockWorkStation(); return 0; }
        else if (id == 32) { ShowWindow(h, SW_HIDE); showSession(); return 0; }
        else if (id == 40) sendKeys({ VK_MEDIA_PLAY_PAUSE });
        else if (id == 41) sendKeys({ VK_MEDIA_NEXT_TRACK });
        if (id == 11 || id == 12 || id == 5) { ShowWindow(h, SW_HIDE); return 0; }
        paintQuick(); return 0; }
    }
    return DefWindowProcW(h, m, w, l);
}
static void showQuick(RECT bar, int cx) {
    if (g_qsWnd && IsWindowVisible(g_qsWnd)) { ShowWindow(g_qsWnd, SW_HIDE); return; }
    if (GetTickCount() - g_qsClosedAt < 250) return;
    if (!g_qsWnd) {
        WNDCLASSW wc{}; wc.lpfnWndProc = QuickProc; wc.hInstance = g_inst; wc.lpszClassName = L"WintuxQuick"; wc.hCursor = LoadCursor(nullptr, IDC_ARROW); RegisterClassW(&wc);
        g_qsWnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST, L"WintuxQuick", L"Quick settings", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, g_inst, nullptr);
    }
    int W = S(380), H = S(16) + S(56) + 3 * S(66) + S(6) + S(50) + S(64) + S(16), gap = S(8);
    int x = std::max((int)g_mon.left + gap, std::min((int)(bar.left + cx - W / 2), (int)g_mon.right - W - gap));
    bool below = bar.top < (g_mon.top + g_mon.bottom) / 2;
    int y = below ? bar.bottom + gap : bar.top - H - gap;
    if (T().vbar) { x = bar.right + gap; y = std::max((int)g_mon.top + gap, std::min((int)(bar.top + cx - H / 2), (int)g_mon.bottom - H - gap)); }
    g_qsRc = { x, y, x + W, y + H };
    g_qsOpenT0 = GetTickCount(); g_qsHover = -1; g_qsAnim.clear(); g_qsVolShown = -1;
    paintQuick(); ShowWindow(g_qsWnd, SW_SHOW); forceForeground(g_qsWnd);
    radioDo(0);
    SetTimer(g_qsWnd, 2, 1000, nullptr);       // keep battery / song fresh
}

// ------------------------------------------------------------------ window buttons for ALL apps (no code injection):
// a small Wintux window sits exactly on top of the active window's own minimize/maximize/close buttons, draws your
// style there, and sends the normal Windows commands when clicked.
static HWND g_ovWnd, g_ovTarget; static Surface g_ovS; static RECT g_ovRc; static int g_ovHover = -1; static RectF g_ovBtn[3]; static ARGB g_ovBg; static int g_ovMask = 7;
static bool ovEnabled() { return iniInt(L"btnAllApps", 1) != 0 && btnStyle() != 0; }
static bool ovSkipExe(const wstring& exe) {      // apps that draw their own title bar (their buttons aren't the Windows ones)
    wstring e = lower(fileName(exe));
    for (const wchar_t* s : { L"chrome.exe", L"msedge.exe", L"firefox.exe", L"brave.exe", L"opera.exe", L"vivaldi.exe", L"code.exe", L"discord.exe", L"spotify.exe",
                              L"ms-teams.exe", L"teams.exe", L"slack.exe", L"whatsapp.exe", L"steamwebhelper.exe", L"obsidian.exe", L"notion.exe", L"figma.exe", L"wintux.exe", L"windowsterminal.exe" })
        if (e == s) return true;
    return false;
}
static void paintOverlay() {
    int W = g_ovRc.right - g_ovRc.left, H = g_ovRc.bottom - g_ovRc.top;
    Graphics* g = g_ovS.begin(W, H);
    SolidBrush bg{ Color(g_ovBg | 0xFF000000) }; g->FillRectangle(&bg, 0, 0, W, H);   // covers the Windows buttons
    int st = btnStyle();
    REAL sc = std::min(1.f, std::min(H / (REAL)S(30), (W - S(4)) / std::max(1.f, winBtnsWidth(st, 1.f, g_ovMask))));
    REAL bw = winBtnsWidth(st, sc, g_ovMask);
    int lum = (int)(((g_ovBg >> 16) & 255) * 0.3 + ((g_ovBg >> 8) & 255) * 0.59 + (g_ovBg & 255) * 0.11);
    drawWinBtns(g, W - bw - S(6) * sc, (H - S(28) * sc) / 2, st, false, g_ovHover, g_ovBtn, sc, lum > 150 ? 0xFF1A1A1A : 0xFFFFFFFF, true, g_ovMask);
    delete g;
    g_ovS.present(g_ovWnd, g_ovRc.left, g_ovRc.top);
}
static LRESULT CALLBACK OverlayProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_MOUSEMOVE: {
        TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE, h, 0 }; TrackMouseEvent(&t);
        int hit = -1; for (int b = 0; b < 3; b++) if ((g_ovMask & (1 << b)) && g_ovBtn[b].Contains((REAL)GET_X_LPARAM(l), (REAL)GET_Y_LPARAM(l))) hit = b;
        if (hit != g_ovHover) { g_ovHover = hit; paintOverlay(); }
        return 0; }
    case WM_MOUSELEAVE: g_ovHover = -1; paintOverlay(); return 0;
    case WM_LBUTTONUP: {
        HWND t = g_ovTarget; if (!t || !IsWindow(t)) return 0;
        if (g_ovHover == 0) PostMessageW(t, WM_SYSCOMMAND, SC_MINIMIZE, 0);
        else if (g_ovHover == 1) PostMessageW(t, WM_SYSCOMMAND, IsZoomed(t) ? SC_RESTORE : SC_MAXIMIZE, 0);
        else if (g_ovHover == 2) PostMessageW(t, WM_SYSCOMMAND, SC_CLOSE, 0);
        return 0; }
    case WM_TIMER: {
        HWND fg = GetForegroundWindow(); bool show = false;
        if (ovEnabled() && fg && fg != g_ovWnd && IsWindowVisible(fg) && !IsIconic(fg) && (GetWindowLongW(fg, GWL_STYLE) & WS_CAPTION) == WS_CAPTION) {
            wchar_t cls[64]; GetClassNameW(fg, cls, 64);
            if (wcsncmp(cls, L"Wintux", 6) && !ovSkipExe(exeOf(fg))) {
                RECT wr, cb{}; GetWindowRect(fg, &wr);
                if (SUCCEEDED(DwmGetWindowAttribute(fg, 5 /*DWMWA_CAPTION_BUTTON_BOUNDS*/, &cb, sizeof cb)) && cb.right - cb.left > S(40) && cb.bottom - cb.top > S(16)) {
                    RECT r = { wr.left + cb.left, wr.top + cb.top, wr.left + cb.right, wr.top + cb.bottom };
                    if (IsZoomed(fg)) { RECT eb; if (SUCCEEDED(DwmGetWindowAttribute(fg, DWMWA_EXTENDED_FRAME_BOUNDS, &eb, sizeof eb))) { int dy = eb.top - wr.top; r.top += dy; r.bottom += dy; r.right = std::min(r.right, eb.right); } }
                    LONG wsty = GetWindowLongW(fg, GWL_STYLE);
                    int mask = 4 | ((wsty & WS_MINIMIZEBOX) ? 1 : 0) | ((wsty & WS_MAXIMIZEBOX) ? 2 : 0);   // dialogs often have only close
                    bool moved = fg != g_ovTarget || memcmp(&r, &g_ovRc, sizeof r) || mask != g_ovMask;
                    g_ovMask = mask;
                    if (moved || !IsWindowVisible(h)) {
                        ShowWindow(h, SW_HIDE);   // sample the title bar color next to the buttons
                        HDC sdc = GetDC(nullptr); COLORREF c = GetPixel(sdc, r.left - S(6), r.top + (r.bottom - r.top) / 2); ReleaseDC(nullptr, sdc);
                        g_ovBg = (c == CLR_INVALID) ? 0x202020 : (ARGB)((GetRValue(c) << 16) | (GetGValue(c) << 8) | GetBValue(c));
                        g_ovTarget = fg; g_ovRc = r; paintOverlay();
                    }
                    SetWindowPos(h, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
                    show = true;
                }
            }
        }
        if (!show && IsWindowVisible(h)) { ShowWindow(h, SW_HIDE); g_ovTarget = nullptr; }
        return 0; }
    }
    return DefWindowProcW(h, m, w, l);
}
static void startOverlay() {
    if (!g_ovWnd) {
        WNDCLASSW wc{}; wc.lpfnWndProc = OverlayProc; wc.hInstance = g_inst; wc.lpszClassName = L"WintuxButtons"; wc.hCursor = LoadCursor(nullptr, IDC_ARROW); RegisterClassW(&wc);
        g_ovWnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE, L"WintuxButtons", L"", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, g_inst, nullptr);
    }
    SetTimer(g_ovWnd, 1, 40, nullptr);
}

// ------------------------------------------------------------------ Windows boot logo (the logo before sign-in) via HackBGRT
// Windows has no setting for it; HackBGRT (open source) swaps the firmware logo during boot. Wintux makes the image and guides you.
static bool saveBootBmp(const wstring& path) {
    Bitmap* lb = logoBitmap(); if (!lb) return false;
    Bitmap out(260, 260, PixelFormat24bppRGB);
    { Graphics g(&out); g.Clear(Color(0xFF000000)); g.SetInterpolationMode(InterpolationModeHighQualityBicubic); g.DrawImage(lb, 20, 20, 220, 220); }
    UINT n = 0, sz = 0; GetImageEncodersSize(&n, &sz); if (!sz) return false;
    vector<BYTE> buf(sz); auto* enc = (ImageCodecInfo*)buf.data(); GetImageEncoders(n, sz, enc);
    for (UINT i = 0; i < n; i++) if (wcscmp(enc[i].MimeType, L"image/bmp") == 0) return out.Save(path.c_str(), &enc[i].Clsid, nullptr) == Ok;
    return false;
}
static void bootLogoGuide() {
    wstring bmp = g_dir + L"\\wintux-boot.bmp";
    bool ok = saveBootBmp(bmp);
    int r = MessageBoxW(nullptr,
        L"Windows has no setting for the boot logo (the logo you see before Windows starts). "
        L"The free open-source tool HackBGRT can swap it for the Wintux penguin.\n\n"
        L"Before you start:\n"
        L"\x2022 The PC (or VM) must boot with UEFI. In VMware: VM Settings > Options > Advanced > Firmware type: UEFI.\n"
        L"\x2022 Turn off Secure Boot, or follow HackBGRT's Secure Boot steps.\n"
        L"\x2022 Turn off BitLocker, or have your recovery key ready.\n"
        L"\x2022 Try it in your VM first.\n\n"
        L"Steps:\n"
        L"1. Download HackBGRT (the page opens now) and unzip it.\n"
        L"2. Run setup.exe as administrator and press I (install).\n"
        L"3. When Paint opens the image, open the Wintux logo instead (its folder opens now: wintux-boot.bmp), "
        L"then Save As over Paint's file (24-bit bitmap) and close Paint.\n"
        L"4. Restart. To undo, run setup.exe again and choose remove.\n\n"
        L"The logo is a still picture: Windows' own loading dots still spin under it.\n\n"
        L"Open the HackBGRT download page and the logo folder now?",
        L"Wintux boot logo", MB_YESNO | MB_ICONINFORMATION | MB_TOPMOST);
    if (r != IDYES) return;
    launch(L"https://github.com/Metabolix/HackBGRT/releases");
    if (ok) { wstring a = L"/select,\"" + bmp + L"\""; ShellExecuteW(nullptr, L"open", L"explorer.exe", a.c_str(), nullptr, SW_SHOWNORMAL); }
}
// ------------------------------------------------------------------ Wintux startup screen (shown when Wintux starts with Windows)
// styles: 0 off, 1 spinning dots, 2 progress bar, 3 glow pulse, 4 pixel
static HWND g_spWnd; static Surface g_spS; static DWORD g_spT0; static int g_spStyle; static const DWORD SP_SHOW = 2600, SP_FADE = 450; static bool g_spEnding; static DWORD g_spEndT0;
static void paintSplash() {
    int W = g_mon.right - g_mon.left, H = g_mon.bottom - g_mon.top;
    Graphics* g = g_spS.begin(W, H);
    DWORD t = GetTickCount() - g_spT0; float ts = t / 1000.f; ARGB acc = T().accent | 0xFF000000;
    SolidBrush bg{ Color(g_spStyle == 4 ? 0xFF0D0F1A : 0xFF000000) }; g->FillRectangle(&bg, 0, 0, W, H);
    REAL cx = W / 2.f, cy = H / 2.f - S(30);
    float in = std::min(1.f, t / 700.f), e = 1 - (1 - in) * (1 - in) * (1 - in);
    REAL ls = (REAL)S(150) * (0.82f + 0.18f * e);
    if (g_spStyle == 3 || g_spStyle == 1 || g_spStyle == 2) {      // soft accent glow behind the penguin
        float pulse = g_spStyle == 3 ? 0.55f + 0.45f * sinf(ts * 3.2f) : 0.5f;
        GraphicsPath gp; REAL gr = ls * (1.1f + 0.15f * pulse); gp.AddEllipse(cx - gr, cy - gr, gr * 2, gr * 2);
        PathGradientBrush pg(&gp); pg.SetCenterColor(Color((ARGB)(e * pulse * 110) << 24 | (acc & 0x00FFFFFF))); Color tr(0); int n = 1; pg.SetSurroundColors(&tr, &n); g->FillPath(&pg, &gp);
    }
    if (Bitmap* lb = logoBitmap()) {
        REAL fy = (REAL)(sinf(ts * 2.0f) * S(4)) * e;     // gentle float
        if (g_spStyle == 4) {       // pixel: the penguin builds up from big blocks to sharp
            int px = std::max(6, (int)(64 * std::min(1.f, t / 1400.f)));
            Bitmap small(px, px, PixelFormat32bppPARGB); { Graphics sg(&small); sg.SetInterpolationMode(InterpolationModeHighQualityBilinear); sg.DrawImage(lb, 0, 0, px, px); }
            g->SetInterpolationMode(InterpolationModeNearestNeighbor); g->SetPixelOffsetMode(PixelOffsetModeHalf);
            if (t > 1400) { g->SetInterpolationMode(InterpolationModeHighQualityBicubic); g->DrawImage(lb, cx - ls / 2, cy - ls / 2 + fy, ls, ls); }
            else g->DrawImage(&small, cx - ls / 2, cy - ls / 2 + fy, ls, ls);
            g->SetPixelOffsetMode(PixelOffsetModeDefault);
        } else {
            ColorMatrix cm = { 1,0,0,0,0, 0,1,0,0,0, 0,0,1,0,0, 0,0,0,e,0, 0,0,0,0,1 }; ImageAttributes ia; ia.SetColorMatrix(&cm);
            g->SetInterpolationMode(InterpolationModeHighQualityBicubic);
            g->DrawImage(lb, RectF(cx - ls / 2, cy - ls / 2 + fy, ls, ls), 0, 0, (REAL)lb->GetWidth(), (REAL)lb->GetHeight(), UnitPixel, &ia);
        }
    }
    float te = std::min(1.f, std::max(0.f, (t - 350) / 600.f));
    text(g, L"Wintux", 0, cy + ls / 2 + S(18) + (1 - te) * S(10), (REAL)W, (REAL)S(40), (REAL)S(28), (ARGB)(te * 255) << 24 | 0xFFFFFF, StringAlignmentCenter, FontStyleBold, g_spStyle == 4 ? L"Consolas" : nullptr);
    REAL ly = H - S(120);
    if (g_spStyle == 1) {           // Windows-like orbiting dots, in Wintux colors
        for (int k = 0; k < 5; k++) {
            float ph = fmodf(ts * 0.9f - k * 0.075f, 1.f), a = ph < 0.5f ? ph * 2 : 1.f;   // dots chase each other around the circle
            float ang = (float)(-M_PI / 2 + 2 * M_PI * (a - 0.5f * sinf((float)(2 * M_PI * a)) / (float)(2 * M_PI) * 0.6f));
            REAL r = (REAL)S(16), dx = cx + r * cosf(ang), dy = ly + r * sinf(ang);
            SolidBrush db{ Color(ph < 0.5f ? 0xFFFFFFFF : 0x00FFFFFF) }; g->FillEllipse(&db, dx - S(2.5), dy - S(2.5), (REAL)S(5), (REAL)S(5));
        }
    } else if (g_spStyle == 2) {    // progress bar, like a Mac booting
        REAL bw = (REAL)S(220), bh = (REAL)S(5); float pr = std::min(1.f, t / (float)SP_SHOW); pr = 1 - (1 - pr) * (1 - pr);
        fillRound(g, 0x40FFFFFF, cx - bw / 2, ly, bw, bh, bh / 2); fillRound(g, 0xFFFFFFFF, cx - bw / 2, ly, std::max(bh, bw * pr), bh, bh / 2);
    } else if (g_spStyle == 3) {    // three dots fading in turn, like Ubuntu's boot screen
        for (int k = 0; k < 3; k++) { float a = 0.25f + 0.75f * std::max(0.f, sinf(ts * 4.f - k * 0.9f));
            SolidBrush db{ Color((ARGB)(a * 255) << 24 | (acc & 0x00FFFFFF)) }; g->FillEllipse(&db, cx - S(22) + k * S(18), ly, (REAL)S(8), (REAL)S(8)); }
    } else if (g_spStyle == 4) {    // blocky loading bar
        int segs = 12, on = std::min(segs, (int)(t / (float)SP_SHOW * segs) + 1); REAL sw = (REAL)S(14), gp = (REAL)S(4), bx = cx - (segs * sw + (segs - 1) * gp) / 2;
        for (int k = 0; k < segs; k++) { SolidBrush sb{ Color(k < on ? acc : 0x30FFFFFF) }; g->FillRectangle(&sb, bx + k * (sw + gp), ly, sw, (REAL)S(10)); }
    }
    delete g;
    BYTE alpha = 255;
    if (g_spEnding) { float f = std::min(1.f, (GetTickCount() - g_spEndT0) / (float)SP_FADE); alpha = (BYTE)(255 * (1 - f * f)); }
    g_spS.present(g_spWnd, g_mon.left, g_mon.top, alpha);
}
static LRESULT CALLBACK SplashProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_TIMER: {
        DWORD t = GetTickCount() - g_spT0;
        if (!g_spEnding && t > SP_SHOW) { g_spEnding = true; g_spEndT0 = GetTickCount(); }
        if (g_spEnding && GetTickCount() - g_spEndT0 > SP_FADE) { KillTimer(h, 1); ShowWindow(h, SW_HIDE); g_spS.free_(); g_spS.w = g_spS.h = 0; return 0; }
        paintSplash(); return 0; }
    case WM_LBUTTONDOWN: case WM_KEYDOWN: if (!g_spEnding) { g_spEnding = true; g_spEndT0 = GetTickCount(); } return 0;   // click or key skips it
    }
    return DefWindowProcW(h, m, w, l);
}
static void showSplash(int style) {
    if (style <= 0) return;
    if (!g_spWnd) {
        WNDCLASSW wc{}; wc.lpfnWndProc = SplashProc; wc.hInstance = g_inst; wc.lpszClassName = L"WintuxSplash"; wc.hCursor = LoadCursor(nullptr, IDC_ARROW); RegisterClassW(&wc);
        g_spWnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST, L"WintuxSplash", L"Wintux", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, g_inst, nullptr);
    }
    g_spStyle = style; g_spT0 = GetTickCount(); g_spEnding = false;
    paintSplash(); ShowWindow(g_spWnd, SW_SHOW); SetForegroundWindow(g_spWnd);
    SetTimer(g_spWnd, 1, 15, nullptr);
}
// GlassDesk opens its menu behind other windows (Windows' focus rules); bring it to the front, or explain if it never shows
static BOOL CALLBACK gdSnapEnum(HWND hw, LPARAM) {
    if (lower(fileName(exeOf(hw))).find(L"glassdesk") != wstring::npos && IsWindowVisible(hw)) g_gdBefore.push_back(hw);
    return TRUE;
}
static void gdSnapshot() { g_gdBefore.clear(); EnumWindows(gdSnapEnum, 0); }
static BOOL CALLBACK gdEnum(HWND hw, LPARAM lp) {
    if (!IsWindowVisible(hw) || IsIconic(hw)) return TRUE;
    if (std::find(g_gdBefore.begin(), g_gdBefore.end(), hw) != g_gdBefore.end()) return TRUE;   // was already there (fences)
    wstring e = lower(fileName(exeOf(hw))); if (e.find(L"glassdesk") == wstring::npos) return TRUE;
    wchar_t t[128]; GetWindowTextW(hw, t, 128); if (!t[0]) return TRUE;
    RECT r; GetWindowRect(hw, &r); int a = (r.right - r.left) * (r.bottom - r.top);
    auto* p = (std::pair<HWND, int>*)lp; if (a > p->second && a < (g_mon.right - g_mon.left) * (g_mon.bottom - g_mon.top) * 9 / 10) { p->first = hw; p->second = a; }
    return TRUE;
}
static HWND findGlassDeskWindow() { std::pair<HWND, int> best(nullptr, 0); EnumWindows(gdEnum, (LPARAM)&best); return best.first; }

// ------------------------------------------------------------------ GlassDesk showcase: shown from Widgets when GlassDesk isn't installed
// Real GlassDesk screenshots (resources 11-16) in a Ken Burns slideshow, floating color orbs over a blurred backdrop,
// live mini widgets, features that slide in, and a shimmering download button.
static HWND g_gsWnd; static Surface g_gsS; static RECT g_gsRc; static DWORD g_gsT0, g_gsSlideT0, g_gsCloseT0; static int g_gsSlide, g_gsPrev = -1, g_gsHover = -1; static bool g_gsClosing;
struct GsHit { RectF rc; int id; };     // 1 close, 2 download, 3 website, 4 not now, 10+n dot / feature, 20 slideshow
static vector<GsHit> g_gsHits; static std::map<int, float> g_gsAnim;
static const wchar_t* GS_CAP[] = { L"Liquid glass widgets on your desktop", L"Icons sort themselves into glass fences", L"Weather that matches the sky",
                                   L"Now playing, with real controls", L"Find anything on your desktop: Ctrl+Alt+F", L"Tidy the whole desktop in one click" };
static const int GS_N = 6;
static Bitmap* gsShot(int i) {
    static Bitmap* shots[GS_N] = {}; static bool tried[GS_N] = {};
    if (i < 0 || i >= GS_N) return nullptr;
    if (tried[i]) return shots[i]; tried[i] = true;
    HRSRC r = FindResourceW(g_inst, MAKEINTRESOURCEW(11 + i), MAKEINTRESOURCEW(10)); if (!r) return nullptr;
    DWORD n = SizeofResource(g_inst, r); const void* data = LockResource(LoadResource(g_inst, r)); if (!data || !n) return nullptr;
    HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, n); if (!hg) return nullptr; memcpy(GlobalLock(hg), data, n); GlobalUnlock(hg);
    IStream* st = nullptr;
    if (SUCCEEDED(CreateStreamOnHGlobal(hg, TRUE, &st))) { Bitmap src(st);
        if (src.GetLastStatus() == Ok) { shots[i] = new Bitmap(src.GetWidth(), src.GetHeight(), PixelFormat32bppPARGB); Graphics gg(shots[i]); gg.DrawImage(&src, 0, 0, src.GetWidth(), src.GetHeight()); }
        st->Release(); } else GlobalFree(hg);
    return shots[i];
}
static float gsA(int key, float target, float sp = 0.2f) { float& v = g_gsAnim[key]; v += (target - v) * sp; if (fabsf(target - v) < 0.005f) v = target; return v; }
static float ease3(float t) { t = std::max(0.f, std::min(1.f, t)); return 1 - (1 - t) * (1 - t) * (1 - t); }
static float easeBack(float t) { t = std::max(0.f, std::min(1.f, t)); float c = 1.6f; return 1 + (c + 1) * powf(t - 1, 3) + c * powf(t - 1, 2); }
static void drawShot(Graphics* g, Bitmap* b, RectF r, float zoom, float panX, float alpha) {
    if (!b) return;
    REAL sw = b->GetWidth() / zoom, sh = b->GetHeight() / zoom, sx = (b->GetWidth() - sw) * (0.5f + panX * 0.5f), sy = (b->GetHeight() - sh) * 0.5f;
    ColorMatrix cm = { 1,0,0,0,0, 0,1,0,0,0, 0,0,1,0,0, 0,0,0,alpha,0, 0,0,0,0,1 }; ImageAttributes ia; ia.SetColorMatrix(&cm);
    g->DrawImage(b, r, sx, sy, sw, sh, UnitPixel, alpha < 1 ? &ia : nullptr);
}
static void paintShowcase() {
    int W = g_gsRc.right - g_gsRc.left, H = g_gsRc.bottom - g_gsRc.top;
    Graphics* g = g_gsS.begin(W, H); g_gsHits.clear();
    g->SetInterpolationMode(InterpolationModeHighQualityBilinear);
    DWORD now = GetTickCount(); float t = (now - g_gsT0) / 1000.f;
    auto at = [&](float delay, float dur = 0.55f) { return ease3((t - delay) / dur); };     // staggered entrance
    const ARGB P = 0xFF8B5CF6, B = 0xFF3B82F6, K = 0xFFEC4899;       // GlassDesk colors: purple, blue, pink
    REAL R = (REAL)S(22);
    GraphicsPath win; roundRect(win, 0.5f, 0.5f, W - 1.f, H - 1.f, R);
    // see-through glass: dark tint over the blurred desktop, then slow floating color orbs
    { SolidBrush bg{ Color(0xB0101018) }; g->FillPath(&bg, &win); }
    g->SetClip(&win);
    struct Orb { ARGB c; float x, y, r, sx, sy, ph; } orbs[] = { { P, .18f, .25f, .42f, .07f, .05f, 0 }, { B, .82f, .30f, .38f, .06f, .08f, 2 }, { K, .65f, .92f, .40f, .08f, .05f, 4 }, { P, .35f, .95f, .30f, .05f, .07f, 1 } };
    for (auto& o : orbs) {
        REAL cx = W * (o.x + o.sx * sinf(t * 0.35f + o.ph)), cy = H * (o.y + o.sy * cosf(t * 0.3f + o.ph)), r = W * o.r;
        GraphicsPath gp; gp.AddEllipse(cx - r, cy - r, r * 2, r * 2); PathGradientBrush pg(&gp);
        pg.SetCenterColor(Color((o.c & 0x00FFFFFF) | 0x50000000)); Color tr(0); int one = 1; pg.SetSurroundColors(&tr, &one); g->FillPath(&pg, &gp);
    }
    // fine noise-free sheen across the top
    { LinearGradientBrush sh(PointF(0, 0), PointF(0, (REAL)S(120)), Color(0x22FFFFFF), Color(0x00FFFFFF)); g->FillRectangle(&sh, 0, 0, W, S(120)); }
    g->ResetClip();
    Pen rim(Color(0x50FFFFFF), 1.2f); g->DrawPath(&rim, &win);
    REAL pad = (REAL)S(26);
    // ---- header: floating logo with glow, title, tagline
    float hA = at(0.05f); REAL fl = sinf(t * 1.8f) * S(3);
    if (Bitmap* lg = glassDeskLogo()) {
        REAL ls = (REAL)S(58) * (0.7f + 0.3f * easeBack((t - 0.05f) / 0.6f));
        GraphicsPath gg; REAL gr = ls * 0.95f; gg.AddEllipse(pad + S(29) - gr, pad + S(29) - gr + fl, gr * 2, gr * 2);
        PathGradientBrush pg(&gg); pg.SetCenterColor(Color((ARGB)(0x70 * hA) << 24 | (P & 0xFFFFFF))); Color tr(0); int one = 1; pg.SetSurroundColors(&tr, &one); g->FillPath(&pg, &gg);
        ColorMatrix cm = { 1,0,0,0,0, 0,1,0,0,0, 0,0,1,0,0, 0,0,0,hA,0, 0,0,0,0,1 }; ImageAttributes ia; ia.SetColorMatrix(&cm);
        g->SetInterpolationMode(InterpolationModeHighQualityBicubic);
        g->DrawImage(lg, RectF(pad + S(29) - ls / 2, pad + S(29) - ls / 2 + fl, ls, ls), 0, 0, (REAL)lg->GetWidth(), (REAL)lg->GetHeight(), UnitPixel, &ia);
        g->SetInterpolationMode(InterpolationModeHighQualityBilinear);
    }
    float tA = at(0.15f);
    text(g, L"GlassDesk", pad + S(72), pad + S(2) + (1 - tA) * S(10), (REAL)S(300), (REAL)S(34), (REAL)S(26), (ARGB)(tA * 255) << 24 | 0xFFFFFF, StringAlignmentNear, FontStyleBold);
    float sA = at(0.25f);
    text(g, L"Widgets for Wintux \x2022 Free and open source \x2022 Windows, Linux, Android", pad + S(72), pad + S(36) + (1 - sA) * S(8), (REAL)S(520), (REAL)S(20), (REAL)S(12), (ARGB)(sA * 0xBB) << 24 | 0xFFFFFF);
    // close
    { RectF cr((REAL)W - S(48), (REAL)S(16), (REAL)S(32), (REAL)S(32)); float a = gsA(1001, g_gsHover == 1 ? 1.f : 0.f);
      SolidBrush cb{ Color(lerpC(0x22FFFFFF, 0xFFE5484D, a)) }; g->FillEllipse(&cb, cr); text(g, L"\x2715", cr.X, cr.Y, cr.Width, cr.Height, (REAL)S(12), 0xFFFFFFFF, StringAlignmentCenter);
      g_gsHits.push_back({ cr, 1 }); }
    // ---- slideshow of real screenshots (crossfade + slow zoom/pan)
    RectF ss(pad, (REAL)S(100), (REAL)S(600), (REAL)S(338));
    float ssA = at(0.2f, 0.7f);
    RectF sr(ss.X, ss.Y + (1 - ssA) * S(30), ss.Width, ss.Height);
    if (now - g_gsSlideT0 > 4200 && g_gsHover != 20) { g_gsPrev = g_gsSlide; g_gsSlide = (g_gsSlide + 1) % GS_N; g_gsSlideT0 = now; }
    float st = (now - g_gsSlideT0) / 1000.f, fade = ease3(st / 0.9f);
    { GraphicsPath sp; roundRect(sp, sr.X, sr.Y, sr.Width, sr.Height, (REAL)S(16));
      SolidBrush sh{ Color((ARGB)(0x60 * ssA) << 24) }; GraphicsPath sh2; roundRect(sh2, sr.X + S(4), sr.Y + S(10), sr.Width, sr.Height, (REAL)S(16)); g->FillPath(&sh, &sh2);
      g->SetClip(&sp);
      if (g_gsPrev >= 0 && fade < 1) drawShot(g, gsShot(g_gsPrev), sr, 1.07f, -0.3f, ssA);
      drawShot(g, gsShot(g_gsSlide), sr, 1.0f + 0.07f * std::min(1.f, st / 4.2f), (g_gsSlide % 2 ? 0.4f : -0.4f) * std::min(1.f, st / 4.2f), fade * ssA);
      // caption pill slides in
      float ca = ease3((st - 0.35f) / 0.5f);
      wstring cap = GS_CAP[g_gsSlide]; REAL cw = cap.size() * (REAL)S(7.4) + S(30);
      fillRound(g, (ARGB)(0xB0 * ca) << 24 | 0x0E0E14, sr.X + S(14) - (1 - ca) * S(20), sr.Y + sr.Height - S(48), cw, (REAL)S(34), (REAL)S(17));
      text(g, cap, sr.X + S(14) - (1 - ca) * S(20), sr.Y + sr.Height - S(48), cw, (REAL)S(34), (REAL)S(12.5), (ARGB)(ca * 255) << 24 | 0xFFFFFF, StringAlignmentCenter, FontStyleBold);
      // progress line for this slide
      fillRound(g, 0x30FFFFFF, sr.X, sr.Y + sr.Height - S(3), sr.Width, (REAL)S(3), 0); fillRound(g, 0xCCFFFFFF, sr.X, sr.Y + sr.Height - S(3), sr.Width * std::min(1.f, st / 4.2f), (REAL)S(3), 0);
      g->ResetClip();
      Pen sp2(Color((ARGB)(0x40 * ssA) << 24 | 0xFFFFFF), 1.f); g->DrawPath(&sp2, &sp); }
    g_gsHits.push_back({ sr, 20 });
    // dots
    for (int i = 0; i < GS_N; i++) {
        float on = gsA(2000 + i, i == g_gsSlide ? 1.f : 0.f, 0.18f); REAL dw = S(8) + on * S(16);
        REAL dx = ss.X + ss.Width / 2 - (GS_N * S(14) + S(16)) / 2 + i * S(14) + (i > g_gsSlide ? S(16) : 0) - (i == g_gsSlide ? 0 : 0);
        fillRound(g, lerpC(0x55FFFFFF, 0xFFFFFFFF, on), dx, ss.Y + ss.Height + S(14), dw, (REAL)S(8), (REAL)S(4));
        g_gsHits.push_back({ RectF(dx - S(3), ss.Y + ss.Height + S(8), dw + S(6), (REAL)S(20)), 10 + i });
    }
    // ---- features (right column), staggered; the one matching the slide glows
    struct Feat { wchar_t gl; const wchar_t* t; const wchar_t* d; int slide; ARGB c; } feats[] = {
        { 0xE8A9, L"Glass fences", L"Your icons sort themselves into boxes", 1, P },
        { 0xECA5, L"Live widgets", L"Clock, weather, music, calendar, system", 0, B },
        { 0xE721, L"Desktop search", L"Find any file in a blink", 4, K },
        { 0xE945, L"Almost no CPU", L"Sleeps when nothing changes", 5, 0xFF22C55E } };
    REAL fx = ss.X + ss.Width + S(22), fw = (REAL)W - fx - pad;
    for (int i = 0; i < 4; i++) {
        auto& f = feats[i]; float a = at(0.35f + i * 0.09f, 0.6f);
        bool cur = f.slide == g_gsSlide, hv = g_gsHover == 30 + i; float gl = gsA(3000 + i, cur ? 1.f : 0.f, 0.12f), hvA = gsA(3100 + i, hv ? 1.f : 0.f);
        RectF fr(fx + (1 - a) * S(60), ss.Y + i * S(86) - hvA * S(2), fw, (REAL)S(76));
        fillRound(g, (ARGB)(a * (0x16 + gl * 0x18 + hvA * 0x10)) << 24 | 0xFFFFFF, fr.X, fr.Y, fr.Width, fr.Height, (REAL)S(16));
        if (gl > 0.01f) { GraphicsPath bp; roundRect(bp, fr.X, fr.Y, fr.Width, fr.Height, (REAL)S(16)); Pen bpen(Color((ARGB)(gl * a * 0xC0) << 24 | (f.c & 0xFFFFFF)), 1.6f); g->DrawPath(&bpen, &bp); }
        RectF ic(fr.X + S(14), fr.Y + S(16), (REAL)S(44), (REAL)S(44));
        { LinearGradientBrush ib(PointF(ic.X, ic.Y), PointF(ic.X + ic.Width, ic.Y + ic.Height), Color((ARGB)(a * 255) << 24 | (f.c & 0xFFFFFF)), Color((ARGB)(a * 0x90) << 24 | (f.c & 0xFFFFFF)));
          GraphicsPath ip; roundRect(ip, ic.X, ic.Y, ic.Width, ic.Height, (REAL)S(12)); g->FillPath(&ib, &ip); }
        glyph(g, f.gl, ic.X, ic.Y, ic.Width, ic.Height, (REAL)S(17), (ARGB)(a * 255) << 24 | 0xFFFFFF);
        text(g, f.t, ic.X + S(56), fr.Y + S(15), fr.Width - S(80), (REAL)S(22), (REAL)S(14), (ARGB)(a * 255) << 24 | 0xFFFFFF, StringAlignmentNear, FontStyleBold);
        text(g, f.d, ic.X + S(56), fr.Y + S(38), fr.Width - S(80), (REAL)S(20), (REAL)S(11.5), (ARGB)(a * 0xAA) << 24 | 0xFFFFFF);
        g_gsHits.push_back({ fr, 30 + i });
    }
    // ---- live mini widgets (real clock, real CPU, music bars) bobbing gently
    REAL wy = ss.Y + ss.Height + S(44), ww = (REAL)S(186), wh = (REAL)S(104);
    for (int i = 0; i < 3; i++) {
        float a = at(0.6f + i * 0.1f, 0.6f); REAL bob = sinf(t * 1.6f + i * 1.3f) * S(3);
        RectF wr(pad + i * (ww + S(21)), wy + (1 - a) * S(30) + bob, ww, wh);
        fillRound(g, (ARGB)(a * 0x1E) << 24 | 0xFFFFFF, wr.X, wr.Y, wr.Width, wr.Height, (REAL)S(18));
        { GraphicsPath wp; roundRect(wp, wr.X, wr.Y, wr.Width, wr.Height, (REAL)S(18)); Pen wpn(Color((ARGB)(a * 0x40) << 24 | 0xFFFFFF), 1.f); g->DrawPath(&wpn, &wp); }
        ARGB tc = (ARGB)(a * 255) << 24 | 0xFFFFFF, dc = (ARGB)(a * 0xAA) << 24 | 0xFFFFFF;
        if (i == 0) { SYSTEMTIME s2; GetLocalTime(&s2); wchar_t tb[16], db[40]; swprintf(tb, 16, L"%02d:%02d", s2.wHour, s2.wMinute);
            GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, 0, &s2, L"dddd, d MMM", db, 40, nullptr);
            text(g, s2.wHour < 12 ? L"Good morning" : s2.wHour < 18 ? L"Good afternoon" : L"Good evening", wr.X + S(16), wr.Y + S(10), wr.Width, (REAL)S(18), (REAL)S(11), dc);
            text(g, tb, wr.X + S(14), wr.Y + S(26), wr.Width, (REAL)S(46), (REAL)S(36), tc, StringAlignmentNear, FontStyleRegular);
            text(g, db, wr.X + S(16), wr.Y + S(74), wr.Width, (REAL)S(18), (REAL)S(11), tc, StringAlignmentNear, FontStyleBold); }
        else if (i == 1) { static float shown = 0; shown += ((float)g_cpu / 100.f - shown) * 0.05f;
            REAL rr = (REAL)S(30); RectF ring(wr.X + S(20), wr.Y + (wh - rr * 2) / 2, rr * 2, rr * 2);
            Pen tr2(Color((ARGB)(a * 0x30) << 24 | 0xFFFFFF), (REAL)S(7)); g->DrawEllipse(&tr2, ring);
            Pen ar(Color((ARGB)(a * 255) << 24 | (P & 0xFFFFFF)), (REAL)S(7)); ar.SetStartCap(LineCapRound); ar.SetEndCap(LineCapRound);
            g->DrawArc(&ar, ring, -90, std::max(4.f, 360 * std::min(1.f, shown)));
            text(g, std::to_wstring((int)(shown * 100 + 0.5f)) + L"%", ring.X, ring.Y, ring.Width, ring.Height, (REAL)S(13), tc, StringAlignmentCenter, FontStyleBold);
            text(g, L"CPU", ring.X + ring.Width + S(14), wr.Y + S(30), (REAL)S(80), (REAL)S(20), (REAL)S(13), tc, StringAlignmentNear, FontStyleBold);
            text(g, L"live from\nyour PC", ring.X + ring.Width + S(14), wr.Y + S(50), (REAL)S(80), (REAL)S(34), (REAL)S(11), dc); }
        else { REAL cs = (REAL)S(52); RectF cr(wr.X + S(16), wr.Y + S(14), cs, cs);
            { LinearGradientBrush cb(PointF(cr.X, cr.Y), PointF(cr.X + cs, cr.Y + cs), Color((ARGB)(a * 255) << 24 | (K & 0xFFFFFF)), Color((ARGB)(a * 255) << 24 | (P & 0xFFFFFF)));
              GraphicsPath cp; roundRect(cp, cr.X, cr.Y, cs, cs, (REAL)S(12)); g->FillPath(&cb, &cp); }
            glyph(g, 0xE8D6, cr.X, cr.Y, cs, cs, (REAL)S(18), tc);
            text(g, L"Now playing", cr.X + cs + S(10), wr.Y + S(16), (REAL)S(110), (REAL)S(18), (REAL)S(10.5), dc);
            text(g, L"Neon Avenue", cr.X + cs + S(10), wr.Y + S(32), (REAL)S(110), (REAL)S(20), (REAL)S(13), tc, StringAlignmentNear, FontStyleBold);
            for (int k = 0; k < 16; k++) { REAL bh = (REAL)S(3) + (REAL)(S(14) * (0.5f + 0.5f * sinf(t * 6.f + k * 0.7f) * sinf(t * 2.3f + k))) ;
                fillRound(g, (ARGB)(a * 0xDD) << 24 | 0xFFFFFF, wr.X + S(16) + k * S(10), wr.Y + wh - S(12) - bh, (REAL)S(6), bh, (REAL)S(3)); } }
    }
    // ---- download (shimmer + glow), website, not now
    REAL bx = fx, bw = fw;
    float dA = at(0.85f, 0.7f), dh = gsA(4001, g_gsHover == 2 ? 1.f : 0.f);
    RectF db(bx, wy + S(6) + (1 - dA) * S(24) - dh * S(2), bw, (REAL)S(54));
    { float pulse = 0.5f + 0.5f * sinf(t * 2.4f);
      GraphicsPath gp; gp.AddEllipse(db.X - S(10), db.Y - S(14), db.Width + S(20), db.Height + S(28)); PathGradientBrush pg(&gp);
      pg.SetCenterColor(Color((ARGB)(dA * (0x38 + 0x30 * pulse + 0x30 * dh)) << 24 | (P & 0xFFFFFF))); Color tr(0); int one = 1; pg.SetSurroundColors(&tr, &one); g->FillPath(&pg, &gp); }
    GraphicsPath dp; roundRect(dp, db.X, db.Y, db.Width, db.Height, db.Height / 2);
    { LinearGradientBrush lb(PointF(db.X, 0), PointF(db.X + db.Width, 0), Color((ARGB)(dA * 255) << 24 | (P & 0xFFFFFF)), Color((ARGB)(dA * 255) << 24 | (B & 0xFFFFFF))); g->FillPath(&lb, &dp); }
    g->SetClip(&dp);
    { float sweep = fmodf(t, 2.8f) / 1.1f;          // shimmer band sweeping across every few seconds
      if (sweep < 1) { REAL sx = db.X - S(80) + (db.Width + S(160)) * sweep;
          LinearGradientBrush sh(PointF(sx - S(50), 0), PointF(sx + S(50), 0), Color(0x00FFFFFF), Color(0x00FFFFFF));
          Color cs[3] = { Color(0x00FFFFFF), Color((ARGB)(dA * 0x70) << 24 | 0xFFFFFF), Color(0x00FFFFFF) }; REAL ps[3] = { 0, 0.5f, 1 }; sh.SetInterpolationColors(cs, ps, 3);
          g->FillRectangle(&sh, sx - S(50), db.Y, (REAL)S(100), db.Height); } }
    if (dh > 0) { SolidBrush hb{ Color((ARGB)(dh * 0x26) << 24 | 0xFFFFFF) }; g->FillRectangle(&hb, db); }
    g->ResetClip();
    text(g, L"\x2193  Download GlassDesk \x2014 free", db.X, db.Y, db.Width, db.Height, (REAL)S(15), (ARGB)(dA * 255) << 24 | 0xFFFFFF, StringAlignmentCenter, FontStyleBold);
    g_gsHits.push_back({ db, 2 });
    RectF w1(bx, db.Y + db.Height + S(12), bw / 2 - S(5), (REAL)S(38)), w2(bx + bw / 2 + S(5), w1.Y, bw / 2 - S(5), (REAL)S(38));
    for (int k = 0; k < 2; k++) { RectF r2 = k ? w2 : w1; float h2 = gsA(4100 + k, g_gsHover == 3 + k ? 1.f : 0.f);
        fillRound(g, (ARGB)(dA * (0x1C + h2 * 0x22)) << 24 | 0xFFFFFF, r2.X, r2.Y - h2 * S(1), r2.Width, r2.Height, r2.Height / 2);
        text(g, k ? L"Not now" : L"Visit website", r2.X, r2.Y - h2 * S(1), r2.Width, r2.Height, (REAL)S(12.5), (ARGB)(dA * 255) << 24 | 0xFFFFFF, StringAlignmentCenter);
        g_gsHits.push_back({ r2, 3 + k }); }
    delete g;
    // open: rise + fade with a little overshoot; close: sink + fade
    float oa = ease3(t / 0.45f), oy = (1 - easeBack(t / 0.6f)) * S(30);
    if (g_gsClosing) { float c = std::min(1.f, (now - g_gsCloseT0) / 220.f); oa *= 1 - c; oy += c * S(16);
        if (c >= 1) { KillTimer(g_gsWnd, 1); ShowWindow(g_gsWnd, SW_HIDE); g_gsClosing = false; return; } }
    g_gsS.present(g_gsWnd, g_gsRc.left, g_gsRc.top + (int)oy, (BYTE)(255 * std::max(0.f, std::min(1.f, oa))));
}
static void closeShowcase() { if (g_gsWnd && IsWindowVisible(g_gsWnd) && !g_gsClosing) { g_gsClosing = true; g_gsCloseT0 = GetTickCount(); } }
static LRESULT CALLBACK ShowcaseProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_TIMER: paintShowcase(); return 0;
    case WM_KEYDOWN: if (w == VK_ESCAPE) closeShowcase(); else if (w == VK_RIGHT || w == VK_LEFT) { g_gsPrev = g_gsSlide; g_gsSlide = (g_gsSlide + (w == VK_RIGHT ? 1 : GS_N - 1)) % GS_N; g_gsSlideT0 = GetTickCount(); } return 0;
    case WM_MOUSEMOVE: {
        TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE, h, 0 }; TrackMouseEvent(&t);
        int hit = -1; for (auto& q : g_gsHits) if (q.rc.Contains((REAL)GET_X_LPARAM(l), (REAL)GET_Y_LPARAM(l))) hit = q.id;
        g_gsHover = hit; SetCursor(LoadCursor(nullptr, hit > 0 ? IDC_HAND : IDC_ARROW)); return 0; }
    case WM_MOUSELEAVE: g_gsHover = -1; return 0;
    case WM_LBUTTONDOWN: { int y = GET_Y_LPARAM(l); bool onHit = false; for (auto& q : g_gsHits) if (q.rc.Contains((REAL)GET_X_LPARAM(l), (REAL)y)) onHit = true;
        if (!onHit) { ReleaseCapture(); SendMessageW(h, WM_NCLBUTTONDOWN, HTCAPTION, 0); } return 0; }
    case WM_MOVE: { RECT r; GetWindowRect(h, &r); if (GetTickCount() - g_gsT0 > 700) { int W = g_gsRc.right - g_gsRc.left, H = g_gsRc.bottom - g_gsRc.top; g_gsRc = { r.left, r.top, r.left + W, r.top + H }; } return 0; }
    case WM_LBUTTONUP: {
        int id = g_gsHover;
        if (id == 1 || id == 4) closeShowcase();
        else if (id == 2) { launch(L"https://github.com/Stapc-svg/GlassDesk/releases"); closeShowcase(); }
        else if (id == 3) launch(L"https://glassdesk.freedev.app");
        else if (id >= 10 && id < 10 + GS_N && id - 10 != g_gsSlide) { g_gsPrev = g_gsSlide; g_gsSlide = id - 10; g_gsSlideT0 = GetTickCount(); }
        else if (id >= 30 && id < 34) { const int map[] = { 1, 0, 4, 5 }; if (map[id - 30] != g_gsSlide) { g_gsPrev = g_gsSlide; g_gsSlide = map[id - 30]; g_gsSlideT0 = GetTickCount(); } }
        else if (id == 20) { g_gsPrev = g_gsSlide; g_gsSlide = (g_gsSlide + 1) % GS_N; g_gsSlideT0 = GetTickCount(); }
        return 0; }
    }
    return DefWindowProcW(h, m, w, l);
}
static void showGlassDeskShowcase() {
    if (!g_gsWnd) {
        WNDCLASSW wc{}; wc.lpfnWndProc = ShowcaseProc; wc.hInstance = g_inst; wc.lpszClassName = L"WintuxGlassDesk"; wc.hCursor = LoadCursor(nullptr, IDC_ARROW); RegisterClassW(&wc);
        g_gsWnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST, L"WintuxGlassDesk", L"GlassDesk", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, g_inst, nullptr);
    }
    int W = S(1000), H = S(616);
    int x = g_mon.left + ((g_mon.right - g_mon.left) - W) / 2, y = g_mon.top + ((g_mon.bottom - g_mon.top) - H) / 2;
    g_gsRc = { x, y, x + W, y + H };
    g_gsT0 = g_gsSlideT0 = GetTickCount(); g_gsSlide = 0; g_gsPrev = -1; g_gsHover = -1; g_gsClosing = false; g_gsAnim.clear();
    SetWindowPos(g_gsWnd, HWND_TOPMOST, x, y, W, H, SWP_NOACTIVATE);
    setBlurBehind(g_gsWnd, true);           // the desktop shows through, blurred
    { DWORD round = 2; DwmSetWindowAttribute(g_gsWnd, 33, &round, sizeof round); }
    paintShowcase(); ShowWindow(g_gsWnd, SW_SHOW); forceForeground(g_gsWnd);
    SetTimer(g_gsWnd, 1, 15, nullptr);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR cmdLine, int) {
    g_inst = inst;
    {   wstring cl = cmdLine ? cmdLine : L"";
        size_t gpos = cl.find(L"--guard ");
        if (gpos != wstring::npos) return runGuard((DWORD)_wtoi(cl.c_str() + gpos + 8));
        if (cl.find(L"--restore") != wstring::npos) {
            CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); initPaths(); restoreTaskbarFromIni(); return 0; }
    }
    bool wantSettings = cmdLine && wcsstr(cmdLine, L"--settings");
    HANDLE single = CreateMutexW(nullptr, TRUE, L"Wintux.Single");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {      // already running: ask it to open Settings
        if (HWND r = FindWindowW(L"WintuxRoot", nullptr)) { AllowSetForegroundWindow(ASFW_ANY); PostMessageW(r, WM_APP + 20, 0, 0); }
        CloseHandle(single); return 0; }

    using SetCtx = BOOL(WINAPI*)(HANDLE);
    if (auto f = (SetCtx)GetProcAddress(GetModuleHandleW(L"user32"), "SetProcessDpiAwarenessContext")) f((HANDLE)-4);
    else SetProcessDPIAware();
    using GetDpi = UINT(WINAPI*)();
    if (auto f = (GetDpi)GetProcAddress(GetModuleHandleW(L"user32"), "GetDpiForSystem")) g_dpi = f();

    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    GdiplusStartupInput gsi; GdiplusStartup(&g_gdipToken, &gsi, nullptr);
    {   // Segoe Fluent Icons on Windows 11, MDL2 Assets on Windows 10
        FontFamily ff(g_iconFont.c_str()); if (!ff.IsAvailable()) g_iconFont = L"Segoe MDL2 Assets";
    }

    initPaths();
    loadConfig();
    SetUnhandledExceptionFilter(crashFilter);
    startGuard();
    loadPins();
    if (g_cfg.palette == PAL_MATERIAL) materialFromWallpaper();
    if (g_cfg.tint == 1) wallTintFromWallpaper();

    WM_TASKBARCREATED = RegisterWindowMessageW(L"TaskbarCreated");
    WNDCLASSW wc{}; wc.lpfnWndProc = RootProc; wc.hInstance = inst; wc.lpszClassName = L"WintuxRoot"; RegisterClassW(&wc);
    g_root = CreateWindowExW(0, L"WintuxRoot", L"Wintux", WS_OVERLAPPED, 0, 0, 0, 0, nullptr, nullptr, inst, nullptr);
    RegisterHotKey(g_root, HOTKEY_QUIT, MOD_CONTROL | MOD_ALT | MOD_SHIFT | MOD_NOREPEAT, VK_F12);
    RegisterHotKey(g_root, 2, MOD_CONTROL | MOD_ALT | MOD_SHIFT | MOD_NOREPEAT, VK_F11);   // emergency exit, same clean restore

    buildShell();
    loadApps();
    startIndex();
    SetTimer(g_root, 1, 700, nullptr);
    SetTimer(g_root, 3, 70, nullptr);       // music visualizer + music dock styles
    if (g_cfg.liveWall) startLiveWallpaper();
    if (iniInt(L"tiling", 0)) { g_tiling = true; g_wins = listWindows(); retile(true); }
    g_kbHook = SetWindowsHookExW(WH_KEYBOARD_LL, KbProc, inst, 0);
    if (iniGet(L"welcomed", L"").empty()) { iniSet(L"welcomed", L"1"); g_iniTime = iniStamp(); notify(L"Welcome to Wintux", L"Tap the Win key for your apps. Right-click the panel to customize."); showCenter(0); }

    {   wstring as = iniGet(L"autostart", L"");          // only if you turned it on (keeps the path fresh if the exe moved)
        if (as == L"1") setAutostart(true);
        else if (as.empty() && isAutostart()) iniSet(L"autostart", L"1"); }
    makeSettingsShortcut();
    startOverlay();
    if (wantSettings) showSettings();
    if (cmdLine && wcsstr(cmdLine, L"--startup")) showSplash(iniInt(L"splashStyle", 1));
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (msg.message == WM_LAUNCHER) { showLauncher(); continue; }   // Win tap or Alt+Space
        if (msg.message == WM_RUNBIND) { runBinding(msg.wParam); continue; }
        TranslateMessage(&msg); DispatchMessageW(&msg);
    }

    if (g_kbHook) UnhookWindowsHookEx(g_kbHook);
    stopLiveWallpaper();
    teardownShell();
    hideTaskbar(false);
    for (auto& kv : g_icons) delete kv.second;
    g_panelS.free_(); g_dockS.free_(); g_lnS.free_(); g_tipS.free_();
    GdiplusShutdown(g_gdipToken);
    CoUninitialize();
    return 0;
}
