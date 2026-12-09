#pragma once

#include "core/snapshot.hpp"
#include "core/tweak_base.hpp"
#include "core/startup_manager.hpp"
#include "core/sys_info.hpp"
#include "core/live_inspector.hpp"
#include "core/appx_browser.hpp"
#include "core/task_manager.hpp"
#include "core/troubleshooter.hpp"
#include "core/game_booster.hpp"
#include "core/action_log.hpp"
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
    std::wstring on_enable_info;
    std::wstring on_disable_info;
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
    TweakResult apply_category(Category cat);
    TweakResult revert_category(Category cat);

    void scan_startup();
    std::vector<StartupEntry> snapshot_startup() const;
    TweakResult toggle_startup(size_t index, bool enable);
    TweakResult set_all_safe_startup(bool enable);

    TweakResult export_profile_to(const std::wstring& path_opt = L"");
    TweakResult import_profile_from(const std::wstring& path_opt = L"");
    SystemSummary system_summary() const;

    void scan_appx();
    std::vector<AppxItem> snapshot_appx() const;
    TweakResult remove_appx_item(size_t index);

    void scan_tasks();
    std::vector<ScheduledTaskItem> snapshot_tasks() const;
    TweakResult toggle_task(size_t index, bool enable);

    std::vector<TroubleshootItem> snapshot_troubleshooter() const;
    TweakResult run_troubleshooter(size_t index);
    TweakResult open_windows_restore_ui();

    void set_game_booster(bool enabled);
    void set_auto_purge(bool enabled);
    void set_idle_maint(bool enabled);
    bool game_booster_enabled() const { return booster_.booster_enabled(); }
    bool auto_purge_enabled() const { return booster_.auto_purge_enabled(); }
    bool idle_maint_enabled() const { return booster_.idle_maint_enabled(); }
    std::wstring active_boosted_game() const { return booster_.active_game(); }
    std::wstring active_booster_profile() const { return booster_.active_profile_status(); }
    TweakResult quick_standby_purge();

    void refresh_health();
    void refresh_live_metrics_fast();
    std::vector<logic::CustomGameProfile> snapshot_custom_game_profiles() const { return booster_.custom_profiles(); }
    TweakResult add_custom_game_profile(const logic::CustomGameProfile& prof);
    TweakResult remove_custom_game_profile(size_t index);
    TweakResult toggle_custom_game_profile_flag(size_t index, int flag_kind);

    TweakResult run_shader_cache_clean();
    std::wstring last_shader_clean_summary() const;
    void scan_top_processes();
    std::vector<ProcessInspectItem> snapshot_top_processes() const;
    TweakResult lower_process_priority(size_t index);
    TweakResult kill_background_process(size_t index);
    TweakResult run_ping_monitor(const std::wstring& label, const std::wstring& host);
    PingMonitorResult last_ping_result() const;
    size_t drifted_count() const;
    std::vector<std::wstring> drifted_names() const;
    TweakResult reapply_drifted();

    std::vector<std::wstring> log_lines() const { return log_.lines(); }
    std::wstring log_file_path() const { return log_.log_file_path(); }

private:
    static int query_process_count();

    mutable std::mutex mtx_;
    SnapshotManager snap_;
    StartupManager startup_;
    AppxBrowser appx_browser_;
    ScheduledTaskManager task_mgr_;
    Troubleshooter troubleshooter_;
    ActionLog log_;
    GameBooster booster_;
    std::vector<std::unique_ptr<ITweak>> tweaks_;
    std::vector<TweakView> views_;
    std::wstring last_log_ = L"Vanguard-Safe profile ready. Browse categories on the left or click '?' on any tweak.";
    void load_baseline_ids();
    void save_baseline_ids() const;
    void record_baseline_applied(const std::string& id);
    void record_baseline_reverted(const std::string& id);
    void recompute_drift_locked();

    int proc_count_ = 0;
    SystemSummary sys_info_;
    std::vector<std::string> baseline_ids_;
    std::vector<std::string> drifted_ids_;
    std::wstring last_shader_clean_;
    std::vector<ProcessInspectItem> top_procs_;
    PingMonitorResult last_ping_;
};

} // namespace maxopt
