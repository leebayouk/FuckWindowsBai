#include "tweaks/gpu_vendor_tweak.hpp"
#include "core/pure_logic.hpp"
#include "core/snapshot.hpp"
#include "core/win_raii.hpp"

#include <taskschd.h>
#include <vector>

namespace maxopt {

namespace {
constexpr wchar_t kDisplayClassRoot[] =
    L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}";

struct AdapterInfo {
    std::wstring class_key;
    std::wstring desc;
};

std::vector<AdapterInfo> find_vendor_adapters(bool want_nvidia) {
    std::vector<AdapterInfo> out;
    HKEY raw = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, kDisplayClassRoot, 0, KEY_ENUMERATE_SUB_KEYS, &raw) != ERROR_SUCCESS) {
        return out;
    }
    UniqueHKey root(raw);

    wchar_t sub[64]{};
    for (DWORD i = 0; ; ++i) {
        DWORD len = 64;
        if (RegEnumKeyExW(root.k, i, sub, &len, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
        if (len != 4 || sub[0] < L'0' || sub[0] > L'9') continue;

        std::wstring full = std::wstring(kDisplayClassRoot) + L"\\" + sub;
        auto prov = reg::read_string(HKEY_LOCAL_MACHINE, full.c_str(), L"ProviderName").value_or(L"");
        auto mid  = reg::read_string(HKEY_LOCAL_MACHINE, full.c_str(), L"MatchingDeviceId").value_or(L"");
        auto desc = reg::read_string(HKEY_LOCAL_MACHINE, full.c_str(), L"DriverDesc").value_or(L"GPU");

        bool match = want_nvidia ? logic::is_nvidia_adapter_match(prov, mid)
                                 : logic::is_amd_adapter_match(prov, mid);
        if (match) {
            out.push_back({std::move(full), std::move(desc)});
        }
    }
    return out;
}

bool read_reg_binary_eq(HKEY root, const wchar_t* subkey, const wchar_t* value, const BYTE* expected, size_t len) {
    std::vector<BYTE> buf(len + 8);
    DWORD sz = static_cast<DWORD>(buf.size());
    DWORD type = 0;
    if (RegGetValueW(root, subkey, value, RRF_RT_REG_BINARY, &type, buf.data(), &sz) != ERROR_SUCCESS) {
        return false;
    }
    if (sz != len) return false;
    for (size_t i = 0; i < len; ++i) {
        if (buf[i] != expected[i]) return false;
    }
    return true;
}

LONG write_reg_binary(HKEY root, const wchar_t* subkey, const wchar_t* value, const BYTE* data, DWORD len) {
    HKEY raw = nullptr;
    LONG rc = RegCreateKeyExW(root, subkey, 0, nullptr, REG_OPTION_NON_VOLATILE, KEY_SET_VALUE, nullptr, &raw, nullptr);
    if (rc != ERROR_SUCCESS) return rc;
    UniqueHKey key(raw);
    return RegSetValueExW(key.k, value, 0, REG_BINARY, data, len);
}

size_t set_nvidia_telemetry_tasks(bool enable) {
    ComPtr<ITaskService> svc;
    if (FAILED(CoCreateInstance(CLSID_TaskScheduler, nullptr, CLSCTX_INPROC_SERVER, IID_ITaskService,
                                reinterpret_cast<void**>(svc.put()))) || !svc) return 0;
    VARIANT empty{};
    VariantInit(&empty);
    if (FAILED(svc->Connect(empty, empty, empty, empty))) return 0;

    ComPtr<ITaskFolder> root;
    BstrGuard fpath(L"\\");
    if (FAILED(svc->GetFolder(fpath, root.put())) || !root) return 0;

    ComPtr<IRegisteredTaskCollection> tasks;
    if (FAILED(root->GetTasks(TASK_ENUM_HIDDEN, tasks.put())) || !tasks) return 0;

    LONG count = 0;
    tasks->get_Count(&count);
    size_t changed = 0;
    for (LONG i = 1; i <= count; ++i) {
        VARIANT idx{};
        idx.vt = VT_I4;
        idx.lVal = i;
        ComPtr<IRegisteredTask> task;
        if (FAILED(tasks->get_Item(idx, task.put())) || !task) continue;
        BSTR bname = nullptr;
        if (FAILED(task->get_Name(&bname)) || !bname) continue;
        std::wstring name(bname);
        SysFreeString(bname);

        if (logic::contains_ci_wide(name, L"NvTmRep") ||
            logic::contains_ci_wide(name, L"NvTmMon") ||
            logic::contains_ci_wide(name, L"NvProfileUpdater")) {
            if (SUCCEEDED(task->put_Enabled(enable ? VARIANT_TRUE : VARIANT_FALSE))) ++changed;
        }
    }
    return changed;
}
} // namespace

