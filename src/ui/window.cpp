#include "ui/window.hpp"
#include "ui/theme.hpp"
#include "core/pure_logic.hpp"
#include "core/version.hpp"

#include <dwmapi.h>
#include <wincodec.h>
#include <objbase.h>
#include <windowsx.h>
#include <algorithm>

namespace maxopt {

namespace {
constexpr UINT WM_APP_REFRESH = WM_APP + 1;
constexpr UINT WM_APP_EXIT_FOR_UPDATE = WM_APP + 2;
constexpr DWORD kDwmUseImmersiveDarkMode = 20;
constexpr DWORD kDwmWindowCornerPreference = 33;
constexpr DWORD kDwmCornerRound = 2;

constexpr float kTitleH = 50.0f;
constexpr float kRailW  = 238.0f;
constexpr float kFooterH = 36.0f;
constexpr float kMinWinW = 1020.0f;
constexpr float kMinWinH = 600.0f;

constexpr int kNavCount = 9;
constexpr int kStartupNavIdx = 8;
const wchar_t* kNavLabels[kNavCount] = {
    L"Overview (All)",
    L"MS Apps Debloat",
    L"Services & Tasks",
    L"Defender & Updates",
    L"CPU, Power & Kernel",
    L"GPU & Input Latency",
    L"Network",
    L"Memory & Storage",
    L"Startup Manager"
};

bool pt_in_rect(D2D1_POINT_2F p, const D2D1_RECT_F& r) {
    return p.x >= r.left && p.x <= r.right && p.y >= r.top && p.y <= r.bottom;
}
} // namespace

MainWindow::MainWindow(OptimizerEngine& engine) : engine_(engine) {}

MainWindow::~MainWindow() {
    closing_.store(true);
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
    if (!mk_font(11.5f, DWRITE_FONT_WEIGHT_BOLD, font_section_)) return false;

    font_title_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    font_badge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
    font_badge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    font_section_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    return true;
}

void MainWindow::discard_device_resources() {
    logo_bmp_.reset();
    brush_.reset();
    rt_.reset();
}

void MainWindow::load_logo_bitmap() {
    if (!rt_ || !inst_) return;
    HRSRC res = FindResourceW(inst_, MAKEINTRESOURCEW(IDR_APP_LOGO), RT_RCDATA);
    if (!res) return;
    DWORD sz = SizeofResource(inst_, res);
    HGLOBAL mem = LoadResource(inst_, res);
    if (!mem || sz == 0) return;
    void* data = LockResource(mem);
    if (!data) return;

    ComPtr<IWICImagingFactory> wic;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(wic.put()))) || !wic) return;

    ComPtr<IWICStream> stream;
    if (FAILED(wic->CreateStream(stream.put())) || !stream) return;
    if (FAILED(stream->InitializeFromMemory(reinterpret_cast<BYTE*>(data), sz))) return;

    ComPtr<IWICBitmapDecoder> decoder;
    if (FAILED(wic->CreateDecoderFromStream(stream.ptr, nullptr, WICDecodeMetadataCacheOnLoad,
                                            decoder.put())) || !decoder) return;

    ComPtr<IWICBitmapFrameDecode> frame;
    if (FAILED(decoder->GetFrame(0, frame.put())) || !frame) return;

    ComPtr<IWICFormatConverter> conv;
    if (FAILED(wic->CreateFormatConverter(conv.put())) || !conv) return;
    if (FAILED(conv->Initialize(frame.ptr, GUID_WICPixelFormat32bppPBGRA,
                                WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom))) return;

    rt_->CreateBitmapFromWicBitmap(conv.ptr, nullptr, logo_bmp_.put());
}

bool MainWindow::ensure_render_target() {
    if (rt_ && brush_) return true;
    discard_device_resources();
    RECT rc{};
    GetClientRect(hwnd_, &rc);
    D2D1_SIZE_U sz = D2D1::SizeU(
        std::max<UINT>(1, static_cast<UINT>(rc.right - rc.left)),
        std::max<UINT>(1, static_cast<UINT>(rc.bottom - rc.top)));
    HRESULT hr = d2d_factory_->CreateHwndRenderTarget(
        D2D1::RenderTargetProperties(),
        D2D1::HwndRenderTargetProperties(hwnd_, sz),
        rt_.put());
    if (FAILED(hr) || !rt_) return false;
    rt_->SetDpi(static_cast<float>(dpi_), static_cast<float>(dpi_));
    if (FAILED(rt_->CreateSolidColorBrush(theme::kText, brush_.put())) || !brush_) {
        discard_device_resources();
        return false;
    }
    load_logo_bitmap();
    return true;
}

