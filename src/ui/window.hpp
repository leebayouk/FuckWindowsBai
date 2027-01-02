#pragma once

#include "core/engine.hpp"
#include "core/updater.hpp"
#include "core/win_raii.hpp"
#include "ui/window_internal.hpp"

#include <d2d1_1.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <dwrite_3.h>
#include <atomic>
#include <functional>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace maxopt {

class MainWindow {
public:
    explicit MainWindow(OptimizerEngine& engine);
    ~MainWindow();

    bool create(HINSTANCE inst);
    int run();

private:
    struct HitRect {
        D2D1_RECT_F rect{};
        int kind = 0;
        // 1=main_nav, 2=apply_one, 3=revert_one, 4=restore_point, 5=apply_all, 6=revert_all,
        // 7=min, 8=close, 9=info_tweak, 10=update_btn, 11=about_logo, 12=modal_close,
        // 13=confirm_rp_and_apply, 14=confirm_apply_only,
        // 15=startup_disable, 16=startup_enable, 17=startup_disable_all, 18=startup_enable_all, 19=startup_refresh,
        // 22=filter_pill, 23=search_box, 24=clear_search,
        // 25=appx_remove, 26=appx_refresh,
        // 27=task_disable, 28=task_enable, 29=task_refresh,
        // 33=reboot_now, 34=reboot_dismiss, 35=open_log_modal, 36=open_whats_new,
        // 37=modal_apply_tweak, 38=modal_revert_tweak,
        // 39=sub_tab, 40=apply_category, 41=revert_category,
        // 43=troubleshoot_run, 44=open_rstrui, 45=dismiss_toast, 46=reapply_drifted,
        // 47=refresh_health, 48=drift_pill,
        // 55=accent_preset, 57=clean_shader_cache,
        // 58=ping_preset, 59=ping_host_input, 60=ping_run_custom,
        // 61=proc_refresh, 62=proc_lower_prio, 63=proc_kill,
        // 64=toggle_auto_reapply_logon, 65=toggle_auto_reapply_launch,
        // 66=toggle_advanced_mode, 67=apply_balanced_preset, 68=jump_repairs, 69=jump_monitor,
        // 70=repair_filter_chip, 71=repair_search_box, 72=repair_search_clear,
        // 73=maximize_toggle, 74=safe_game_boost, 75=safe_lag_reduction,
        // 76=fix_refresh_rate, 77=dismiss_opt_comp, 78=toggle_weekly_cleanup,
        // 79=scan_games, 80=toggle_game_gpu, 81=toggle_game_cpu,
        // 82=toggle_expand_card, 83=toggle_mica_backdrop, 84=toggle_reduced_motion,
        // 85=open_command_palette, 86=cmd_palette_item, 87=cmd_palette_close,
        // 88=add_custom_game, 89=toggle_game_fso, 90=export_profile, 91=import_profile,
        // 92=edit_custom_av_list, 93=copy_session_log, 94=open_session_log_file,
        // 95=ecoqos_throttle, 96=ecoqos_restore, 97=boost_game, 98=toggle_game_defender, 99=prot_confirm_proceed
        int param = 0;
    };

    struct ClickPulse {
        D2D1_RECT_F rect{};
        double start_ms = 0.0;
        D2D1_COLOR_F color{};
    };

    static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT handle_msg(UINT msg, WPARAM wp, LPARAM lp);

    bool init_d2d();
    void discard_device_resources();
    bool ensure_render_target();
    bool create_swapchain_bitmap();
    void resize_swapchain(UINT width, UINT height);
    void load_logo_bitmap();

    // Shared rendering helpers (window_render.cpp & window_modals.cpp)
    void fill_rrect(D2D1_RECT_F r, float rad, D2D1_COLOR_F col);
    void draw_rrect(D2D1_RECT_F r, float rad, D2D1_COLOR_F col);
    void draw_animated_checkmark(D2D1_POINT_2F center, float size, float progress, D2D1_COLOR_F col, float stroke = 1.8f);
    void draw_nav_icon(int icon_id, D2D1_POINT_2F center, D2D1_COLOR_F col);
    void spawn_click_pulse(D2D1_RECT_F r, D2D1_COLOR_F col);
    void draw_text(const std::wstring& txt, IDWriteTextFormat* fmt, D2D1_RECT_F r, D2D1_COLOR_F col);
    void draw_btn(D2D1_RECT_F r, const std::wstring& label, D2D1_COLOR_F bg, D2D1_COLOR_F fg,
                  int kind, int param, bool modal_open, float bottom_bar_h, D2D1_SIZE_F sz, bool clip_to_view = false);
    void draw_app_logo(D2D1_RECT_F r);
    void draw_spotlight_border(D2D1_RECT_F r, float rad, float intensity = 1.0f);
    void draw_sparkline(D2D1_RECT_F r, const std::vector<float>& samples, D2D1_COLOR_F stroke_col, float floor_min = 0.0f, float min_span = 10.0f);
    void draw_toggle_switch(D2D1_RECT_F r, float anim_t, bool hot, bool pressed, bool is_running);
    void render();
    void render_modals(D2D1_SIZE_F sz, const std::vector<TweakView>& items);
    void render_tooltip(D2D1_SIZE_F sz, bool modal_open);

