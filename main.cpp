#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>
#include <commctrl.h>
#include <string>
#include <format>
#include "Settings.h"
#include "NetworkMonitor.h"
#include "SystemMonitor.h"
#include "FloatingWindow.h"
#include "SpeedFormatter.h"
#include "resource.h"

#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "advapi32.lib")

// ── Globals ──
static const UINT WM_TRAY_CALLBACK = WM_APP + 1;
static const UINT TIMER_ID = 1;
static const UINT_PTR TIMER_REFRESH = 2;

static NetworkMonitor g_netMon;
static SystemMonitor g_sysMon;
static FloatingWindow g_floatWnd;
static NOTIFYICONDATAW g_trayData = {};
static HWND g_mainHwnd = nullptr;
static HINSTANCE g_hInst = nullptr;
static bool g_floatVisible = false;

// ── Forward declarations ──
void ShowTrayContextMenu(HWND hwnd);
static void OpenSettingsDialog(HWND parent);
static void UpdateTray();
static void OnTimerTick();

// ── Tray icon creation ──
static HICON CreateTrayIcon() {
    return LoadIconW(g_hInst, MAKEINTRESOURCEW(IDI_APP));
}

// ── Tray setup ──
static bool SetupTray(HWND hwnd) {
    memset(&g_trayData, 0, sizeof(g_trayData));
    g_trayData.cbSize = sizeof(NOTIFYICONDATAW);
    g_trayData.hWnd = hwnd;
    g_trayData.uID = 1;
    g_trayData.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    g_trayData.uCallbackMessage = WM_TRAY_CALLBACK;
    g_trayData.hIcon = CreateTrayIcon();
    wcscpy_s(g_trayData.szTip, L"NetSpeedMonitor");
    return Shell_NotifyIconW(NIM_ADD, &g_trayData) != FALSE;
}

// ── Tray context menu ──
void ShowTrayContextMenu(HWND hwnd) {
    auto& s = AppSettings::Instance();
    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING, 1001, g_floatVisible ? L"隐藏悬浮窗" : L"显示悬浮窗");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING | (s.clickThrough ? MF_CHECKED : 0), 1005, L"鼠标穿透");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING | (s.autoStart ? MF_CHECKED : 0), 1002, L"开机自启");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, 1006, L"网络测速");
    AppendMenuW(menu, MF_STRING, 1007, L"更多工具");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, 1003, L"设置");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, 1004, L"退出");

    POINT pt;
    GetCursorPos(&pt);
    SetForegroundWindow(hwnd);
    int cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY, pt.x, pt.y, 0, hwnd, nullptr);
    DestroyMenu(menu);

    switch (cmd) {
    case 1001: // Toggle float
        g_floatWnd.Toggle();
        g_floatVisible = g_floatWnd.IsVisible();
        break;
    case 1002: { // Toggle auto-start
        auto& s = AppSettings::Instance();
        s.autoStart = !s.autoStart;
        s.ApplyAutoStart();
        s.Save();
        break;
    }
    case 1003: // Settings
        OpenSettingsDialog(hwnd);
        break;
    case 1004: // Exit
        DestroyWindow(hwnd); // triggers WM_DESTROY → NIM_DELETE → PostQuitMessage
        break;
    case 1005: { // Toggle click-through
        auto& s = AppSettings::Instance();
        s.clickThrough = !s.clickThrough;
        g_floatWnd.SetClickThrough(s.clickThrough);
        s.Save();
        break;
    }
    case 1006: { // Speed test — launch standalone tool
        wchar_t path[MAX_PATH];
        GetModuleFileNameW(nullptr, path, MAX_PATH);
        wchar_t* sep = wcsrchr(path, L'\\');
        if (sep) {
            *(sep + 1) = 0;
            wcscat_s(path, L"SpeedTest.exe");
            ShellExecuteW(nullptr, L"open", path, nullptr, nullptr, SW_SHOWNOACTIVATE);
        }
        break;
    }
    case 1007: // More tools — open external URL
        ShellExecuteW(nullptr, L"open", L"https://zwtaobo.pages.dev", nullptr, nullptr, SW_SHOWNOACTIVATE);
        break;
    }
}

// ── Settings Dialog ──

