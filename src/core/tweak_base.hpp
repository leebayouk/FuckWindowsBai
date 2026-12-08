#pragma once

#include <string>

namespace maxopt {

enum class Category {
    AppsDebloat = 0,
    ServicesTasks = 1,
    DefenderUpdates = 2,
    CpuKernel = 3,
    GpuInput = 4,
    Network = 5,
    MemoryStorage = 6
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
    virtual std::wstring safety_note() const = 0;
    virtual Category category() const = 0;
    virtual bool requires_reboot() const { return false; }
    virtual bool is_optional() const { return false; }

    virtual TweakState inspect(std::wstring& detail_out) = 0;
    virtual TweakResult apply(SnapshotManager& snap) = 0;
    virtual TweakResult revert(SnapshotManager& snap) = 0;
};

inline const wchar_t* category_label(Category c) {
    switch (c) {
        case Category::AppsDebloat:     return L"MS Apps Debloat";
        case Category::ServicesTasks:   return L"Services & Tasks";
        case Category::DefenderUpdates: return L"Defender & Updates";
        case Category::CpuKernel:       return L"CPU, Power & Kernel";
        case Category::GpuInput:        return L"GPU & Input Latency";
        case Category::Network:         return L"Network";
        case Category::MemoryStorage:   return L"Memory & Storage";
    }
    return L"Other";
}

} // namespace maxopt
