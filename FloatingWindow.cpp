#include "FloatingWindow.h"
#include "SpeedFormatter.h"
#include "Settings.h"
#include <dwmapi.h>
#include <windowsx.h>

#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "gdi32.lib")

extern void ShowTrayContextMenu(HWND hwnd);

FloatingWindow::FloatingWindow() {}

FloatingWindow::~FloatingWindow() {
    if (hwnd_) {
        KillTimer(hwnd_, kTopmostTimerId);
        DestroyWindow(hwnd_);
    }
}

bool FloatingWindow::Create(HINSTANCE hInst) {
    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = L"NetSpeedMonitorFloat";
    ATOM atom = RegisterClassExW(&wc);
    if (!atom && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
        return false;

    auto& s = AppSettings::Instance();
    int x = s.floatX, y = s.floatY;

    // If position is set, verify the window's center is on a real monitor.
    // Corrupted settings (e.g. from partial file write during crash) can
    // push the window off-screen — fall back to default if so.
    if (x != 0 || y != 0) {
        POINT center = { x + kWidth / 2, y + kHeight / 2 };
        if (!MonitorFromPoint(center, MONITOR_DEFAULTTONULL))
            x = 0, y = 0;
    }

    if (x == 0 && y == 0) {
        x = GetSystemMetrics(SM_CXSCREEN) - kWidth - 16;
        y = GetSystemMetrics(SM_CYSCREEN) - kHeight - 80;
    }

    hwnd_ = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE,
        L"NetSpeedMonitorFloat", L"NetSpeedMonitor",
        WS_POPUP,
        x, y, kWidth, kHeight,
        nullptr, nullptr, hInst, this
    );

    if (!hwnd_) return false;

    // Per-pixel alpha for smooth transparency
    SetLayeredWindowAttributes(hwnd_, 0, (BYTE)(s.floatOpacityPercent * 255 / 100), LWA_ALPHA);

    // Periodic topmost re-assertion — fights fullscreen apps & shell z-order demotion
    SetTimer(hwnd_, kTopmostTimerId, 1000, nullptr);
    ApplySettings();
    return true;
}

void FloatingWindow::Show() {
    if (hwnd_ && !visible_) {
        ShowWindow(hwnd_, SW_SHOWNOACTIVATE);
        visible_ = true;
    }
}

void FloatingWindow::Hide() {
    if (hwnd_ && visible_) {
        ShowWindow(hwnd_, SW_HIDE);
        visible_ = false;
    }
}

void FloatingWindow::Toggle() {
    if (visible_) Hide(); else Show();
}

void FloatingWindow::UpdateStats(double up, double down) {
    uploadSpeed_ = up;
    downloadSpeed_ = down;
    if (hwnd_ && visible_) InvalidateRect(hwnd_, nullptr, TRUE);
}

void FloatingWindow::UpdateSystemStats(double cpu, double memPct) {
    cpuUsage_ = cpu;
    memUsagePct_ = memPct;
    if (hwnd_ && visible_) InvalidateRect(hwnd_, nullptr, TRUE);
}

void FloatingWindow::ApplySettings() {
    auto& s = AppSettings::Instance();
    SetLayeredWindowAttributes(hwnd_, 0, (BYTE)(s.floatOpacityPercent * 255 / 100), LWA_ALPHA);
    SetCornerRadius(s.floatCornerRadius);
    SetClickThrough(s.clickThrough);
    InvalidateRect(hwnd_, nullptr, TRUE);
}

void FloatingWindow::SetClickThrough(bool enable) {
    if (!hwnd_) return;
    LONG style = GetWindowLongW(hwnd_, GWL_EXSTYLE);
    if (enable)
        style |= WS_EX_TRANSPARENT;
    else
        style &= ~WS_EX_TRANSPARENT;
    SetWindowLongW(hwnd_, GWL_EXSTYLE, style);
}