bool MainWindow::create(HINSTANCE inst) {
    inst_ = inst;
    if (!init_d2d()) return false;

    int cx_big = GetSystemMetrics(SM_CXICON);
    int cy_big = GetSystemMetrics(SM_CYICON);
    int cx_sm  = GetSystemMetrics(SM_CXSMICON);
    int cy_sm  = GetSystemMetrics(SM_CYSMICON);
    HICON icon_big = static_cast<HICON>(LoadImageW(inst, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON, cx_big, cy_big, LR_DEFAULTCOLOR));
    HICON icon_sm  = static_cast<HICON>(LoadImageW(inst, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON, cx_sm, cy_sm, LR_DEFAULTCOLOR));

    WNDCLASSEXW wc{sizeof(wc)};
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = inst;
    wc.hIcon = icon_big;
    wc.hIconSm = icon_sm;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = L"FuckWindowsBaiMainWindow";
    RegisterClassExW(&wc);

    RECT work{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    int w = std::min<int>(1180, static_cast<int>((work.right - work.left) * 0.92));
    int h = std::min<int>(740, static_cast<int>((work.bottom - work.top) * 0.90));
    int x = work.left + ((work.right - work.left) - w) / 2;
    int y = work.top + ((work.bottom - work.top) - h) / 2;

    hwnd_ = CreateWindowExW(
        0, wc.lpszClassName, L"FuckWindowsBai - Max Windows Gaming Optimizer",
        WS_POPUP | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX,
        x, y, w, h, nullptr, nullptr, inst, this);
    if (!hwnd_) return false;

    if (icon_big) SendMessageW(hwnd_, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(icon_big));
    if (icon_sm)  SendMessageW(hwnd_, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(icon_sm));

    dpi_ = GetDpiForWindow(hwnd_);
    int scaled_w = std::min<int>(to_px(1180.0f), static_cast<int>((work.right - work.left) * 0.94));
    int scaled_h = std::min<int>(to_px(740.0f), static_cast<int>((work.bottom - work.top) * 0.92));
    int sx = work.left + ((work.right - work.left) - scaled_w) / 2;
    int sy = work.top + ((work.bottom - work.top) - scaled_h) / 2;
    SetWindowPos(hwnd_, nullptr, sx, sy, scaled_w, scaled_h, SWP_NOZORDER | SWP_NOACTIVATE);

    BOOL dark = TRUE;
    DwmSetWindowAttribute(hwnd_, kDwmUseImmersiveDarkMode, &dark, sizeof(dark));
    DWORD corner = kDwmCornerRound;
    DwmSetWindowAttribute(hwnd_, kDwmWindowCornerPreference, &corner, sizeof(corner));

    ShowWindow(hwnd_, SW_SHOW);
    UpdateWindow(hwnd_);

    run_async(L"Inspecting system state & checking updates...", [this] {
        engine_.inspect_all();
        auto info = AutoUpdater::check_latest();
        {
            std::lock_guard lock(ui_mtx_);
            update_info_ = info;
        }
        if (info.available) {
            engine_.set_log(info.status + L" - Click the Update button in the top bar to install.");
        }
    });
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
    if (closing_.load() || busy_.exchange(true)) return;
    if (worker_.joinable()) worker_.join();
    {
        std::lock_guard lock(ui_mtx_);
        busy_text_ = std::move(busy_label);
    }
    InvalidateRect(hwnd_, nullptr, FALSE);

    worker_ = std::thread([this, task = std::move(fn)] {
        CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        task();
        CoUninitialize();
        busy_.store(false);
        if (!closing_.load() && hwnd_) {
            PostMessageW(hwnd_, WM_APP_REFRESH, 0, 0);
        }
    });
}

void MainWindow::trigger_update_check(bool silent) {
    run_async(L"Checking GitHub releases...", [this, silent] {
        auto info = AutoUpdater::check_latest();
        {
            std::lock_guard lock(ui_mtx_);
            update_info_ = info;
        }
        if (!silent || info.available) {
            engine_.set_log(info.status);
        }
    });
}

void MainWindow::trigger_update_install() {
    std::wstring url;
    {
        std::lock_guard lock(ui_mtx_);
        url = update_info_.download_url;
    }
    if (url.empty()) {
        trigger_update_check(false);
        return;
    }
    run_async(L"Starting update download...", [this, url] {
        update_progress_.store(0.01f);
        std::wstring err;
        bool ok = AutoUpdater::download_and_launch_installer(
            url,
            [this](float pct, const std::wstring& msg) {
                update_progress_.store(pct);
                {
                    std::lock_guard lock(ui_mtx_);
                    busy_text_ = msg;
                }
                if (!closing_.load() && hwnd_) {
                    PostMessageW(hwnd_, WM_APP_REFRESH, 0, 0);
                }
            },
            err);
        if (ok) {
            if (!closing_.load() && hwnd_) {
                PostMessageW(hwnd_, WM_APP_EXIT_FOR_UPDATE, 0, 0);
            }
        } else {
            update_progress_.store(-1.0f);
            engine_.set_log(L"Update failed: " + err);
        }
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

        case WM_ERASEBKGND:
            return 1;

        case WM_GETMINMAXINFO: {
            auto* mmi = reinterpret_cast<MINMAXINFO*>(lp);
            mmi->ptMinTrackSize.x = to_px(kMinWinW);
            mmi->ptMinTrackSize.y = to_px(kMinWinH);
            return 0;
        }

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

        case WM_KEYDOWN:
            if (wp == VK_ESCAPE && (info_modal_idx_ >= 0 || confirm_modal_idx_ >= 0 || about_modal_open_)) {
                info_modal_idx_ = -1;
                confirm_modal_idx_ = -1;
                about_modal_open_ = false;
                InvalidateRect(hwnd_, nullptr, FALSE);
                return 0;
            }
            return 0;

        case WM_MOUSEMOVE:
            if (!tracking_mouse_) {
                TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, hwnd_, 0};
                TrackMouseEvent(&tme);
                tracking_mouse_ = true;
            }
            mouse_dip_ = {to_dip(GET_X_LPARAM(lp)), to_dip(GET_Y_LPARAM(lp))};
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;

        case WM_MOUSELEAVE:
            tracking_mouse_ = false;
            mouse_dip_ = {-1.0f, -1.0f};
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;

        case WM_MOUSEWHEEL: {
            if (info_modal_idx_ >= 0 || confirm_modal_idx_ >= 0 || about_modal_open_) return 0;
            int delta = GET_WHEEL_DELTA_WPARAM(wp);
            scroll_y_ = logic::clamp_scroll(scroll_y_, static_cast<float>(delta) / 120.0f, 48.0f, max_scroll_);
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }

        case WM_LBUTTONUP: {
            D2D1_POINT_2F p{to_dip(GET_X_LPARAM(lp)), to_dip(GET_Y_LPARAM(lp))};
            if (info_modal_idx_ >= 0 || confirm_modal_idx_ >= 0 || about_modal_open_) {
                for (const auto& h : hits_) {
                    if (!pt_in_rect(p, h.rect)) continue;
                    if (h.kind == 12) {
                        info_modal_idx_ = -1;
                        confirm_modal_idx_ = -1;
                        about_modal_open_ = false;
                        InvalidateRect(hwnd_, nullptr, FALSE);
                        return 0;
                    }
                    if (h.kind == 13 && !busy_.load()) {
                        int idx = confirm_modal_idx_;
                        confirm_modal_idx_ = -1;
                        InvalidateRect(hwnd_, nullptr, FALSE);
                        run_async(L"Creating restore point & applying advanced tweak...", [this, idx] {
                            engine_.create_snapshot();
                            engine_.apply_one(static_cast<size_t>(idx));
                        });
                        return 0;
                    }
                    if (h.kind == 14 && !busy_.load()) {
                        int idx = confirm_modal_idx_;
                        confirm_modal_idx_ = -1;
                        InvalidateRect(hwnd_, nullptr, FALSE);
                        run_async(L"Applying advanced tweak...", [this, idx] {
                            engine_.apply_one(static_cast<size_t>(idx));
                        });
                        return 0;
                    }
                }
                if (!pt_in_rect(p, modal_rect_)) {
                    info_modal_idx_ = -1;
                    confirm_modal_idx_ = -1;
                    about_modal_open_ = false;
                    InvalidateRect(hwnd_, nullptr, FALSE);
                }
                return 0;
            }

            for (const auto& h : hits_) {
                if (!pt_in_rect(p, h.rect)) continue;
                if (h.kind == 7) { ShowWindow(hwnd_, SW_MINIMIZE); return 0; }
                if (h.kind == 8) { DestroyWindow(hwnd_); return 0; }
                if (h.kind == 11) { about_modal_open_ = true; InvalidateRect(hwnd_, nullptr, FALSE); return 0; }
                if (h.kind == 9) { info_modal_idx_ = h.param; InvalidateRect(hwnd_, nullptr, FALSE); return 0; }
                if (h.kind == 1) { selected_nav_ = h.param; scroll_y_ = 0.0f; InvalidateRect(hwnd_, nullptr, FALSE); return 0; }
                if (busy_.load()) return 0;
                if (h.kind == 2) {
                    int idx = h.param;
                    auto views = engine_.snapshot_views();
                    if (idx >= 0 && static_cast<size_t>(idx) < views.size() && views[static_cast<size_t>(idx)].is_optional) {
                        confirm_modal_idx_ = idx;
                        InvalidateRect(hwnd_, nullptr, FALSE);
                        return 0;
                    }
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
                } else if (h.kind == 10) {
                    bool avail = false;
                    {
                        std::lock_guard lock(ui_mtx_);
                        avail = update_info_.available;
                    }
                    if (avail) trigger_update_install();
                    else trigger_update_check(false);
                } else if (h.kind == 15) {
                    int idx = h.param;
                    run_async(L"Disabling startup item...", [this, idx] { engine_.toggle_startup(static_cast<size_t>(idx), false); });
                } else if (h.kind == 16) {
                    int idx = h.param;
                    run_async(L"Enabling startup item...", [this, idx] { engine_.toggle_startup(static_cast<size_t>(idx), true); });
                } else if (h.kind == 17) {
                    run_async(L"Disabling all safe startup items...", [this] { engine_.set_all_safe_startup(false); });
                } else if (h.kind == 18) {
                    run_async(L"Re-enabling all safe startup items...", [this] { engine_.set_all_safe_startup(true); });
                } else if (h.kind == 19) {
                    run_async(L"Scanning startup apps & services...", [this] { engine_.scan_startup(); });
                } else if (h.kind == 20) {
                    run_async(L"Exporting custom profile...", [this] { engine_.export_profile(); });
                } else if (h.kind == 21) {
                    run_async(L"Importing & applying custom profile...", [this] { engine_.import_profile(); });
                }
                return 0;
            }
            return 0;
        }

        case WM_APP_REFRESH:
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;

        case WM_APP_EXIT_FOR_UPDATE:
            DestroyWindow(hwnd_);
            return 0;

        case WM_PAINT: {
            PAINTSTRUCT ps{};
            BeginPaint(hwnd_, &ps);
            render();
            EndPaint(hwnd_, &ps);
            return 0;
        }

        case WM_DESTROY:
            closing_.store(true);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd_, msg, wp, lp);
}

void MainWindow::draw_app_logo(D2D1_RECT_F r) {
    if (logo_bmp_) {
        rt_->DrawBitmap(logo_bmp_.ptr, r, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
        return;
    }

    // Fallback vector icon: metallic ring + shattered 4-pane window + orange/red impact cross
    float w = r.right - r.left;
    float h = r.bottom - r.top;
    float cx = r.left + w * 0.5f;
    float cy = r.top + h * 0.5f;
    D2D1_ELLIPSE ring = D2D1::Ellipse({cx, cy}, w * 0.48f, h * 0.48f);
    brush_->SetColor(theme::kBg);
    rt_->FillEllipse(ring, brush_.ptr);
    brush_->SetColor(theme::hex(0xF97316));
    rt_->DrawEllipse(ring, brush_.ptr, 2.0f);

    float g = w * 0.24f;
    float gap = w * 0.05f;
    brush_->SetColor(theme::hex(0x38BDF8));
    rt_->FillRectangle({cx - g, cy - g, cx - gap, cy - gap}, brush_.ptr);
    rt_->FillRectangle({cx + gap, cy - g, cx + g, cy - gap}, brush_.ptr);
    rt_->FillRectangle({cx - g, cy + gap, cx - gap, cy + g}, brush_.ptr);
    rt_->FillRectangle({cx + gap, cy + gap, cx + g, cy + g}, brush_.ptr);

    brush_->SetColor(theme::hex(0xEF4444));
    rt_->DrawLine({cx - g, cy - g}, {cx + g, cy + g}, brush_.ptr, 2.5f);
    rt_->DrawLine({cx + g, cy - g}, {cx - g, cy + g}, brush_.ptr, 2.5f);
}

void MainWindow::render() {
    if (!ensure_render_target()) return;

    rt_->BeginDraw();
    rt_->Clear(theme::kBg);
    hits_.clear();

    const D2D1_SIZE_F sz = rt_->GetSize();
    const bool modal_open = (info_modal_idx_ >= 0 || confirm_modal_idx_ >= 0 || about_modal_open_);

    auto fill_rrect = [&](D2D1_RECT_F r, float rad, D2D1_COLOR_F col) {
        brush_->SetColor(col);
        rt_->FillRoundedRectangle(D2D1::RoundedRect(r, rad, rad), brush_.ptr);
    };
    auto draw_rrect = [&](D2D1_RECT_F r, float rad, D2D1_COLOR_F col) {
        brush_->SetColor(col);
        rt_->DrawRoundedRectangle(D2D1::RoundedRect(r, rad, rad), brush_.ptr, 1.0f);
    };
    auto draw_text = [&](const std::wstring& txt, IDWriteTextFormat* fmt, D2D1_RECT_F r, D2D1_COLOR_F col) {
        brush_->SetColor(col);
        rt_->DrawTextW(txt.c_str(), static_cast<UINT32>(txt.size()), fmt, r, brush_.ptr);
    };

    brush_->SetColor(theme::kRail);
    rt_->FillRectangle(D2D1::RectF(0, 0, kRailW, sz.height - kFooterH), brush_.ptr);

    brush_->SetColor(theme::kBorder);
    rt_->DrawLine({kRailW, kTitleH}, {sz.width, kTitleH}, brush_.ptr, 1.0f);
    rt_->DrawLine({kRailW, 0}, {kRailW, sz.height - kFooterH}, brush_.ptr, 1.0f);
    rt_->DrawLine({0, sz.height - kFooterH}, {sz.width, sz.height - kFooterH}, brush_.ptr, 1.0f);

    // Prominent clickable Windows Destroyer Brand Card at top of left rail (84x84 logo)
    D2D1_RECT_F brand_box{12, 12, kRailW - 12, 134};
    fill_rrect(brand_box, 10.0f, theme::kCard);
    draw_rrect(brand_box, 10.0f, (!modal_open && pt_in_rect(mouse_dip_, brand_box)) ? theme::kAccent : theme::kBorder);
    float logo_cx = (brand_box.left + brand_box.right) * 0.5f;
    draw_app_logo({logo_cx - 42.0f, brand_box.top + 8.0f, logo_cx + 42.0f, brand_box.top + 92.0f});
    draw_text(L"FuckWindowsBai", font_badge_.ptr, {brand_box.left + 6, brand_box.top + 96.0f, brand_box.right - 6, brand_box.bottom - 4.0f}, theme::kText);
    hits_.push_back({brand_box, 11, 0});

    // Vanguard-Safe + Version + Live Process Count pills
    D2D1_RECT_F pill{kRailW + 16, 14, kRailW + 116, 36};
    fill_rrect(pill, 6.0f, theme::hex(0x132A1E));
    draw_rrect(pill, 6.0f, theme::kGreen);
    draw_text(L"Vanguard-Safe", font_badge_.ptr, pill, theme::kGreen);

    D2D1_RECT_F ver_pill{kRailW + 124, 14, kRailW + 178, 36};
    fill_rrect(ver_pill, 6.0f, theme::kCard);
    draw_rrect(ver_pill, 6.0f, theme::kBorder);
    draw_text(std::wstring(L"v") + kAppVersion, font_badge_.ptr, ver_pill, theme::kMuted);

    int procs = engine_.live_process_count();
    D2D1_RECT_F proc_pill{kRailW + 186, 14, kRailW + 272, 36};
    fill_rrect(proc_pill, 6.0f, theme::kCard);
    draw_rrect(proc_pill, 6.0f, procs > 0 && procs <= 80 ? theme::kGreen : theme::kBorder);
    draw_text(L"Procs: " + std::to_wstring(procs), font_badge_.ptr, proc_pill,
              procs > 0 && procs <= 80 ? theme::kGreen : theme::kText);

    auto draw_btn = [&](D2D1_RECT_F r, const std::wstring& label, D2D1_COLOR_F bg, D2D1_COLOR_F fg,
                        int kind, int param, bool clip_to_view = false) {
        D2D1_RECT_F hit_r = r;
        if (clip_to_view) {
            auto clipped = logic::clip_rect_vertical({r.left, r.top, r.right, r.bottom}, kTitleH + 1.0f, sz.height - kFooterH - 1.0f);
            if (!clipped) return;
            hit_r = {clipped->left, clipped->top, clipped->right, clipped->bottom};
        }
        bool hot = !modal_open && pt_in_rect(mouse_dip_, hit_r);
        fill_rrect(r, 6.0f, hot ? theme::kCardHover : bg);
        draw_rrect(r, 6.0f, hot ? theme::kAccent : theme::kBorder);
        draw_text(label, font_badge_.ptr, r, fg);
        hits_.push_back({hit_r, kind, param});
    };

    UpdateInfo uinfo;
    {
        std::lock_guard lock(ui_mtx_);
        uinfo = update_info_;
    }

    float right_x = sz.width - 14.0f;
    draw_btn({right_x - 32, 11, right_x, 39}, L"X", theme::kCard, theme::kMuted, 8, 0);
    right_x -= 38.0f;
    draw_btn({right_x - 32, 11, right_x, 39}, L"_", theme::kCard, theme::kMuted, 7, 0);
    right_x -= 48.0f;
    draw_btn({right_x - 86, 11, right_x, 39}, L"Revert All", theme::kCard, theme::kText, 6, 0);
    right_x -= 94.0f;
    draw_btn({right_x - 88, 11, right_x, 39}, L"Apply All", theme::kAccent, theme::kText, 5, 0);
    right_x -= 96.0f;
    draw_btn({right_x - 106, 11, right_x, 39}, L"Restore Point", theme::kCard, theme::kText, 4, 0);
    right_x -= 114.0f;

    std::wstring upd_label = uinfo.available ? (L"Update " + uinfo.latest_version) : L"Check Update";
    D2D1_COLOR_F upd_bg = uinfo.available ? theme::hex(0x132A1E) : theme::kCard;
    D2D1_COLOR_F upd_fg = uinfo.available ? theme::kGreen : theme::kText;
    draw_btn({right_x - 108, 11, right_x, 39}, upd_label, upd_bg, upd_fg, 10, 0);

    auto items = engine_.snapshot_views();
    auto startup_items = engine_.snapshot_startup();
    int cat_total[kNavCount]{};
    int cat_applied[kNavCount]{};
    for (const auto& tv : items) {
        int c = static_cast<int>(tv.category) + 1;
        cat_total[0]++;
        if (c >= 1 && c < kStartupNavIdx) cat_total[c]++;
        if (tv.state == TweakState::Applied || tv.state == TweakState::RebootNeeded) {
            cat_applied[0]++;
            if (c >= 1 && c < kStartupNavIdx) cat_applied[c]++;
        }
    }
    cat_total[kStartupNavIdx] = static_cast<int>(startup_items.size());
    for (const auto& se : startup_items) {
        if (!se.enabled) cat_applied[kStartupNavIdx]++;
    }

    for (int i = 0; i < kNavCount; ++i) {
        D2D1_RECT_F nr{12, 142.0f + i * 38.0f, kRailW - 12, 174.0f + i * 38.0f};
        bool sel = (selected_nav_ == i);
        bool hot = !modal_open && pt_in_rect(mouse_dip_, nr);
        if (sel || hot) fill_rrect(nr, 6.0f, sel ? theme::hex(0x1D283A) : theme::kCard);
        if (sel) {
            brush_->SetColor(theme::kAccent);
            rt_->FillRoundedRectangle(D2D1::RoundedRect({nr.left, nr.top + 6, nr.left + 3, nr.bottom - 6}, 1.5f, 1.5f), brush_.ptr);
        }
        draw_text(kNavLabels[i], font_body_.ptr, {nr.left + 12, nr.top + 6, nr.right - 46, nr.bottom}, sel ? theme::kText : theme::kMuted);

        std::wstring cnt = std::to_wstring(cat_applied[i]) + L"/" + std::to_wstring(cat_total[i]);
        D2D1_RECT_F cnt_rc{nr.right - 42, nr.top + 7, nr.right - 6, nr.bottom - 7};
        bool all_done = (cat_total[i] > 0 && cat_applied[i] == cat_total[i]);
        draw_text(cnt, font_badge_.ptr, cnt_rc, all_done ? theme::kGreen : theme::kMuted);
        hits_.push_back({nr, 1, i});
    }

    // Profile Export / Import controls docked at bottom of left rail
    float prof_y = sz.height - kFooterH - 42.0f;
    float half_w = (kRailW - 30.0f) * 0.5f;
    draw_btn({12.0f, prof_y, 12.0f + half_w, prof_y + 30.0f}, L"Export Prof", theme::kCard, theme::kText, 20, 0);
    draw_btn({18.0f + half_w, prof_y, kRailW - 12.0f, prof_y + 30.0f}, L"Import Prof", theme::kCard, theme::kAccent, 21, 0);

    D2D1_RECT_F view_rc{kRailW + 1, kTitleH + 1, sz.width - 1, sz.height - kFooterH - 1};
    rt_->PushAxisAlignedClip(view_rc, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

    float content_y = 14.0f;
    const float card_l = kRailW + 18.0f;
    const float card_r = sz.width - 24.0f;
    const float card_h = 94.0f;
    int last_cat = -1;

    if (selected_nav_ == kStartupNavIdx) {
        // Banner & quick actions for Safe Startup Manager (Autoruns)
        float by = kTitleH + content_y - scroll_y_;
        D2D1_RECT_F banner{card_l, by, card_r, by + 62.0f};
        if (banner.bottom >= kTitleH && banner.top <= sz.height - kFooterH) {
            fill_rrect(banner, 8.0f, theme::hex(0x131B26));
            draw_rrect(banner, 8.0f, theme::kAccent);
            draw_text(L"Safe Startup Manager (Autoruns — Task Manager Synced)", font_title_.ptr,
                      {banner.left + 14, banner.top + 6, banner.right - 340, banner.top + 30}, theme::kText);
            draw_text(L"All startup apps & services are shown (including Vanguard, Defender, drivers & FuckWindowsBai). Disable All Safe skips System/AC items.",
                      font_small_.ptr, {banner.left + 14, banner.top + 32, banner.right - 340, banner.bottom - 6}, theme::kMuted);

            draw_btn({banner.right - 328, banner.top + 15, banner.right - 208, banner.top + 45},
                     L"Disable All Safe", theme::kAccent, theme::kText, 17, 0, true);
            draw_btn({banner.right - 200, banner.top + 15, banner.right - 104, banner.top + 45},
                     L"Enable All", theme::kCard, theme::kText, 18, 0, true);
            draw_btn({banner.right - 96, banner.top + 15, banner.right - 14, banner.top + 45},
                     L"Refresh", theme::kBg, theme::kMuted, 19, 0, true);
        }
        content_y += 74.0f;

        if (startup_items.empty()) {
            float ey = kTitleH + content_y - scroll_y_;
            draw_text(L"No safe-to-disable startup apps or services detected on this system.",
                      font_body_.ptr, {card_l + 6, ey, card_r, ey + 30.0f}, theme::kMuted);
            content_y += 40.0f;
        } else {
            int last_kind = -1;
            const float scard_h = 68.0f;
            for (const auto& se : startup_items) {
                int kind_grp = se.is_service ? 1 : 0;
                if (kind_grp != last_kind) {
                    last_kind = kind_grp;
                    if (content_y > 90.0f) content_y += 6.0f;
                    float hy = kTitleH + content_y - scroll_y_;
                    if (hy + 26.0f >= kTitleH && hy <= sz.height - kFooterH) {
                        draw_text(se.is_service ? L"Auto-Start Services" : L"Startup Apps (Registry Run)",
                                  font_title_.ptr, {card_l + 2, hy, card_r, hy + 24.0f}, theme::kAccent);
                    }
                    content_y += 28.0f;
                }

                float y = kTitleH + content_y - scroll_y_;
                D2D1_RECT_F cr{card_l, y, card_r, y + scard_h};
                if (cr.bottom >= kTitleH && cr.top <= sz.height - kFooterH) {
                    fill_rrect(cr, 8.0f, theme::kCard);
                    draw_rrect(cr, 8.0f, theme::kBorder);

                    float text_r = se.is_protected ? (cr.right - 384.0f) : (cr.right - 290.0f);
                    draw_text(se.name, font_title_.ptr, {cr.left + 14, cr.top + 6, text_r, cr.top + 30}, theme::kText);
                    draw_text(se.detail, font_small_.ptr, {cr.left + 14, cr.top + 34, text_r, cr.top + 60}, theme::kMuted);

                    if (se.is_protected) {
                        D2D1_RECT_F prot_rc{cr.right - 376, cr.top + 20, cr.right - 288, cr.top + 44};
                        fill_rrect(prot_rc, 5.0f, theme::hex(0x2B1618));
                        draw_rrect(prot_rc, 5.0f, theme::kRed);
                        draw_text(L"System / AC", font_badge_.ptr, prot_rc, theme::kRed);
                    }

                    D2D1_RECT_F loc_rc{cr.right - 280, cr.top + 20, cr.right - 196, cr.top + 44};
                    fill_rrect(loc_rc, 5.0f, theme::kBg);
                    draw_rrect(loc_rc, 5.0f, theme::kBorder);
                    draw_text(se.location, font_badge_.ptr, loc_rc, theme::kMuted);

                    D2D1_RECT_F st_rc{cr.right - 188, cr.top + 20, cr.right - 108, cr.top + 44};
                    D2D1_COLOR_F st_col = se.enabled ? theme::kAmber : theme::kGreen;
                    draw_rrect(st_rc, 5.0f, st_col);
                    draw_text(se.enabled ? L"Enabled" : L"Disabled", font_badge_.ptr, st_rc, st_col);

                    if (se.enabled) {
                        draw_btn({cr.right - 98, cr.top + 18, cr.right - 14, cr.top + 48},
                                 L"Disable", theme::kAccent, theme::kText, 15, static_cast<int>(se.index), true);
                    } else {
                        draw_btn({cr.right - 98, cr.top + 18, cr.right - 14, cr.top + 48},
                                 L"Enable", theme::kBg, theme::kGreen, 16, static_cast<int>(se.index), true);
                    }
                }
                content_y += scard_h + 8.0f;
            }
        }
    } else {
        if (selected_nav_ == 0) {
            auto sys = engine_.system_summary();
            float sy = kTitleH + content_y - scroll_y_;
            D2D1_RECT_F strip{card_l, sy, card_r, sy + 34.0f};
            if (strip.bottom >= kTitleH && strip.top <= sz.height - kFooterH) {
                fill_rrect(strip, 6.0f, theme::hex(0x131B26));
                draw_rrect(strip, 6.0f, theme::kBorder);
                draw_text(sys.one_line(), font_small_.ptr, {strip.left + 12, strip.top + 8, strip.right - 12, strip.bottom - 4}, theme::kText);
            }
            content_y += 44.0f;
        }
        for (const auto& tv : items) {
        if (selected_nav_ != 0 && static_cast<int>(tv.category) + 1 != selected_nav_) continue;

        if (selected_nav_ == 0 && static_cast<int>(tv.category) != last_cat) {
            last_cat = static_cast<int>(tv.category);
            if (content_y > 16.0f) content_y += 6.0f;
            float hy = kTitleH + content_y - scroll_y_;
            if (hy + 26.0f >= kTitleH && hy <= sz.height - kFooterH) {
                draw_text(category_label(tv.category), font_title_.ptr, {card_l + 2, hy, card_r, hy + 24.0f}, theme::kAccent);
            }
            content_y += 28.0f;
        }

        float y = kTitleH + content_y - scroll_y_;
        D2D1_RECT_F cr{card_l, y, card_r, y + card_h};
        if (cr.bottom >= kTitleH && cr.top <= sz.height - kFooterH) {
            fill_rrect(cr, 8.0f, theme::kCard);
            draw_rrect(cr, 8.0f, theme::kBorder);

            draw_text(tv.name, font_title_.ptr, {cr.left + 14, cr.top + 8, cr.right - 252, cr.top + 32}, theme::kText);
            draw_text(tv.description, font_small_.ptr, {cr.left + 14, cr.top + 34, cr.right - 252, cr.top + 66}, theme::kMuted);
            draw_text(tv.detail, font_small_.ptr, {cr.left + 14, cr.top + 68, cr.right - 252, cr.top + 88}, theme::kAccent);

            const wchar_t* st_lbl = L"Default";
            D2D1_COLOR_F st_col = theme::kMuted;
            switch (tv.state) {
                case TweakState::Applied:      st_lbl = L"Applied";       st_col = theme::kGreen; break;
                case TweakState::Partial:      st_lbl = L"Partial";       st_col = theme::kAmber; break;
                case TweakState::RebootNeeded: st_lbl = L"Reboot Needed"; st_col = theme::kAmber; break;
                case TweakState::Error:        st_lbl = L"Error";         st_col = theme::kRed;   break;
                default: break;
            }
            D2D1_RECT_F badge{cr.right - 236, cr.top + 14, cr.right - 138, cr.top + 36};
            draw_rrect(badge, 5.0f, st_col);
            draw_text(st_lbl, font_badge_.ptr, badge, st_col);

            if (tv.is_optional) {
                D2D1_RECT_F opt_rc{cr.right - 236, cr.top + 48, cr.right - 138, cr.top + 68};
                fill_rrect(opt_rc, 5.0f, theme::hex(0x231F14));
                draw_rrect(opt_rc, 5.0f, theme::kAmber);
                draw_text(L"Optional", font_badge_.ptr, opt_rc, theme::kAmber);
            }

            draw_btn({cr.right - 130, cr.top + 14, cr.right - 100, cr.top + 42}, L"?", theme::kBg, theme::kText, 9, static_cast<int>(tv.index), true);
            draw_btn({cr.right - 92, cr.top + 14, cr.right - 14, cr.top + 42}, L"Apply", theme::kAccent, theme::kText, 2, static_cast<int>(tv.index), true);
            draw_btn({cr.right - 92, cr.top + 48, cr.right - 14, cr.top + 76}, L"Revert", theme::kBg, theme::kMuted, 3, static_cast<int>(tv.index), true);
        }
        content_y += card_h + 10.0f;
        }
    }

    float view_h = sz.height - kTitleH - kFooterH;
    max_scroll_ = std::max(0.0f, content_y + 12.0f - view_h);
    if (scroll_y_ > max_scroll_) scroll_y_ = max_scroll_;

    if (max_scroll_ > 1.0f && view_h > 40.0f) {
        float track_h = view_h - 16.0f;
        float thumb_h = std::max(32.0f, track_h * (view_h / (content_y + 12.0f)));
        float thumb_y = kTitleH + 8.0f + (track_h - thumb_h) * (scroll_y_ / max_scroll_);
        fill_rrect({sz.width - 10.0f, thumb_y, sz.width - 5.0f, thumb_y + thumb_h}, 2.5f, theme::kBorder);
    }

    rt_->PopAxisAlignedClip();

    // Footer status log + visual update progress bar
    std::wstring foot;
    if (busy_.load()) {
        std::lock_guard lock(ui_mtx_);
        foot = busy_text_;
    } else {
        foot = engine_.last_log();
    }

    float prog = update_progress_.load();
    if (prog >= 0.0f) {
        draw_text(foot, font_small_.ptr, {14, sz.height - kFooterH + 8, sz.width - 260, sz.height - 4}, theme::kText);
        D2D1_RECT_F bar_bg{sz.width - 246, sz.height - kFooterH + 12, sz.width - 16, sz.height - 12};
        fill_rrect(bar_bg, 5.0f, theme::kCard);
        draw_rrect(bar_bg, 5.0f, theme::kBorder);
        float fill_w = (bar_bg.right - bar_bg.left) * std::clamp(prog, 0.0f, 1.0f);
        if (fill_w > 2.0f) {
            fill_rrect({bar_bg.left, bar_bg.top, bar_bg.left + fill_w, bar_bg.bottom}, 5.0f, theme::kGreen);
        }
    } else {
        draw_text(foot, font_small_.ptr, {14, sz.height - kFooterH + 8, sz.width - 14, sz.height - 4}, theme::kMuted);
    }

    // Modal overlay
    modal_rect_ = {};
    if (info_modal_idx_ >= 0 && static_cast<size_t>(info_modal_idx_) < items.size()) {
        const auto& tv = items[static_cast<size_t>(info_modal_idx_)];
        brush_->SetColor(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.65f));
        rt_->FillRectangle({0, 0, sz.width, sz.height}, brush_.ptr);

        D2D1_RECT_F m{sz.width * 0.5f - 330, sz.height * 0.5f - 190, sz.width * 0.5f + 330, sz.height * 0.5f + 190};
        modal_rect_ = m;
        fill_rrect(m, 10.0f, theme::kCard);
        draw_rrect(m, 10.0f, theme::kAccent);

        draw_text(tv.name, font_title_.ptr, {m.left + 22, m.top + 14, m.right - 64, m.top + 46}, theme::kText);
        D2D1_RECT_F close_r{m.right - 46, m.top + 14, m.right - 16, m.top + 42};
        fill_rrect(close_r, 6.0f, theme::kBg);
        draw_rrect(close_r, 6.0f, theme::kBorder);
        draw_text(L"X", font_badge_.ptr, close_r, theme::kText);
        hits_.push_back({close_r, 12, 0});

        draw_text(L"WHAT IT DOES", font_section_.ptr, {m.left + 22, m.top + 56, m.right - 22, m.top + 76}, theme::kAccent);
        draw_text(tv.what_it_does, font_body_.ptr, {m.left + 22, m.top + 80, m.right - 22, m.top + 216}, theme::kText);

        draw_text(L"SAFETY & VANGUARD IMPACT", font_section_.ptr, {m.left + 22, m.top + 224, m.right - 22, m.top + 244}, theme::kGreen);
        draw_text(tv.safety_note, font_body_.ptr, {m.left + 22, m.top + 248, m.right - 22, m.bottom - 18}, theme::kMuted);
    } else if (confirm_modal_idx_ >= 0 && static_cast<size_t>(confirm_modal_idx_) < items.size()) {
        const auto& tv = items[static_cast<size_t>(confirm_modal_idx_)];
        brush_->SetColor(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.68f));
        rt_->FillRectangle({0, 0, sz.width, sz.height}, brush_.ptr);

        D2D1_RECT_F m{sz.width * 0.5f - 310, sz.height * 0.5f - 155, sz.width * 0.5f + 310, sz.height * 0.5f + 155};
        modal_rect_ = m;
        fill_rrect(m, 10.0f, theme::kCard);
        draw_rrect(m, 10.0f, theme::kAmber);

        draw_text(L"Advanced Feature — Create Restore Point?", font_title_.ptr, {m.left + 22, m.top + 14, m.right - 64, m.top + 46}, theme::kAmber);
        D2D1_RECT_F close_r{m.right - 46, m.top + 14, m.right - 16, m.top + 42};
        fill_rrect(close_r, 6.0f, theme::kBg);
        draw_rrect(close_r, 6.0f, theme::kBorder);
        draw_text(L"X", font_badge_.ptr, close_r, theme::kText);
        hits_.push_back({close_r, 12, 0});

        draw_text(tv.name, font_title_.ptr, {m.left + 22, m.top + 52, m.right - 22, m.top + 80}, theme::kText);
        draw_text(tv.safety_note, font_body_.ptr, {m.left + 22, m.top + 86, m.right - 22, m.bottom - 68}, theme::kMuted);

        auto draw_mbtn = [&](D2D1_RECT_F r, const wchar_t* lbl, D2D1_COLOR_F bg, D2D1_COLOR_F fg, int kind) {
            bool hot = pt_in_rect(mouse_dip_, r);
            fill_rrect(r, 6.0f, hot ? theme::kCardHover : bg);
            draw_rrect(r, 6.0f, hot ? theme::kAccent : theme::kBorder);
            draw_text(lbl, font_badge_.ptr, r, fg);
            hits_.push_back({r, kind, 0});
        };
        draw_mbtn({m.left + 22, m.bottom - 52, m.left + 258, m.bottom - 18}, L"Create Restore Point & Apply", theme::hex(0x132A1E), theme::kGreen, 13);
        draw_mbtn({m.left + 268, m.bottom - 52, m.left + 448, m.bottom - 18}, L"Apply Without Restore Pt", theme::kAccent, theme::kText, 14);
        draw_mbtn({m.right - 120, m.bottom - 52, m.right - 22, m.bottom - 18}, L"Cancel", theme::kBg, theme::kMuted, 12);
    } else if (about_modal_open_) {
        brush_->SetColor(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.65f));
        rt_->FillRectangle({0, 0, sz.width, sz.height}, brush_.ptr);

        D2D1_RECT_F m{sz.width * 0.5f - 290, sz.height * 0.5f - 165, sz.width * 0.5f + 290, sz.height * 0.5f + 165};
        modal_rect_ = m;
        fill_rrect(m, 10.0f, theme::kCard);
        draw_rrect(m, 10.0f, theme::kAccent);

        draw_app_logo({m.left + 20, m.top + 16, m.left + 116, m.top + 112});
        draw_text(std::wstring(L"FuckWindowsBai v") + kAppVersion, font_title_.ptr, {m.left + 130, m.top + 38, m.right - 60, m.top + 70}, theme::kText);
        draw_text(L"Max Windows Gaming Optimizer", font_small_.ptr, {m.left + 130, m.top + 70, m.right - 60, m.top + 96}, theme::kAccent);

        D2D1_RECT_F close_r{m.right - 46, m.top + 18, m.right - 16, m.top + 46};
        fill_rrect(close_r, 6.0f, theme::kBg);
        draw_rrect(close_r, 6.0f, theme::kBorder);
        draw_text(L"X", font_badge_.ptr, close_r, theme::kText);
        hits_.push_back({close_r, 12, 0});

        std::wstring about_txt =
            L"Built in native C++20 (Pure Win32 + Direct2D) by leebayouk.\n\n"
            L"Safe Gaming Defaults: Apply All never touches TPM, Secure Boot, HVCI/VBS, bcdedit integrity flags, "
            L"vgc/vgk, EventLog, BFE, Defender, Windows Update, or Microsoft Store.\n"
            L"Advanced optional removals prompt for a Windows Restore Point before applying.\n\n"
            L"System: " + engine_.system_summary().one_line() + L"\n"
            L"Snapshots: %ProgramData%\\FuckWindowsBai\\snapshots\\";
        draw_text(about_txt, font_body_.ptr, {m.left + 22, m.top + 126, m.right - 22, m.bottom - 18}, theme::kMuted);
    }

    brush_->SetColor(theme::kBorder);
    rt_->DrawRectangle({0.5f, 0.5f, sz.width - 0.5f, sz.height - 0.5f}, brush_.ptr, 1.0f);

    if (rt_->EndDraw() == D2DERR_RECREATE_TARGET) {
        discard_device_resources();
    }
}

} // namespace maxopt