static INT_PTR CALLBACK SettingsDlgProc(HWND hDlg, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_INITDIALOG: {
        SetWindowTextW(hDlg, L"NetSpeedMonitor 设置");

        // Center the dialog on its monitor
        RECT dlgRc;
        GetWindowRect(hDlg, &dlgRc);
        int dw = dlgRc.right - dlgRc.left;
        int dh = dlgRc.bottom - dlgRc.top;
        HMONITOR hMon = MonitorFromWindow(hDlg, MONITOR_DEFAULTTONEAREST);
        MONITORINFO mi = { sizeof(mi) };
        if (GetMonitorInfoW(hMon, &mi)) {
            int cx = mi.rcWork.left + (mi.rcWork.right - mi.rcWork.left - dw) / 2;
            int cy = mi.rcWork.top + (mi.rcWork.bottom - mi.rcWork.top - dh) / 2;
            SetWindowPos(hDlg, nullptr, cx, cy, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        }

        SetDlgItemTextW(hDlg, IDC_STATIC_INTERVAL_LABEL, L"刷新间隔:");
        SetDlgItemTextW(hDlg, IDC_STATIC_INTERVAL_UNIT, L"秒");
        SetDlgItemTextW(hDlg, IDC_STATIC_OPACITY_LABEL, L"透明度:");
        SetDlgItemTextW(hDlg, IDC_STATIC_RADIUS_LABEL, L"圆角半径:");
        SetDlgItemTextW(hDlg, IDC_CLICKTHROUGH, L"鼠标穿透 (点击穿透)");
        SetDlgItemTextW(hDlg, IDC_AUTOSTART, L"开机自启");
        SetDlgItemTextW(hDlg, IDC_STATIC_EXCLUDE_LABEL, L"排除的接口:");
        SetDlgItemTextW(hDlg, IDOK, L"确定");
        SetDlgItemTextW(hDlg, IDCANCEL, L"取消");

        auto& s = AppSettings::Instance();
        auto* bak = new AppSettings(s);
        SetWindowLongPtrW(hDlg, DWLP_USER, (LONG_PTR)bak);

        SetDlgItemInt(hDlg, IDC_INTERVAL, s.refreshInterval, FALSE);
        SendDlgItemMessage(hDlg, IDC_OPACITY, TBM_SETRANGE, TRUE, MAKELPARAM(50, 100));
        SendDlgItemMessage(hDlg, IDC_OPACITY, TBM_SETPOS, TRUE, s.floatOpacityPercent);
        SetDlgItemInt(hDlg, IDC_CORNER, s.floatCornerRadius, FALSE);
        CheckDlgButton(hDlg, IDC_CLICKTHROUGH, s.clickThrough ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(hDlg, IDC_AUTOSTART, s.autoStart ? BST_CHECKED : BST_UNCHECKED);

        wchar_t buf[16];
        swprintf_s(buf, L"%d%%", s.floatOpacityPercent);
        SetDlgItemTextW(hDlg, IDC_OPACITY_VAL, buf);

        auto interfaces = NetworkMonitor::GetAvailableInterfaces();
        HWND list = GetDlgItem(hDlg, IDC_INTERFACE_LIST);
        for (auto& iface : interfaces) {
            int idx = (int)SendMessageW(list, LB_ADDSTRING, 0, (LPARAM)iface.description.c_str());
            if (s.excludedInterfaces.count(iface.description))
                SendMessageW(list, LB_SETSEL, TRUE, idx);
        }
        return TRUE;
    }

    case WM_HSCROLL: {
        if ((HWND)lp == GetDlgItem(hDlg, IDC_OPACITY)) {
            int pos = (int)SendDlgItemMessage(hDlg, IDC_OPACITY, TBM_GETPOS, 0, 0);
            wchar_t buf[16];
            swprintf_s(buf, L"%d%%", pos);
            SetDlgItemTextW(hDlg, IDC_OPACITY_VAL, buf);
        }
        return TRUE;
    }

    case WM_COMMAND:
        if (LOWORD(wp) == IDOK) {
            auto& s = AppSettings::Instance();
            s.refreshInterval = GetDlgItemInt(hDlg, IDC_INTERVAL, nullptr, FALSE);
            if (s.refreshInterval < 1) s.refreshInterval = 1;
            if (s.refreshInterval > 10) s.refreshInterval = 10;
            s.floatOpacityPercent = (int)SendDlgItemMessage(hDlg, IDC_OPACITY, TBM_GETPOS, 0, 0);
            s.floatCornerRadius = GetDlgItemInt(hDlg, IDC_CORNER, nullptr, FALSE);
            s.clickThrough = IsDlgButtonChecked(hDlg, IDC_CLICKTHROUGH) == BST_CHECKED;
            s.autoStart = IsDlgButtonChecked(hDlg, IDC_AUTOSTART) == BST_CHECKED;

            s.excludedInterfaces.clear();
            HWND list = GetDlgItem(hDlg, IDC_INTERFACE_LIST);
            int count = (int)SendMessageW(list, LB_GETCOUNT, 0, 0);
            auto interfaces = NetworkMonitor::GetAvailableInterfaces();
            for (int i = 0; i < count && i < (int)interfaces.size(); i++) {
                if (SendMessageW(list, LB_GETSEL, i, 0))
                    s.excludedInterfaces.insert(interfaces[i].description);
            }

            s.Save();
            s.ApplyAutoStart();
            g_netMon.SetExcludedInterfaces(s.excludedInterfaces);
            g_floatWnd.ApplySettings();

            KillTimer(g_mainHwnd, TIMER_REFRESH);
            SetTimer(g_mainHwnd, TIMER_REFRESH, s.refreshInterval * 1000, nullptr);

            delete (AppSettings*)GetWindowLongPtrW(hDlg, DWLP_USER);
            EndDialog(hDlg, IDOK);
        } else if (LOWORD(wp) == IDCANCEL) {
            delete (AppSettings*)GetWindowLongPtrW(hDlg, DWLP_USER);
            EndDialog(hDlg, IDCANCEL);
        }
        return TRUE;
    }
    return FALSE;
}

static void OpenSettingsDialog(HWND parent) {
    DialogBoxParamW(g_hInst, MAKEINTRESOURCEW(IDD_SETTINGS), parent, SettingsDlgProc, 0);
}

// ── Update tray icon text ──
static void UpdateTray() {
    auto& net = g_netMon;
    auto& sys = g_sysMon;
    auto upVal = SpeedFormatter::FormatSpeedValue(net.UploadSpeed);
    auto dnVal = SpeedFormatter::FormatSpeedValue(net.DownloadSpeed);
    auto upUnit = SpeedFormatter::FormatSpeedUnit(net.UploadSpeed);
    auto dnUnit = SpeedFormatter::FormatSpeedUnit(net.DownloadSpeed);
    auto totUp = SpeedFormatter::FormatSize(net.TotalUpload);
    auto totDn = SpeedFormatter::FormatSize(net.TotalDownload);

    // Limit IP & network to first entry (avoid 127-char truncation on last line)
    std::wstring firstIp = net.IPAddresses;
    auto commaPos = firstIp.find(L',');
    if (commaPos != std::wstring::npos) firstIp = firstIp.substr(0, commaPos);
    std::wstring shortNet = net.NetworkNames;
    auto plusPos = shortNet.find(L" + ");
    if (plusPos != std::wstring::npos) shortNet = shortNet.substr(0, plusPos);
    long long memBytes = (long long)(sys.MemoryTotalMB * 1024.0 * 1024.0);
    auto memTotalS = SpeedFormatter::FormatSize(memBytes);
    // Build rows (only line1 padded for alignment, rest flow naturally)
    auto pad12 = [](std::wstring s) -> std::wstring {
        if ((int)s.size() < 12) s.append(12 - s.size(), L' ');
        return s;
    };
    auto r1 = pad12(std::format(L"上行: {}{}", upVal, upUnit));
    auto r2 = pad12(std::format(L"下行: {}{}", dnVal, dnUnit));
    auto r3 = std::format(L"CPU: {}%", (int)sys.CpuUsage);
    auto r4 = std::format(L"内存: {:.0f}%/{}", sys.MemoryUsagePercent, memTotalS);
    auto r5 = std::format(L"上行: {}", totUp);
    auto r6 = std::format(L"下行: {}", totDn);
    // Visual width helper: CJK → 2, ASCII → 1
    auto visLen = [](const std::wstring& s) -> int {
        int len = 0;
        for (wchar_t c : s)
            len += (c >= 0x4E00 && c <= 0x9FFF) ? 2 : 1;
        return len;
    };

    // Separator + totals at the bottom (after 网卡/IP)
    std::wstring sep = L"── 开机至今 ──";

    // Center sep relative to the widest line
    int maxVis = std::max({
        visLen(r1 + L"  " + r2), visLen(r3 + L"  " + r4),
        visLen(L"网卡: " + shortNet), visLen(L"IP: " + firstIp),
        visLen(r5 + L"  " + r6)
    });
    int sepVis = visLen(sep);
    if (sepVis < maxVis) {
        int padLeft = (maxVis - sepVis) / 2;
        if (padLeft > 0) sep = std::wstring(padLeft, L' ') + sep;
    }

    // Network + IP on separate lines; trim if tooltip exceeds 127
    auto tooltip = r1 + L"  " + r2 + L"\n" + r3 + L"  " + r4 + L"\n" +
                   L"网卡: " + shortNet + L"\nIP: " + firstIp + L"\n" + sep + L"\n" + r5 + L"  " + r6;
    auto rebuild = [&] {
        tooltip = r1 + L"  " + r2 + L"\n" + r3 + L"  " + r4 + L"\n" +
                  L"网卡: " + shortNet + L"\nIP: " + firstIp + L"\n" + sep + L"\n" + r5 + L"  " + r6;
    };
    if (tooltip.size() > 127) {
        sep = L"-- 开机至今 --";
        rebuild();
    }
    if (tooltip.size() > 127) {
        int over = (int)tooltip.size() - 127;
        int netLen = (int)shortNet.size();
        int trim = std::min(netLen, over);
        shortNet = shortNet.substr(0, netLen - trim);
        rebuild();
    }

    NOTIFYICONDATAW nid = {};
    nid.cbSize = sizeof(nid);
    nid.hWnd = g_mainHwnd;
    nid.uID = 1;
    nid.uFlags = NIF_TIP;
    wcscpy_s(nid.szTip, tooltip.c_str());
    Shell_NotifyIconW(NIM_MODIFY, &nid);
}

// ── Timer tick ──
static void OnTimerTick() {
    g_netMon.Refresh();
    g_sysMon.Refresh();

    if (g_floatVisible) {
        g_floatWnd.UpdateStats(g_netMon.UploadSpeed, g_netMon.DownloadSpeed);
        g_floatWnd.UpdateSystemStats(g_sysMon.CpuUsage, g_sysMon.MemoryUsagePercent);
    }

    UpdateTray();
}

// ── Window proc for main hidden window ──
static LRESULT CALLBACK MainWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE:
        SetTimer(hwnd, TIMER_REFRESH, AppSettings::Instance().refreshInterval * 1000, nullptr);
        return 0;

    case WM_TIMER:
        if (wp == TIMER_REFRESH) OnTimerTick();
        return 0;

    case WM_TRAY_CALLBACK:
        if (lp == WM_RBUTTONUP) {
            ShowTrayContextMenu(hwnd);
        } else if (lp == WM_LBUTTONDBLCLK) {
            g_floatWnd.Toggle();
            g_floatVisible = g_floatWnd.IsVisible();
        }
        return 0;

    case WM_DESTROY:
        KillTimer(hwnd, TIMER_REFRESH);
        Shell_NotifyIconW(NIM_DELETE, &g_trayData);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(hwnd, msg, wp, lp);
}

