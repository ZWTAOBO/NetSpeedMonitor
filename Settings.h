#pragma once
#include <string>
#include <unordered_set>
#include <vector>

struct AppSettings {
    int refreshInterval = 2;
    int floatOpacityPercent = 60;   // 50-100
    int floatCornerRadius = 4;
    bool clickThrough = false;
    bool autoStart = false;
    int floatX = 0;
    int floatY = 0;
    std::unordered_set<std::wstring> excludedInterfaces;

    void Load();
    void Save();
    void ApplyAutoStart() const;

    static AppSettings& Instance() {
        static AppSettings s;
        return s;
    }

private:
    static std::wstring GetPath();
};
