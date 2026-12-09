#pragma once

#include "core/tweak_base.hpp"
#include <string>
#include <vector>

namespace maxopt {

class SnapshotManager;

struct TroubleshootItem {
    size_t index = 0;
    std::wstring id;
    std::wstring title;
    std::wstring symptom;
    std::wstring fix_detail;
    bool reboot_recommended = false;
};

class Troubleshooter {
public:
    Troubleshooter();

    std::vector<TroubleshootItem> items() const { return items_; }
    TweakResult run_fix(size_t index, SnapshotManager& snap);
    static TweakResult launch_system_restore_ui();

private:
    std::vector<TroubleshootItem> items_;
};

} // namespace maxopt
