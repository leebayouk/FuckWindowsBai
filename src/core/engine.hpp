#pragma once

#include "core/snapshot.hpp"
#include "core/tweak_base.hpp"
#include "core/startup_manager.hpp"
#include "core/sys_info.hpp"
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace maxopt {

struct TweakView {
    size_t index = 0;
    std::wstring id;
    std::wstring name;
    std::wstring description;
    std::wstring what_it_does;
    std::wstring safety_note;
    Category category = Category::AppsDebloat;
    bool requires_reboot = false;
    bool is_optional = false;
    TweakState state = TweakState::Default;
    std::wstring detail;
};

class OptimizerEngine {
public:
    OptimizerEngine();

    void inspect_all();
    std::vector<TweakView> snapshot_views() const;
    std::wstring last_log() const;
    void set_log(const std::wstring& msg);
    int live_process_count() const;

    TweakResult create_snapshot();
    TweakResult apply_one(size_t index);
    TweakResult revert_one(size_t index);
    TweakResult apply_all();
    TweakResult revert_all();

    void scan_startup();
    std::vector<StartupEntry> snapshot_startup() const;
    TweakResult toggle_startup(size_t index, bool enable);
    TweakResult set_all_safe_startup(bool enable);

    TweakResult export_profile();
    TweakResult import_profile();
    SystemSummary system_summary() const;

private:
    static int query_process_count();

    mutable std::mutex mtx_;
    SnapshotManager snap_;
    StartupManager startup_;
    std::vector<std::unique_ptr<ITweak>> tweaks_;
    std::vector<TweakView> views_;
    std::wstring last_log_ = L"Vanguard-Safe profile ready. Browse categories on the left or click '?' on any tweak.";
    int proc_count_ = 0;
    SystemSummary sys_info_;
};

} // namespace maxopt
