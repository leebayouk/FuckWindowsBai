#pragma once

#include <string>

namespace maxopt {

enum class Category {
    Power,
    Interrupts,
    Network,
    Services,
    Shell,
    Memory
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

    virtual TweakState inspect(std::wstring& detail_out) = 0;
    virtual TweakResult apply(SnapshotManager& snap) = 0;
    virtual TweakResult revert(SnapshotManager& snap) = 0;
};

inline const wchar_t* category_label(Category c) {
    switch (c) {
        case Category::Power:      return L"Power & CPU";
        case Category::Interrupts: return L"Interrupts & MSI";
        case Category::Network:    return L"Network";
        case Category::Services:   return L"Services & Tasks";
        case Category::Shell:      return L"Shell & AppX";
        case Category::Memory:     return L"Memory";
    }
    return L"Other";
}

} // namespace maxopt
