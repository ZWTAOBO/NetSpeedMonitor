#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <winhttp.h>
#include <stdio.h>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "winhttp.lib")

// ── Layout ──
static constexpr int kW = 400, kH = 260;
static constexpr int kTtlH = 28;
static constexpr int kCardY = 32, kCardH = 100, kCardW = 184;
static constexpr int kCardGap = 8;
static constexpr int kCx1 = 10 + kCardW/2;          // left card center
static constexpr int kCx2 = 10 + kCardW + kCardGap + kCardW/2; // right card center
static constexpr int kCrdLbl = 8;   // from card top
static constexpr int kCrdVal = 36;  // from card top
static constexpr int kCrdDot = 78;  // from card top
static constexpr int kSepY = 142;
static constexpr int kStatY = 150;
static constexpr int kProgY = 176;
static constexpr int kBtnY = 210;
static constexpr int kBtnW = 84, kBtnH = 28;
static constexpr int kCloseS = 28;

// ── Colors ──
static constexpr COLORREF
    cBg    = RGB(38,38,38),
    cTtlBg = RGB(30,30,30),
    cTxt   = RGB(225,225,225),
    cDim   = RGB(140,140,140),
    cGrn   = RGB(0,200,83),
    cBlu   = RGB(0,184,255),
    cLt    = RGB(255,170,0),
    cBtnH  = RGB(78,78,78),
    cCardB = RGB(44,44,44),
    cProgB = RGB(55,55,55),
    cSep   = RGB(50,50,50),
    cX     = RGB(160,160,160),
    cXHov  = RGB(220,60,60);

// ── Globals ──
static HWND g_hwnd = nullptr;
static bool g_run = false;
static bool g_dlOK = false, g_upOK = false;
static double g_dlMbps = 0, g_upMbps = 0, g_prog = 0;
static int  g_spin = 0;
static bool g_hovX = false, g_hovRet = false, g_hovClose = false;
static RECT g_rX, g_rRet, g_rClose;

static constexpr UINT WM_M_DL   = WM_APP+1;
static constexpr UINT WM_M_UP   = WM_APP+2;
static constexpr UINT WM_M_PROG = WM_APP+3;
static constexpr UINT_PTR kSpinTimerId = 1001;

// ── Font helper ──
static HFONT HFC(int h, int w) {
    return CreateFontW(-h,0,0,0,w,0,0,0,DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,FF_DONTCARE,L"Consolas");
}

static HFONT HFY(int h, int w) {
    return CreateFontW(-h,0,0,0,w,0,0,0,DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,FF_DONTCARE,L"Microsoft YaHei UI");
}

// ── Small dot row at bottom of card ──
static void DrawDots(HDC dc, int cx, int cy, int frame, bool active, bool done) {
    const int n = 5;
    for (int i = 0; i < n; i++) {
        int x = cx - (n-1)*5 + i*10;
        if (active) {
            int off = (i - frame % n + n) % n;
            int v = off == 0 ? 200 : (off < 3 ? 80 + 80*(3-off)/3 : 45);
            SetDCBrushColor(dc, RGB(v,v,v));
        } else {
            SetDCBrushColor(dc, done ? RGB(180,180,180) : RGB(45,45,45));
        }
        SelectObject(dc, GetStockObject(DC_BRUSH));
        SelectObject(dc, GetStockObject(NULL_PEN));
        Ellipse(dc, x-3, cy-3, x+4, cy+4);
    }
}