void FloatingWindow::SetCornerRadius(int radius) {
    if (!hwnd_) return;
    if (radius <= 0) {
        SetWindowRgn(hwnd_, nullptr, TRUE);
        return;
    }
    HRGN rgn = CreateRoundRectRgn(0, 0, kWidth + 1, kHeight + 1, radius, radius);
    SetWindowRgn(hwnd_, rgn, TRUE);
    DeleteObject(rgn);
}

void FloatingWindow::Draw(HDC hdc) {
    RECT rc = { 0, 0, kWidth, kHeight };

    // Background
    HBRUSH bgBrush = CreateSolidBrush(kBgColor);
    FillRect(hdc, &rc, bgBrush);
    DeleteObject(bgBrush);

    HFONT monoFont = CreateFontW(-15, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, FF_DONTCARE, L"Consolas");
    HFONT unitFont = CreateFontW(-12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, FF_DONTCARE, L"Consolas");

    SetBkMode(hdc, TRANSPARENT);

    // ── Line 1: Network speeds ──
    auto valUp = SpeedFormatter::FormatSpeedValue(uploadSpeed_);
    auto unitUp = SpeedFormatter::FormatSpeedUnit(uploadSpeed_);
    auto valDown = SpeedFormatter::FormatSpeedValue(downloadSpeed_);
    auto unitDown = SpeedFormatter::FormatSpeedUnit(downloadSpeed_);

    std::wstring upArrow = L"\u2191";
    std::wstring downArrow = L"\u2193";

    // Measure text width
    auto tw = [&](HFONT f, const std::wstring& t) -> int {
        SelectObject(hdc, f);
        SIZE sz = {};
        GetTextExtentPoint32W(hdc, t.c_str(), (int)t.size(), &sz);
        return sz.cx;
    };

    // Draw text at (x, y) position
    auto draw = [&](int x, int y, const std::wstring& t, COLORREF c, HFONT f) {
        SelectObject(hdc, f);
        SetTextColor(hdc, c);
        TextOutW(hdc, x, y, t.c_str(), (int)t.size());
    };

    // Line 1 Y offset (vertically centered for two lines)
    int y1 = (kHeight - 15 - kLineGap - 15) / 2;  // ~8 for kHeight=55

    int upW = tw(monoFont, upArrow);
    int valUpW = tw(monoFont, valUp);
    int unitUpW = tw(unitFont, unitUp);
    int downW = tw(monoFont, downArrow);
    int valDownW = tw(monoFont, valDown);
    int unitDownW = tw(unitFont, unitDown);

    // Center line 1 horizontally
    int totalLine1 = upW + kGapAV + valUpW + kGapVU + unitUpW + kGapMid +
                     downW + kGapAV + valDownW + kGapVU + unitDownW;
    int x = (kWidth - totalLine1) / 2;
    if (x < kMargin) x = kMargin;

    // Upload: arrow + value + unit
    draw(x, y1, upArrow, kUpColor, monoFont);   x += upW + kGapAV;
    draw(x, y1, valUp, kUpColor, monoFont);     x += valUpW + kGapVU;
    draw(x, y1, unitUp, kUpColor, unitFont);    x += unitUpW + kGapMid;

    // Download: arrow + value + unit
    draw(x, y1, downArrow, kDownColor, monoFont); x += downW + kGapAV;
    draw(x, y1, valDown, kDownColor, monoFont);   x += valDownW + kGapVU;
    draw(x, y1, unitDown, kDownColor, unitFont);

    // ── Line 2: CPU + Memory ──
    int y2 = y1 + 15 + kLineGap;  // gap between line bottom and next line top
    auto cpuLabel = std::to_wstring((int)cpuUsage_) + L"%";
    auto memLabel = std::to_wstring((int)memUsagePct_) + L"%";

    std::wstring sysLine = L"CPU: " + cpuLabel + L"  MEM: " + memLabel;

    // Center the system line
    int sysW = tw(unitFont, sysLine);
    int sysX = (kWidth - sysW) / 2;
    if (sysX < kMargin) sysX = kMargin;
    draw(sysX, y2, sysLine, kSysColor, unitFont);

    DeleteObject(monoFont);
    DeleteObject(unitFont);
}

