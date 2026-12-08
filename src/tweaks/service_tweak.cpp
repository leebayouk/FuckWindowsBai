#include "tweaks/service_tweak.hpp"
#include "core/snapshot.hpp"
#include "core/win_raii.hpp"

namespace maxopt {

namespace {
constexpr const wchar_t* kProtectedServices[] = {
    L"vgc", L"vgk", L"EventLog", L"BFE", L"mpssvc", L"CryptSvc",
    L"Dhcp", L"Dnscache", L"NlaSvc", L"WinDefend", L"SecurityHealthService",
    L"AppXSvc", L"InstallService", L"GamingServices", L"GamingServicesNet",
    L"TrustedInstaller", L"RpcSs", L"DcomLaunch", L"PlugPlay", L"AudioSrv"
};

std::optional<DWORD> query_service_start_type(SC_HANDLE scm, const wchar_t* name) {
    UniqueScHandle svc(OpenServiceW(scm, name, SERVICE_QUERY_CONFIG));
    if (!svc) return std::nullopt;
    DWORD needed = 0;
    QueryServiceConfigW(svc.h, nullptr, 0, &needed);
    if (needed == 0) return std::nullopt;
    std::vector<BYTE> buf(needed);
    auto* cfg = reinterpret_cast<QUERY_SERVICE_CONFIGW*>(buf.data());
    if (!QueryServiceConfigW(svc.h, cfg, needed, &needed)) return std::nullopt;
    return cfg->dwStartType;
}
} // namespace

ServiceDebloatTweak::ServiceDebloatTweak(
    std::wstring id, std::wstring name, std::wstring desc,
    std::wstring what, std::wstring safety, std::vector<std::wstring> services, bool optional)
    : id_(std::move(id)), name_(std::move(name)), desc_(std::move(desc)),
      what_(std::move(what)), safety_(std::move(safety)), services_(std::move(services)), optional_(optional) {}

bool ServiceDebloatTweak::is_protected_service(const std::wstring& svc) {
    for (const wchar_t* p : kProtectedServices) {
        if (_wcsicmp(svc.c_str(), p) == 0) return true;
    }
    return false;
}

TweakState ServiceDebloatTweak::inspect(std::wstring& detail_out) {
    UniqueScHandle scm(OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT));
    if (!scm) {
        detail_out = L"SCM access denied";
        return TweakState::Error;
    }

    size_t present = 0;
    size_t disabled = 0;
    for (const auto& s : services_) {
        auto st = query_service_start_type(scm.h, s.c_str());
        if (!st) continue;
        ++present;
        if (*st == SERVICE_DISABLED) ++disabled;
    }

    if (present == 0) {
        detail_out = L"None of these services are installed on this SKU";
        return TweakState::Applied;
    }
    detail_out = std::to_wstring(disabled) + L"/" + std::to_wstring(present) + L" services disabled";
    if (disabled == present) return TweakState::Applied;
    if (disabled > 0) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult ServiceDebloatTweak::apply(SnapshotManager& snap) {
    UniqueScHandle scm(OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT));
    if (!scm) return {false, false, L"OpenSCManagerW failed: " + reg::format_win32_error(GetLastError())};

    size_t changed = 0;
    for (const auto& s : services_) {
        if (is_protected_service(s)) continue;

        auto orig = query_service_start_type(scm.h, s.c_str());
        if (!orig) continue;
        snap.record_service(s, *orig);

        UniqueScHandle svc(OpenServiceW(scm.h, s.c_str(), SERVICE_CHANGE_CONFIG | SERVICE_STOP));
        if (!svc) continue;

        SERVICE_STATUS st{};
        ControlService(svc.h, SERVICE_CONTROL_STOP, &st);

        if (ChangeServiceConfigW(svc.h, SERVICE_NO_CHANGE, SERVICE_DISABLED, SERVICE_NO_CHANGE,
                                 nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr)) {
            ++changed;
        }
    }
    return {true, false, L"Disabled " + std::to_wstring(changed) + L" non-essential service(s)"};
}

TweakResult ServiceDebloatTweak::revert(SnapshotManager& snap) {
    UniqueScHandle scm(OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT));
    if (!scm) return {false, false, L"OpenSCManagerW failed: " + reg::format_win32_error(GetLastError())};

    size_t restored = 0;
    for (const auto& s : services_) {
        if (is_protected_service(s)) continue;
        DWORD target = snap.find_service_start(s).value_or(SERVICE_DEMAND_START);
        UniqueScHandle svc(OpenServiceW(scm.h, s.c_str(), SERVICE_CHANGE_CONFIG));
        if (!svc) continue;
        if (ChangeServiceConfigW(svc.h, SERVICE_NO_CHANGE, target, SERVICE_NO_CHANGE,
                                 nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr)) {
            ++restored;
        }
    }
    return {true, false, L"Restored start type on " + std::to_wstring(restored) + L" service(s)"};
}

} // namespace maxopt