    void run_async(std::wstring busy_label, std::function<void()> fn, bool show_toast_on_done = true, int target_tweak_idx = -1, int target_repair_idx = -1, bool batch_celebration = false);
    void trigger_update_check(bool silent);
    void trigger_update_install();

    void restart_pc_now();
    void check_first_run_whats_new();
    void load_ui_settings();
    void save_ui_settings() const;
    void capture_window_geometry();
    void apply_mica_backdrop();
    void open_command_palette();
    void close_command_palette();
    void rebuild_palette_results();
    void execute_palette_entry(int result_pos);
    void switch_main_nav(int nav_idx);
    void switch_sub_tab(int sub_idx);
    void show_toast(const std::wstring& msg, int kind);

    double qpc_now_ms() const;
    void request_anim_frame();
    bool step_animations(float dt_sec);
    void reset_scroll_immediate();

    float to_dip(int px) const { return static_cast<float>(px) * 96.0f / static_cast<float>(dpi_); }
    int to_px(float dip) const { return static_cast<int>(dip * static_cast<float>(dpi_) / 96.0f); }

    OptimizerEngine& engine_;
    HINSTANCE inst_ = nullptr;
    HWND hwnd_ = nullptr;

    UINT dpi_ = 96;
    int selected_nav_ = 4;    // 4=Quick Start Home (default), 0=Performance, 1=Debloat, 2=System Tools, 3=Profiles & Backups
    int perf_sub_ = 0;        // 0=CPU & Kernel, 1=GPU & Input, 2=Network, 3=Memory & Storage
    int debloat_sub_ = 0;     // 0=MS Apps & Shell, 1=Services & Tasks, 2=Defender & Updates, 3=Daily Apps
    int tools_sub_ = 0;       // 0=Startup, 1=AppX, 2=Tasks, 3=Repairs, 4=Monitor
    int filter_mode_ = 0;     // 0=All, 1=Changed, 2=Default, 3=Reboot, 4=Optional
    std::wstring search_query_;
    bool search_focused_ = false;

    // Accent color preset & Live Ping Monitor inline input state
    int accent_preset_ = 0;
    bool auto_reapply_on_launch_ = false;
    bool advanced_mode_ = false;
    bool mica_backdrop_ = false;
    bool reduced_motion_ = false;
    bool reduced_motion_user_set_ = false;
    int saved_win_x_ = -32000;
    int saved_win_y_ = -32000;
    int saved_win_w_ = 0;
    int saved_win_h_ = 0;
    bool saved_win_max_ = false;
    int repair_filter_ = 0;
    std::wstring repair_query_;
    bool repair_search_focused_ = false;
    std::wstring ping_host_input_ = L"1.1.1.1";
    bool ping_host_focused_ = false;

    float scroll_y_ = 0.0f;
    float target_scroll_y_ = 0.0f;
    float max_scroll_ = 0.0f;
    float modal_scroll_y_ = 0.0f;
    float modal_target_scroll_y_ = 0.0f;
    float modal_max_scroll_ = 0.0f;
    D2D1_POINT_2F mouse_dip_{-1.0f, -1.0f};
    bool tracking_mouse_ = false;

    // Slim auto-fading draggable scrollbars (main viewport & info modal)
    float main_sb_alpha_ = 0.0f;
    double main_sb_active_ms_ = -10000.0;
    D2D1_RECT_F main_sb_thumb_rc_{};
    float main_sb_track_top_ = 0.0f;
    float main_sb_track_h_ = 0.0f;
    float main_sb_thumb_h_ = 0.0f;
    bool main_sb_dragging_ = false;
    float main_sb_drag_offset_y_ = 0.0f;

    float modal_sb_alpha_ = 0.0f;
    double modal_sb_active_ms_ = -10000.0;
    D2D1_RECT_F modal_sb_thumb_rc_{};
    float modal_sb_track_top_ = 0.0f;
    float modal_sb_track_h_ = 0.0f;
    float modal_sb_thumb_h_ = 0.0f;
    bool modal_sb_dragging_ = false;
    float modal_sb_drag_offset_y_ = 0.0f;

    int info_modal_idx_ = -1;
    int confirm_modal_idx_ = -1;
    int prot_confirm_kind_ = 0; // 0=none, 1=startup_disable, 2=appx_remove
    int prot_confirm_idx_ = -1;
    std::wstring prot_confirm_name_;
    std::wstring prot_confirm_detail_;
    bool about_modal_open_ = false;
    bool log_modal_open_ = false;
    bool whats_new_modal_open_ = false;
    bool cmd_palette_open_ = false;
    std::wstring cmd_palette_query_;
    int cmd_palette_sel_ = 0;
    std::vector<ui_detail::PaletteEntry> cmd_palette_results_;
    std::atomic<bool> reboot_banner_visible_{false};
    D2D1_RECT_F modal_rect_{};

