#pragma once

#include "core/engine.hpp"
#include "core/win_raii.hpp"

#include <d2d1.h>
#include <dwrite.h>
#include <atomic>
#include <functional>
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
        int param = 0;
    };

    static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT handle_msg(UINT msg, WPARAM wp, LPARAM lp);

    bool init_d2d();
    void discard_device_resources();
    bool ensure_render_target();
    void render();
    void run_async(std::wstring busy_label, std::function<void()> fn);
    float to_dip(int px) const { return static_cast<float>(px) * 96.0f / static_cast<float>(dpi_); }

    OptimizerEngine& engine_;
    HWND hwnd_ = nullptr;
    UINT dpi_ = 96;
    int selected_nav_ = 0;
    float scroll_y_ = 0.0f;
    D2D1_POINT_2F mouse_dip_{-1.0f, -1.0f};

    std::atomic<bool> busy_{false};
    std::wstring busy_text_;
    std::thread worker_;
    std::vector<HitRect> hits_;

    ComPtr<ID2D1Factory> d2d_factory_;
    ComPtr<ID2D1HwndRenderTarget> rt_;
    ComPtr<IDWriteFactory> dw_factory_;
    ComPtr<IDWriteTextFormat> font_title_;
    ComPtr<IDWriteTextFormat> font_body_;
    ComPtr<IDWriteTextFormat> font_small_;
    ComPtr<IDWriteTextFormat> font_badge_;
};

} // namespace maxopt
