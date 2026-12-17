// v54 start-up window. See SplashScreen.h.
#include "app/SplashScreen.h"

#if defined(_WIN32) && defined(STAGE_NATIVE_WINDOW)
#include <windows.h>
#include <dwmapi.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>

#ifndef STAGE_VERSION
#define STAGE_VERSION "dev"
#endif

namespace splash {
namespace {

constexpr int kWidth = 520, kHeight = 300;        // logical pixels (scaled by the monitor's DPI)
constexpr UINT kTick = 1, kTickMs = 16;
constexpr UINT WM_SPLASH_STATUS = WM_APP + 1, WM_SPLASH_CLOSE = WM_APP + 2;
constexpr int kExpectedSteps = 11;                 // bootStep calls of an ordinary start (progress only)

std::mutex g_mutex;
std::condition_variable g_ready;
std::thread g_thread;
HWND g_hwnd = nullptr;
std::atomic<bool> g_visible{false};
bool g_started = false;                            // the thread has created (or failed to create) its window
std::wstring g_status = L"Iniciando…";
int g_steps = 0;
// UI-thread state
double g_shown = 0.0;                              // drawn progress, eases towards the target
double g_phase = 0.0;                              // shimmer
int g_alpha = 0;                                   // fade in / out
bool g_closing = false;
UINT g_dpi = 96;

int px(int v) { return MulDiv(v, int(g_dpi), 96); }

std::wstring widen(const char* s) {
    if (!s) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0);
    if (n <= 1) return {};
    std::wstring w(size_t(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s, -1, w.data(), n);
    w.pop_back();
    return w;
}

COLORREF mix(COLORREF a, COLORREF b, double t) {
    t = std::clamp(t, 0.0, 1.0);
    return RGB(int(GetRValue(a) + (GetRValue(b) - GetRValue(a)) * t),
               int(GetGValue(a) + (GetGValue(b) - GetGValue(a)) * t),
               int(GetBValue(a) + (GetBValue(b) - GetBValue(a)) * t));
}

void fill(HDC dc, int x, int y, int w, int h, COLORREF c) {
    RECT r{x, y, x + w, y + h};
    HBRUSH b = CreateSolidBrush(c);
    FillRect(dc, &r, b);
    DeleteObject(b);
}

HFONT font(int sizePx, int weight, const wchar_t* face) {
    return CreateFontW(-px(sizePx), 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                       CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, face);
}

void text(HDC dc, const std::wstring& s, RECT r, HFONT f, COLORREF c, UINT format, int spacing = 0) {
    HGDIOBJ old = SelectObject(dc, f);
    SetTextColor(dc, c);
    SetTextCharacterExtra(dc, px(spacing));
    DrawTextW(dc, s.c_str(), int(s.size()), &r, format | DT_NOPREFIX | DT_SINGLELINE | ((format & DT_END_ELLIPSIS) ? 0 : DT_NOCLIP));
    SetTextCharacterExtra(dc, 0);
    SelectObject(dc, old);
}

void paint(HDC dc, int w, int h) {
    // Background: a dark vertical gradient, the logo's keyboard faintly behind the name.
    const COLORREF top = RGB(0x15, 0x19, 0x20), bottom = RGB(0x07, 0x08, 0x0b);
    for (int y = 0; y < h; y += 2) fill(dc, 0, y, w, 2, mix(top, bottom, double(y) / h));
    const int keyW = px(40), keysH = px(170);
    for (int x = keyW; x < w; x += keyW) fill(dc, x, 0, 1, keysH, RGB(0x1d, 0x22, 0x2a));
    static const bool black[7] = {true, true, false, true, true, true, false};   // C D | F G A |
    for (int k = 0, x = 0; x < w; ++k, x += keyW)
        if (black[k % 7]) fill(dc, x + keyW - px(12), 0, px(24), px(104), RGB(0x0a, 0x0c, 0x10));
    // Fade the separators into the panel below the keyboard (GDI has no alpha).
    for (int i = 0; i < px(70); ++i) {
        const int y = keysH - px(70) + i;
        const double t = double(i) / px(70);
        for (int x = keyW; x < w; x += keyW) fill(dc, x, y, 1, 1, mix(RGB(0x1d, 0x22, 0x2a), mix(top, bottom, double(y) / h), t));
    }
    SetBkMode(dc, TRANSPARENT);
    HFONT title = font(56, FW_BOLD, L"Bahnschrift");
    HFONT sub = font(19, FW_LIGHT, L"Bahnschrift");
    HFONT small = font(11, FW_SEMIBOLD, L"Bahnschrift");
    HFONT status = font(12, FW_NORMAL, L"Segoe UI");
    text(dc, L"SONUS", RECT{0, px(62), w, px(130)}, title, RGB(0xf4, 0xf6, 0xf8), DT_CENTER | DT_VCENTER, 2);
    text(dc, L"LIVE STAGE", RECT{0, px(128), w, px(158)}, sub, RGB(0xc6, 0xcd, 0xd6), DT_CENTER | DT_VCENTER, 5);
    text(dc, widen("v" STAGE_VERSION), RECT{0, px(14), w - px(18), px(30)}, small, RGB(0x6b, 0x76, 0x85), DT_RIGHT | DT_VCENTER);
    // Status and progress.
    std::wstring line;
    { std::lock_guard<std::mutex> lock(g_mutex); line = g_status; }
    const int left = px(32), right = w - px(32);
    text(dc, line, RECT{left, h - px(66), right, h - px(46)}, status, RGB(0x8f, 0x9b, 0xab), DT_LEFT | DT_VCENTER | DT_END_ELLIPSIS);
    const int barY = h - px(36), barH = std::max(2, px(3));
    fill(dc, left, barY, right - left, barH, RGB(0x1b, 0x21, 0x2b));
    const int filled = int((right - left) * g_shown);
    const COLORREF blue = RGB(0x3d, 0x9b, 0xff), blueHi = RGB(0x9c, 0xcd, 0xff);
    fill(dc, left, barY, filled, barH, blue);
    // A soft highlight runs along the filled part: the start is alive even when a step takes long.
    const int glow = px(60);
    const int gx = left + int(std::fmod(g_phase, 1.0) * (filled + glow)) - glow;
    for (int i = 0; i < glow; ++i) {
        const int x = gx + i;
        if (x < left || x >= left + filled) continue;
        const double t = 1.0 - std::fabs(i - glow / 2.0) / (glow / 2.0);
        fill(dc, x, barY, 1, barH, mix(blue, blueHi, t * 0.8));
    }
    text(dc, L"Sonus Live Stage", RECT{left, h - px(28), right, h - px(10)}, small, RGB(0x4a, 0x54, 0x62), DT_LEFT | DT_VCENTER, 1);
    text(dc, L"Cargando", RECT{left, h - px(28), right, h - px(10)}, small, RGB(0x4a, 0x54, 0x62), DT_RIGHT | DT_VCENTER);
    // Hairline frame.
    HBRUSH frame = CreateSolidBrush(RGB(0x26, 0x2e, 0x3a));
    RECT all{0, 0, w, h};
    FrameRect(dc, &all, frame);
    DeleteObject(frame);
    DeleteObject(title); DeleteObject(sub); DeleteObject(small); DeleteObject(status);
}

LRESULT CALLBACK proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_TIMER: {
        double target;
        { std::lock_guard<std::mutex> lock(g_mutex); target = std::min(0.92, double(g_steps) / kExpectedSteps); }
        if (g_closing) target = 1.0;
        g_shown += (target - g_shown) * (g_closing ? 0.35 : 0.08);
        if (!g_closing && g_shown < 0.92) g_shown += 0.0004;                 // never looks stuck
        g_phase += 0.012;
        g_alpha = g_closing ? std::max(0, g_alpha - 24) : std::min(255, g_alpha + 28);
        SetLayeredWindowAttributes(hwnd, 0, BYTE(g_alpha), LWA_ALPHA);
        InvalidateRect(hwnd, nullptr, FALSE);
        if (g_closing && g_alpha == 0) DestroyWindow(hwnd);
        return 0;
    }
    case WM_SPLASH_STATUS:
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    case WM_SPLASH_CLOSE:
        g_closing = true;
        // Above the main window while it fades: the console's first frames paint underneath.
        SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        RECT rc; GetClientRect(hwnd, &rc);
        HDC mem = CreateCompatibleDC(dc);
        HBITMAP bmp = CreateCompatibleBitmap(dc, rc.right, rc.bottom);
        HGDIOBJ old = SelectObject(mem, bmp);
        paint(mem, rc.right, rc.bottom);
        BitBlt(dc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
        SelectObject(mem, old);
        DeleteObject(bmp);
        DeleteDC(mem);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_NCHITTEST:                                                   // it can be dragged aside
        return HTCAPTION;
    case WM_CLOSE:
        return 0;                                                        // only splash::close ends it
    case WM_DESTROY:
        KillTimer(hwnd, kTick);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void enableDpiAwareness() {
    // Before any window of the process: the splash is drawn sharp on HiDPI screens (the webview
    // library asks for the same per-monitor awareness later; a second request is harmless).
    using SetCtx = BOOL(WINAPI*)(HANDLE);
    if (HMODULE user32 = GetModuleHandleW(L"user32.dll"))
        if (auto fn = reinterpret_cast<SetCtx>(reinterpret_cast<void*>(GetProcAddress(user32, "SetProcessDpiAwarenessContext"))))
            if (!fn(reinterpret_cast<HANDLE>(-4))) fn(reinterpret_cast<HANDLE>(-3));   // per-monitor v2, else v1
}

UINT dpiFor(POINT at) {
    using GetDpi = HRESULT(WINAPI*)(HMONITOR, int, UINT*, UINT*);
    UINT x = 96, y = 96;
    if (HMODULE shcore = LoadLibraryW(L"shcore.dll")) {
        if (auto fn = reinterpret_cast<GetDpi>(reinterpret_cast<void*>(GetProcAddress(shcore, "GetDpiForMonitor"))))
            fn(MonitorFromPoint(at, MONITOR_DEFAULTTOPRIMARY), 0, &x, &y);
        FreeLibrary(shcore);
    }
    return x ? x : 96;
}

void threadMain() {
    HINSTANCE inst = GetModuleHandleW(nullptr);
    WNDCLASSEXW wc{sizeof(WNDCLASSEXW)};
    wc.style = CS_DROPSHADOW;
    wc.lpfnWndProc = proc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));   // IDC_ARROW
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    wc.lpszClassName = L"SonusLiveStageSplash";
    RegisterClassExW(&wc);
    // Centred on the primary monitor: the main window opens there (CW_USEDEFAULT, then centred
    // on its own monitor by NativeWindow.cpp).
    const POINT origin{0, 0};
    g_dpi = dpiFor(origin);
    MONITORINFO mi{sizeof(MONITORINFO)};
    GetMonitorInfoW(MonitorFromPoint(origin, MONITOR_DEFAULTTOPRIMARY), &mi);
    const int w = px(kWidth), h = px(kHeight);
    const int x = mi.rcWork.left + (mi.rcWork.right - mi.rcWork.left - w) / 2;
    const int y = mi.rcWork.top + (mi.rcWork.bottom - mi.rcWork.top - h) / 2;
    // WS_EX_APPWINDOW: "Sonus Live Stage" is on the taskbar from the first instant.
    HWND hwnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_APPWINDOW, wc.lpszClassName, L"Sonus Live Stage",
                                WS_POPUP, x, y, w, h, nullptr, nullptr, inst, nullptr);
    if (hwnd) {
        const DWORD round = 2;                                           // DWMWCP_ROUND (Windows 11)
        if (FAILED(DwmSetWindowAttribute(hwnd, 33, &round, sizeof(round))))
            SetWindowRgn(hwnd, CreateRoundRectRgn(0, 0, w + 1, h + 1, px(14), px(14)), FALSE);
        SetLayeredWindowAttributes(hwnd, 0, 0, LWA_ALPHA);
        ShowWindow(hwnd, SW_SHOWNOACTIVATE);
        SetForegroundWindow(hwnd);
        SetTimer(hwnd, kTick, kTickMs, nullptr);
        g_visible = true;
    }
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        g_hwnd = hwnd;
        g_started = true;
    }
    g_ready.notify_all();
    if (!hwnd) return;
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    g_visible = false;
    std::lock_guard<std::mutex> lock(g_mutex);
    g_hwnd = nullptr;
}

} // namespace

void show() {
    std::unique_lock<std::mutex> lock(g_mutex);
    if (g_thread.joinable()) return;
    enableDpiAwareness();
    g_thread = std::thread(threadMain);
    g_ready.wait_for(lock, std::chrono::seconds(2), [] { return g_started; });
}

void status(const char* message) {
    std::wstring text = widen(message);
    HWND hwnd;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        if (!text.empty()) g_status = text + L"…";
        ++g_steps;
        hwnd = g_hwnd;
    }
    if (hwnd) PostMessageW(hwnd, WM_SPLASH_STATUS, 0, 0);
}

void close() {
    HWND hwnd;
    { std::lock_guard<std::mutex> lock(g_mutex); hwnd = g_hwnd; }
    if (hwnd) PostMessageW(hwnd, WM_SPLASH_CLOSE, 0, 0);
    if (g_thread.joinable() && g_thread.get_id() != std::this_thread::get_id()) g_thread.join();
}

bool visible() { return g_visible.load(); }

} // namespace splash

#else
namespace splash {
void show() {}
void status(const char*) {}
void close() {}
bool visible() { return false; }
} // namespace splash
#endif