// ===================== NVIDIA GPU Tweak =====================

TweakState NvidiaGpuTweak::inspect(std::wstring& detail_out) {
    auto gpus = find_vendor_adapters(true);
    if (gpus.empty()) {
        detail_out = L"No NVIDIA GPU detected on this system";
        return TweakState::Default;
    }

    size_t tuned = 0;
    for (const auto& g : gpus) {
        auto pstate = reg::read_dword(HKEY_LOCAL_MACHINE, g.class_key.c_str(), L"DisableDynamicPstate");
        auto dpc    = reg::read_dword(HKEY_LOCAL_MACHINE, g.class_key.c_str(), L"RmGpsPsEnablePerCpuCoreDpc");
        if (pstate && *pstate == 1 && dpc && *dpc == 1) ++tuned;
    }

    detail_out = gpus[0].desc + L" (" + std::to_wstring(tuned) + L"/" + std::to_wstring(gpus.size()) + L" tuned)";
    if (tuned == gpus.size()) return TweakState::Applied;
    if (tuned > 0) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult NvidiaGpuTweak::apply(SnapshotManager& snap) {
    auto gpus = find_vendor_adapters(true);
    if (gpus.empty()) {
        return {true, false, L"No NVIDIA GPU detected; skipped safely"};
    }

    size_t ok = 0;
    for (const auto& g : gpus) {
        snap.record_reg_dword(HKEY_LOCAL_MACHINE, g.class_key.c_str(), L"DisableDynamicPstate");
        snap.record_reg_dword(HKEY_LOCAL_MACHINE, g.class_key.c_str(), L"RmGpsPsEnablePerCpuCoreDpc");
        if (reg::write_dword(HKEY_LOCAL_MACHINE, g.class_key.c_str(), L"DisableDynamicPstate", 1) == ERROR_SUCCESS &&
            reg::write_dword(HKEY_LOCAL_MACHINE, g.class_key.c_str(), L"RmGpsPsEnablePerCpuCoreDpc", 1) == ERROR_SUCCESS) {
            ++ok;
        }
    }

    constexpr wchar_t kNvTweak[] = L"SYSTEM\\CurrentControlSet\\Services\\nvlddmkm\\Global\\NVTweak";
    snap.record_reg_dword(HKEY_LOCAL_MACHINE, kNvTweak, L"DisplayPowerSaving");
    reg::write_dword(HKEY_LOCAL_MACHINE, kNvTweak, L"DisplayPowerSaving", 0);

    // Disable NvTelemetryContainer service if present (never touches NVDisplay.ContainerLocalSystem)
    UniqueScHandle scm(OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT));
    if (scm) {
        UniqueScHandle svc(OpenServiceW(scm.h, L"NvTelemetryContainer", SERVICE_CHANGE_CONFIG | SERVICE_STOP));
        if (svc) {
            snap.record_service(L"NvTelemetryContainer", SERVICE_AUTO_START);
            SERVICE_STATUS st{};
            ControlService(svc.h, SERVICE_CONTROL_STOP, &st);
            ChangeServiceConfigW(svc.h, SERVICE_NO_CHANGE, SERVICE_DISABLED, SERVICE_NO_CHANGE,
                                 nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
        }
    }

    size_t tasks = set_nvidia_telemetry_tasks(false);
    return {ok > 0, true, L"Tuned " + gpus[0].desc + L" (P-State lock, Per-Core DPC, " +
                          std::to_wstring(tasks) + L" telemetry task(s) off; reboot required)"};
}

TweakResult NvidiaGpuTweak::revert(SnapshotManager& snap) {
    auto gpus = find_vendor_adapters(true);
    for (const auto& g : gpus) {
        for (const wchar_t* v : {L"DisableDynamicPstate", L"RmGpsPsEnablePerCpuCoreDpc"}) {
            auto rec = snap.find_reg(HKEY_LOCAL_MACHINE, g.class_key.c_str(), v);
            if (rec && rec->existed) reg::write_dword(HKEY_LOCAL_MACHINE, g.class_key.c_str(), v, rec->dword_val);
            else reg::delete_value(HKEY_LOCAL_MACHINE, g.class_key.c_str(), v);
        }
    }

    constexpr wchar_t kNvTweak[] = L"SYSTEM\\CurrentControlSet\\Services\\nvlddmkm\\Global\\NVTweak";
    if (auto rec = snap.find_reg(HKEY_LOCAL_MACHINE, kNvTweak, L"DisplayPowerSaving"); rec && rec->existed) {
        reg::write_dword(HKEY_LOCAL_MACHINE, kNvTweak, L"DisplayPowerSaving", rec->dword_val);
    } else {
        reg::delete_value(HKEY_LOCAL_MACHINE, kNvTweak, L"DisplayPowerSaving");
    }

    UniqueScHandle scm(OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT));
    if (scm) {
        UniqueScHandle svc(OpenServiceW(scm.h, L"NvTelemetryContainer", SERVICE_CHANGE_CONFIG));
        if (svc) {
            DWORD orig = snap.find_service_start(L"NvTelemetryContainer").value_or(SERVICE_AUTO_START);
            ChangeServiceConfigW(svc.h, SERVICE_NO_CHANGE, orig, SERVICE_NO_CHANGE,
                                 nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
        }
    }
    set_nvidia_telemetry_tasks(true);
    return {true, true, L"Restored NVIDIA GPU driver and telemetry defaults (reboot required)"};
}

// ===================== AMD Radeon / RX 580 Tweak =====================

TweakState AmdGpuTweak::inspect(std::wstring& detail_out) {
    auto gpus = find_vendor_adapters(false);
    if (gpus.empty()) {
        detail_out = L"No AMD Radeon GPU detected on this system";
        return TweakState::Default;
    }

    const BYTE kFlip1[2] = {0x31, 0x00};   // "1"
    const BYTE kCacheOn[2] = {0x32, 0x00}; // Always On

    size_t tuned = 0;
    for (const auto& g : gpus) {
        auto ulps = reg::read_dword(HKEY_LOCAL_MACHINE, g.class_key.c_str(), L"EnableUlps");
        auto stut = reg::read_dword(HKEY_LOCAL_MACHINE, g.class_key.c_str(), L"StutterMode");
        std::wstring umd = g.class_key + L"\\UMD";
        bool fq = read_reg_binary_eq(HKEY_LOCAL_MACHINE, umd.c_str(), L"FlipQueueSize", kFlip1, 2);
        bool sc = read_reg_binary_eq(HKEY_LOCAL_MACHINE, umd.c_str(), L"ShaderCache", kCacheOn, 2);
        if (ulps && *ulps == 0 && stut && *stut == 0 && fq && sc) ++tuned;
    }

    detail_out = gpus[0].desc + L" (" + std::to_wstring(tuned) + L"/" + std::to_wstring(gpus.size()) + L" tuned)";
    if (tuned == gpus.size()) return TweakState::Applied;
    if (tuned > 0) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult AmdGpuTweak::apply(SnapshotManager& snap) {
    auto gpus = find_vendor_adapters(false);
    if (gpus.empty()) {
        return {true, false, L"No AMD Radeon GPU detected; skipped safely"};
    }

    const BYTE kFlip1[2]   = {0x31, 0x00};
    const BYTE kCacheOn[2] = {0x32, 0x00};

    size_t ok = 0;
    for (const auto& g : gpus) {
        snap.record_reg_dword(HKEY_LOCAL_MACHINE, g.class_key.c_str(), L"EnableUlps");
        snap.record_reg_dword(HKEY_LOCAL_MACHINE, g.class_key.c_str(), L"StutterMode");
        snap.record_reg_dword(HKEY_LOCAL_MACHINE, g.class_key.c_str(), L"KMD_DeLagEnabled");

        reg::write_dword(HKEY_LOCAL_MACHINE, g.class_key.c_str(), L"EnableUlps", 0);
        reg::write_dword(HKEY_LOCAL_MACHINE, g.class_key.c_str(), L"StutterMode", 0);
        reg::write_dword(HKEY_LOCAL_MACHINE, g.class_key.c_str(), L"KMD_DeLagEnabled", 1);

        if (reg::read_string(HKEY_LOCAL_MACHINE, g.class_key.c_str(), L"EnableUlps_NA").has_value()) {
            snap.record_reg_string(HKEY_LOCAL_MACHINE, g.class_key.c_str(), L"EnableUlps_NA");
            reg::write_string(HKEY_LOCAL_MACHINE, g.class_key.c_str(), L"EnableUlps_NA", L"0");
        }

        std::wstring umd = g.class_key + L"\\UMD";
        write_reg_binary(HKEY_LOCAL_MACHINE, umd.c_str(), L"FlipQueueSize", kFlip1, 2);
        write_reg_binary(HKEY_LOCAL_MACHINE, umd.c_str(), L"ShaderCache", kCacheOn, 2);
        ++ok;
    }

    // Disable AMD Crash Defender telemetry service if present (keeps AMD External Events / FreeSync intact)
    UniqueScHandle scm(OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT));
    if (scm) {
        UniqueScHandle svc(OpenServiceW(scm.h, L"AMD Crash Defender Service", SERVICE_CHANGE_CONFIG | SERVICE_STOP));
        if (svc) {
            snap.record_service(L"AMD Crash Defender Service", SERVICE_AUTO_START);
            SERVICE_STATUS st{};
            ControlService(svc.h, SERVICE_CONTROL_STOP, &st);
            ChangeServiceConfigW(svc.h, SERVICE_NO_CHANGE, SERVICE_DISABLED, SERVICE_NO_CHANGE,
                                 nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
        }
    }

    return {ok > 0, true, L"Tuned " + gpus[0].desc + L" (ULPS Off, FlipQueue=1, ShaderCache=On, Anti-Lag; reboot required)"};
}

TweakResult AmdGpuTweak::revert(SnapshotManager& snap) {
    auto gpus = find_vendor_adapters(false);
    const BYTE kCacheOpt[2] = {0x31, 0x00}; // AMD Optimized default

    for (const auto& g : gpus) {
        auto restore_dw = [&](const wchar_t* v, DWORD fallback) {
            auto rec = snap.find_reg(HKEY_LOCAL_MACHINE, g.class_key.c_str(), v);
            if (rec && rec->existed) reg::write_dword(HKEY_LOCAL_MACHINE, g.class_key.c_str(), v, rec->dword_val);
            else reg::write_dword(HKEY_LOCAL_MACHINE, g.class_key.c_str(), v, fallback);
        };
        restore_dw(L"EnableUlps", 1);
        restore_dw(L"StutterMode", 2);
        if (auto rec = snap.find_reg(HKEY_LOCAL_MACHINE, g.class_key.c_str(), L"KMD_DeLagEnabled"); rec && rec->existed) {
            reg::write_dword(HKEY_LOCAL_MACHINE, g.class_key.c_str(), L"KMD_DeLagEnabled", rec->dword_val);
        } else {
            reg::delete_value(HKEY_LOCAL_MACHINE, g.class_key.c_str(), L"KMD_DeLagEnabled");
        }
        if (auto rec = snap.find_reg(HKEY_LOCAL_MACHINE, g.class_key.c_str(), L"EnableUlps_NA"); rec && rec->existed) {
            reg::write_string(HKEY_LOCAL_MACHINE, g.class_key.c_str(), L"EnableUlps_NA", rec->str_val);
        }

        std::wstring umd = g.class_key + L"\\UMD";
        reg::delete_value(HKEY_LOCAL_MACHINE, umd.c_str(), L"FlipQueueSize");
        write_reg_binary(HKEY_LOCAL_MACHINE, umd.c_str(), L"ShaderCache", kCacheOpt, 2);
    }

    UniqueScHandle scm(OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT));
    if (scm) {
        UniqueScHandle svc(OpenServiceW(scm.h, L"AMD Crash Defender Service", SERVICE_CHANGE_CONFIG));
        if (svc) {
            DWORD orig = snap.find_service_start(L"AMD Crash Defender Service").value_or(SERVICE_AUTO_START);
            ChangeServiceConfigW(svc.h, SERVICE_NO_CHANGE, orig, SERVICE_NO_CHANGE,
                                 nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
        }
    }
    return {true, true, L"Restored AMD Radeon ULPS, FlipQueue, and ShaderCache defaults (reboot required)"};
}

} // namespace maxopt
