#include "tweaks/defender_tweak.hpp"
#include "core/snapshot.hpp"
#include "core/win_raii.hpp"

#include <taskschd.h>

namespace maxopt {

namespace {
struct DefRule {
    HKEY root;
    const wchar_t* subkey;
    const wchar_t* value;
    DWORD target;
};

const DefRule kLowCpuRules[] = {
    {HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows Defender\\Scan", L"AvgCPULoadFactor", 15},
    {HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows Defender\\Spynet", L"SpynetReporting", 0},
    {HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows Defender\\Spynet", L"SubmitSamplesConsent", 2}
};

const DefRule kDisableDefRules[] = {
    {HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows Defender", L"DisableAntiSpyware", 1},
    {HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows Defender", L"DisableAntiVirus", 1},
    {HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows Defender\\Real-Time Protection", L"DisableRealtimeMonitoring", 1},
    {HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows Defender\\Real-Time Protection", L"DisableBehaviorMonitoring", 1},
    {HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows Defender\\Real-Time Protection", L"DisableOnAccessProtection", 1},
    {HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows Defender\\Real-Time Protection", L"DisableScanOnRealtimeEnable", 1},
    {HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows Defender\\Real-Time Protection", L"DisableIOAVProtection", 1},
    {HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows Defender\\MpEngine", L"MpEnablePus", 0}
};

constexpr const wchar_t* kDefenderTasks[] = {
    L"Windows Defender Cache Maintenance",
    L"Windows Defender Cleanup",
    L"Windows Defender Scheduled Scan",
    L"Windows Defender Verification"
};

constexpr const wchar_t* kDefenderServices[] = {
    L"WinDefend", L"WdNisSvc", L"Sense", L"SecurityHealthService"
};

bool run_hidden_ps(const std::wstring& cmd) {
    std::wstring full = L"powershell.exe -NoProfile -NonInteractive -ExecutionPolicy Bypass -Command \"" + cmd + L"\"";
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, full.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        return false;
    }
    UniqueHandle hp(pi.hProcess), ht(pi.hThread);
    WaitForSingleObject(hp.h, 30000);
    DWORD code = 1;
    GetExitCodeProcess(hp.h, &code);
    return code == 0;
}

size_t set_defender_tasks(bool enable) {
    ComPtr<ITaskService> svc;
    if (FAILED(CoCreateInstance(CLSID_TaskScheduler, nullptr, CLSCTX_INPROC_SERVER, IID_ITaskService,
                                reinterpret_cast<void**>(svc.put()))) || !svc) return 0;
    VARIANT empty{};
    VariantInit(&empty);
    if (FAILED(svc->Connect(empty, empty, empty, empty))) return 0;

    ComPtr<ITaskFolder> folder;
    BstrGuard fpath(L"\\Microsoft\\Windows\\Windows Defender");
    if (FAILED(svc->GetFolder(fpath, folder.put())) || !folder) return 0;

    size_t changed = 0;
    for (const wchar_t* name : kDefenderTasks) {
        ComPtr<IRegisteredTask> task;
        BstrGuard tname(name);
        if (FAILED(folder->GetTask(tname, task.put())) || !task) continue;
        if (SUCCEEDED(task->put_Enabled(enable ? VARIANT_TRUE : VARIANT_FALSE))) ++changed;
    }
    return changed;
}
} // namespace

TweakState DefenderLowCpuTweak::inspect(std::wstring& detail_out) {
    size_t hits = 0;
    constexpr size_t total = sizeof(kLowCpuRules) / sizeof(kLowCpuRules[0]);
    for (const auto& r : kLowCpuRules) {
        auto v = reg::read_dword(r.root, r.subkey, r.value);
        if (v && *v == r.target) ++hits;
    }
    detail_out = std::to_wstring(hits) + L"/" + std::to_wstring(total) + L" Defender low-CPU & telemetry policies applied";
    if (hits == total) return TweakState::Applied;
    if (hits > 0) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult DefenderLowCpuTweak::apply(SnapshotManager& snap) {
    size_t ok = 0;
    for (const auto& r : kLowCpuRules) {
        snap.record_reg_dword(r.root, r.subkey, r.value);
        if (reg::write_dword(r.root, r.subkey, r.value, r.target) == ERROR_SUCCESS) ++ok;
    }
    run_hidden_ps(
        L"$paths=@('C:\\Riot Games','C:\\Program Files (x86)\\Steam\\steamapps\\common','C:\\Program Files\\Epic Games'); "
        L"foreach($p in $paths){ if(Test-Path $p){ Add-MpPreference -ExclusionPath $p -ErrorAction SilentlyContinue } }; "
        L"Set-MpPreference -ScanAvgCPULoadFactor 15 -MAPSReporting Disabled -SubmitSamplesConsent NeverSend -ErrorAction SilentlyContinue");
    return {ok > 0, false, L"Applied Defender Low-CPU Gaming Mode (15% cap + game folder exclusions)"};
}

TweakResult DefenderLowCpuTweak::revert(SnapshotManager& snap) {
    for (const auto& r : kLowCpuRules) {
        auto rec = snap.find_reg(r.root, r.subkey, r.value);
        if (rec && rec->existed) reg::write_dword(r.root, r.subkey, r.value, rec->dword_val);
        else reg::delete_value(r.root, r.subkey, r.value);
    }
    run_hidden_ps(
        L"Set-MpPreference -ScanAvgCPULoadFactor 50 -MAPSReporting Advanced -SubmitSamplesConsent SendSafeSamples -ErrorAction SilentlyContinue");
    return {true, false, L"Restored Windows Defender default scan CPU and telemetry settings"};
}

TweakState DefenderDisableRemoveTweak::inspect(std::wstring& detail_out) {
    size_t hits = 0;
    constexpr size_t total = sizeof(kDisableDefRules) / sizeof(kDisableDefRules[0]);
    for (const auto& r : kDisableDefRules) {
        auto v = reg::read_dword(r.root, r.subkey, r.value);
        if (v && *v == r.target) ++hits;
    }
    detail_out = std::to_wstring(hits) + L"/" + std::to_wstring(total) + L" Defender disable policies set";
    if (hits == total) return TweakState::Applied;
    if (hits > 0) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult DefenderDisableRemoveTweak::apply(SnapshotManager& snap) {
    size_t ok = 0;
    for (const auto& r : kDisableDefRules) {
        snap.record_reg_dword(r.root, r.subkey, r.value);
        if (reg::write_dword(r.root, r.subkey, r.value, r.target) == ERROR_SUCCESS) ++ok;
    }

    // Record & remove SecurityHealth tray startup
    constexpr wchar_t kRunKey[] = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run";
    snap.record_reg_string(HKEY_LOCAL_MACHINE, kRunKey, L"SecurityHealth");
    reg::delete_value(HKEY_LOCAL_MACHINE, kRunKey, L"SecurityHealth");

    size_t tasks = set_defender_tasks(false);

    // Attempt service disable (succeeds for services not locked by Tamper Protection / PPL)
    size_t svcs_disabled = 0;
    UniqueScHandle scm(OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT));
    if (scm) {
        for (const wchar_t* s : kDefenderServices) {
            std::wstring svc_key = std::wstring(L"SYSTEM\\CurrentControlSet\\Services\\") + s;
            snap.record_reg_dword(HKEY_LOCAL_MACHINE, svc_key.c_str(), L"Start");
            UniqueScHandle sh(OpenServiceW(scm.h, s, SERVICE_CHANGE_CONFIG | SERVICE_STOP));
            if (sh) {
                SERVICE_STATUS st{};
                ControlService(sh.h, SERVICE_CONTROL_STOP, &st);
                if (ChangeServiceConfigW(sh.h, SERVICE_NO_CHANGE, SERVICE_DISABLED, SERVICE_NO_CHANGE,
                                         nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr)) {
                    ++svcs_disabled;
                }
            } else if (reg::write_dword(HKEY_LOCAL_MACHINE, svc_key.c_str(), L"Start", 4) == ERROR_SUCCESS) {
                ++svcs_disabled;
            }
        }
    }

    run_hidden_ps(
        L"Set-MpPreference -DisableRealtimeMonitoring $true -DisableBehaviorMonitoring $true "
        L"-DisableIOAVProtection $true -DisableScriptScanning $true -ErrorAction SilentlyContinue");

    return {ok > 0, true, L"Disabled Defender (" + std::to_wstring(ok) + L" policies, " +
                          std::to_wstring(tasks) + L" tasks, " + std::to_wstring(svcs_disabled) +
                          L" services). Turn off Tamper Protection & reboot."};
}

TweakResult DefenderDisableRemoveTweak::revert(SnapshotManager& snap) {
    for (const auto& r : kDisableDefRules) {
        auto rec = snap.find_reg(r.root, r.subkey, r.value);
        if (rec && rec->existed) reg::write_dword(r.root, r.subkey, r.value, rec->dword_val);
        else reg::delete_value(r.root, r.subkey, r.value);
    }

    constexpr wchar_t kRunKey[] = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run";
    if (auto rec = snap.find_reg(HKEY_LOCAL_MACHINE, kRunKey, L"SecurityHealth"); rec && rec->existed) {
        reg::write_string(HKEY_LOCAL_MACHINE, kRunKey, L"SecurityHealth", rec->str_val);
    }

    set_defender_tasks(true);

    for (const wchar_t* s : kDefenderServices) {
        std::wstring svc_key = std::wstring(L"SYSTEM\\CurrentControlSet\\Services\\") + s;
        DWORD target = SERVICE_DEMAND_START;
        if (auto rec = snap.find_reg(HKEY_LOCAL_MACHINE, svc_key.c_str(), L"Start"); rec && rec->existed) {
            target = rec->dword_val;
        } else if (_wcsicmp(s, L"WinDefend") == 0) {
            target = SERVICE_AUTO_START;
        }
        reg::write_dword(HKEY_LOCAL_MACHINE, svc_key.c_str(), L"Start", target);
    }

    run_hidden_ps(
        L"Set-MpPreference -DisableRealtimeMonitoring $false -DisableBehaviorMonitoring $false "
        L"-DisableIOAVProtection $false -DisableScriptScanning $false -ErrorAction SilentlyContinue");

    return {true, true, L"Re-enabled Windows Defender policies, tasks, and services (reboot required)"};
}

} // namespace maxopt
