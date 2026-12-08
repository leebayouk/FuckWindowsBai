#include "ui/window.hpp"
#include "ui/theme.hpp"

#include <dwmapi.h>
#include <objbase.h>
#include <windowsx.h>
#include <algorithm>

namespace maxopt {

namespace {
constexpr UINT WM_APP_REFRESH = WM_APP + 1;
constexpr DWORD kDwmUseImmersiveDarkMode = 20;
constexpr DWORD kDwmWindowCornerPreference = 33;
constexpr DWORD kDwmCornerRound = 2;

constexpr float kTitleH = 48.0f;
constexpr float kRailW  = 196.0f;
constexpr float kFooterH = 34.0f;

const wchar_t* kNavLabels[] = {
    L"All Safe Tweaks",
    L"Power & CPU",
    L"Interrupts & MSI",
    L"Network",
    L"Services & Tasks",
    L"Shell & AppX",
    L"Memory"
};

bool pt_in_rect(D2D1_POINT_2F p, const D2D1_RECT_F& r) {
    return p.x >= r.left && p.x <= r.right && p.y >= r.top && p.y <= r.bottom;
}
} // namespace

MainWindow::MainWindow(OptimizerEngine& engine) : engine_(engine) {}

MainWindow::~MainWindow() {
    if (worker_.joinable()) worker_.join();
    discard_device_resources();
}

bool MainWindow::init_d2d() {
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, d2d_factory_.put()))) return false;
    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                   reinterpret_cast<IUnknown**>(dw_factory_.put())))) return false;

    auto mk_font = [&](float size, DWRITE_FONT_WEIGHT w, ComPtr<IDWriteTextFormat>& out) {
        return SUCCEEDED(dw_factory_->CreateTextFormat(
            L"Segoe UI", nullptr, w, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
            size, L"en-us", out.put()));
    };
    if (!mk_font(15.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, font_title_)) return false;
    if (!mk_font(13.5f, DWRITE_FONT_WEIGHT_NORMAL, font_body_)) return false;
    if (!mk_font(12.0f, DWRITE_FONT_WEIGHT_NORMAL, font_small_)) return false;
    if (!mk_font(11.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, font_badge_)) return false;

    font_title_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    font_badge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
    font_badge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    return true;
}

void MainWindow::discard_device_resources() {
    rt_.reset();
}

bool MainWindow::ensure_render_target() {
    if (rt_) return true;
    RECT rc{};
    GetClientRect(hwnd_, &rc);
    D2D1_SIZE_U sz = D2D1::SizeU(
        std::max<UINT>(1, rc.right - rc.left),
        std::max<UINT>(1, rc.bottom - rc.top));
    HRESULT hr = d2d_factory_->CreateHwndRenderTarget(
        D2D1::RenderTargetProperties(),
        D2D1::HwndRenderTargetProperties(hwnd_, sz),
        rt_.put());
    if (SUCCEEDED(hr) && rt_) {
        rt_->SetDpi(static_cast<float>(dpi_), static_cast<float>(dpi_));
        return true;
    }
    return false;
}

bool MainWindow::create(HINSTANCE inst) {
    if (!init_d2d()) return false;

    WNDCLASSEXW wc{sizeof(wc)};
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = L"FuckWindowsMainWindow";
    RegisterClassExW(&wc);

    int w = 1040, h = 680;
    int x = (GetSystemMetrics(SM_CXSCREEN) - w) / 2;
    int y = (GetSystemMetrics(SM_CYSCREEN) - h) / 2;

    hwnd_ = CreateWindowExW(
        0, wc.lpszClassName, L"FuckWindows - Vanguard-Safe Gaming Optimizer",
        WS_POPUP | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX,
        x, y, w, h, nullptr, nullptr, inst, this);
    if (!hwnd_) return false;

    dpi_ = GetDpiForWindow(hwnd_);
    BOOL dark = TRUE;
    DwmSetWindowAttribute(hwnd_, kDwmUseImmersiveDarkMode, &dark, sizeof(dark));
    DWORD corner = kDwmCornerRound;
    DwmSetWindowAttribute(hwnd_, kDwmWindowCornerPreference, &corner, sizeof(corner));

    ShowWindow(hwnd_, SW_SHOW);
    UpdateWindow(hwnd_);

    run_async(L"Inspecting system state...", [this] { engine_.inspect_all(); });
    return true;
}

