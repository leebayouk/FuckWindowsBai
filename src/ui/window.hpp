#pragma once

#include "core/engine.hpp"
#include "core/updater.hpp"
#include "core/win_raii.hpp"

#include <d2d1.h>
#include <dwrite.h>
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
        // 1=nav, 2=apply_one, 3=revert_one, 4=restore_point, 5=apply_all, 6=revert_all,
        // 7=min, 8=close, 9=info_tweak, 10=update_btn, 11=about_logo, 12=modal_close,
        // 13=confirm_rp_and_apply, 14=confirm_apply_only,
        // 15=startup_disable, 16=startup_enable, 17=startup_disable_all, 18=startup_enable_all, 19=startup_refresh,
        // 20=export_profile, 21=import_profile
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
    void run_async(std::wstring busy_label, std::function<void()> fn);
    void trigger_update_check(bool silent);
    void trigger_update_install();
    float to_dip(int px) const { return static_cast<float>(px) * 96.0f / static_cast<float>(dpi_); }
    int to_px(float dip) const { return static_cast<int>(dip * static_cast<float>(dpi_) / 96.0f); }

    OptimizerEngine& engine_;
    HINSTANCE inst_ = nullptr;
    HWND hwnd_ = nullptr;
    UINT dpi_ = 96;
    int selected_nav_ = 0;
    float scroll_y_ = 0.0f;
    float max_scroll_ = 0.0f;
    D2D1_POINT_2F mouse_dip_{-1.0f, -1.0f};
    bool tracking_mouse_ = false;

    int info_modal_idx_ = -1;
    int confirm_modal_idx_ = -1;
    bool about_modal_open_ = false;
    D2D1_RECT_F modal_rect_{};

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
};

} // namespace maxopt
