#pragma once

#include "core/engine.hpp"
#include "core/updater.hpp"
#include "core/win_raii.hpp"

#include <d2d1.h>
#include <dwrite.h>
#include <shellapi.h>
#include <atomic>
#include <functional>
#include <mutex>
#include <thread>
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
        // 20=export_profile, 21=import_profile,
        // 22=filter_pill, 23=search_box, 24=clear_search,
        // 25=appx_remove, 26=appx_refresh,
        // 27=task_disable, 28=task_enable, 29=task_refresh,
        // 30=toggle_booster, 31=toggle_autopurge, 32=hide_to_tray,
        // 33=reboot_now, 34=reboot_dismiss, 35=open_log_modal, 36=open_whats_new,
        // 37=modal_apply_tweak, 38=modal_revert_tweak,
        // 39=sub_tab, 40=apply_category, 41=revert_category, 42=quick_purge_ram,
        // 43=troubleshoot_run, 44=open_rstrui, 45=dismiss_toast
        int param = 0;
    };

    static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT handle_msg(UINT msg, WPARAM wp, LPARAM lp);

    bool init_d2d();
    void discard_device_resources();
    bool ensure_render_target();
    void load_logo_bitmap();
    void draw_app_logo(D2D1_RECT_F r);
    void render();
    void run_async(std::wstring busy_label, std::function<void()> fn, bool show_toast_on_done = true, int target_tweak_idx = -1);
    void trigger_update_check(bool silent);
    void trigger_update_install();

    void setup_tray_icon();
    void remove_tray_icon();
    void show_tray_menu();
    std::wstring pick_profile_file(bool save_dialog);
    void restart_pc_now();
    void check_first_run_whats_new();
    void switch_main_nav(int nav_idx);
    void switch_sub_tab(int sub_idx);
    void show_toast(const std::wstring& msg, int kind);
    void ensure_anim_timer();
    void stop_anim_timer_if_idle();

    float to_dip(int px) const { return static_cast<float>(px) * 96.0f / static_cast<float>(dpi_); }
    int to_px(float dip) const { return static_cast<int>(dip * static_cast<float>(dpi_) / 96.0f); }

    OptimizerEngine& engine_;
    HINSTANCE inst_ = nullptr;
    HWND hwnd_ = nullptr;
    HICON tray_hicon_ = nullptr;
    NOTIFYICONDATAW nid_{};
    bool tray_added_ = false;

    UINT dpi_ = 96;
    int selected_nav_ = 0;    // 0=Performance, 1=Debloat, 2=Live Tools, 3=Profiles & Backups
    int perf_sub_ = 0;        // 0=CPU & Kernel, 1=GPU & Input, 2=Network, 3=Memory & Storage
    int debloat_sub_ = 0;     // 0=MS Apps & Shell, 1=Services & Tasks, 2=Defender & Updates, 3=Daily Apps
    int tools_sub_ = 0;       // 0=Startup Manager, 1=AppX Browser, 2=Task Manager, 3=Troubleshooter
    int filter_mode_ = 0;     // 0=All, 1=Changed, 2=Default, 3=Reboot, 4=Optional
    std::wstring search_query_;
    bool search_focused_ = false;

    float scroll_y_ = 0.0f;
    float max_scroll_ = 0.0f;
    float modal_scroll_y_ = 0.0f;
    float modal_max_scroll_ = 0.0f;
    D2D1_POINT_2F mouse_dip_{-1.0f, -1.0f};
    bool tracking_mouse_ = false;

    int info_modal_idx_ = -1;
    int confirm_modal_idx_ = -1;
    bool about_modal_open_ = false;
    bool log_modal_open_ = false;
    bool whats_new_modal_open_ = false;
    std::atomic<bool> reboot_banner_visible_{false};
    D2D1_RECT_F modal_rect_{};

    // Animation, busy pulse, card flash & toast feedback
    bool anim_timer_active_ = false;
    std::atomic<int> active_tweak_idx_{-1};
    int flash_tweak_idx_ = -1;
    ULONGLONG flash_start_tick_ = 0;
    std::wstring toast_text_;
    int toast_kind_ = 1; // 0=info, 1=success, 2=reboot/warn, 3=error
    ULONGLONG toast_start_tick_ = 0;
    bool pending_toast_on_done_ = false;
    int pending_flash_idx_ = -1;

    std::atomic<bool> busy_{false};
    std::atomic<bool> closing_{false};
    std::atomic<float> update_progress_{-1.0f};
    std::mutex ui_mtx_;
    std::wstring busy_text_;
    UpdateInfo update_info_;

    std::thread worker_;
    std::vector<HitRect> hits_;

    ComPtr<ID2D1Factory> d2d_factory_;
    ComPtr<ID2D1HwndRenderTarget> rt_;
    ComPtr<ID2D1SolidColorBrush> brush_;
    ComPtr<ID2D1Bitmap> logo_bmp_;
    ComPtr<IDWriteFactory> dw_factory_;
    ComPtr<IDWriteTextFormat> font_title_;
    ComPtr<IDWriteTextFormat> font_body_;
    ComPtr<IDWriteTextFormat> font_small_;
    ComPtr<IDWriteTextFormat> font_badge_;
    ComPtr<IDWriteTextFormat> font_section_;
    ComPtr<IDWriteTextFormat> font_brand_;
    ComPtr<IDWriteTextFormat> font_group_;
};

} // namespace maxopt