int MainWindow::run() {
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return static_cast<int>(msg.wParam);
}

void MainWindow::run_async(std::wstring busy_label, std::function<void()> fn) {
    if (busy_.exchange(true)) return;
    if (worker_.joinable()) worker_.join();
    busy_text_ = std::move(busy_label);
    InvalidateRect(hwnd_, nullptr, FALSE);

    worker_ = std::thread([this, task = std::move(fn)] {
        CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        task();
        CoUninitialize();
        busy_.store(false);
        PostMessageW(hwnd_, WM_APP_REFRESH, 0, 0);
    });
}

LRESULT CALLBACK MainWindow::wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    MainWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = static_cast<MainWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = hwnd;
    } else {
        self = reinterpret_cast<MainWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (self) return self->handle_msg(msg, wp, lp);
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT MainWindow::handle_msg(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_NCCALCSIZE:
            return 0;

        case WM_NCHITTEST: {
            POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            RECT wr{};
            GetWindowRect(hwnd_, &wr);
            const int b = 6;
            bool left = pt.x < wr.left + b;
            bool right = pt.x >= wr.right - b;
            bool top = pt.y < wr.top + b;
            bool bottom = pt.y >= wr.bottom - b;
            if (top && left) return HTTOPLEFT;
            if (top && right) return HTTOPRIGHT;
            if (bottom && left) return HTBOTTOMLEFT;
            if (bottom && right) return HTBOTTOMRIGHT;
            if (left) return HTLEFT;
            if (right) return HTRIGHT;
            if (top) return HTTOP;
            if (bottom) return HTBOTTOM;

            POINT cli = pt;
            ScreenToClient(hwnd_, &cli);
            D2D1_POINT_2F dip{to_dip(cli.x), to_dip(cli.y)};
            if (dip.y < kTitleH) {
                for (const auto& h : hits_) {
                    if (pt_in_rect(dip, h.rect)) return HTCLIENT;
                }
                return HTCAPTION;
            }
            return HTCLIENT;
        }

        case WM_DPICHANGED: {
            dpi_ = HIWORD(wp);
            if (rt_) rt_->SetDpi(static_cast<float>(dpi_), static_cast<float>(dpi_));
            auto* nr = reinterpret_cast<RECT*>(lp);
            SetWindowPos(hwnd_, nullptr, nr->left, nr->top, nr->right - nr->left, nr->bottom - nr->top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }

        case WM_SIZE:
            if (rt_ && LOWORD(lp) > 0 && HIWORD(lp) > 0) {
                rt_->Resize(D2D1::SizeU(LOWORD(lp), HIWORD(lp)));
            }
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;

        case WM_MOUSEMOVE:
            mouse_dip_ = {to_dip(GET_X_LPARAM(lp)), to_dip(GET_Y_LPARAM(lp))};
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;

        case WM_MOUSEWHEEL: {
            int delta = GET_WHEEL_DELTA_WPARAM(wp);
            scroll_y_ = std::max(0.0f, scroll_y_ - (delta / 120.0f) * 44.0f);
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }

        case WM_LBUTTONUP: {
            D2D1_POINT_2F p{to_dip(GET_X_LPARAM(lp)), to_dip(GET_Y_LPARAM(lp))};
            for (const auto& h : hits_) {
                if (!pt_in_rect(p, h.rect)) continue;
                if (h.kind == 7) { ShowWindow(hwnd_, SW_MINIMIZE); return 0; }
                if (h.kind == 8) { DestroyWindow(hwnd_); return 0; }
                if (h.kind == 1) { selected_nav_ = h.param; scroll_y_ = 0.0f; InvalidateRect(hwnd_, nullptr, FALSE); return 0; }
                if (busy_.load()) return 0;
                if (h.kind == 2) {
                    int idx = h.param;
                    run_async(L"Applying tweak...", [this, idx] { engine_.apply_one(static_cast<size_t>(idx)); });
                } else if (h.kind == 3) {
                    int idx = h.param;
                    run_async(L"Reverting tweak...", [this, idx] { engine_.revert_one(static_cast<size_t>(idx)); });
                } else if (h.kind == 4) {
                    run_async(L"Creating restore point & snapshot...", [this] { engine_.create_snapshot(); });
                } else if (h.kind == 5) {
                    run_async(L"Applying Vanguard-Safe Gaming preset...", [this] { engine_.apply_all(); });
                } else if (h.kind == 6) {
                    run_async(L"Reverting all tweaks from snapshot...", [this] { engine_.revert_all(); });
                }
                return 0;
            }
            return 0;
        }

        case WM_APP_REFRESH:
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;

        case WM_PAINT: {
            PAINTSTRUCT ps{};
            BeginPaint(hwnd_, &ps);
            render();
            EndPaint(hwnd_, &ps);
            return 0;
        }

        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd_, msg, wp, lp);
}

void MainWindow::render() {
    if (!ensure_render_target()) return;

    rt_->BeginDraw();
    rt_->Clear(theme::kBg);
    hits_.clear();

    const D2D1_SIZE_F sz = rt_->GetSize();
    ComPtr<ID2D1SolidColorBrush> brush;
    rt_->CreateSolidColorBrush(theme::kText, brush.put());

    auto fill_rrect = [&](D2D1_RECT_F r, float rad, D2D1_COLOR_F col) {
        brush->SetColor(col);
        rt_->FillRoundedRectangle(D2D1::RoundedRect(r, rad, rad), brush.ptr);
    };
    auto draw_rrect = [&](D2D1_RECT_F r, float rad, D2D1_COLOR_F col) {
        brush->SetColor(col);
        rt_->DrawRoundedRectangle(D2D1::RoundedRect(r, rad, rad), brush.ptr, 1.0f);
    };
    auto draw_text = [&](const std::wstring& txt, IDWriteTextFormat* fmt, D2D1_RECT_F r, D2D1_COLOR_F col) {
        brush->SetColor(col);
        rt_->DrawTextW(txt.c_str(), static_cast<UINT32>(txt.size()), fmt, r, brush.ptr);
    };

    brush->SetColor(theme::kRail);
    rt_->FillRectangle(D2D1::RectF(0, 0, kRailW, sz.height - kFooterH), brush.ptr);

    brush->SetColor(theme::kBorder);
    rt_->DrawLine({0, kTitleH}, {sz.width, kTitleH}, brush.ptr, 1.0f);
    rt_->DrawLine({kRailW, kTitleH}, {kRailW, sz.height - kFooterH}, brush.ptr, 1.0f);
    rt_->DrawLine({0, sz.height - kFooterH}, {sz.width, sz.height - kFooterH}, brush.ptr, 1.0f);

    draw_text(L"FuckWindows", font_title_.ptr, D2D1::RectF(18, 0, kRailW - 12, kTitleH), theme::kText);
    D2D1_RECT_F pill{kRailW + 16, 13, kRailW + 116, 35};
    fill_rrect(pill, 6.0f, theme::hex(0x132A1E));
    draw_rrect(pill, 6.0f, theme::kGreen);
    draw_text(L"Vanguard-Safe", font_badge_.ptr, pill, theme::kGreen);

    auto draw_btn = [&](D2D1_RECT_F r, const wchar_t* label, D2D1_COLOR_F bg, D2D1_COLOR_F fg, int kind, int param) {
        bool hot = pt_in_rect(mouse_dip_, r);
        fill_rrect(r, 6.0f, hot ? theme::kCardHover : bg);
        draw_rrect(r, 6.0f, hot ? theme::kAccent : theme::kBorder);
        draw_text(label, font_badge_.ptr, r, fg);
        hits_.push_back({r, kind, param});
    };

    float right_x = sz.width - 14.0f;
    draw_btn({right_x - 32, 10, right_x, 38}, L"X", theme::kCard, theme::kMuted, 8, 0);
    right_x -= 38.0f;
    draw_btn({right_x - 32, 10, right_x, 38}, L"_", theme::kCard, theme::kMuted, 7, 0);
    right_x -= 48.0f;
    draw_btn({right_x - 88, 10, right_x, 38}, L"Revert All", theme::kCard, theme::kText, 6, 0);
    right_x -= 96.0f;
    draw_btn({right_x - 94, 10, right_x, 38}, L"Apply All", theme::kAccent, theme::kText, 5, 0);
    right_x -= 102.0f;
    draw_btn({right_x - 94, 10, right_x, 38}, L"Snapshot", theme::kCard, theme::kText, 4, 0);

    for (int i = 0; i < 7; ++i) {
        D2D1_RECT_F nr{12, kTitleH + 14.0f + i * 40.0f, kRailW - 12, kTitleH + 46.0f + i * 40.0f};
        bool sel = (selected_nav_ == i);
        bool hot = pt_in_rect(mouse_dip_, nr);
        if (sel || hot) fill_rrect(nr, 6.0f, sel ? theme::hex(0x1D283A) : theme::kCard);
        if (sel) {
            brush->SetColor(theme::kAccent);
            rt_->FillRoundedRectangle(D2D1::RoundedRect({nr.left, nr.top + 6, nr.left + 3, nr.bottom - 6}, 1.5f, 1.5f), brush.ptr);
        }
        draw_text(kNavLabels[i], font_body_.ptr, {nr.left + 12, nr.top + 6, nr.right - 8, nr.bottom}, sel ? theme::kText : theme::kMuted);
        hits_.push_back({nr, 1, i});
    }

    D2D1_RECT_F view_rc{kRailW + 1, kTitleH + 1, sz.width - 1, sz.height - kFooterH - 1};
    rt_->PushAxisAlignedClip(view_rc, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

    auto items = engine_.snapshot_views();
    float y = kTitleH + 16.0f - scroll_y_;
    const float card_l = kRailW + 18.0f;
    const float card_r = sz.width - 18.0f;
    const float card_h = 92.0f;

    for (const auto& tv : items) {
        if (selected_nav_ != 0 && static_cast<int>(tv.category) + 1 != selected_nav_) continue;

        D2D1_RECT_F cr{card_l, y, card_r, y + card_h};
        if (cr.bottom >= kTitleH && cr.top <= sz.height - kFooterH) {
            fill_rrect(cr, 8.0f, theme::kCard);
            draw_rrect(cr, 8.0f, theme::kBorder);

            draw_text(tv.name, font_title_.ptr, {cr.left + 14, cr.top + 8, cr.right - 210, cr.top + 32}, theme::kText);
            draw_text(tv.description, font_small_.ptr, {cr.left + 14, cr.top + 34, cr.right - 210, cr.top + 64}, theme::kMuted);
            draw_text(tv.detail, font_small_.ptr, {cr.left + 14, cr.top + 66, cr.right - 210, cr.top + 86}, theme::kAccent);

            const wchar_t* st_lbl = L"Default";
            D2D1_COLOR_F st_col = theme::kMuted;
            switch (tv.state) {
                case TweakState::Applied:      st_lbl = L"Applied";       st_col = theme::kGreen; break;
                case TweakState::Partial:      st_lbl = L"Partial";       st_col = theme::kAmber; break;
                case TweakState::RebootNeeded: st_lbl = L"Reboot Needed"; st_col = theme::kAmber; break;
                case TweakState::Error:        st_lbl = L"Error";         st_col = theme::kRed;   break;
                default: break;
            }
            D2D1_RECT_F badge{cr.right - 196, cr.top + 14, cr.right - 102, cr.top + 36};
            draw_rrect(badge, 5.0f, st_col);
            draw_text(st_lbl, font_badge_.ptr, badge, st_col);

            D2D1_RECT_F b_apply{cr.right - 92, cr.top + 14, cr.right - 14, cr.top + 42};
            D2D1_RECT_F b_rev{cr.right - 92, cr.top + 48, cr.right - 14, cr.top + 76};
            draw_btn(b_apply, L"Apply", theme::kAccent, theme::kText, 2, static_cast<int>(tv.index));
            draw_btn(b_rev, L"Revert", theme::kBg, theme::kMuted, 3, static_cast<int>(tv.index));
        }
        y += card_h + 10.0f;
    }

    rt_->PopAxisAlignedClip();

    std::wstring foot = busy_.load() ? busy_text_ : engine_.last_log();
    draw_text(foot, font_small_.ptr, {14, sz.height - kFooterH + 8, sz.width - 14, sz.height - 4}, theme::kMuted);

    brush->SetColor(theme::kBorder);
    rt_->DrawRectangle({0.5f, 0.5f, sz.width - 0.5f, sz.height - 0.5f}, brush.ptr, 1.0f);

    if (rt_->EndDraw() == D2DERR_RECREATE_TARGET) {
        discard_device_resources();
    }
}

} // namespace maxopt
