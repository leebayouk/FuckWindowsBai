#pragma once

#include <string>

namespace maxopt {

enum class Category {
    CpuKernel = 0,
    GpuInput = 1,
    Network = 2,
    MemoryStorage = 3,
    AppsDebloat = 4,
    ServicesTasks = 5,
    DefenderUpdates = 6,
    DailyApps = 7
};

enum class GpuVendor {
    Any = 0,
    Nvidia = 1,
    Amd = 2
};

enum class TweakState {
    Default,
    Applied,
    Partial,
    RebootNeeded,
    Error
};

struct TweakResult {
    bool ok = false;
    bool reboot_needed = false;
    std::wstring message;
};

class SnapshotManager;

class ITweak {
public:
    virtual ~ITweak() = default;
    virtual std::wstring id() const = 0;
    virtual std::wstring name() const = 0;
    virtual std::wstring description() const = 0;
    virtual std::wstring what_it_does() const = 0;
    virtual std::wstring on_enable_info() const = 0;
    virtual std::wstring on_disable_info() const = 0;
    virtual std::wstring safety_note() const = 0;
    virtual Category category() const = 0;
    virtual GpuVendor gpu_vendor() const { return GpuVendor::Any; }
    virtual bool requires_reboot() const { return false; }
    virtual bool is_optional() const { return false; }

    virtual TweakState inspect(std::wstring& detail_out) = 0;
    virtual TweakResult apply(SnapshotManager& snap) = 0;
    virtual TweakResult revert(SnapshotManager& snap) = 0;
};

inline const wchar_t* category_label(Category c) {
    switch (c) {
        case Category::CpuKernel:       return L"CPU, Power & Kernel";
        case Category::GpuInput:        return L"GPU, Audio & Input";
        case Category::Network:         return L"Network & Latency";
        case Category::MemoryStorage:   return L"Memory & Storage";
        case Category::AppsDebloat:     return L"MS Apps & Shell";
        case Category::ServicesTasks:   return L"Services & Tasks";
        case Category::DefenderUpdates: return L"Defender & Updates";
        case Category::DailyApps:       return L"Daily Apps";
    }
    return L"Other";
}

} // namespace maxopt