// ── Worker thread ──
static DWORD WINAPI Worker(LPVOID) {
    g_run = true;
    g_prog = 0;
    HINTERNET hs = WinHttpOpen(L"Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36",
        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, NULL, NULL, 0);

    // 1. Download test — time-based, large file, grace period
    g_prog = 0;
    if (hs && g_run) {
        HINTERNET hc = WinHttpConnect(hs, L"speed.nuaa.edu.cn", INTERNET_DEFAULT_HTTPS_PORT, 0);
        if (hc) {
            HINTERNET hr = WinHttpOpenRequest(hc, L"GET",
                L"/backend/garbage.php?ckSize=400", NULL, NULL, NULL, WINHTTP_FLAG_SECURE);
            if (hr) {
                BOOL ok = WinHttpSendRequest(hr, WINHTTP_NO_ADDITIONAL_HEADERS, 0, NULL, 0, 0, 0);
                if (ok) ok = WinHttpReceiveResponse(hr, NULL);
                if (ok) {
                    char buf[65536]; DWORD br = 0;
                    LONGLONG total = 0, measStart = 0;
                    LARGE_INTEGER f, s, n;
                    QueryPerformanceFrequency(&f);
                    QueryPerformanceCounter(&s);
                    BOOL graceDone = FALSE;
                    constexpr double DL_MAX = 6.0, DL_GRACE = 1.5;
                    while (g_run) {
                        QueryPerformanceCounter(&n);
                        double el = double(n.QuadPart - s.QuadPart) / f.QuadPart;
                        if (el >= DL_MAX) break;
                        if (!graceDone && el >= DL_GRACE) { graceDone = TRUE; measStart = total; }
                        if (!WinHttpReadData(hr, buf, sizeof(buf), &br)) break;
                        if (br == 0) break;
                        total += br;
                        double p = el / DL_MAX * 0.5;
                        g_prog = p < 0.5 ? p : 0.5;
                        PostMessageW(g_hwnd, WM_M_PROG, 0, 0);
                    }
                    QueryPerformanceCounter(&n);
                    double el = double(n.QuadPart - s.QuadPart) / f.QuadPart;
                    double overhead = 1.06;
                    if (graceDone && el > DL_GRACE + 0.3) {
                        double measEl = el - DL_GRACE;
                        LONGLONG measBytes = total - measStart;
                        if (measBytes > 0)
                            g_dlMbps = double(measBytes) * overhead / measEl / (1024.0 * 1024.0);
                    } else if (el > 0.1 && total > 0) {
                        g_dlMbps = double(total) * overhead / el / (1024.0 * 1024.0);
                    }
                }
                WinHttpCloseHandle(hr);
            }
            WinHttpCloseHandle(hc);
        }
    }
    g_dlOK = true;
    PostMessageW(g_hwnd, WM_M_DL, 0, 0);

    // 2. Upload test — time-based, 20MB POST
    if (hs && g_run) {
        HINTERNET hc = WinHttpConnect(hs, L"speed.nuaa.edu.cn", INTERNET_DEFAULT_HTTPS_PORT, 0);
        if (hc) {
            HINTERNET hr = WinHttpOpenRequest(hc, L"POST",
                L"/backend/empty.php", NULL, NULL, NULL, WINHTTP_FLAG_SECURE);
            if (hr) {
                constexpr DWORD UL_TOTAL = 20 * 1024 * 1024;
                DWORD blk = 65536;
                char* buf = new char[blk];
                memset(buf, 'A', blk);
                LARGE_INTEGER f, s, n;
                QueryPerformanceFrequency(&f);
                QueryPerformanceCounter(&s);
                WinHttpSendRequest(hr, WINHTTP_NO_ADDITIONAL_HEADERS, 0, NULL, 0, UL_TOTAL, 0);
                DWORD written = 0;
                constexpr double UL_MAX = 6.0;
                while (written < UL_TOTAL && g_run) {
                    QueryPerformanceCounter(&n);
                    double el = double(n.QuadPart - s.QuadPart) / f.QuadPart;
                    if (el >= UL_MAX) break;
                    DWORD chunk = (UL_TOTAL - written > blk) ? blk : (UL_TOTAL - written);
                    DWORD w = 0;
                    if (!WinHttpWriteData(hr, buf, chunk, &w)) break;
                    written += w;
                    g_prog = 0.5 + el / UL_MAX * 0.5;
                    PostMessageW(g_hwnd, WM_M_PROG, 0, 0);
                }
                delete[] buf;
                QueryPerformanceCounter(&n);
                double el = double(n.QuadPart - s.QuadPart) / f.QuadPart;
                if (written > 0 && el > 0.05) {
                    double overhead = 1.06;
                    g_upMbps = double(written) * overhead / el / (1024.0 * 1024.0);
                }
                WinHttpCloseHandle(hr);
            }
            WinHttpCloseHandle(hc);
        }
    }
    if (hs) WinHttpCloseHandle(hs);

    g_upOK = true; g_run = false;
    g_prog = 1.0;
    PostMessageW(g_hwnd, WM_M_UP, 0, 0);
    return 0;
}

