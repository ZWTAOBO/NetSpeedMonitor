#pragma once
#include <windows.h>

class FloatingWindow {
public:
    FloatingWindow();
    ~FloatingWindow();

    bool Create(HINSTANCE hInst);
    void Show();
    void Hide();
    void Toggle();
    bool IsVisible() const { return visible_; }

    void UpdateStats(double uploadSpeed, double downloadSpeed);
    void UpdateSystemStats(double cpuUsage, double memPct);
    void ApplySettings();
    void SetClickThrough(bool enable);
    void SetCornerRadius(int radius);

    HWND Handle() const { return hwnd_; }

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);

    HWND hwnd_ = nullptr;
    bool visible_ = false;
    bool dragging_ = false;
    bool showingMenu_ = false;
    int dragStartX_ = 0, dragStartY_ = 0;

    double uploadSpeed_ = 0;
    double downloadSpeed_ = 0;
    double cpuUsage_ = 0;
    double memUsagePct_ = 0;

    // Colors
    static constexpr COLORREF kBgColor = 0x303030;        // RGB(48,48,48)
    static constexpr COLORREF kUpColor = RGB(0, 200, 83);
    static constexpr COLORREF kDownColor = RGB(0, 184, 255);
    static constexpr COLORREF kSysColor = RGB(180, 180, 180); // system info color

    // Layout gaps (positions computed dynamically from text extents)
    static constexpr int kWidth = 200;
    static constexpr int kHeight = 55;
    static constexpr int kMargin = 10;
    static constexpr int kGapAV = 3;   // arrow → value
    static constexpr int kGapVU = 3;   // value → unit
    static constexpr int kGapMid = 12; // upload ↔ download
    static constexpr int kLineGap = 10; // vertical gap between lines
    static constexpr UINT kTopmostTimerId = 1001;

    void Draw(HDC hdc);
};
