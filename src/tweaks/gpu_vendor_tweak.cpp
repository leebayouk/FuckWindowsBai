#include "tweaks/gpu_vendor_tweak.hpp"
#include "core/pure_logic.hpp"
#include "core/service_util.hpp"
#include "core/snapshot.hpp"
#include "core/win_raii.hpp"

#include <taskschd.h>
#include <vector>

namespace maxopt {

namespace {
constexpr GUID kClassDisplay = {0x4d36e968, 0xe325, 0x11ce, {0xbf, 0xc1, 0x08, 0x00, 0x2b, 0xe1, 0x03, 0x18}};
constexpr wchar_t kDisplayClassRoot[] =
    L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}";
constexpr wchar_t kNvServiceKey[] = L"SYSTEM\\CurrentControlSet\\Services\\nvlddmkm";
constexpr wchar_t kGfxSchedKey[]  = L"SYSTEM\\CurrentControlSet\\Control\\GraphicsDrivers\\Scheduler";

struct AdapterInfo {
    std::wstring class_key;
    std::wstring desc;
};

std::wstring read_dev_prop(HDEVINFO info, SP_DEVINFO_DATA* data, DWORD prop) {
    DWORD needed = 0;
    SetupDiGetDeviceRegistryPropertyW(info, data, prop, nullptr, nullptr, 0, &needed);
    if (needed == 0) return {};
    std::vector<BYTE> buf(needed);
    if (!SetupDiGetDeviceRegistryPropertyW(info, data, prop, nullptr, buf.data(), needed, nullptr)) return {};
    std::wstring out(reinterpret_cast<const wchar_t*>(buf.data()), needed / sizeof(wchar_t));
    while (!out.empty() && out.back() == L'\0') out.pop_back();
    return out;
}

std::vector<AdapterInfo> find_vendor_adapters(bool want_nvidia) {
    std::vector<AdapterInfo> out;

    // Prefer live present PCI devices via SetupAPI SPDRP_DRIVER so ghost entries are never modified
    UniqueDevInfo dev_info(SetupDiGetClassDevsW(&kClassDisplay, L"PCI", nullptr, DIGCF_PRESENT));
    if (dev_info) {
        SP_DEVINFO_DATA data{};
        data.cbSize = sizeof(data);
        for (DWORD idx = 0; SetupDiEnumDeviceInfo(dev_info.h, idx, &data); ++idx) {
            std::wstring drv  = read_dev_prop(dev_info.h, &data, SPDRP_DRIVER);
            std::wstring mfg  = read_dev_prop(dev_info.h, &data, SPDRP_MFG);
            std::wstring hwid = read_dev_prop(dev_info.h, &data, SPDRP_HARDWAREID);
            std::wstring desc = read_dev_prop(dev_info.h, &data, SPDRP_DEVICEDESC);
            if (drv.empty()) continue;

            bool match = want_nvidia
                ? (logic::is_nvidia_adapter_match(mfg, hwid) || logic::contains_ci_wide(desc, L"nvidia"))
                : (logic::is_amd_adapter_match(mfg, hwid) || logic::contains_ci_wide(desc, L"radeon"));
            if (match) {
                std::wstring full = L"SYSTEM\\CurrentControlSet\\Control\\Class\\" + drv;
                out.push_back({std::move(full), desc.empty() ? L"GPU" : std::move(desc)});
            }
        }
    }
    if (!out.empty()) return out;

    // Fallback to Display Class scan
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
        if (match) out.push_back({std::move(full), std::move(desc)});
    }
    return out;
}

