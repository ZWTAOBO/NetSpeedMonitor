#include "Settings.h"
#include <fstream>
#include <sstream>
#include <shlobj.h>
#include <winreg.h>
#include <format>

#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "advapi32.lib")

static const wchar_t* REG_AUTO_START_KEY = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const wchar_t* REG_AUTO_START_NAME = L"NetSpeedMonitorCPP";

std::wstring AppSettings::GetPath() {
    wchar_t path[MAX_PATH] = {};
    SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, path);
    std::wstring dir = std::wstring(path) + L"\\NetSpeedMonitorCPP";
    CreateDirectoryW(dir.c_str(), nullptr);
    return dir + L"\\settings.cfg";
}

void AppSettings::Load() {
    auto file = GetPath();
    std::ifstream in(file);
    if (!in.is_open()) return;

    std::string line;
    while (std::getline(in, line)) {
        auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = line.substr(0, eq);
        std::string val = line.substr(eq + 1);

        if (key == "refreshInterval") refreshInterval = std::stoi(val);
        else if (key == "floatOpacityPercent") floatOpacityPercent = std::stoi(val);
        else if (key == "floatCornerRadius") floatCornerRadius = std::stoi(val);
        else if (key == "clickThrough") clickThrough = (val == "1");
        else if (key == "autoStart") autoStart = (val == "1");
        else if (key == "floatX") floatX = std::stoi(val);
        else if (key == "floatY") floatY = std::stoi(val);
        else if (key == "exclude" && !val.empty()) {
            int len = MultiByteToWideChar(CP_UTF8, 0, val.c_str(), (int)val.size(), nullptr, 0);
            std::wstring wv(len, 0);
            MultiByteToWideChar(CP_UTF8, 0, val.c_str(), (int)val.size(), &wv[0], len);
            excludedInterfaces.insert(wv);
        }
    }
}

void AppSettings::Save() {
    auto file = GetPath();
    std::ofstream out(file);
    if (!out.is_open()) return;

    auto w2m = [](const std::wstring& ws) -> std::string {
        int len = WideCharToMultiByte(CP_UTF8, 0, ws.c_str(), (int)ws.size(), nullptr, 0, nullptr, nullptr);
        std::string s(len, 0);
        WideCharToMultiByte(CP_UTF8, 0, ws.c_str(), (int)ws.size(), &s[0], len, nullptr, nullptr);
        return s;
    };

    out << "refreshInterval=" << refreshInterval << "\n";
    out << "floatOpacityPercent=" << floatOpacityPercent << "\n";
    out << "floatCornerRadius=" << floatCornerRadius << "\n";
    out << "clickThrough=" << (clickThrough ? "1" : "0") << "\n";
    out << "autoStart=" << (autoStart ? "1" : "0") << "\n";
    out << "floatX=" << floatX << "\n";
    out << "floatY=" << floatY << "\n";
    for (auto& e : excludedInterfaces)
        out << "exclude=" << w2m(e) << "\n";
}

void AppSettings::ApplyAutoStart() const {
    HKEY key;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, REG_AUTO_START_KEY, 0, KEY_SET_VALUE, &key) != ERROR_SUCCESS)
        return;

    if (autoStart) {
        wchar_t path[MAX_PATH];
        GetModuleFileNameW(nullptr, path, MAX_PATH);
        std::wstring cmd = L"\"" + std::wstring(path) + L"\"";
        RegSetValueExW(key, REG_AUTO_START_NAME, 0, REG_SZ,
            (const BYTE*)cmd.c_str(), (DWORD)((cmd.size() + 1) * sizeof(wchar_t)));
    } else {
        RegDeleteValueW(key, REG_AUTO_START_NAME);
    }
    RegCloseKey(key);
}
