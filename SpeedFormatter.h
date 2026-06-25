#pragma once
#include <string>
#include <cstdio>

struct SpeedFormatter {
    // "0.00", "1.50", " 125" (4 chars, padded)
    static std::wstring FormatSpeedValue(double bytesPerSec) {
        double kb = bytesPerSec / 1024.0;
        double val;
        if (kb >= 1024.0)
            val = kb / 1024.0; // MB
        else
            val = kb;          // KB

        wchar_t buf[32];
        if (val < 10.0)
            swprintf(buf, 32, L"%.2f", val);
        else if (val < 100.0)
            swprintf(buf, 32, L"%.1f", val);
        else
            swprintf(buf, 32, L"%.0f", val);

        std::wstring s = buf;
        // Pad to 4 chars
        if (s.size() < 4) s = std::wstring(4 - s.size(), L' ') + s;
        return s;
    }

    // "KB/s" or "MB/s"
    static std::wstring FormatSpeedUnit(double bytesPerSec) {
        double kb = bytesPerSec / 1024.0;
        return (kb >= 1024.0) ? L"MB/s" : L"KB/s";
    }

    // Full + unit: "0.00 KB/s"
    static std::wstring FormatSpeed(double bytesPerSec) {
        return FormatSpeedValue(bytesPerSec) + L" " + FormatSpeedUnit(bytesPerSec);
    }

    // "↑ 0.00 KB/s"
    static std::wstring FormatUpload(double bytesPerSec) {
        return L"\u2191 " + FormatSpeed(bytesPerSec);
    }

    // "↓ 0.00 KB/s"
    static std::wstring FormatDownload(double bytesPerSec) {
        return L"\u2193 " + FormatSpeed(bytesPerSec);
    }

    // Compact tray: "↑15K ↓23K" or "↑1.2M ↓3.4M" (bytes based)
    static std::wstring FormatTray(double up, double down) {
        auto fmtOne = [](double b) -> std::wstring {
            long long kb = (long long)(b / 1024.0);
            wchar_t buf[32];
            if (kb >= 1024)
                swprintf(buf, 32, L"%.1fM", kb / 1024.0);
            else
                swprintf(buf, 32, L"%lldK", kb);
            return buf;
        };
        wchar_t buf[64];
        swprintf(buf, 64, L"\u2191%s \u2193%s", fmtOne(up).c_str(), fmtOne(down).c_str());
        return buf;
    }

    // Total traffic: "1.2 GB"
    static std::wstring FormatSize(long long bytes) {
        static const wchar_t* units[] = { L"B", L"KB", L"MB", L"GB", L"TB" };
        if (bytes < 0) return L"0 B";
        double v = (double)bytes;
        int u = 0;
        while (v >= 1024.0 && u < 4) { v /= 1024.0; u++; }
        wchar_t buf[32];
        if (u == 0)
            swprintf(buf, 32, L"%.0f %s", v, units[u]);
        else
            swprintf(buf, 32, L"%.1f %s", v, units[u]);
        return buf;
    }
};