static void StartTest() {
    g_run = true; g_dlOK = false; g_upOK = false;
    g_dlMbps = 0; g_upMbps = 0; g_prog = 0;
    InvalidateRect(g_hwnd, nullptr, TRUE);
    CreateThread(nullptr, 0, Worker, nullptr, 0, nullptr);
}

// ── Paint ──
static void Draw(HDC dc) {
    RECT rc = {0,0,kW,kH};
    SetBkMode(dc, TRANSPARENT);

    HBRUSH bg = CreateSolidBrush(cBg);
    FillRect(dc, &rc, bg);
    DeleteObject(bg);

    // Title
    HBRUSH tb = CreateSolidBrush(cTtlBg);
    RECT tr = {0,0,kW,kTtlH};
    FillRect(dc, &tr, tb);
    DeleteObject(tb);

    HPEN sep = CreatePen(PS_SOLID, 1, cSep);
    SelectObject(dc, sep);
    MoveToEx(dc, 0, kTtlH, nullptr); LineTo(dc, kW, kTtlH);
    DeleteObject(sep);

    HFONT tf = HFY(13, FW_BOLD);
    SelectObject(dc, tf);
    SetTextColor(dc, cTxt);
    TextOutW(dc, 12, 5, L"\u25CF 网络测速", 6);

    g_rX = {kW-kCloseS, 0, kW, kCloseS};
    HFONT xf = HFC(17, FW_NORMAL);
    SelectObject(dc, xf);
    SetTextColor(dc, g_hovX ? cXHov : cX);
    DrawTextW(dc, L"\u00D7", 1, &g_rX, DT_CENTER|DT_VCENTER|DT_SINGLELINE);

    // ── Cards ──
    int cxs[] = {kCx1, kCx2};
    COLORREF accents[] = {cBlu, cGrn};
    const wchar_t* labels[] = {L"下载速度", L"上传速度"};

    for (int i = 0; i < 2; i++) {
        int cx = cxs[i];
        int cy = kCardY;
        COLORREF accent = accents[i];
        bool isDL = (i == 0);
        bool done = isDL ? g_dlOK : g_upOK;
        bool testing = g_run && !done && (isDL || g_dlOK);
        double val = isDL ? g_dlMbps : g_upMbps;

        // Card bg
        RECT cr = {cx - kCardW/2, cy, cx + kCardW/2, cy + kCardH};
        HBRUSH cb = CreateSolidBrush(cCardB);
        FillRect(dc, &cr, cb);
        DeleteObject(cb);

        HPEN bp = CreatePen(PS_SOLID, 1, cSep);
        SelectObject(dc, bp);
        SelectObject(dc, GetStockObject(NULL_BRUSH));
        Rectangle(dc, cr.left, cr.top, cr.right, cr.bottom);
        DeleteObject(bp);

        // Determine unit string
        const wchar_t* unitStr = nullptr;
        if (done && val > 0)
            unitStr = (val >= 1.0) ? L"MB/s" : L"KB/s";

        // Label + Unit
        HFONT lf = HFY(10, FW_NORMAL);
        SelectObject(dc, lf);
        SetTextColor(dc, cDim);
        SIZE ls = {}, us = {};
        GetTextExtentPoint32W(dc, labels[i], 4, &ls);
        if (unitStr)
            GetTextExtentPoint32W(dc, unitStr, (int)wcslen(unitStr), &us);
        int totalLblW = ls.cx + (us.cx ? us.cx + 4 : 0);
        int lx = cx - totalLblW / 2;
        TextOutW(dc, lx, cy + kCrdLbl, labels[i], 4);
        if (unitStr)
            TextOutW(dc, lx + ls.cx + 4, cy + kCrdLbl, unitStr, (int)wcslen(unitStr));

        // Value (only when done)
        if (done) {
            HFONT vf = HFC(24, FW_BOLD);
            SelectObject(dc, vf);
            if (val > 0) {
                SetTextColor(dc, accent);
                wchar_t valBuf[32];
                if (val >= 1.0)
                    swprintf(valBuf, 32, L"%.1f", val);
                else
                    swprintf(valBuf, 32, L"%.1f", val * 1024.0);
                SIZE vs = {};
                GetTextExtentPoint32W(dc, valBuf, (int)wcslen(valBuf), &vs);
                TextOutW(dc, cx - vs.cx / 2, cy + kCrdVal, valBuf, (int)wcslen(valBuf));
            } else {
                SetTextColor(dc, cLt);
                TextOutW(dc, cx - 8, cy + kCrdVal, L"\u2718", 1);
            }
            DeleteObject(vf);
        }

        // Status dots
        DrawDots(dc, cx, cy + kCrdDot, g_spin, testing, done);

        DeleteObject(lf);
    }

    // ── Separator ──
    HPEN sp = CreatePen(PS_SOLID, 1, cSep);
    SelectObject(dc, sp);
    MoveToEx(dc, 12, kSepY, nullptr); LineTo(dc, kW-12, kSepY);
    DeleteObject(sp);

    // Status
    HFONT sf = HFY(10, FW_NORMAL);
    SelectObject(dc, sf);
    SetTextColor(dc, cDim);
    const wchar_t* info;
    if (!g_dlOK) info = L"\u25B6 下载测试中...";
    else if (!g_upOK) info = L"\u25B6 上传测试中...";
    else info = L"南京航空航天大学5G测速网站";
    TextOutW(dc, 12, kStatY, info, (int)wcslen(info));

    // Progress bar
    RECT pb = {12, kProgY, kW-12, kProgY+5};
    HBRUSH pgb = CreateSolidBrush(cProgB);
    FillRect(dc, &pb, pgb);
    DeleteObject(pgb);
    if (g_prog > 0) {
        int fw = int((kW-24)*g_prog);
        if (fw > 0) {
            RECT pf = {12, kProgY, 12+fw, kProgY+5};
            HBRUSH pff = CreateSolidBrush(cBlu);
            FillRect(dc, &pf, pff);
            DeleteObject(pff);
        }
    }
    // Buttons
    int bx = (kW - kBtnW*2 - 12)/2;
    g_rRet  = {bx, kBtnY, bx+kBtnW, kBtnY+kBtnH};
    g_rClose = {bx+kBtnW+12, kBtnY, bx+kBtnW*2+12, kBtnY+kBtnH};

    auto DrawBtn = [&](RECT r, const wchar_t* t, bool h, COLORREF ac) {
        if (h) {
            HBRUSH hb = CreateSolidBrush(cBtnH);
            FillRect(dc, &r, hb);
            DeleteObject(hb);
        }
        HPEN pn = CreatePen(PS_SOLID, 1, h ? ac : cSep);
        SelectObject(dc, pn);
        SelectObject(dc, GetStockObject(NULL_BRUSH));
        Rectangle(dc, r.left, r.top, r.right, r.bottom);
        DeleteObject(pn);
        HFONT bf = HFY(12, FW_NORMAL);
        SelectObject(dc, bf);
        SetTextColor(dc, h ? ac : cTxt);
        DrawTextW(dc, t, -1, &r, DT_CENTER|DT_VCENTER|DT_SINGLELINE);
        DeleteObject(bf);
    };
    DrawBtn(g_rRet, L"重新测试", g_hovRet, cBlu);
    DrawBtn(g_rClose, L"关闭", g_hovClose, cXHov);

    DeleteObject(tf);
    DeleteObject(xf);
    DeleteObject(sf);
}

