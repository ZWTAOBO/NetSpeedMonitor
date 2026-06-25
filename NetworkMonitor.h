#pragma once
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <iphlpapi.h>

#pragma comment(lib, "iphlpapi.lib")

struct InterfaceInfo {
    std::wstring name;
    std::wstring description;
    std::wstring type;
    bool operational = false;
};

class NetworkMonitor {
public:
    NetworkMonitor();
    void Refresh();
    void SetExcludedInterfaces(const std::unordered_set<std::wstring>& descs);

    double UploadSpeed = 0;
    double DownloadSpeed = 0;
    long long TotalUpload = 0;
    long long TotalDownload = 0;
    std::wstring NetworkNames;
    std::wstring IPAddresses;

    static std::vector<InterfaceInfo> GetAvailableInterfaces();

private:
    struct IfStats {
        long long prevSent = 0;
        long long prevRecv = 0;
    };

    std::unordered_map<std::wstring, IfStats> stats_;
    std::unordered_set<std::wstring> excluded_;
    ULONGLONG prevTick_ = 0;
};