    // High-resolution QPC timing & smooth UI animation state
    LARGE_INTEGER qpc_freq_{};
    LARGE_INTEGER last_qpc_{};
    bool anim_running_ = false;
    float nav_indicator_y_ = -1.0f;
    logic::SpringState nav_spring_{-1.0f, 0.0f};
    logic::SpringState mode_pill_spring_{0.0f, 0.0f};
    bool mode_pill_init_ = false;
    float sub_underline_l_ = -1.0f;
    float sub_underline_r_ = -1.0f;
    float target_sub_l_ = -1.0f;
    float target_sub_r_ = -1.0f;
    float smooth_safe_ratio_ = -1.0f;
    float target_safe_ratio_ = 0.0f;
    float modal_anim_ = 0.0f;
    int focused_tweak_idx_ = -1;
    std::vector<int> visible_tweak_indices_;
    uint64_t hovered_hit_key_ = 0;
    uint64_t tooltip_hit_key_ = 0;
    double tooltip_hover_start_ms_ = 0.0;
    uint64_t pressed_hit_key_ = 0;
    int hovered_card_idx_ = -1;
    float view_transition_t_ = 1.0f;
    std::unordered_map<uint64_t, float> hover_alphas_;
    std::unordered_map<int, float> card_hover_alphas_;
    int expanded_tweak_idx_ = -1;
    std::unordered_map<int, float> card_expand_alphas_;
    std::unordered_map<int, float> tweak_toggle_anims_;
    std::vector<uint8_t> cached_tweak_on_;
    std::vector<ClickPulse> click_pulses_;

    std::atomic<int> active_tweak_idx_{-1};
    std::atomic<int> active_repair_idx_{-1};
    int flash_tweak_idx_ = -1;
    double flash_start_ms_ = 0.0;
    int flash_repair_idx_ = -1;
    double repair_flash_start_ms_ = 0.0;
    std::atomic<bool> last_repair_ok_{true};
    std::unordered_set<int> completed_repairs_;
    double batch_flash_start_ms_ = -10000.0;
    std::wstring toast_text_;
    int toast_kind_ = 1; // 0=info, 1=success, 2=reboot/warn, 3=error
    double toast_start_ms_ = 0.0;
    std::atomic<bool> pending_toast_on_done_{false};
    std::atomic<bool> pending_batch_flash_{false};
    int pending_flash_idx_ = -1;
    int pending_repair_flash_idx_ = -1;

    std::atomic<bool> busy_{false};
    std::atomic<bool> closing_{false};
    std::atomic<float> update_progress_{-1.0f};
    std::mutex ui_mtx_;
    std::atomic<float> batch_progress_{-1.0f};
    std::wstring batch_step_label_;
    std::wstring busy_text_;
    UpdateInfo update_info_;

    std::thread worker_;
    std::vector<HitRect> hits_;
    HCURSOR cur_arrow_ = nullptr;
    HCURSOR cur_hand_ = nullptr;
    HCURSOR cur_ibeam_ = nullptr;

    ComPtr<ID2D1Factory1> d2d_factory_;
    ComPtr<ID3D11Device> d3d_device_;
    ComPtr<ID2D1Device> d2d_device_;
    ComPtr<ID2D1DeviceContext> rt_;
    ComPtr<IDXGISwapChain1> swap_chain_;
    ComPtr<ID2D1Bitmap1> backbuffer_bmp_;
    ComPtr<ID2D1SolidColorBrush> brush_;
    ComPtr<ID2D1LinearGradientBrush> top_fade_brush_;
    ComPtr<ID2D1LinearGradientBrush> bot_fade_brush_;
    ComPtr<ID2D1RadialGradientBrush> spotlight_brush_;
    ComPtr<ID2D1Bitmap> logo_bmp_;
    ComPtr<IDWriteFactory> dw_factory_;
    ComPtr<IDWriteInMemoryFontFileLoader> mem_font_loader_;
    ComPtr<IDWriteFontCollection1> custom_font_collection_;
    ComPtr<IDWriteTextFormat> font_title_;
    ComPtr<IDWriteTextFormat> font_body_;
    ComPtr<IDWriteTextFormat> font_body_mid_;
    ComPtr<IDWriteTextFormat> font_small_;
    ComPtr<IDWriteTextFormat> font_small_mid_;
    ComPtr<IDWriteTextFormat> font_badge_;
    ComPtr<IDWriteTextFormat> font_section_;
    ComPtr<IDWriteTextFormat> font_group_;
    ComPtr<IDWriteTextFormat> font_hero_;
    ComPtr<IDWriteTextFormat> font_subtitle_;
    ComPtr<IDWriteTextFormat> font_cta_;
    ComPtr<IDWriteTextFormat> font_cta_sub_;
    ComPtr<IDWriteTextFormat> font_brand_left_;
};

} // namespace maxopt