// ── Window proc ──
static LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
    case WM_CREATE:
        g_hwnd = h;
        SetTimer(h, kSpinTimerId, 45, nullptr);
        StartTest();
        return 0;
    case WM_TIMER:
        if (wp == kSpinTimerId) {
            if (g_run) { g_spin++; InvalidateRect(h, nullptr, TRUE); }
        }
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        // Double buffer — draw offscreen, BitBlt once
        HDC mem = CreateCompatibleDC(dc);
        HBITMAP bmp = CreateCompatibleBitmap(dc, kW, kH);
        HBITMAP old = (HBITMAP)SelectObject(mem, bmp);
        Draw(mem);
        BitBlt(dc, 0, 0, kW, kH, mem, 0, 0, SRCCOPY);
        SelectObject(mem, old);
        DeleteObject(bmp);
        DeleteDC(mem);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_ERASEBKGND: return 1;
    case WM_M_DL: case WM_M_UP: case WM_M_PROG:
        InvalidateRect(h, nullptr, TRUE);
        return 0;
    case WM_SETCURSOR: {
        if (LOWORD(lp) != HTCLIENT)
            return DefWindowProc(h, m, wp, lp);
        POINT pt;
        GetCursorPos(&pt);
        ScreenToClient(h, &pt);
        if (PtInRect(&g_rX, pt) || PtInRect(&g_rRet, pt) || PtInRect(&g_rClose, pt)) {
            SetCursor(LoadCursor(nullptr, IDC_HAND));
            return TRUE;
        }
        return DefWindowProc(h, m, wp, lp);
    }
    case WM_MOUSEMOVE: {
        POINT pt = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        bool ch = (PtInRect(&g_rX,pt)!=0) != g_hovX ||
                  (PtInRect(&g_rRet,pt)!=0) != g_hovRet ||
                  (PtInRect(&g_rClose,pt)!=0) != g_hovClose;
        g_hovX = PtInRect(&g_rX,pt)!=0;
        g_hovRet = PtInRect(&g_rRet,pt)!=0;
        g_hovClose = PtInRect(&g_rClose,pt)!=0;
        if (ch) {
            TRACKMOUSEEVENT te = {sizeof(te), TME_LEAVE, h, 0};
            TrackMouseEvent(&te);
            InvalidateRect(h, nullptr, TRUE);
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        g_hovX = g_hovRet = g_hovClose = false;
        InvalidateRect(h, nullptr, TRUE);
        return 0;
    case WM_LBUTTONDOWN: {
        POINT pt = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        if (PtInRect(&g_rX,pt)) { DestroyWindow(h); }
        else if (PtInRect(&g_rRet,pt) && !g_run) { StartTest(); }
        else if (PtInRect(&g_rClose,pt)) { DestroyWindow(h); }
        else { SendMessage(h, WM_NCLBUTTONDOWN, HTCAPTION, 0); }
        return 0;
    }
    case WM_DESTROY:
        g_run = false;
        KillTimer(h, kSpinTimerId);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(h, m, wp, lp);
}

// ── Entry ──
int WINAPI WinMain(HINSTANCE hi, HINSTANCE, LPSTR, int) {
    HANDLE mx = CreateMutexW(nullptr, TRUE, L"SpeedTestCPP_Mutex");
    if (!mx || GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND e = FindWindowW(L"SpeedTestCPP", nullptr);
        if (e) SetForegroundWindow(e);
        if (mx) CloseHandle(mx);
        return 0;
    }

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hi;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = L"SpeedTestCPP";
    RegisterClassExW(&wc);

    int x = (GetSystemMetrics(SM_CXSCREEN)-kW)/2;
    int y = (GetSystemMetrics(SM_CYSCREEN)-kH)/2;
    HWND hw = CreateWindowExW(
        WS_EX_LAYERED|WS_EX_TOOLWINDOW|WS_EX_TOPMOST,
        L"SpeedTestCPP", nullptr, WS_POPUP,
        x, y, kW, kH, nullptr, nullptr, hi, nullptr);
    if (!hw) { CloseHandle(mx); return 1; }

    SetLayeredWindowAttributes(hw, 0, 255, LWA_ALPHA);
    HRGN rgn = CreateRoundRectRgn(0, 0, kW+1, kH+1, 12, 12);
    SetWindowRgn(hw, rgn, TRUE);
    DeleteObject(rgn);
    ShowWindow(hw, SW_SHOWNOACTIVATE);

    MSG msg;
    while (GetMessage(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    CloseHandle(mx);
    return 0;
}
