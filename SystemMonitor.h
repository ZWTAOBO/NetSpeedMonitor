#pragma once
#include <windows.h>

class SystemMonitor {
public:
    SystemMonitor();
    void Refresh();

    double CpuUsage = 0;       // 0.0-100.0
    double MemoryUsedMB = 0;
    double MemoryTotalMB = 0;
    double MemoryUsagePercent = 0;

private:
    ULONGLONG prevIdle_ = 0;
    ULONGLONG prevKernel_ = 0;
    ULONGLONG prevUser_ = 0;
};
