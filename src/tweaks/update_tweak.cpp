#include "tweaks/update_tweak.hpp"
#include "core/snapshot.hpp"
#include "core/win_raii.hpp"

#include <taskschd.h>

namespace maxopt {

namespace {
struct WuRule {
    const wchar_t* subkey;
    const wchar_t* value;
    DWORD target;
};

const WuRule kWuPolicies[] = {
    {L"SOFTWARE\\Policies\\Microsoft\\Windows\\WindowsUpdate\\AU", L"NoAutoUpdate", 1},
    {L"SOFTWARE\\Policies\\Microsoft\\Windows\\WindowsUpdate\\AU", L"AUOptions", 1},
    {L"SOFTWARE\\Policies\\Microsoft\\Windows\\WindowsUpdate", L"ExcludeWUDriversInQualityUpdate", 1},
    {L"SOFTWARE\\Policies\\Microsoft\\Windows\\WindowsUpdate", L"DoNotConnectToWindowsUpdateInternetLocations", 1}
};

constexpr const wchar_t* kWuServices[] = {L"wuauserv", L"UsoSvc"};

constexpr const wchar_t* kWuTasks[] = {
    L"Schedule Scan",
    L"Schedule Scan Static Task",
    L"USO_UxBroker"
};

size_t set_wu_tasks(bool enable) {
    ComPtr<ITaskService> svc;
    if (FAILED(CoCreateInstance(CLSID_TaskScheduler, nullptr, CLSCTX_INPROC_SERVER, IID_ITaskService,
                                reinterpret_cast<void**>(svc.put()))) || !svc) return 0;
    VARIANT empty{};
    VariantInit(&empty);
    if (FAILED(svc->Connect(empty, empty, empty, empty))) return 0;

    ComPtr<ITaskFolder> folder;
    BstrGuard fpath(L"\\Microsoft\\Windows\\UpdateOrchestrator");
    if (FAILED(svc->GetFolder(fpath, folder.put())) || !folder) return 0;

    size_t changed = 0;
    for (const wchar_t* name : kWuTasks) {
        ComPtr<IRegisteredTask> task;
        BstrGuard tname(name);
        if (FAILED(folder->GetTask(tname, task.put())) || !task) continue;
        if (SUCCEEDED(task->put_Enabled(enable ? VARIANT_TRUE : VARIANT_FALSE))) ++changed;
    }
    return changed;
}
} // namespace

TweakState WindowsUpdateDisablerTweak::inspect(std::wstring& detail_out) {
    size_t hits = 0;
    constexpr size_t total = sizeof(kWuPolicies) / sizeof(kWuPolicies[0]);
    for (const auto& r : kWuPolicies) {
        auto v = reg::read_dword(HKEY_LOCAL_MACHINE, r.subkey, r.value);
        if (v && *v == r.target) ++hits;
    }
    detail_out = std::to_wstring(hits) + L"/" + std::to_wstring(total) + L" Windows Update block policies active";
    if (hits == total) return TweakState::Applied;
    if (hits > 0) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult WindowsUpdateDisablerTweak::apply(SnapshotManager& snap) {
    size_t ok = 0;
    for (const auto& r : kWuPolicies) {
        snap.record_reg_dword(HKEY_LOCAL_MACHINE, r.subkey, r.value);
        if (reg::write_dword(HKEY_LOCAL_MACHINE, r.subkey, r.value, r.target) == ERROR_SUCCESS) ++ok;
    }

    size_t svcs = 0;
    UniqueScHandle scm(OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT));
    if (scm) {
        for (const wchar_t* s : kWuServices) {
            std::wstring key = std::wstring(L"SYSTEM\\CurrentControlSet\\Services\\") + s;
            snap.record_reg_dword(HKEY_LOCAL_MACHINE, key.c_str(), L"Start");
            UniqueScHandle sh(OpenServiceW(scm.h, s, SERVICE_CHANGE_CONFIG | SERVICE_STOP));
            if (sh) {
                SERVICE_STATUS st{};
                ControlService(sh.h, SERVICE_CONTROL_STOP, &st);
                if (ChangeServiceConfigW(sh.h, SERVICE_NO_CHANGE, SERVICE_DISABLED, SERVICE_NO_CHANGE,
                                         nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr)) {
                    ++svcs;
                }
            } else if (reg::write_dword(HKEY_LOCAL_MACHINE, key.c_str(), L"Start", 4) == ERROR_SUCCESS) {
                ++svcs;
            }
        }
    }

    size_t tasks = set_wu_tasks(false);
    return {ok > 0, true, L"Disabled Windows Update (" + std::to_wstring(ok) + L" policies, " +
                          std::to_wstring(svcs) + L" services, " + std::to_wstring(tasks) + L" tasks)"};
}

TweakResult WindowsUpdateDisablerTweak::revert(SnapshotManager& snap) {
    for (const auto& r : kWuPolicies) {
        auto rec = snap.find_reg(HKEY_LOCAL_MACHINE, r.subkey, r.value);
        if (rec && rec->existed) reg::write_dword(HKEY_LOCAL_MACHINE, r.subkey, r.value, rec->dword_val);
        else reg::delete_value(HKEY_LOCAL_MACHINE, r.subkey, r.value);
    }

    UniqueScHandle scm(OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT));
    for (const wchar_t* s : kWuServices) {
        std::wstring key = std::wstring(L"SYSTEM\\CurrentControlSet\\Services\\") + s;
        DWORD target = SERVICE_DEMAND_START;
        if (auto rec = snap.find_reg(HKEY_LOCAL_MACHINE, key.c_str(), L"Start"); rec && rec->existed) {
            target = rec->dword_val;
        }
        if (scm) {
            UniqueScHandle sh(OpenServiceW(scm.h, s, SERVICE_CHANGE_CONFIG));
            if (sh) {
                ChangeServiceConfigW(sh.h, SERVICE_NO_CHANGE, target, SERVICE_NO_CHANGE,
                                     nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
            }
        }
        reg::write_dword(HKEY_LOCAL_MACHINE, key.c_str(), L"Start", target);
    }

    set_wu_tasks(true);
    return {true, true, L"Re-enabled Windows Update policies, services, and scheduled tasks"};
}

} // namespace maxopt