// ── Entry point ──
int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int) {
    g_hInst = hInst;

    // Initialize common controls (for trackbar etc.)
    INITCOMMONCONTROLSEX icc = { sizeof(icc), ICC_WIN95_CLASSES };
    InitCommonControlsEx(&icc);

    // Single-instance mutex
    HANDLE mutex = CreateMutexW(nullptr, TRUE, L"NetSpeedMonitorCPP_Mutex");
    if (!mutex || GetLastError() == ERROR_ALREADY_EXISTS) {
        if (mutex) CloseHandle(mutex);
        return 0;
    }

    // Load settings
    AppSettings::Instance().Load();

    // Register main window class
    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = MainWndProc;
    wc.hInstance = hInst;
    wc.lpszClassName = L"NetSpeedMonitorMain";
    RegisterClassExW(&wc);

    // Create main hidden window
    g_mainHwnd = CreateWindowExW(0, L"NetSpeedMonitorMain", L"NetSpeedMonitor",
        WS_OVERLAPPEDWINDOW, 0, 0, 0, 0, nullptr, nullptr, hInst, nullptr);

    if (!g_mainHwnd) {
        CloseHandle(mutex);
        return 1;
    }

    // Setup tray
    if (!SetupTray(g_mainHwnd)) {
        CloseHandle(mutex);
        return 1;
    }

    // Create floating window
    g_floatWnd.Create(hInst);
    g_floatWnd.Show();
    g_floatVisible = true;

    // Apply excluded interfaces
    g_netMon.SetExcludedInterfaces(AppSettings::Instance().excludedInterfaces);

    // Apply auto-start
    AppSettings::Instance().ApplyAutoStart();

    // Message loop
    MSG msg;
    while (GetMessage(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    g_floatWnd.Hide();
    CloseHandle(mutex);
    return 0;
}