LRESULT CALLBACK FloatingWindow::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto fw = (FloatingWindow*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);

    switch (msg) {
    case WM_CREATE: {
        auto cs = (CREATESTRUCTW*)lp;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)cs->lpCreateParams);
        return 0;
    }

    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        fw->Draw(hdc);
        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_ERASEBKGND:
        return 1; // We paint everything

    case WM_SETCURSOR: {
        if (!fw) return DefWindowProc(hwnd, msg, wp, lp);
        if (fw->showingMenu_)
            return DefWindowProc(hwnd, msg, wp, lp); // arrow during menu
        // Move cursor when not in click-through mode
        LONG es = GetWindowLongW(hwnd, GWL_EXSTYLE);
        if (!(es & WS_EX_TRANSPARENT)) {
            SetCursor(LoadCursor(nullptr, IDC_SIZEALL));
            return TRUE;
        }
        return DefWindowProc(hwnd, msg, wp, lp);
    }

    case WM_LBUTTONDOWN: {
        fw->dragging_ = true;
        fw->dragStartX_ = GET_X_LPARAM(lp);
        fw->dragStartY_ = GET_Y_LPARAM(lp);
        SetCapture(hwnd);
        return 0;
    }

    case WM_MOUSEMOVE: {
        if (fw->dragging_) {
            RECT r;
            GetWindowRect(hwnd, &r);
            int x = r.left + GET_X_LPARAM(lp) - fw->dragStartX_;
            int y = r.top + GET_Y_LPARAM(lp) - fw->dragStartY_;

            // Clamp to work area (prevent dragging off-screen)
            HMONITOR hMon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
            MONITORINFO mi = { sizeof(mi) };
            if (GetMonitorInfoW(hMon, &mi)) {
                RECT& wa = mi.rcWork;
                int w = r.right - r.left;
                int h = r.bottom - r.top;
                if (x < wa.left) x = wa.left;
                if (x + w > wa.right) x = wa.right - w;
                if (y < wa.top) y = wa.top;
                if (y + h > wa.bottom) y = wa.bottom - h;
            }

            SetWindowPos(hwnd, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
        }
        return 0;
    }

    case WM_LBUTTONUP: {
        if (fw->dragging_) {
            fw->dragging_ = false;
            ReleaseCapture();

            RECT r;
            GetWindowRect(hwnd, &r);
            int w = r.right - r.left;
            int h = r.bottom - r.top;

            // Edge snapping (360-like)
            static constexpr int kSnapThreshold = 20;
            HMONITOR hMon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
            MONITORINFO mi = { sizeof(mi) };
            if (GetMonitorInfoW(hMon, &mi)) {
                RECT& wa = mi.rcWork;
                // Snap to nearest edge if within threshold
                if (r.left - wa.left < kSnapThreshold) r.left = wa.left;
                else if (wa.right - r.right < kSnapThreshold) r.left = wa.right - w;
                if (r.top - wa.top < kSnapThreshold) r.top = wa.top;
                else if (wa.bottom - r.bottom < kSnapThreshold) r.top = wa.bottom - h;
            }

            auto& s = AppSettings::Instance();
            s.floatX = r.left;
            s.floatY = r.top;
            s.Save();

            // Apply snapped position
            SetWindowPos(hwnd, nullptr, r.left, r.top, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
        }
        return 0;
    }

    case WM_RBUTTONUP: {
        fw->showingMenu_ = true;
        ShowTrayContextMenu(hwnd);
        fw->showingMenu_ = false;
        return 0;
    }

    case WM_TIMER:
        if (wp == kTopmostTimerId && fw && fw->visible_) {
            // Re-assert topmost — Windows can demote us after fullscreen apps,
            // UAC prompts, Win+Tab, etc.
            SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        }
        return 0;

    case WM_DESTROY:
        if (fw) fw->hwnd_ = nullptr;
        return 0;
    }

    return DefWindowProc(hwnd, msg, wp, lp);
}
