#pragma once

#include "core/snapshot.hpp"
#include "core/tweak_base.hpp"
#include "core/startup_manager.hpp"
#include "core/sys_info.hpp"
#include "core/live_inspector.hpp"
#include "core/appx_browser.hpp"
#include "core/task_manager.hpp"
#include "core/troubleshooter.hpp"
#include "core/action_log.hpp"
#include "core/game_scanner.hpp"
#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <cstdint>
#include <string>
#include <vector>

namespace maxopt {

struct OptimizationComparison {
    bool valid = false;
    std::wstring preset_name;
    int before_procs = 0;
    int after_procs = 0;
    unsigned long long before_ram_mb = 0;
    unsigned long long after_ram_mb = 0;
    unsigned long before_timer_100ns = 0;
    unsigned long after_timer_100ns = 0;
    int before_ping_ms = -1;
    int after_ping_ms = -1;
};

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
    std::vector<uint8_t> snapshot_tweak_applied_flags() const;
    size_t troubleshooter_count() const;
    size_t startup_count() const;
    size_t appx_count() const;
    size_t task_count() const;
    size_t game_count() const;
    std::wstring last_log() const;
    void set_log(const std::wstring& msg);
    int live_process_count() const;

    TweakResult create_snapshot();
    TweakResult apply_one(size_t index);
    TweakResult revert_one(size_t index);
    using BatchProgressFn = std::function<void(size_t current, size_t total, const std::wstring& step_name)>;
    TweakResult apply_balanced_preset(BatchProgressFn on_progress = nullptr);
    TweakResult apply_safe_game_boost();
    TweakResult apply_safe_lag_reduction();
    TweakResult apply_all(BatchProgressFn on_progress = nullptr);
    TweakResult revert_all();
    bool has_backup_snapshot() const;
    TweakResult apply_category(Category cat);
    TweakResult revert_category(Category cat);

    void scan_startup();
    std::vector<StartupEntry> snapshot_startup() const;
    TweakResult toggle_startup(size_t index, bool enable);
    TweakResult set_all_safe_startup(bool enable);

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

    void refresh_health();
    void refresh_live_metrics_fast();
    void refresh_monitor_only();

    TweakResult run_shader_cache_clean();
    std::wstring last_shader_clean_summary() const;
    void scan_shader_cache_preview();
    std::wstring shader_cache_preview_summary() const;
    void scan_top_processes();
    std::vector<ProcessInspectItem> snapshot_top_processes() const;
    TweakResult lower_process_priority(size_t index);
    TweakResult kill_background_process(size_t index);
    TweakResult run_ping_monitor(const std::wstring& label, const std::wstring& host);
    PingMonitorResult last_ping_result() const;
    std::vector<float> snapshot_ram_history() const;
    std::vector<float> snapshot_ping_history() const;
    size_t drifted_count() const;
    std::vector<std::wstring> drifted_names() const;
    TweakResult reapply_drifted();
    bool auto_reapply_logon_enabled() const;
    TweakResult set_auto_reapply_logon(bool enable);
    bool weekly_cleanup_enabled() const;
    TweakResult set_weekly_cleanup(bool enable);
    TweakResult apply_max_refresh_rate();
    OptimizationComparison last_opt_comparison() const;
    void clear_opt_comparison();
    void scan_installed_games();
    std::vector<GameEntry> snapshot_games() const;
    TweakResult add_custom_game(const std::wstring& exe_path);
    TweakResult toggle_game_high_perf_gpu(size_t index, bool enable);
    TweakResult toggle_game_high_cpu_prio(size_t index, bool enable);
    TweakResult toggle_game_disable_fso(size_t index, bool enable);
    TweakResult toggle_game_defender_excl(size_t index, bool enable);
    TweakResult boost_game(size_t index);
    TweakResult throttle_background_hogs();
    TweakResult restore_background_hogs();
    size_t throttled_hog_count() const;
    TweakResult export_profile_to_file(const std::wstring& file_path);
    TweakResult import_profile_from_file(const std::wstring& file_path, BatchProgressFn on_progress = nullptr);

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
    std::vector<std::unique_ptr<ITweak>> tweaks_;
    std::vector<TweakView> views_;
    std::wstring last_log_ = L"Vanguard-Safe profile ready. Browse categories on the left or click '?' on any tweak.";
    void load_baseline_ids();
    void save_baseline_ids() const;
    void record_baseline_applied(const std::string& id, bool persist = true);
    void record_baseline_reverted(const std::string& id, bool persist = true);
    void recompute_drift_locked();

    int proc_count_ = 0;
    SystemSummary sys_info_;
    std::vector<std::string> baseline_ids_;
    std::vector<std::string> drifted_ids_;
    std::wstring last_shader_clean_;
    std::wstring shader_cache_preview_;
    std::vector<ProcessInspectItem> top_procs_;
    PingMonitorResult last_ping_;
    std::vector<float> ram_history_;
    std::vector<float> ping_history_;
    GameScanner game_scanner_;
    OptimizationComparison opt_comp_;
    bool auto_reapply_logon_ = false;
    bool weekly_cleanup_ = false;
    std::atomic<bool> backup_created_{false};
};

} // namespace maxopt
