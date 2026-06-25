#include "SystemMonitor.h"

SystemMonitor::SystemMonitor() {
    // Initialize with a first read to set baseline
    FILETIME idle, kernel, user;
    GetSystemTimes(&idle, &kernel, &user);
    prevIdle_ = ((ULONGLONG)idle.dwHighDateTime << 32) | idle.dwLowDateTime;
    prevKernel_ = ((ULONGLONG)kernel.dwHighDateTime << 32) | kernel.dwLowDateTime;
    prevUser_ = ((ULONGLONG)user.dwHighDateTime << 32) | user.dwLowDateTime;
}

void SystemMonitor::Refresh() {
    // ── CPU via GetSystemTimes ──
    FILETIME idle, kernel, user;
    GetSystemTimes(&idle, &kernel, &user);

    ULONGLONG idleNow = ((ULONGLONG)idle.dwHighDateTime << 32) | idle.dwLowDateTime;
    ULONGLONG kernelNow = ((ULONGLONG)kernel.dwHighDateTime << 32) | kernel.dwLowDateTime;
    ULONGLONG userNow = ((ULONGLONG)user.dwHighDateTime << 32) | user.dwLowDateTime;

    ULONGLONG idleDelta = idleNow - prevIdle_;
    ULONGLONG kernelDelta = kernelNow - prevKernel_;
    ULONGLONG userDelta = userNow - prevUser_;
    ULONGLONG totalDelta = kernelDelta + userDelta;

    if (totalDelta > 0)
        CpuUsage = 100.0 - (100.0 * idleDelta / totalDelta);
    else
        CpuUsage = 0;

    prevIdle_ = idleNow;
    prevKernel_ = kernelNow;
    prevUser_ = userNow;

    // ── Memory via GlobalMemoryStatusEx ──
    MEMORYSTATUSEX mem = { sizeof(MEMORYSTATUSEX) };
    if (GlobalMemoryStatusEx(&mem)) {
        MemoryTotalMB = (double)mem.ullTotalPhys / (1024.0 * 1024.0);
        MemoryUsedMB = (double)(mem.ullTotalPhys - mem.ullAvailPhys) / (1024.0 * 1024.0);
        MemoryUsagePercent = mem.dwMemoryLoad;
    }
}