bool read_reg_binary_eq(HKEY root, const wchar_t* subkey, const wchar_t* value, const BYTE* expected, size_t len) {
    std::vector<BYTE> buf(len + 8);
    DWORD sz = static_cast<DWORD>(buf.size());
    DWORD type = 0;
    if (RegGetValueW(root, subkey, value, RRF_RT_REG_BINARY, &type, buf.data(), &sz) != ERROR_SUCCESS) return false;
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

size_t set_root_tasks_matching(const std::vector<const wchar_t*>& tokens, bool enable) {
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

        for (const wchar_t* tok : tokens) {
            if (logic::contains_ci_wide(name, tok)) {
                if (SUCCEEDED(task->put_Enabled(enable ? VARIANT_TRUE : VARIANT_FALSE))) ++changed;
                break;
            }
        }
    }
    return changed;
}

constexpr const wchar_t* kNvPreemptVals[] = {
    L"EnableMidGfxPreemption",
    L"EnableMidBufferPreemption",
    L"EnableAsyncMidBufferPreemption",
    L"EnableSCGMidBufferPreemption",
    L"EnableCEPreemption"
};
} // namespace

// ===================== 1. NVIDIA GeForce Latency & Telemetry =====================

TweakState NvidiaGpuTweak::inspect(std::wstring& detail_out) {
    auto gpus = find_vendor_adapters(true);
    if (gpus.empty()) {
        detail_out = L"No NVIDIA GPU detected";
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
    if (gpus.empty()) return {true, false, L"No NVIDIA GPU detected; skipped safely"};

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

    if (auto orig = service_util::query_service_start_type(L"NvTelemetryContainer")) {
        snap.record_service(L"NvTelemetryContainer", *orig);
        service_util::set_service_start_type(L"NvTelemetryContainer", SERVICE_DISABLED, true);
    }

    size_t tasks = set_root_tasks_matching({L"NvTmRep", L"NvTmMon", L"NvProfileUpdater"}, false);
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

    if (service_util::query_service_start_type(L"NvTelemetryContainer").has_value()) {
        DWORD orig = snap.find_service_start(L"NvTelemetryContainer").value_or(SERVICE_AUTO_START);
        service_util::set_service_start_type(L"NvTelemetryContainer", orig, false);
    }
    set_root_tasks_matching({L"NvTmRep", L"NvTmMon", L"NvProfileUpdater"}, true);
    return {true, true, L"Restored NVIDIA GPU driver and telemetry defaults (reboot required)"};
}

// ===================== 2. NVIDIA PowerMizer, VRAM & Mid-Preemption Off =====================

TweakState NvidiaDriverLatencyTweak::inspect(std::wstring& detail_out) {
    auto gpus = find_vendor_adapters(true);
    if (gpus.empty()) {
        detail_out = L"No NVIDIA GPU detected";
        return TweakState::Default;
    }

    size_t hits = 0;
    size_t total = 2 + (sizeof(kNvPreemptVals) / sizeof(kNvPreemptVals[0]));
    auto pm = reg::read_dword(HKEY_LOCAL_MACHINE, gpus[0].class_key.c_str(), L"PowerMizerLevel");
    auto dr = reg::read_dword(HKEY_LOCAL_MACHINE, gpus[0].class_key.c_str(), L"RmClkPowerOffDramOnAutoRefresh");
    if (pm && *pm == 1) ++hits;
    if (dr && *dr == 0) ++hits;
    for (const wchar_t* v : kNvPreemptVals) {
        auto r = reg::read_dword(HKEY_LOCAL_MACHINE, kNvServiceKey, v);
        if (r && *r == 0) ++hits;
    }

    detail_out = std::to_wstring(hits) + L"/" + std::to_wstring(total) + L" PowerMizer/VRAM/Preemption parameters tuned";
    if (hits == total) return TweakState::Applied;
    if (hits > 0) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult NvidiaDriverLatencyTweak::apply(SnapshotManager& snap) {
    auto gpus = find_vendor_adapters(true);
    if (gpus.empty()) return {true, false, L"No NVIDIA GPU detected; skipped"};

    size_t ok = 0;
    for (const auto& g : gpus) {
        struct Kv { const wchar_t* k; DWORD v; };
        const Kv kvs[] = {
            {L"PowerMizerEnable", 1},
            {L"PowerMizerLevel", 1},
            {L"PowerMizerLevelAC", 1},
            {L"PerfLevelSrc", 0x2222},
            {L"RmClkPowerOffDramOnAutoRefresh", 0}
        };
        for (const auto& kv : kvs) {
            snap.record_reg_dword(HKEY_LOCAL_MACHINE, g.class_key.c_str(), kv.k);
            if (reg::write_dword(HKEY_LOCAL_MACHINE, g.class_key.c_str(), kv.k, kv.v) == ERROR_SUCCESS) ++ok;
        }
    }

    for (const wchar_t* v : kNvPreemptVals) {
        snap.record_reg_dword(HKEY_LOCAL_MACHINE, kNvServiceKey, v);
        if (reg::write_dword(HKEY_LOCAL_MACHINE, kNvServiceKey, v, 0) == ERROR_SUCCESS) ++ok;
    }
    return {ok > 0, true, L"Applied NVIDIA PowerMizer Max Perf, DRAM refresh lock & mid-preemption off (reboot required)"};
}

TweakResult NvidiaDriverLatencyTweak::revert(SnapshotManager& snap) {
    auto gpus = find_vendor_adapters(true);
    auto restore = [&](const wchar_t* key, const wchar_t* val) {
        auto rec = snap.find_reg(HKEY_LOCAL_MACHINE, key, val);
        if (rec && rec->existed) reg::write_dword(HKEY_LOCAL_MACHINE, key, val, rec->dword_val);
        else reg::delete_value(HKEY_LOCAL_MACHINE, key, val);
    };
    for (const auto& g : gpus) {
        for (const wchar_t* v : {L"PowerMizerEnable", L"PowerMizerLevel", L"PowerMizerLevelAC",
                                 L"PerfLevelSrc", L"RmClkPowerOffDramOnAutoRefresh"}) {
            restore(g.class_key.c_str(), v);
        }
    }
    for (const wchar_t* v : kNvPreemptVals) restore(kNvServiceKey, v);
    return {true, true, L"Restored NVIDIA PowerMizer, VRAM & preemption defaults (reboot required)"};
}

// ===================== 3. NVIDIA Deep Driver Latency (Optional) =====================

TweakState NvidiaDeepDriverTweak::inspect(std::wstring& detail_out) {
    auto gpus = find_vendor_adapters(true);
    if (gpus.empty()) {
        detail_out = L"No NVIDIA GPU detected";
        return TweakState::Default;
    }

    size_t hits = 0;
    if (auto v = reg::read_dword(HKEY_LOCAL_MACHINE, kGfxSchedKey, L"EnablePreemption"); v && *v == 0) ++hits;
    if (auto v = reg::read_dword(HKEY_LOCAL_MACHINE, gpus[0].class_key.c_str(), L"RMHdcpKeyglobZero"); v && *v == 1) ++hits;
    if (auto v = reg::read_dword(HKEY_LOCAL_MACHINE, gpus[0].class_key.c_str(), L"DisableAsyncPStates"); v && *v == 1) ++hits;
    if (auto v = reg::read_dword(HKEY_LOCAL_MACHINE, gpus[0].class_key.c_str(), L"RmEnableAggressiveVblank"); v && *v == 1) ++hits;

    detail_out = std::to_wstring(hits) + L"/4 NVIDIA deep latency flags set";
    if (hits == 4) return TweakState::Applied;
    if (hits > 0) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult NvidiaDeepDriverTweak::apply(SnapshotManager& snap) {
    auto gpus = find_vendor_adapters(true);
    if (gpus.empty()) return {true, false, L"No NVIDIA GPU detected; skipped"};

    snap.record_reg_dword(HKEY_LOCAL_MACHINE, kGfxSchedKey, L"EnablePreemption");
    reg::write_dword(HKEY_LOCAL_MACHINE, kGfxSchedKey, L"EnablePreemption", 0);

    size_t changed = 1;
    for (const auto& g : gpus) {
        struct Kv { const wchar_t* k; DWORD v; };
        const Kv kvs[] = {
            {L"RMHdcpKeyglobZero", 1},
            {L"EnableTiledDisplay", 0},
            {L"DisableAsyncPStates", 1},
            {L"RmEnableAggressiveVblank", 1}
        };
        for (const auto& kv : kvs) {
            snap.record_reg_dword(HKEY_LOCAL_MACHINE, g.class_key.c_str(), kv.k);
            if (reg::write_dword(HKEY_LOCAL_MACHINE, g.class_key.c_str(), kv.k, kv.v) == ERROR_SUCCESS) ++changed;
        }
    }
    return {changed > 0, true, L"Applied NVIDIA deep driver latency flags (reboot required)"};
}

TweakResult NvidiaDeepDriverTweak::revert(SnapshotManager& snap) {
    auto gpus = find_vendor_adapters(true);
    auto restore = [&](const wchar_t* key, const wchar_t* val) {
        auto rec = snap.find_reg(HKEY_LOCAL_MACHINE, key, val);
        if (rec && rec->existed) reg::write_dword(HKEY_LOCAL_MACHINE, key, val, rec->dword_val);
        else reg::delete_value(HKEY_LOCAL_MACHINE, key, val);
    };
    restore(kGfxSchedKey, L"EnablePreemption");
    for (const auto& g : gpus) {
        for (const wchar_t* v : {L"RMHdcpKeyglobZero", L"EnableTiledDisplay", L"DisableAsyncPStates", L"RmEnableAggressiveVblank"}) {
            restore(g.class_key.c_str(), v);
        }
    }
    return {true, true, L"Reverted NVIDIA deep driver latency settings (reboot required)"};
}

// ===================== 4. AMD Radeon Polaris / RX 580 Core Tweak =====================

TweakState AmdGpuTweak::inspect(std::wstring& detail_out) {
    auto gpus = find_vendor_adapters(false);
    if (gpus.empty()) {
        detail_out = L"No AMD Radeon GPU detected";
        return TweakState::Default;
    }

    const BYTE kFlip1[2] = {0x31, 0x00};
    const BYTE kCacheOn[2] = {0x32, 0x00};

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
    if (gpus.empty()) return {true, false, L"No AMD Radeon GPU detected; skipped safely"};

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

    if (auto orig = service_util::query_service_start_type(L"AMD Crash Defender Service")) {
        snap.record_service(L"AMD Crash Defender Service", *orig);
        service_util::set_service_start_type(L"AMD Crash Defender Service", SERVICE_DISABLED, true);
    }
    return {ok > 0, true, L"Tuned " + gpus[0].desc + L" (ULPS Off, FlipQueue=1, ShaderCache=On, Anti-Lag; reboot required)"};
}

TweakResult AmdGpuTweak::revert(SnapshotManager& snap) {
    auto gpus = find_vendor_adapters(false);
    const BYTE kCacheOpt[2] = {0x31, 0x00};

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

    if (service_util::query_service_start_type(L"AMD Crash Defender Service").has_value()) {
        DWORD orig = snap.find_service_start(L"AMD Crash Defender Service").value_or(SERVICE_AUTO_START);
        service_util::set_service_start_type(L"AMD Crash Defender Service", orig, false);
    }
    return {true, true, L"Restored AMD Radeon ULPS, FlipQueue, and ShaderCache defaults (reboot required)"};
}

// ===================== 5. AMD Deep Sleep Off, ASPM Off, Large Pages & Tessellation =====================

TweakState AmdDriverLatencyTweak::inspect(std::wstring& detail_out) {
    auto gpus = find_vendor_adapters(false);
    if (gpus.empty()) {
        detail_out = L"No AMD Radeon GPU detected";
        return TweakState::Default;
    }

    size_t hits = 0;
    if (auto v = reg::read_dword(HKEY_LOCAL_MACHINE, gpus[0].class_key.c_str(), L"PP_SclkDeepSleepDisable"); v && *v == 1) ++hits;
    if (auto v = reg::read_dword(HKEY_LOCAL_MACHINE, gpus[0].class_key.c_str(), L"EnableAspmL0s"); v && *v == 0) ++hits;
    if (auto v = reg::read_dword(HKEY_LOCAL_MACHINE, gpus[0].class_key.c_str(), L"EnableAspmL1"); v && *v == 0) ++hits;
    if (auto v = reg::read_dword(HKEY_LOCAL_MACHINE, gpus[0].class_key.c_str(), L"KMD_EnableInternalLargePage"); v && *v == 1) ++hits;

    detail_out = std::to_wstring(hits) + L"/4 AMD KMD sleep/ASPM/LargePage flags tuned";
    if (hits == 4) return TweakState::Applied;
    if (hits > 0) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult AmdDriverLatencyTweak::apply(SnapshotManager& snap) {
    auto gpus = find_vendor_adapters(false);
    if (gpus.empty()) return {true, false, L"No AMD Radeon GPU detected; skipped"};

    const BYTE kTfqPerf[2]  = {0x32, 0x00}; // Performance texture filtering
    const BYTE kSurfOn[2]   = {0x31, 0x00};
    const BYTE kTessOpt[2]  = {0x32, 0x00}; // AMD optimized tessellation

    size_t ok = 0;
    for (const auto& g : gpus) {
        struct Kv { const wchar_t* k; DWORD v; };
        const Kv kvs[] = {
            {L"PP_SclkDeepSleepDisable", 1},
            {L"EnableAspmL0s", 0},
            {L"EnableAspmL1", 0},
            {L"KMD_EnableInternalLargePage", 1}
        };
        for (const auto& kv : kvs) {
            snap.record_reg_dword(HKEY_LOCAL_MACHINE, g.class_key.c_str(), kv.k);
            if (reg::write_dword(HKEY_LOCAL_MACHINE, g.class_key.c_str(), kv.k, kv.v) == ERROR_SUCCESS) ++ok;
        }
        std::wstring umd = g.class_key + L"\\UMD";
        write_reg_binary(HKEY_LOCAL_MACHINE, umd.c_str(), L"TFQ", kTfqPerf, 2);
        write_reg_binary(HKEY_LOCAL_MACHINE, umd.c_str(), L"SurfaceFormatReplacements", kSurfOn, 2);
        write_reg_binary(HKEY_LOCAL_MACHINE, umd.c_str(), L"Tessellation_OPTION", kTessOpt, 2);
    }
    return {ok > 0, true, L"Applied AMD Deep Sleep Off, PCIe ASPM Off, Large Pages & Polaris Tessellation cap (reboot required)"};
}

TweakResult AmdDriverLatencyTweak::revert(SnapshotManager& snap) {
    auto gpus = find_vendor_adapters(false);
    for (const auto& g : gpus) {
        for (const wchar_t* v : {L"PP_SclkDeepSleepDisable", L"EnableAspmL0s", L"EnableAspmL1", L"KMD_EnableInternalLargePage"}) {
            auto rec = snap.find_reg(HKEY_LOCAL_MACHINE, g.class_key.c_str(), v);
            if (rec && rec->existed) reg::write_dword(HKEY_LOCAL_MACHINE, g.class_key.c_str(), v, rec->dword_val);
            else reg::delete_value(HKEY_LOCAL_MACHINE, g.class_key.c_str(), v);
        }
        std::wstring umd = g.class_key + L"\\UMD";
        reg::delete_value(HKEY_LOCAL_MACHINE, umd.c_str(), L"TFQ");
        reg::delete_value(HKEY_LOCAL_MACHINE, umd.c_str(), L"SurfaceFormatReplacements");
        reg::delete_value(HKEY_LOCAL_MACHINE, umd.c_str(), L"Tessellation_OPTION");
    }
    return {true, true, L"Restored AMD Deep Sleep, ASPM, Large Pages & UMD defaults (reboot required)"};
}

// ===================== 6. AMD Deep Driver Latency (Optional) =====================

TweakState AmdDeepDriverTweak::inspect(std::wstring& detail_out) {
    auto gpus = find_vendor_adapters(false);
    if (gpus.empty()) {
        detail_out = L"No AMD Radeon GPU detected";
        return TweakState::Default;
    }

    size_t hits = 0;
    if (auto v = reg::read_dword(HKEY_LOCAL_MACHINE, gpus[0].class_key.c_str(), L"DalAllowDirectMemoryAccessTrig"); v && *v == 1) ++hits;
    if (auto v = reg::read_dword(HKEY_LOCAL_MACHINE, gpus[0].class_key.c_str(), L"PP_GfxOffControl"); v && *v == 0) ++hits;
    if (auto v = reg::read_dword(HKEY_LOCAL_MACHINE, gpus[0].class_key.c_str(), L"EnableVceSwClockGating"); v && *v == 0) ++hits;
    if (auto v = reg::read_dword(HKEY_LOCAL_MACHINE, gpus[0].class_key.c_str(), L"EnableUvdClockGating"); v && *v == 0) ++hits;

    detail_out = std::to_wstring(hits) + L"/4 AMD deep DMA/GFXOFF/clock-gating flags set";
    if (hits == 4) return TweakState::Applied;
    if (hits > 0) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult AmdDeepDriverTweak::apply(SnapshotManager& snap) {
    auto gpus = find_vendor_adapters(false);
    if (gpus.empty()) return {true, false, L"No AMD Radeon GPU detected; skipped"};

    size_t changed = 0;
    for (const auto& g : gpus) {
        struct Kv { const wchar_t* k; DWORD v; };
        const Kv kvs[] = {
            {L"DalAllowDirectMemoryAccessTrig", 1},
            {L"PP_GfxOffControl", 0},
            {L"EnableVceSwClockGating", 0},
            {L"EnableUvdClockGating", 0},
            {L"DisableDMACopy", 0},
            {L"DisableBlockWrite", 0}
        };
        for (const auto& kv : kvs) {
            snap.record_reg_dword(HKEY_LOCAL_MACHINE, g.class_key.c_str(), kv.k);
            if (reg::write_dword(HKEY_LOCAL_MACHINE, g.class_key.c_str(), kv.k, kv.v) == ERROR_SUCCESS) ++changed;
        }
    }
    size_t tasks = set_root_tasks_matching({L"ModifyLinkUpdate", L"StartCN"}, false);
    return {changed > 0, true, L"Applied AMD deep DMA/GFXOFF/clock-gating flags (" + std::to_wstring(tasks) + L" telemetry task(s) off; reboot required)"};
}

TweakResult AmdDeepDriverTweak::revert(SnapshotManager& snap) {
    auto gpus = find_vendor_adapters(false);
    for (const auto& g : gpus) {
        for (const wchar_t* v : {L"DalAllowDirectMemoryAccessTrig", L"PP_GfxOffControl",
                                 L"EnableVceSwClockGating", L"EnableUvdClockGating",
                                 L"DisableDMACopy", L"DisableBlockWrite"}) {
            auto rec = snap.find_reg(HKEY_LOCAL_MACHINE, g.class_key.c_str(), v);
            if (rec && rec->existed) reg::write_dword(HKEY_LOCAL_MACHINE, g.class_key.c_str(), v, rec->dword_val);
            else reg::delete_value(HKEY_LOCAL_MACHINE, g.class_key.c_str(), v);
        }
    }
    set_root_tasks_matching({L"ModifyLinkUpdate", L"StartCN"}, true);
    return {true, true, L"Reverted AMD deep DMA/GFXOFF settings (reboot required)"};
}

} // namespace maxopt
