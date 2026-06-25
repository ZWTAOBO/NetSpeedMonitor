#define WIN32_LEAN_AND_MEAN
#define NOMINMAX

// Include order matters: winsock2 before windows headers
#include <winsock2.h>
#include <ws2tcpip.h>   // inet_ntop
#include <iphlpapi.h>   // MIB_IF_ROW2, GetIfEntry2 (via ifdef.h)
#include "NetworkMonitor.h"
#include <vector>
#include <set>

#pragma comment(lib, "iphlpapi.lib")
#pragma comment(lib, "ws2_32.lib")

NetworkMonitor::NetworkMonitor() {}

static std::wstring ToWide(const std::string& s) {
    if (s.empty()) return {};
    int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    std::wstring w(len, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &w[0], len);
    return w;
}

std::vector<InterfaceInfo> NetworkMonitor::GetAvailableInterfaces() {
    std::vector<InterfaceInfo> result;
    ULONG bufLen = 0;
    GetAdaptersAddresses(AF_UNSPEC, 0, nullptr, nullptr, &bufLen);
    if (bufLen == 0) return result;

    std::vector<BYTE> buf(bufLen);
    auto paa = (PIP_ADAPTER_ADDRESSES)buf.data();
    if (GetAdaptersAddresses(AF_UNSPEC, 0, nullptr, paa, &bufLen) != NO_ERROR)
        return result;

    for (auto p = paa; p; p = p->Next) {
        if (p->IfType == IF_TYPE_SOFTWARE_LOOPBACK) continue;
        InterfaceInfo info;
        info.name = p->AdapterName ? ToWide(p->AdapterName) : L"";
        info.description = p->Description ? std::wstring(p->Description) : L"";
        info.type = std::to_wstring(p->IfType);
        info.operational = (p->OperStatus == IfOperStatusUp);
        result.push_back(std::move(info));
    }
    return result;
}

void NetworkMonitor::SetExcludedInterfaces(const std::unordered_set<std::wstring>& descs) {
    excluded_ = descs;
    stats_.clear();
    prevTick_ = 0;
}

void NetworkMonitor::Refresh() {
    ULONG bufLen = 0;
    GetAdaptersAddresses(AF_UNSPEC, 0, nullptr, nullptr, &bufLen);
    if (bufLen == 0) return;

    std::vector<BYTE> buf(bufLen);
    auto paa = (PIP_ADAPTER_ADDRESSES)buf.data();
    if (GetAdaptersAddresses(AF_UNSPEC, 0, nullptr, paa, &bufLen) != NO_ERROR)
        return;

    ULONGLONG now = GetTickCount64();
    double elapsed = (prevTick_ == 0) ? 0 : (double)(now - prevTick_) / 1000.0;

    double sumSent = 0, sumRecv = 0;
    long long totalSent = 0, totalRecv = 0;
    std::vector<std::wstring> activeNames, activeIPs;
    std::set<std::wstring> seenMACs;

    for (auto p = paa; p; p = p->Next) {
        if (p->IfType == IF_TYPE_SOFTWARE_LOOPBACK) continue;
        if (p->OperStatus != IfOperStatusUp) continue;

        std::wstring desc = p->Description ? std::wstring(p->Description) : L"";
        if (!excluded_.empty() && excluded_.count(desc)) continue;

        // MAC dedup
        std::wstring mac;
        if (p->PhysicalAddressLength > 0) {
            wchar_t macBuf[64] = {};
            for (ULONG i = 0; i < p->PhysicalAddressLength; i++) {
                swprintf_s(macBuf + wcslen(macBuf), 64 - wcslen(macBuf), L"%02X", p->PhysicalAddress[i]);
            }
            mac = macBuf;
        }

        if (mac.empty()) {
            if (!seenMACs.insert(L"__nomac:" + desc).second) continue;
        } else {
            if (!seenMACs.insert(mac).second) continue;
        }

        // Get byte counts via GetIfEntry2
        MIB_IF_ROW2 row = {};
        row.InterfaceIndex = p->IfIndex;
        bool hasTraffic = false;
        if (GetIfEntry2(&row) == NO_ERROR) {
            long long curSent = (long long)row.OutOctets;
            long long curRecv = (long long)row.InOctets;
            totalSent += curSent;
            totalRecv += curRecv;

            std::wstring key = p->AdapterName ? ToWide(p->AdapterName) : L"";
            auto it = stats_.find(key);
            if (it != stats_.end()) {
                long long dSent = std::max(0LL, curSent - it->second.prevSent);
                long long dRecv = std::max(0LL, curRecv - it->second.prevRecv);
                hasTraffic = (dSent > 0 || dRecv > 0);
                if (elapsed > 0) {
                    sumSent += (double)dSent / elapsed;
                    sumRecv += (double)dRecv / elapsed;
                }
                it->second.prevSent = curSent;
                it->second.prevRecv = curRecv;
            } else {
                stats_[key] = { curSent, curRecv };
            }
        }

        // Only show interfaces that are actively transferring data
        if (hasTraffic) {
            activeNames.push_back(desc);

            // Collect IPs (must match active interface)
            std::vector<std::wstring> v4, v6;
            for (auto ua = p->FirstUnicastAddress; ua; ua = ua->Next) {
                auto sa = ua->Address.lpSockaddr;
                if (!sa) continue;
                char buf[128] = {};
                if (sa->sa_family == AF_INET) {
                    inet_ntop(AF_INET, &((sockaddr_in*)sa)->sin_addr, buf, sizeof(buf));
                    v4.push_back(ToWide(buf));
                } else if (sa->sa_family == AF_INET6) {
                    inet_ntop(AF_INET6, &((sockaddr_in6*)sa)->sin6_addr, buf, sizeof(buf));
                    v6.push_back(ToWide(buf));
                }
            }
            auto& ips = v4.empty() ? v6 : v4;
            for (auto& ip : ips)
                activeIPs.push_back(ip);
        }
    }

    // Clean stale interfaces
    std::set<std::wstring> currentNames;
    for (auto p = paa; p; p = p->Next) {
        if (p->AdapterName) currentNames.insert(ToWide(p->AdapterName));
    }
    for (auto it = stats_.begin(); it != stats_.end(); ) {
        if (!currentNames.count(it->first)) it = stats_.erase(it);
        else ++it;
    }

    // Per-boot traffic: raw counter from GetIfEntry2 = total bytes since boot
    TotalUpload = totalSent;
    TotalDownload = totalRecv;

    UploadSpeed = sumSent;
    DownloadSpeed = sumRecv;

    NetworkNames.clear();
    for (size_t i = 0; i < activeNames.size(); i++) {
        // Use actual interface description (not keyword-shortened)
        std::wstring n = activeNames[i];
        // Trim at common vendor suffixes to keep it readable
        auto trimAt = [&](const std::wstring& marker) {
            auto p = n.find(marker);
            if (p != std::wstring::npos) n = n.substr(0, p);
        };
        trimAt(L"#");     // "#2" style suffix from some virtual adapters
        // Remove trailing whitespace
        while (!n.empty() && (n.back() == L' ' || n.back() == L'\t'))
            n.pop_back();

        if (!NetworkNames.empty()) NetworkNames += L" + ";
        NetworkNames += n;
    }
    if (NetworkNames.empty()) NetworkNames = L"N/A";

    IPAddresses.clear();
    for (size_t i = 0; i < activeIPs.size(); i++) {
        if (!IPAddresses.empty()) IPAddresses += L", ";
        IPAddresses += activeIPs[i];
    }
    if (IPAddresses.empty()) IPAddresses = L"N/A";

    prevTick_ = now;
}
