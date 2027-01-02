#include "ui/window.hpp"
#include "ui/window_internal.hpp"
#include "core/privilege.hpp"
#include "core/pure_logic.hpp"
#include "core/changelog.hpp"
#include "core/version.hpp"

#include <commdlg.h>
#include <dwmapi.h>
#include <objbase.h>
#include <shellapi.h>
#include <shlobj.h>
#include <wincodec.h>
#include <windowsx.h>
#include <algorithm>
#include <initializer_list>
#include <cmath>
#include <cstring>
#include <cwctype>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace maxopt {
using namespace ui_detail;

namespace {
void open_custom_av_list_in_notepad() {
    std::filesystem::path dir = fs::app_data_dir();
    std::error_code ec;
    auto file = dir / L"custom_av_names.txt";
    if (!std::filesystem::exists(file, ec)) {
        std::ofstream out(file, std::ios::binary | std::ios::trunc);
        if (out) {
            out << "# FuckWindowsBai Custom Bloatware Antivirus List\r\n"
                << "# Add one DisplayName keyword per line (case-insensitive). Lines starting with # are ignored.\r\n"
                << "# Windows Defender, Riot Vanguard, EAC, and BattlEye are always protected.\r\n"
                << "# Example:\r\n"
                << "# MyBloatAntivirus\r\n";
        }
    }
    ShellExecuteW(nullptr, L"open", L"notepad.exe", (L"\"" + file.wstring() + L"\"").c_str(), nullptr, SW_SHOWNORMAL);
}

bool copy_wide_text_to_clipboard(HWND owner, const std::wstring& text) {
    if (!OpenClipboard(owner)) return false;
    EmptyClipboard();
    const size_t bytes = (text.size() + 1) * sizeof(wchar_t);
    HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (!mem) {
        CloseClipboard();
        return false;
    }
    void* dst = GlobalLock(mem);
    if (dst) {
        memcpy(dst, text.c_str(), bytes);
        GlobalUnlock(mem);
        SetClipboardData(CF_UNICODETEXT, mem);
    } else {
        GlobalFree(mem);
    }
    CloseClipboard();
    return dst != nullptr;
}

std::wstring read_wide_text_from_clipboard(HWND owner) {
    if (!IsClipboardFormatAvailable(CF_UNICODETEXT) || !OpenClipboard(owner)) return {};
    std::wstring out;
    if (HANDLE h = GetClipboardData(CF_UNICODETEXT)) {
        if (const wchar_t* ptr = static_cast<const wchar_t*>(GlobalLock(h))) {
            out.assign(ptr);
            GlobalUnlock(h);
        }
    }
    CloseClipboard();
    return out;
}
} // namespace

MainWindow::MainWindow(OptimizerEngine& engine) : engine_(engine) {
    QueryPerformanceFrequency(&qpc_freq_);
    QueryPerformanceCounter(&last_qpc_);
    load_ui_settings();
    mode_pill_spring_.value = advanced_mode_ ? 1.0f : 0.0f;
    mode_pill_init_ = true;
}

MainWindow::~MainWindow() {
    closing_.store(true);
    if (worker_.joinable()) worker_.join();
    discard_device_resources();
    custom_font_collection_.reset();
    if (dw_factory_ && mem_font_loader_) {
        dw_factory_->UnregisterFontFileLoader(mem_font_loader_.ptr);
    }
    mem_font_loader_.reset();
}

bool MainWindow::init_d2d() {
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory1),
                                 nullptr, reinterpret_cast<void**>(d2d_factory_.put())))) return false;
    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                   reinterpret_cast<IUnknown**>(dw_factory_.put())))) return false;

    // Load bundled Lato (Regular, Semibold, Bold) from EXE RCDATA via DirectWrite 5
    ComPtr<IDWriteFactory5> dw5;
    if (SUCCEEDED(dw_factory_->QueryInterface(__uuidof(IDWriteFactory5), reinterpret_cast<void**>(dw5.put()))) && dw5) {
        ComPtr<IDWriteInMemoryFontFileLoader> loader;
        ComPtr<IDWriteFontSetBuilder1> builder;
        if (SUCCEEDED(dw5->CreateInMemoryFontFileLoader(loader.put())) && loader &&
            SUCCEEDED(dw5->RegisterFontFileLoader(loader.ptr)) &&
            SUCCEEDED(dw5->CreateFontSetBuilder(builder.put())) && builder) {
            auto add_res_font = [&](int res_id) -> bool {
                HRSRC hr = FindResourceW(nullptr, MAKEINTRESOURCEW(res_id), RT_RCDATA);
                if (!hr) return false;
                HGLOBAL hg = LoadResource(nullptr, hr);
                if (!hg) return false;
                const void* data = LockResource(hg);
                DWORD sz = SizeofResource(nullptr, hr);
                if (!data || sz == 0) return false;
                ComPtr<IDWriteFontFile> ff;
                if (FAILED(loader->CreateInMemoryFontFileReference(dw5.ptr, data, sz, nullptr, ff.put())) || !ff) {
                    return false;
                }
                return SUCCEEDED(builder->AddFontFile(ff.ptr));
            };
            bool has_reg = add_res_font(IDR_FONT_REGULAR);
            add_res_font(IDR_FONT_SEMIBOLD);
            add_res_font(IDR_FONT_BOLD);
            ComPtr<IDWriteFontSet> fset;
            if (has_reg &&
                SUCCEEDED(builder->CreateFontSet(fset.put())) && fset &&
                SUCCEEDED(dw5->CreateFontCollectionFromFontSet(fset.ptr, custom_font_collection_.put())) &&
                custom_font_collection_) {
                mem_font_loader_ = std::move(loader);
            } else {
                dw5->UnregisterFontFileLoader(loader.ptr);
            }
        }
    }

    IDWriteFontCollection* font_col = nullptr;
    const wchar_t* display_family = L"Segoe UI";
    const wchar_t* body_family    = L"Segoe UI";
    if (custom_font_collection_) {
        font_col       = custom_font_collection_.ptr;
        display_family = L"Lato";
        body_family    = L"Lato";
    } else {
        ComPtr<IDWriteFontCollection> sys_fonts;
        dw_factory_->GetSystemFontCollection(sys_fonts.put(), FALSE);
        auto pick_font = [&](std::initializer_list<const wchar_t*> candidates) -> const wchar_t* {
            if (sys_fonts) {
                for (const wchar_t* name : candidates) {
                    UINT32 idx = 0;
                    BOOL exists = FALSE;
                    if (SUCCEEDED(sys_fonts->FindFamilyName(name, &idx, &exists)) && exists) {
                        return name;
                    }
                }
            }
            return L"Segoe UI";
        };
        display_family = pick_font({L"Inter", L"Segoe UI Variable Display", L"Segoe UI"});
        body_family    = pick_font({L"Inter", L"Segoe UI Variable Text", L"Segoe UI"});
    }

    auto mk_font = [&](const wchar_t* family, float size, DWRITE_FONT_WEIGHT w, ComPtr<IDWriteTextFormat>& out) {
        return SUCCEEDED(dw_factory_->CreateTextFormat(
            family, font_col, w, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
            size, L"en-us", out.put()));
    };
    if (!mk_font(display_family, 15.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, font_title_)) return false;
    if (!mk_font(body_family,    13.5f, DWRITE_FONT_WEIGHT_NORMAL,    font_body_)) return false;
    if (!mk_font(body_family,    13.5f, DWRITE_FONT_WEIGHT_NORMAL,    font_body_mid_)) return false;
    if (!mk_font(body_family,    12.3f, DWRITE_FONT_WEIGHT_NORMAL,    font_small_)) return false;
    if (!mk_font(body_family,    12.3f, DWRITE_FONT_WEIGHT_NORMAL,    font_small_mid_)) return false;
    if (!mk_font(display_family, 11.6f, DWRITE_FONT_WEIGHT_SEMI_BOLD, font_badge_)) return false;
    if (!mk_font(display_family, 11.8f, DWRITE_FONT_WEIGHT_SEMI_BOLD, font_section_)) return false;
    if (!mk_font(display_family, 10.6f, DWRITE_FONT_WEIGHT_SEMI_BOLD, font_group_)) return false;
    if (!mk_font(display_family, 28.5f, DWRITE_FONT_WEIGHT_BOLD,      font_hero_)) return false;
    if (!mk_font(body_family,    14.0f, DWRITE_FONT_WEIGHT_NORMAL,    font_subtitle_)) return false;
    if (!mk_font(display_family, 16.0f, DWRITE_FONT_WEIGHT_BOLD,      font_cta_)) return false;
    if (!mk_font(body_family,    11.6f, DWRITE_FONT_WEIGHT_NORMAL,    font_cta_sub_)) return false;
    if (!mk_font(display_family, 15.5f, DWRITE_FONT_WEIGHT_BOLD,      font_brand_left_)) return false;

    font_hero_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
    font_hero_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    font_subtitle_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
    font_subtitle_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    font_cta_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
    font_cta_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    font_cta_sub_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
    font_cta_sub_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    font_brand_left_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    font_title_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    font_badge_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
    font_badge_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    font_section_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    font_group_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

    auto apply_single_line_trim = [&](IDWriteTextFormat* fmt) {
        if (!fmt) return;
        fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        ComPtr<IDWriteInlineObject> ellipsis;
        if (SUCCEEDED(dw_factory_->CreateEllipsisTrimmingSign(fmt, ellipsis.put())) && ellipsis) {
            DWRITE_TRIMMING trim{};
            trim.granularity = DWRITE_TRIMMING_GRANULARITY_CHARACTER;
            fmt->SetTrimming(&trim, ellipsis.ptr);
        }
    };
    apply_single_line_trim(font_title_.ptr);
    apply_single_line_trim(font_badge_.ptr);
    apply_single_line_trim(font_brand_left_.ptr);
    apply_single_line_trim(font_section_.ptr);
    apply_single_line_trim(font_group_.ptr);
    font_body_mid_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    font_small_mid_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    apply_single_line_trim(font_body_mid_.ptr);
    apply_single_line_trim(font_small_mid_.ptr);
    return true;
}

void MainWindow::discard_device_resources() {
    logo_bmp_.reset();
    spotlight_brush_.reset();
    bot_fade_brush_.reset();
    top_fade_brush_.reset();
    brush_.reset();
    if (rt_) rt_->SetTarget(nullptr);
    backbuffer_bmp_.reset();
    swap_chain_.reset();
    rt_.reset();
    d2d_device_.reset();
    d3d_device_.reset();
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

bool MainWindow::create_swapchain_bitmap() {
    if (!rt_ || !swap_chain_) return false;
    rt_->SetTarget(nullptr);
    backbuffer_bmp_.reset();

    ComPtr<IDXGISurface> surface;
    if (FAILED(swap_chain_->GetBuffer(0, __uuidof(IDXGISurface), reinterpret_cast<void**>(surface.put()))) || !surface) {
        return false;
    }

    D2D1_BITMAP_PROPERTIES1 props = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE),
        static_cast<float>(dpi_), static_cast<float>(dpi_));
    if (FAILED(rt_->CreateBitmapFromDxgiSurface(surface.ptr, &props, backbuffer_bmp_.put())) || !backbuffer_bmp_) {
        return false;
    }
    rt_->SetTarget(backbuffer_bmp_.ptr);
    rt_->SetDpi(static_cast<float>(dpi_), static_cast<float>(dpi_));
    rt_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    return true;
}

void MainWindow::resize_swapchain(UINT width, UINT height) {
    if (!rt_ || !swap_chain_ || width == 0 || height == 0) return;
    rt_->SetTarget(nullptr);
    backbuffer_bmp_.reset();
    HRESULT hr = swap_chain_->ResizeBuffers(0, width, height, DXGI_FORMAT_UNKNOWN, 0);
    if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET) {
        discard_device_resources();
        return;
    }
    create_swapchain_bitmap();
}

bool MainWindow::ensure_render_target() {
    if (rt_ && swap_chain_ && backbuffer_bmp_ && brush_) return true;
    discard_device_resources();

    constexpr UINT kFlags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
    static constexpr D3D_FEATURE_LEVEL kLevels[] = {
        D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0,
        D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0
    };
    HRESULT hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, kFlags,
                                   kLevels, static_cast<UINT>(std::size(kLevels)), D3D11_SDK_VERSION,
                                   d3d_device_.put(), nullptr, nullptr);
    if (FAILED(hr)) {
        hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, kFlags,
                               kLevels, static_cast<UINT>(std::size(kLevels)), D3D11_SDK_VERSION,
                               d3d_device_.put(), nullptr, nullptr);
    }
    if (FAILED(hr) || !d3d_device_) return false;

    ComPtr<IDXGIDevice1> dxgi_dev;
    if (FAILED(d3d_device_->QueryInterface(__uuidof(IDXGIDevice1), reinterpret_cast<void**>(dxgi_dev.put()))) || !dxgi_dev) {
        discard_device_resources();
        return false;
    }
    dxgi_dev->SetMaximumFrameLatency(1);

    if (FAILED(d2d_factory_->CreateDevice(dxgi_dev.ptr, d2d_device_.put())) || !d2d_device_) {
        discard_device_resources();
        return false;
    }
    if (FAILED(d2d_device_->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, rt_.put())) || !rt_) {
        discard_device_resources();
        return false;
    }

    ComPtr<IDXGIAdapter> adapter;
    ComPtr<IDXGIFactory2> dxgi_factory;
    if (FAILED(dxgi_dev->GetAdapter(adapter.put())) || !adapter ||
        FAILED(adapter->GetParent(__uuidof(IDXGIFactory2), reinterpret_cast<void**>(dxgi_factory.put()))) || !dxgi_factory) {
        discard_device_resources();
        return false;
    }

    RECT rc{};
    GetClientRect(hwnd_, &rc);
    DXGI_SWAP_CHAIN_DESC1 scd{};
    scd.Width = std::max<UINT>(1, static_cast<UINT>(rc.right - rc.left));
    scd.Height = std::max<UINT>(1, static_cast<UINT>(rc.bottom - rc.top));
    scd.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    scd.SampleDesc.Count = 1;
    scd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    scd.BufferCount = 2;
    scd.Scaling = DXGI_SCALING_STRETCH;
    scd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    scd.AlphaMode = DXGI_ALPHA_MODE_IGNORE;

    if (FAILED(dxgi_factory->CreateSwapChainForHwnd(d3d_device_.ptr, hwnd_, &scd, nullptr, nullptr, swap_chain_.put())) || !swap_chain_) {
        discard_device_resources();
        return false;
    }
    dxgi_factory->MakeWindowAssociation(hwnd_, DXGI_MWA_NO_ALT_ENTER);

    if (!create_swapchain_bitmap()) {
        discard_device_resources();
        return false;
    }
    if (FAILED(rt_->CreateSolidColorBrush(theme::kText, brush_.put())) || !brush_) {
        discard_device_resources();
        return false;
    }
    // Soft top & bottom scroll edge fade brushes
    {
        D2D1_GRADIENT_STOP stops_top[2] = {
            {0.0f, D2D1::ColorF(theme::kBg.r, theme::kBg.g, theme::kBg.b, 0.96f)},
            {1.0f, D2D1::ColorF(theme::kBg.r, theme::kBg.g, theme::kBg.b, 0.0f)}
        };
        ComPtr<ID2D1GradientStopCollection> sc_top;
        if (SUCCEEDED(rt_->CreateGradientStopCollection(stops_top, 2, sc_top.put())) && sc_top) {
            rt_->CreateLinearGradientBrush(
                D2D1::LinearGradientBrushProperties({0.0f, 0.0f}, {0.0f, 24.0f}),
                sc_top.ptr, top_fade_brush_.put());
        }
        D2D1_GRADIENT_STOP stops_bot[2] = {
            {0.0f, D2D1::ColorF(theme::kBg.r, theme::kBg.g, theme::kBg.b, 0.0f)},
            {1.0f, D2D1::ColorF(theme::kBg.r, theme::kBg.g, theme::kBg.b, 0.96f)}
        };
        ComPtr<ID2D1GradientStopCollection> sc_bot;
        if (SUCCEEDED(rt_->CreateGradientStopCollection(stops_bot, 2, sc_bot.put())) && sc_bot) {
            rt_->CreateLinearGradientBrush(
                D2D1::LinearGradientBrushProperties({0.0f, 0.0f}, {0.0f, 24.0f}),
                sc_bot.ptr, bot_fade_brush_.put());
        }
        D2D1_GRADIENT_STOP stops_spot[3] = {
            {0.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.42f)},
            {0.45f, D2D1::ColorF(0.65f, 0.85f, 0.95f, 0.16f)},
            {1.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.0f)}
        };
        ComPtr<ID2D1GradientStopCollection> sc_spot;
        if (SUCCEEDED(rt_->CreateGradientStopCollection(stops_spot, 3, sc_spot.put())) && sc_spot) {
            rt_->CreateRadialGradientBrush(
                D2D1::RadialGradientBrushProperties({0.0f, 0.0f}, {0.0f, 0.0f}, 150.0f, 150.0f),
                sc_spot.ptr, spotlight_brush_.put());
        }
    }
    load_logo_bitmap();
    return true;
}

void MainWindow::restart_pc_now() {
    enable_privilege(SE_SHUTDOWN_NAME);
    wchar_t shut_msg[] = L"FuckWindowsBai applying reboot-required optimizations";
    if (!InitiateSystemShutdownExW(nullptr, shut_msg,
                                   3, FALSE, TRUE, SHTDN_REASON_MAJOR_APPLICATION | SHTDN_REASON_MINOR_RECONFIG)) {
        std::wstring cmd = L"shutdown.exe /r /t 3";
        STARTUPINFOW si{sizeof(si)};
        si.dwFlags = STARTF_USESHOWWINDOW;
        si.wShowWindow = SW_HIDE;
        PROCESS_INFORMATION pi{};
        if (CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
        }
    }
}

namespace {
std::filesystem::path ui_settings_file_path() { return fs::app_data_dir() / L"ui_settings.json"; }
} // namespace

void MainWindow::load_ui_settings() {
    BOOL win_anim = TRUE;
    SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &win_anim, 0);
    reduced_motion_ = (win_anim == FALSE);
    reduced_motion_user_set_ = false;

    std::ifstream in(ui_settings_file_path(), std::ios::binary);
    if (!in) {
        theme::apply_accent_preset(0);
        auto_reapply_on_launch_ = false;
        advanced_mode_ = false;
        mica_backdrop_ = false;
        return;
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    auto s = logic::parse_ui_settings_full_json(ss.str());
    accent_preset_           = s.accent_preset;
    auto_reapply_on_launch_  = s.auto_reapply_on_launch;
    advanced_mode_           = s.advanced_mode;
    mica_backdrop_           = s.mica_backdrop;
    if (s.has_reduced_motion) {
        reduced_motion_          = s.reduced_motion;
        reduced_motion_user_set_ = true;
    }
    saved_win_x_   = s.win_x;
    saved_win_y_   = s.win_y;
    saved_win_w_   = s.win_w;
    saved_win_h_   = s.win_h;
    saved_win_max_ = s.win_maximized;
    theme::apply_accent_preset(accent_preset_);
}

void MainWindow::capture_window_geometry() {
    if (!hwnd_ || !IsWindow(hwnd_)) return;
    WINDOWPLACEMENT wp{};
    wp.length = sizeof(wp);
    if (GetWindowPlacement(hwnd_, &wp)) {
        saved_win_max_ = (wp.showCmd == SW_SHOWMAXIMIZED);
        const RECT& rc = wp.rcNormalPosition;
        int w = rc.right - rc.left;
        int h = rc.bottom - rc.top;
        if (w >= 400 && h >= 300) {
            saved_win_x_ = rc.left;
            saved_win_y_ = rc.top;
            saved_win_w_ = w;
            saved_win_h_ = h;
        }
    }
}

void MainWindow::save_ui_settings() const {
    std::ofstream out(ui_settings_file_path(), std::ios::binary | std::ios::trunc);
    if (!out) return;
    logic::UiSettingsData s;
    s.accent_preset          = accent_preset_;
    s.auto_reapply_on_launch = auto_reapply_on_launch_;
    s.advanced_mode          = advanced_mode_;
    s.mica_backdrop          = mica_backdrop_;
    s.reduced_motion         = reduced_motion_;
    s.has_reduced_motion     = reduced_motion_user_set_;
    s.win_x                  = saved_win_x_;
    s.win_y                  = saved_win_y_;
    s.win_w                  = saved_win_w_;
    s.win_h                  = saved_win_h_;
    s.win_maximized          = saved_win_max_;
    out << logic::serialize_ui_settings_full_json(s);
}

void MainWindow::apply_mica_backdrop() {
    if (!hwnd_) return;
    auto build = reg::read_string(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", L"CurrentBuildNumber").value_or(L"");
    int build_num = build.empty() ? 0 : _wtoi(build.c_str());
    if (build_num < 22621) return; // Windows 11 22H2+ only; Windows 10 stays clean solid dark slate
    DWORD backdrop = mica_backdrop_ ? kDwmSbtMainWindow : kDwmSbtNone;
    DwmSetWindowAttribute(hwnd_, kDwmSystemBackdropType, &backdrop, sizeof(backdrop));
}

void MainWindow::open_command_palette() {
    info_modal_idx_ = -1;
    confirm_modal_idx_ = -1;
    prot_confirm_kind_ = 0;
    prot_confirm_idx_ = -1;
    about_modal_open_ = false;
    log_modal_open_ = false;
    whats_new_modal_open_ = false;
    search_focused_ = false;
    ping_host_focused_ = false;
    repair_search_focused_ = false;
    cmd_palette_open_ = true;
    cmd_palette_query_.clear();
    cmd_palette_sel_ = 0;
    modal_anim_ = reduced_motion_ ? 1.0f : 0.0f;
    rebuild_palette_results();
    request_anim_frame();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void MainWindow::close_command_palette() {
    cmd_palette_open_ = false;
    cmd_palette_query_.clear();
    cmd_palette_sel_ = 0;
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void MainWindow::rebuild_palette_results() {
    struct ScoredEntry {
        int score = 0;
        ui_detail::PaletteEntry entry;
    };
    std::vector<ScoredEntry> scored;
    auto push_if = [&](int action_type, int idx, const std::wstring& title, const std::wstring& detail, const std::wstring& badge) {
        int sc = logic::score_command_match(cmd_palette_query_, title, detail);
        if (sc > 0) scored.push_back({sc + (action_type == 0 ? 5 : 0), {action_type, idx, title, detail, badge}});
    };

    // Quick actions
    push_if(0, 0, L"Start 1-Click Safe Optimization", L"Apply Balanced Gaming safe preset with live progress", L"Action");
    push_if(0, 1, L"Clean GPU Shader Cache & Crash Dumps", L"Wipe stale NVIDIA/AMD/DirectX shader caches", L"Action");
    push_if(0, 2, L"Switch Monitor to Max Refresh Rate", L"Fix 60Hz monitor reset with 1 click", L"Action");
    push_if(0, 3, L"Open 32-Fix Troubleshooter", L"Fix VALORANT VAN-81, slow IDM, Settings crash, audio & USB", L"Action");
    push_if(0, 4, L"Open Monitor & Live Sparklines", L"Refresh rate, game drives, ICMP ping & RAM sparklines", L"Action");
    push_if(0, 5, L"Open Per-Game Optimizer", L"Scan Steam, Epic & Riot games for GPU/CPU priority", L"Action");
    push_if(0, 6, L"Open Restore & Selective Undo", L"Undo individual tweaks or restore stock Windows", L"Action");
    push_if(0, 7, L"Open Settings", L"Interface mode, Mica backdrop, Reduced Motion, Accent colors", L"Action");
    push_if(0, 8, advanced_mode_ ? L"Switch to Simple Mode" : L"Switch to Advanced Mode", L"Toggle clean 4-tab view vs all 70 modules", L"Action");
    push_if(0, 9, L"Export Tweak Profile (.json)", L"Save your active tweaks to a portable JSON preset file", L"Action");
    push_if(0, 10, L"Import Tweak Profile (.json)", L"Load and apply tweaks from a saved JSON profile", L"Action");
    push_if(0, 11, L"Edit Custom AV List (custom_av_names.txt)", L"Open custom_av_names.txt in Notepad to add custom bloatware AV names", L"Action");
    push_if(0, 12, L"Throttle Background Hogs (EcoQoS Booster)", L"Lower browsers/updaters to EcoQoS while sparing Discord, IDM & anti-cheats", L"Action");
    push_if(0, 13, L"Restore Background Process Priorities", L"Restore all EcoQoS-throttled apps back to Normal priority", L"Action");

    // Tweaks
    auto views = engine_.snapshot_views();
    for (const auto& tv : views) {
        push_if(1, static_cast<int>(tv.index), tv.name, tv.description,
                (tv.state == TweakState::Applied || tv.state == TweakState::RebootNeeded) ? L"Active" : L"Tweak");
    }

    // Troubleshooter repairs
    auto repairs = engine_.snapshot_troubleshooter();
    for (size_t i = 0; i < repairs.size(); ++i) {
        push_if(2, static_cast<int>(i), repairs[i].title, repairs[i].symptom, L"Fix");
    }

    // Installed games
    auto games = engine_.snapshot_games();
    for (size_t i = 0; i < games.size(); ++i) {
        push_if(3, static_cast<int>(i), games[i].name, games[i].launcher + L" - " + games[i].exe_name, L"Game");
    }

    std::stable_sort(scored.begin(), scored.end(), [](const ScoredEntry& a, const ScoredEntry& b) {
        return a.score > b.score;
    });
    cmd_palette_results_.clear();
    const size_t limit = std::min<size_t>(8, scored.size());
    cmd_palette_results_.reserve(limit);
    for (size_t i = 0; i < limit; ++i) {
        cmd_palette_results_.push_back(std::move(scored[i].entry));
    }
    if (cmd_palette_results_.empty()) cmd_palette_sel_ = 0;
    else cmd_palette_sel_ = std::clamp(cmd_palette_sel_, 0, static_cast<int>(cmd_palette_results_.size()) - 1);
}

void MainWindow::execute_palette_entry(int result_pos) {
    if (result_pos < 0 || static_cast<size_t>(result_pos) >= cmd_palette_results_.size()) return;
    auto entry = cmd_palette_results_[static_cast<size_t>(result_pos)];
    close_command_palette();

    if (entry.action_type == 0) {
        switch (entry.target_idx) {
            case 0:
                switch_main_nav(kNavHome);
                if (!busy_.load()) {
                    batch_progress_.store(0.02f);
                    { std::lock_guard lock(ui_mtx_); batch_step_label_ = L"Preparing restore point..."; }
                    run_async(L"Applying 1-Click Safe Optimization...", [this] {
                        auto r = engine_.apply_balanced_preset([this](size_t cur, size_t tot, const std::wstring& step) {
                            batch_progress_.store(tot > 0 ? static_cast<float>(cur) / static_cast<float>(tot) : 1.0f);
                            { std::lock_guard lock(ui_mtx_); batch_step_label_ = logic::format_batch_progress_label(cur, tot, step); }
                            if (!closing_.load() && hwnd_) PostMessageW(hwnd_, WM_APP_REFRESH, 0, 0);
                        });
                        batch_progress_.store(-1.0f);
                        if (r.ok && r.reboot_needed) reboot_banner_visible_.store(true);
                    }, true, -1, -1, true);
                }
                break;
            case 1:
                if (!busy_.load()) run_async(L"Cleaning GPU shader caches & crash dumps...", [this] { engine_.run_shader_cache_clean(); });
                break;
            case 2:
                if (!busy_.load()) run_async(L"Switching monitor to max refresh rate...", [this] { engine_.apply_max_refresh_rate(); });
                break;
            case 3:
                switch_main_nav(kNavTools); switch_sub_tab(3); break;
            case 4:
                switch_main_nav(kNavTools); switch_sub_tab(4); break;
            case 5:
                if (!advanced_mode_) { advanced_mode_ = true; save_ui_settings(); }
                switch_main_nav(kNavTools); switch_sub_tab(5); break;
            case 6:
                switch_main_nav(kNavProfiles); break;
            case 7:
                switch_main_nav(kNavSettings); break;
            case 9: {
                wchar_t buf[MAX_PATH] = L"FuckWindowsBai-Profile.json";
                OPENFILENAMEW ofn{};
                ofn.lStructSize = sizeof(ofn);
                ofn.hwndOwner = hwnd_;
                ofn.lpstrFilter = L"JSON Profile (*.json)\0*.json\0All Files (*.*)\0*.*\0";
                ofn.lpstrFile = buf;
                ofn.nMaxFile = MAX_PATH;
                ofn.lpstrDefExt = L"json";
                ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
                if (GetSaveFileNameW(&ofn) && !busy_.load()) {
                    std::wstring path(buf);
                    run_async(L"Exporting tweak profile...", [this, path] { engine_.export_profile_to_file(path); });
                }
                break;
            }
            case 10: {
                wchar_t buf[MAX_PATH]{};
                OPENFILENAMEW ofn{};
                ofn.lStructSize = sizeof(ofn);
                ofn.hwndOwner = hwnd_;
                ofn.lpstrFilter = L"JSON Profile (*.json)\0*.json\0All Files (*.*)\0*.*\0";
                ofn.lpstrFile = buf;
                ofn.nMaxFile = MAX_PATH;
                ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
                if (GetOpenFileNameW(&ofn) && !busy_.load()) {
                    std::wstring path(buf);
                    run_async(L"Importing tweak profile...", [this, path] {
                        auto r = engine_.import_profile_from_file(path);
                        if (r.ok && r.reboot_needed) reboot_banner_visible_.store(true);
                    }, true);
                }
                break;
            }
            case 11:
                open_custom_av_list_in_notepad();
                break;
            case 12:
                if (!busy_.load()) run_async(L"Throttling background hogs (EcoQoS)...", [this] { engine_.throttle_background_hogs(); }, true);
                break;
            case 13:
                if (!busy_.load()) run_async(L"Restoring background priorities...", [this] { engine_.restore_background_hogs(); }, true);
                break;
            case 8:
                advanced_mode_ = !advanced_mode_;
                if (!advanced_mode_ && (selected_nav_ == kNavPerf || selected_nav_ == kNavDebloat)) selected_nav_ = kNavHome;
                save_ui_settings();
                request_anim_frame();
                InvalidateRect(hwnd_, nullptr, FALSE);
                break;
            default: break;
        }
    } else if (entry.action_type == 1) {
        auto views = engine_.snapshot_views();
        if (entry.target_idx >= 0 && static_cast<size_t>(entry.target_idx) < views.size()) {
            const auto& tv = views[static_cast<size_t>(entry.target_idx)];
            if (!advanced_mode_) { advanced_mode_ = true; save_ui_settings(); }
            int cat = static_cast<int>(tv.category);
            if (cat <= 3) { switch_main_nav(kNavPerf); switch_sub_tab(cat); }
            else          { switch_main_nav(kNavDebloat); switch_sub_tab(cat - 4); }
            focused_tweak_idx_ = entry.target_idx;
            expanded_tweak_idx_ = entry.target_idx;
            request_anim_frame();
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
    } else if (entry.action_type == 2) {
        switch_main_nav(kNavTools);
        switch_sub_tab(3);
        repair_filter_ = 0;
        repair_query_ = entry.title;
        InvalidateRect(hwnd_, nullptr, FALSE);
    } else if (entry.action_type == 3) {
        if (!advanced_mode_) { advanced_mode_ = true; save_ui_settings(); }
        switch_main_nav(kNavTools);
        switch_sub_tab(5);
    }
}

void MainWindow::check_first_run_whats_new() {
    constexpr wchar_t kPrefKey[] = L"Software\\FuckWindowsBai";
    constexpr wchar_t kPrefVal[] = L"LastSeenWhatsNewVersion";
    auto seen = reg::read_string(HKEY_CURRENT_USER, kPrefKey, kPrefVal);
    if (!seen.has_value() || *seen != kAppVersion) {
        whats_new_modal_open_ = true; modal_anim_ = 0.0f; modal_scroll_y_ = 0.0f; modal_target_scroll_y_ = 0.0f; modal_max_scroll_ = 0.0f; request_anim_frame();
        reg::write_string(HKEY_CURRENT_USER, kPrefKey, kPrefVal, kAppVersion);
    }
}

bool MainWindow::create(HINSTANCE inst) {
    inst_ = inst;
    if (!init_d2d()) return false;

    int cx_big = GetSystemMetrics(SM_CXICON);
    int cy_big = GetSystemMetrics(SM_CYICON);
    int cx_sm  = GetSystemMetrics(SM_CXSMICON);
    int cy_sm  = GetSystemMetrics(SM_CYSMICON);
    HICON icon_big = static_cast<HICON>(LoadImageW(inst, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON, cx_big, cy_big, LR_DEFAULTCOLOR | LR_SHARED));
    HICON icon_sm  = static_cast<HICON>(LoadImageW(inst, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON, cx_sm, cy_sm, LR_DEFAULTCOLOR | LR_SHARED));

    WNDCLASSEXW wc{sizeof(wc)};
    wc.style = CS_DBLCLKS;
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = inst;
    wc.hIcon = icon_big;
    wc.hIconSm = icon_sm;
    cur_arrow_ = LoadCursorW(nullptr, IDC_ARROW);
    cur_hand_  = LoadCursorW(nullptr, IDC_HAND);
    cur_ibeam_ = LoadCursorW(nullptr, IDC_IBEAM);
    wc.hCursor = cur_arrow_;
    wc.lpszClassName = L"FuckWindowsBaiMainWindow";
    RegisterClassExW(&wc);

    RECT work{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    int w = std::min<int>(1280, static_cast<int>((work.right - work.left) * 0.94));
    int h = std::min<int>(800, static_cast<int>((work.bottom - work.top) * 0.92));
    int x = work.left + ((work.right - work.left) - w) / 2;
    int y = work.top + ((work.bottom - work.top) - h) / 2;

    hwnd_ = CreateWindowExW(
        0, wc.lpszClassName, L"FuckWindowsBai - Windows Gaming Optimizer, Game Booster & Troubleshooter",
        WS_POPUP | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX,
        x, y, w, h, nullptr, nullptr, inst, this);
    if (!hwnd_) return false;

    if (icon_big) SendMessageW(hwnd_, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(icon_big));
    if (icon_sm)  SendMessageW(hwnd_, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(icon_sm));

    dpi_ = GetDpiForWindow(hwnd_);
    int def_w = std::min<int>(to_px(1280.0f), static_cast<int>((work.right - work.left) * 0.95));
    int def_h = std::min<int>(to_px(800.0f), static_cast<int>((work.bottom - work.top) * 0.93));
    auto clamped = logic::clamp_window_rect(
        saved_win_x_, saved_win_y_,
        saved_win_w_ > 0 ? saved_win_w_ : def_w,
        saved_win_h_ > 0 ? saved_win_h_ : def_h,
        work.left, work.top, work.right, work.bottom,
        to_px(kMinWinW), to_px(kMinWinH));
    SetWindowPos(hwnd_, nullptr, clamped.x, clamped.y, clamped.w, clamped.h, SWP_NOZORDER | SWP_NOACTIVATE);

    BOOL dark = TRUE;
    DwmSetWindowAttribute(hwnd_, kDwmUseImmersiveDarkMode, &dark, sizeof(dark));
    DWORD corner = kDwmCornerRound;
    DwmSetWindowAttribute(hwnd_, kDwmWindowCornerPreference, &corner, sizeof(corner));
    apply_mica_backdrop();

    SetTimer(hwnd_, kHealthTimerId, kHealthIntervalMs, nullptr);
    check_first_run_whats_new();
    ShowWindow(hwnd_, saved_win_max_ ? SW_SHOWMAXIMIZED : SW_SHOW);
    UpdateWindow(hwnd_);

    run_async(L"Inspecting system state & checking updates...", [this] {
        engine_.inspect_all();
        if (auto_reapply_on_launch_ && engine_.drifted_count() > 0) {
            auto r = engine_.reapply_drifted();
            if (r.ok && r.reboot_needed) reboot_banner_visible_.store(true);
            pending_toast_on_done_.store(true);
        }
        auto info = AutoUpdater::check_latest();
        {
            std::lock_guard lock(ui_mtx_);
            update_info_ = info;
        }
        if (info.available) {
            engine_.set_log(info.status + L" - Click the Update button in the top bar to install.");
        }
    }, false, -1);
    return true;
}

void MainWindow::spawn_click_pulse(D2D1_RECT_F r, D2D1_COLOR_F col) {
    if (click_pulses_.size() >= 8) click_pulses_.erase(click_pulses_.begin());
    click_pulses_.push_back({r, qpc_now_ms(), col});
    request_anim_frame();
}

double MainWindow::qpc_now_ms() const {
    LARGE_INTEGER now{};
    QueryPerformanceCounter(&now);
    if (qpc_freq_.QuadPart <= 0) return 0.0;
    return static_cast<double>(now.QuadPart) * 1000.0 / static_cast<double>(qpc_freq_.QuadPart);
}

void MainWindow::request_anim_frame() {
    if (!anim_running_) {
        QueryPerformanceCounter(&last_qpc_);
        anim_running_ = true;
    }
}

void MainWindow::reset_scroll_immediate() {
    scroll_y_ = 0.0f;
    target_scroll_y_ = 0.0f;
}

bool MainWindow::step_animations(float dt_sec) {
    bool active = false;
    const float eff_dt = reduced_motion_ ? 1.0f : dt_sec;

    // Smooth view transition (220ms quintic staggered cascade; instant in Reduced Motion)
    if (view_transition_t_ < 1.0f) {
        if (reduced_motion_) {
            view_transition_t_ = 1.0f;
        } else {
            float dt = std::clamp(dt_sec, 0.0f, 0.05f);
            view_transition_t_ = std::min(1.0f, view_transition_t_ + dt / 0.220f);
            if (view_transition_t_ < 1.0f) active = true;
        }
    }

    // Silky smooth main & modal scrolling inertia
    target_scroll_y_ = std::clamp(target_scroll_y_, 0.0f, std::max(0.0f, max_scroll_));
    scroll_y_ = reduced_motion_ ? target_scroll_y_ : logic::exp_smooth(scroll_y_, target_scroll_y_, 14.5f, dt_sec, 0.1f);
    if (std::fabs(scroll_y_ - target_scroll_y_) > 0.1f) active = true;

    modal_target_scroll_y_ = std::clamp(modal_target_scroll_y_, 0.0f, std::max(0.0f, modal_max_scroll_));
    modal_scroll_y_ = reduced_motion_ ? modal_target_scroll_y_ : logic::exp_smooth(modal_scroll_y_, modal_target_scroll_y_, 14.5f, dt_sec, 0.1f);
    if (std::fabs(modal_scroll_y_ - modal_target_scroll_y_) > 0.1f) active = true;

    // Spring-driven active left-rail pill glide (smooth slight settle)
    float target_nav_y = kTitleH + 18.0f + static_cast<float>(nav_display_pos(selected_nav_, advanced_mode_)) * 44.0f;
    if (nav_spring_.value < 0.0f || reduced_motion_) {
        nav_spring_.value = target_nav_y;
        nav_spring_.velocity = 0.0f;
    } else {
        if (logic::spring_step(nav_spring_, target_nav_y, 340.0f, 29.0f, dt_sec, 0.15f)) {
            active = true;
        }
    }
    nav_indicator_y_ = nav_spring_.value;

    // Spring-driven Simple | Advanced segmented pill glide
    float mode_target = advanced_mode_ ? 1.0f : 0.0f;
    if (!mode_pill_init_ || reduced_motion_) {
        mode_pill_spring_.value = mode_target;
        mode_pill_spring_.velocity = 0.0f;
        mode_pill_init_ = true;
    } else if (logic::spring_step(mode_pill_spring_, mode_target, 380.0f, 30.0f, dt_sec, 0.002f)) {
        active = true;
    }

    // Smooth sub-tab underline slide
    if (target_sub_l_ >= 0.0f && target_sub_r_ > target_sub_l_) {
        if (sub_underline_l_ < 0.0f || reduced_motion_) {
            sub_underline_l_ = target_sub_l_;
            sub_underline_r_ = target_sub_r_;
        } else {
            sub_underline_l_ = logic::exp_smooth(sub_underline_l_, target_sub_l_, 24.0f, dt_sec, 0.25f);
            sub_underline_r_ = logic::exp_smooth(sub_underline_r_, target_sub_r_, 24.0f, dt_sec, 0.25f);
            if (std::fabs(sub_underline_l_ - target_sub_l_) > 0.25f ||
                std::fabs(sub_underline_r_ - target_sub_r_) > 0.25f) {
                active = true;
            }
        }
    }

    // Smooth modal fade & scale-in
    bool any_modal_now = (info_modal_idx_ >= 0 || confirm_modal_idx_ >= 0 || prot_confirm_kind_ != 0 || about_modal_open_ || log_modal_open_ || whats_new_modal_open_ || cmd_palette_open_);
    if (any_modal_now) {
        modal_anim_ = reduced_motion_ ? 1.0f : logic::exp_smooth(modal_anim_, 1.0f, 17.0f, dt_sec, 0.004f);
        if (std::fabs(modal_anim_ - 1.0f) > 0.004f) active = true;
    } else {
        modal_anim_ = 0.0f;
    }

    // Smooth Safe Gaming Optimization progress bar interpolation
    if (smooth_safe_ratio_ < 0.0f || reduced_motion_) {
        smooth_safe_ratio_ = target_safe_ratio_;
    } else {
        smooth_safe_ratio_ = logic::exp_smooth(smooth_safe_ratio_, target_safe_ratio_, 12.0f, dt_sec, 0.001f);
        if (std::fabs(smooth_safe_ratio_ - target_safe_ratio_) > 0.001f) active = true;
    }

    // Slim auto-fading scrollbar alpha (main viewport & info modal)
    const double now_ms = qpc_now_ms();
    D2D1_SIZE_F cur_sz = rt_ ? rt_->GetSize() : D2D1::SizeF(0.0f, 0.0f);
    bool main_sb_hover = (!any_modal_now && max_scroll_ > 1.0f && cur_sz.width > 0.0f &&
                          mouse_dip_.x >= cur_sz.width - 18.0f && mouse_dip_.y >= kTitleH);
    bool main_sb_recent = (max_scroll_ > 1.0f && (now_ms - main_sb_active_ms_) < 1100.0);
    float main_sb_target = (main_sb_dragging_ || main_sb_hover || main_sb_recent) ? 1.0f : 0.0f;
    main_sb_alpha_ = logic::exp_smooth(main_sb_alpha_, main_sb_target, 14.0f, dt_sec, 0.01f);
    if (main_sb_recent || std::fabs(main_sb_alpha_ - main_sb_target) > 0.01f) active = true;

    const bool scrollable_modal = (info_modal_idx_ >= 0 || whats_new_modal_open_ || log_modal_open_);
    bool modal_sb_hover = (scrollable_modal && modal_max_scroll_ > 1.0f &&
                           modal_sb_thumb_rc_.right > modal_sb_thumb_rc_.left &&
                           mouse_dip_.x >= modal_sb_thumb_rc_.left - 12.0f &&
                           mouse_dip_.x <= modal_sb_thumb_rc_.right + 8.0f &&
                           mouse_dip_.y >= modal_sb_track_top_ &&
                           mouse_dip_.y <= modal_sb_track_top_ + modal_sb_track_h_);
    bool modal_sb_recent = (scrollable_modal && modal_max_scroll_ > 1.0f && (now_ms - modal_sb_active_ms_) < 1100.0);
    float modal_sb_target = (modal_sb_dragging_ || modal_sb_hover || modal_sb_recent) ? 1.0f : 0.0f;
    modal_sb_alpha_ = logic::exp_smooth(modal_sb_alpha_, modal_sb_target, 14.0f, dt_sec, 0.01f);
    if (modal_sb_recent || std::fabs(modal_sb_alpha_ - modal_sb_target) > 0.01f) active = true;

    // Timed effects (toast, card/repair completion sweeps, batch celebration, click pulses, busy spinner)
    bool toast_live = (!toast_text_.empty() && now_ms >= toast_start_ms_ && (now_ms - toast_start_ms_) < 4500.0);
    if (!toast_live && !toast_text_.empty()) toast_text_.clear();
    bool flash_live = (flash_tweak_idx_ >= 0 && now_ms >= flash_start_ms_ && (now_ms - flash_start_ms_) < 1100.0);
    if (!flash_live && flash_tweak_idx_ >= 0) flash_tweak_idx_ = -1;
    bool repair_flash_live = (flash_repair_idx_ >= 0 && now_ms >= repair_flash_start_ms_ && (now_ms - repair_flash_start_ms_) < 1100.0);
    if (!repair_flash_live && flash_repair_idx_ >= 0) flash_repair_idx_ = -1;
    bool batch_live = (now_ms >= batch_flash_start_ms_ && (now_ms - batch_flash_start_ms_) < 1300.0);

    for (auto it = click_pulses_.begin(); it != click_pulses_.end(); ) {
        if (now_ms < it->start_ms || (now_ms - it->start_ms) >= 360.0) {
            it = click_pulses_.erase(it);
        } else {
            ++it;
        }
    }
    bool pulses_live = !click_pulses_.empty();

    // Smooth hover color fades for buttons, nav items, tweak cards, and repair cards
    if (hovered_hit_key_ != 0 && hover_alphas_.find(hovered_hit_key_) == hover_alphas_.end()) {
        hover_alphas_[hovered_hit_key_] = 0.0f;
    }
    for (auto it = hover_alphas_.begin(); it != hover_alphas_.end(); ) {
        float target = (it->first == hovered_hit_key_) ? 1.0f : 0.0f;
        it->second = reduced_motion_ ? target : logic::exp_smooth(it->second, target, 16.0f, dt_sec, 0.005f);
        if (std::fabs(it->second - target) > 0.005f) {
            active = true;
            ++it;
        } else if (target == 0.0f) {
            it = hover_alphas_.erase(it);
        } else {
            ++it;
        }
    }

    if (hovered_card_idx_ != -1 && card_hover_alphas_.find(hovered_card_idx_) == card_hover_alphas_.end()) {
        card_hover_alphas_[hovered_card_idx_] = 0.0f;
    }
    for (auto it = card_hover_alphas_.begin(); it != card_hover_alphas_.end(); ) {
        float target = (it->first == hovered_card_idx_) ? 1.0f : 0.0f;
        it->second = reduced_motion_ ? target : logic::exp_smooth(it->second, target, 15.0f, dt_sec, 0.005f);
        if (std::fabs(it->second - target) > 0.005f) {
            active = true;
            ++it;
        } else if (target == 0.0f) {
            it = card_hover_alphas_.erase(it);
        } else {
            ++it;
        }
    }

    // Smooth expandable card drawer heights
    if (expanded_tweak_idx_ >= 0 && card_expand_alphas_.find(expanded_tweak_idx_) == card_expand_alphas_.end()) {
        card_expand_alphas_[expanded_tweak_idx_] = reduced_motion_ ? 1.0f : 0.0f;
    }
    for (auto it = card_expand_alphas_.begin(); it != card_expand_alphas_.end(); ) {
        float target = (it->first == expanded_tweak_idx_) ? 1.0f : 0.0f;
        it->second = reduced_motion_ ? target : logic::exp_smooth(it->second, target, 16.0f, eff_dt, 0.004f);
        if (std::fabs(it->second - target) > 0.004f) {
            active = true;
            ++it;
        } else if (target == 0.0f) {
            it = card_expand_alphas_.erase(it);
        } else {
            ++it;
        }
    }

    // Smooth animated toggle switch thumb glide on tweak cards (zero per-frame string allocations)
    if (cached_tweak_on_.empty()) {
        cached_tweak_on_ = engine_.snapshot_tweak_applied_flags();
    }
    for (size_t i = 0; i < cached_tweak_on_.size(); ++i) {
        int idx = static_cast<int>(i);
        float target = cached_tweak_on_[i] ? 1.0f : 0.0f;
        auto it = tweak_toggle_anims_.find(idx);
        if (it == tweak_toggle_anims_.end()) {
            tweak_toggle_anims_[idx] = target;
        } else {
            float next = reduced_motion_ ? target : logic::exp_smooth(it->second, target, 18.0f, eff_dt, 0.004f);
            it->second = next;
            if (std::fabs(next - target) > 0.004f) active = true;
        }
    }

    const bool tooltip_pending = (!any_modal_now && tooltip_hit_key_ != 0 && now_ms >= tooltip_hover_start_ms_ && (now_ms - tooltip_hover_start_ms_) < 520.0);
    if (busy_.load() || batch_progress_.load() >= 0.0f || update_progress_.load() >= 0.0f || toast_live || flash_live || repair_flash_live || batch_live || pulses_live || tooltip_pending) {
        active = true;
    }
    return active;
}

int MainWindow::run() {
    MSG msg{};
    while (true) {
        if (anim_running_ && hwnd_ && IsWindowVisible(hwnd_) && !IsIconic(hwnd_)) {
            while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
                if (msg.message == WM_QUIT) return static_cast<int>(msg.wParam);
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
            if (closing_.load()) break;
            LARGE_INTEGER now{};
            QueryPerformanceCounter(&now);
            float dt = (qpc_freq_.QuadPart > 0)
                ? static_cast<float>(now.QuadPart - last_qpc_.QuadPart) / static_cast<float>(qpc_freq_.QuadPart)
                : 0.016f;
            last_qpc_ = now;
            anim_running_ = step_animations(dt);
            render(); // Presents with DXGI VSync (Present(1, 0))
            ValidateRect(hwnd_, nullptr);
        } else {
            BOOL ret = GetMessageW(&msg, nullptr, 0, 0);
            if (ret <= 0) break;
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    return static_cast<int>(msg.wParam);
}

void MainWindow::show_toast(const std::wstring& msg, int kind) {
    if (msg.empty()) return;
    toast_text_ = msg;
    toast_kind_ = kind;
    toast_start_ms_ = qpc_now_ms();
    request_anim_frame();
    if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
}

void MainWindow::run_async(std::wstring busy_label, std::function<void()> fn, bool show_toast_on_done,
                           int target_tweak_idx, int target_repair_idx, bool batch_celebration) {
    if (closing_.load() || busy_.exchange(true)) return;
    if (worker_.joinable()) worker_.join();
    {
        std::lock_guard lock(ui_mtx_);
        busy_text_ = std::move(busy_label);
    }
    pending_toast_on_done_.store(show_toast_on_done);
    pending_batch_flash_.store(batch_celebration);
    pending_flash_idx_ = target_tweak_idx;
    pending_repair_flash_idx_ = target_repair_idx;
    active_tweak_idx_.store(target_tweak_idx);
    active_repair_idx_.store(target_repair_idx);
    request_anim_frame();

    worker_ = std::thread([this, task = std::move(fn)] {
        CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        task();
        CoUninitialize();
        active_tweak_idx_.store(-1);
        active_repair_idx_.store(-1);
        batch_progress_.store(-1.0f);
        busy_.store(false);
        if (!closing_.load() && hwnd_) {
            PostMessageW(hwnd_, WM_APP_REFRESH, 1, 0);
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
    }, !silent, -1);
}

void MainWindow::trigger_update_install() {
    std::wstring url;
    std::wstring sha_url;
    {
        std::lock_guard lock(ui_mtx_);
        url = update_info_.download_url;
        sha_url = update_info_.sha256_url;
    }
    if (url.empty()) {
        trigger_update_check(false);
        return;
    }
    run_async(L"Starting update download...", [this, url, sha_url] {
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
            err,
            sha_url);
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

void MainWindow::switch_main_nav(int nav_idx) {
    if (nav_idx < 0 || nav_idx >= kNavCount) return;
    selected_nav_ = nav_idx;
    if (!advanced_mode_ && nav_idx == kNavTools) {
        tools_sub_ = 3;
    }
    focused_tweak_idx_ = -1;
    expanded_tweak_idx_ = -1;
    view_transition_t_ = 0.0f;
    reset_scroll_immediate();
    sub_underline_l_ = -1.0f;
    sub_underline_r_ = -1.0f;
    search_focused_ = false;
    ping_host_focused_ = false;
    repair_search_focused_ = false;
    search_query_.clear();
    filter_mode_ = 0;
    request_anim_frame();
    InvalidateRect(hwnd_, nullptr, FALSE);
    if (selected_nav_ == kNavTools) {
        if (tools_sub_ == 1 && engine_.snapshot_appx().empty() && !busy_.load()) {
            run_async(L"Scanning installed AppX packages...", [this] { engine_.scan_appx(); });
        } else if (tools_sub_ == 2 && engine_.snapshot_tasks().empty() && !busy_.load()) {
            run_async(L"Scanning scheduled tasks...", [this] { engine_.scan_tasks(); });
        } else if (tools_sub_ == 4 && engine_.snapshot_top_processes().empty() && !busy_.load()) {
            run_async(L"Scanning top background processes...", [this] { engine_.scan_top_processes(); }, false, -1);
        } else if (tools_sub_ == 5 && engine_.snapshot_games().empty() && !busy_.load()) {
            run_async(L"Scanning Steam, Epic, Riot, GOG & Xbox games...", [this] { engine_.scan_installed_games(); }, false, -1);
        }
    }
}

void MainWindow::switch_sub_tab(int sub_idx) {
    focused_tweak_idx_ = -1;
    expanded_tweak_idx_ = -1;
    view_transition_t_ = 0.0f;
    reset_scroll_immediate();
    request_anim_frame();
    if (selected_nav_ == kNavPerf && sub_idx >= 0 && sub_idx < 4) {
        perf_sub_ = sub_idx;
    } else if (selected_nav_ == kNavDebloat && sub_idx >= 0 && sub_idx < 4) {
        debloat_sub_ = sub_idx;
    } else if (selected_nav_ == kNavTools && sub_idx >= 0 && sub_idx < 6) {
        ping_host_focused_ = false;
        repair_search_focused_ = false;
        tools_sub_ = sub_idx;
        if (tools_sub_ == 1 && engine_.snapshot_appx().empty() && !busy_.load()) {
            run_async(L"Scanning installed AppX packages...", [this] { engine_.scan_appx(); });
        } else if (tools_sub_ == 2 && engine_.snapshot_tasks().empty() && !busy_.load()) {
            run_async(L"Scanning scheduled tasks...", [this] { engine_.scan_tasks(); });
        } else if (tools_sub_ == 4 && engine_.snapshot_top_processes().empty() && !busy_.load()) {
            run_async(L"Scanning top background processes...", [this] { engine_.scan_top_processes(); }, false, -1);
        } else if (tools_sub_ == 5 && engine_.snapshot_games().empty() && !busy_.load()) {
            run_async(L"Scanning Steam, Epic, Riot, GOG & Xbox games...", [this] { engine_.scan_installed_games(); }, false, -1);
        }
    }
    InvalidateRect(hwnd_, nullptr, FALSE);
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
            if (wp == TRUE && IsZoomed(hwnd_)) {
                auto* ncp = reinterpret_cast<NCCALCSIZE_PARAMS*>(lp);
                HMONITOR mon = MonitorFromWindow(hwnd_, MONITOR_DEFAULTTONEAREST);
                MONITORINFO mi{sizeof(mi)};
                if (mon && GetMonitorInfoW(mon, &mi)) {
                    ncp->rgrc[0] = mi.rcWork;
                }
            }
            return 0;

        case WM_ERASEBKGND:
            return 1;

        case WM_GETMINMAXINFO: {
            auto* mmi = reinterpret_cast<MINMAXINFO*>(lp);
            mmi->ptMinTrackSize.x = to_px(kMinWinW);
            mmi->ptMinTrackSize.y = to_px(kMinWinH);
            if (hwnd_) {
                HMONITOR mon = MonitorFromWindow(hwnd_, MONITOR_DEFAULTTONEAREST);
                MONITORINFO mi{};
                mi.cbSize = sizeof(mi);
                if (mon && GetMonitorInfoW(mon, &mi)) {
                    mmi->ptMaxPosition.x = mi.rcWork.left - mi.rcMonitor.left;
                    mmi->ptMaxPosition.y = mi.rcWork.top - mi.rcMonitor.top;
                    mmi->ptMaxSize.x     = mi.rcWork.right - mi.rcWork.left;
                    mmi->ptMaxSize.y     = mi.rcWork.bottom - mi.rcWork.top;
                }
            }
            return 0;
        }

        case WM_NCHITTEST: {
            POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            if (!IsZoomed(hwnd_)) {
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
            }

            POINT cli = pt;
            ScreenToClient(hwnd_, &cli);
            D2D1_POINT_2F dip{to_dip(cli.x), to_dip(cli.y)};
            const bool any_modal = (update_progress_.load() >= 0.0f || info_modal_idx_ >= 0 || confirm_modal_idx_ >= 0 || prot_confirm_kind_ != 0 ||
                                    about_modal_open_ || log_modal_open_ || whats_new_modal_open_ || cmd_palette_open_);
            if (!any_modal && dip.y < kTitleH) {
                for (const auto& h : hits_) {
                    if (pt_in_rect(dip, h.rect)) return HTCLIENT;
                }
                return HTCAPTION;
            }
            return HTCLIENT;
        }

        case WM_SETCURSOR: {
            if (LOWORD(lp) == HTCLIENT && hwnd_) {
                POINT pt{};
                GetCursorPos(&pt);
                ScreenToClient(hwnd_, &pt);
                D2D1_POINT_2F dip{to_dip(pt.x), to_dip(pt.y)};
                HCURSOR target = cur_arrow_;
                const bool any_modal = (info_modal_idx_ >= 0 || confirm_modal_idx_ >= 0 || prot_confirm_kind_ != 0 ||
                                        about_modal_open_ || log_modal_open_ || whats_new_modal_open_);
                if (cmd_palette_open_) {
                    D2D1_RECT_F ibox{modal_rect_.left + 14.0f, modal_rect_.top + 14.0f, modal_rect_.right - 56.0f, modal_rect_.top + 52.0f};
                    if (pt_in_rect(dip, ibox)) {
                        target = cur_ibeam_;
                    } else {
                        for (auto it = hits_.rbegin(); it != hits_.rend(); ++it) {
                            if ((it->kind == 86 || it->kind == 87) && pt_in_rect(dip, it->rect)) {
                                target = cur_hand_;
                                break;
                            }
                        }
                    }
                } else if (any_modal) {
                    for (auto it = hits_.rbegin(); it != hits_.rend(); ++it) {
                        if ((it->kind == 12 || it->kind == 13 || it->kind == 14 ||
                             it->kind == 37 || it->kind == 38 || it->kind == 93 || it->kind == 94 || it->kind == 99) &&
                            pt_in_rect(dip, it->rect)) {
                            target = cur_hand_;
                            break;
                        }
                    }
                } else {
                    for (auto it = hits_.rbegin(); it != hits_.rend(); ++it) {
                        if (!pt_in_rect(dip, it->rect)) continue;
                        target = (it->kind == 23 || it->kind == 59 || it->kind == 71) ? cur_ibeam_ : cur_hand_;
                        break;
                    }
                }
                if (target) SetCursor(target);
                return TRUE;
            }
            return DefWindowProcW(hwnd_, msg, wp, lp);
        }

        case WM_DPICHANGED: {
            dpi_ = HIWORD(wp);
            if (rt_) {
                rt_->SetDpi(static_cast<float>(dpi_), static_cast<float>(dpi_));
                create_swapchain_bitmap();
            }
            auto* nr = reinterpret_cast<RECT*>(lp);
            SetWindowPos(hwnd_, nullptr, nr->left, nr->top, nr->right - nr->left, nr->bottom - nr->top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }

        case WM_SIZE:
            if (LOWORD(lp) > 0 && HIWORD(lp) > 0) {
                resize_swapchain(LOWORD(lp), HIWORD(lp));
                sub_underline_l_ = -1.0f;
                sub_underline_r_ = -1.0f;
            }
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;

        case WM_KEYDOWN: {
            if (update_progress_.load() >= 0.0f) return 0;
            const bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
            const bool any_modal = (info_modal_idx_ >= 0 || confirm_modal_idx_ >= 0 || prot_confirm_kind_ != 0 || about_modal_open_ || log_modal_open_ || whats_new_modal_open_ || cmd_palette_open_);
            if (ctrl && wp == 'K') {
                if (cmd_palette_open_) close_command_palette();
                else open_command_palette();
                return 0;
            }
            if (cmd_palette_open_) {
                if (wp == VK_ESCAPE) { close_command_palette(); return 0; }
                if (ctrl && wp == 'V') {
                    logic::append_sanitized_input(cmd_palette_query_, read_wide_text_from_clipboard(hwnd_), 48, true);
                    cmd_palette_sel_ = 0;
                    rebuild_palette_results();
                    InvalidateRect(hwnd_, nullptr, FALSE);
                    return 0;
                }
                if (ctrl && (wp == VK_BACK || wp == 'U')) {
                    cmd_palette_query_.clear();
                    cmd_palette_sel_ = 0;
                    rebuild_palette_results();
                    InvalidateRect(hwnd_, nullptr, FALSE);
                    return 0;
                }
                if (wp == VK_DOWN && !cmd_palette_results_.empty()) {
                    cmd_palette_sel_ = (cmd_palette_sel_ + 1) % static_cast<int>(cmd_palette_results_.size());
                    InvalidateRect(hwnd_, nullptr, FALSE);
                    return 0;
                }
                if (wp == VK_UP && !cmd_palette_results_.empty()) {
                    int n = static_cast<int>(cmd_palette_results_.size());
                    cmd_palette_sel_ = (cmd_palette_sel_ - 1 + n) % n;
                    InvalidateRect(hwnd_, nullptr, FALSE);
                    return 0;
                }
                if (wp == VK_RETURN && !cmd_palette_results_.empty()) {
                    execute_palette_entry(cmd_palette_sel_);
                    return 0;
                }
                return 0;
            }
            if (wp == VK_ESCAPE) {
                if (any_modal) {
                    info_modal_idx_ = -1;
                    confirm_modal_idx_ = -1;
                    prot_confirm_kind_ = 0;
                    prot_confirm_idx_ = -1;
                    about_modal_open_ = false;
                    log_modal_open_ = false;
                    whats_new_modal_open_ = false;
                    InvalidateRect(hwnd_, nullptr, FALSE);
                    return 0;
                }
                if (repair_search_focused_ || !repair_query_.empty() || repair_filter_ != 0) {
                    if (selected_nav_ == kNavTools && tools_sub_ == 3) {
                        repair_search_focused_ = false;
                        repair_query_.clear();
                        repair_filter_ = 0;
                        reset_scroll_immediate();
                        InvalidateRect(hwnd_, nullptr, FALSE);
                        return 0;
                    }
                }
                if (ping_host_focused_ || repair_search_focused_) {
                    ping_host_focused_ = false;
                    repair_search_focused_ = false;
                    InvalidateRect(hwnd_, nullptr, FALSE);
                    return 0;
                }
                if (search_focused_ || !search_query_.empty() || filter_mode_ != 0) {
                    search_focused_ = false;
                    ping_host_focused_ = false;
                    search_query_.clear();
                    filter_mode_ = 0;
                    reset_scroll_immediate();
                    InvalidateRect(hwnd_, nullptr, FALSE);
                    return 0;
                }
            }
            if ((info_modal_idx_ >= 0 || whats_new_modal_open_ || log_modal_open_) && modal_max_scroll_ > 1.0f) {
                float next_ms = modal_target_scroll_y_;
                bool handled = true;
                if (wp == VK_DOWN)       next_ms = std::min(modal_max_scroll_, modal_target_scroll_y_ + 48.0f);
                else if (wp == VK_UP)    next_ms = std::max(0.0f, modal_target_scroll_y_ - 48.0f);
                else if (wp == VK_NEXT)  next_ms = std::min(modal_max_scroll_, modal_target_scroll_y_ + 220.0f);
                else if (wp == VK_PRIOR) next_ms = std::max(0.0f, modal_target_scroll_y_ - 220.0f);
                else if (wp == VK_HOME)  next_ms = 0.0f;
                else if (wp == VK_END)   next_ms = modal_max_scroll_;
                else handled = false;
                if (handled) {
                    modal_target_scroll_y_ = next_ms;
                    modal_sb_active_ms_ = qpc_now_ms();
                    request_anim_frame();
                    InvalidateRect(hwnd_, nullptr, FALSE);
                    return 0;
                }
            }
            if (ctrl && !any_modal) {
                if (wp == 'V' && (ping_host_focused_ || repair_search_focused_ || search_focused_)) {
                    std::wstring clip = read_wide_text_from_clipboard(hwnd_);
                    if (ping_host_focused_) {
                        logic::append_sanitized_input(ping_host_input_, clip, 48, false);
                    } else if (repair_search_focused_) {
                        logic::append_sanitized_input(repair_query_, clip, 40, true);
                        reset_scroll_immediate();
                    } else if (search_focused_) {
                        logic::append_sanitized_input(search_query_, clip, 40, true);
                        reset_scroll_immediate();
                    }
                    InvalidateRect(hwnd_, nullptr, FALSE);
                    return 0;
                }
                if ((wp == VK_BACK || wp == 'U') && (ping_host_focused_ || repair_search_focused_ || search_focused_)) {
                    if (ping_host_focused_) ping_host_input_.clear();
                    else if (repair_search_focused_) { repair_query_.clear(); reset_scroll_immediate(); }
                    else if (search_focused_) { search_query_.clear(); reset_scroll_immediate(); }
                    InvalidateRect(hwnd_, nullptr, FALSE);
                    return 0;
                }
                if (wp == 'F') {
                    search_focused_ = true;
                    ping_host_focused_ = false;
                    repair_search_focused_ = false;
                    reset_scroll_immediate();
                    InvalidateRect(hwnd_, nullptr, FALSE);
                    return 0;
                }
                int nav_limit = advanced_mode_ ? kAdvNavCount : kSimpleNavCount;
                int slot = logic::map_ctrl_digit_to_nav(static_cast<unsigned int>(wp), nav_limit);
                if (slot >= 0) {
                    switch_main_nav(advanced_mode_ ? kAdvNavOrder[slot] : kSimpleNavOrder[slot]);
                    return 0;
                }
            }
            if (!ctrl && !any_modal && !ping_host_focused_ && !repair_search_focused_ && !visible_tweak_indices_.empty()) {
                if (wp == VK_DOWN || wp == VK_UP) {
                    int delta = (wp == VK_DOWN) ? 1 : -1;
                    focused_tweak_idx_ = logic::step_list_selection(visible_tweak_indices_, focused_tweak_idx_, delta);
                    for (size_t pos = 0; pos < visible_tweak_indices_.size(); ++pos) {
                        if (visible_tweak_indices_[pos] == focused_tweak_idx_) {
                            float desired_y = static_cast<float>(pos) * 122.0f;
                            if (desired_y < target_scroll_y_) target_scroll_y_ = desired_y;
                            else if (desired_y > target_scroll_y_ + 360.0f) target_scroll_y_ = std::min(max_scroll_, desired_y - 240.0f);
                            break;
                        }
                    }
                    request_anim_frame();
                    InvalidateRect(hwnd_, nullptr, FALSE);
                    return 0;
                }
                if (wp == VK_SPACE && !search_focused_ && focused_tweak_idx_ >= 0) {
                    expanded_tweak_idx_ = (expanded_tweak_idx_ == focused_tweak_idx_) ? -1 : focused_tweak_idx_;
                    request_anim_frame();
                    InvalidateRect(hwnd_, nullptr, FALSE);
                    return 0;
                }
                if (wp == VK_RETURN && focused_tweak_idx_ >= 0 && !busy_.load()) {
                    int idx = focused_tweak_idx_;
                    auto views = engine_.snapshot_views();
                    if (static_cast<size_t>(idx) < views.size()) {
                        const auto& tv = views[static_cast<size_t>(idx)];
                        bool is_on = (tv.state == TweakState::Applied || tv.state == TweakState::RebootNeeded);
                        if (is_on) {
                            run_async(L"Reverting tweak...", [this, idx] {
                                auto r = engine_.revert_one(static_cast<size_t>(idx));
                                if (r.ok && r.reboot_needed) reboot_banner_visible_.store(true);
                            }, true, idx);
                        } else if (tv.is_optional) {
                            confirm_modal_idx_ = idx;
                            modal_anim_ = reduced_motion_ ? 1.0f : 0.0f;
                            request_anim_frame();
                            InvalidateRect(hwnd_, nullptr, FALSE);
                        } else {
                            run_async(L"Applying tweak...", [this, idx] {
                                auto r = engine_.apply_one(static_cast<size_t>(idx));
                                if (r.ok && r.reboot_needed) reboot_banner_visible_.store(true);
                            }, true, idx);
                        }
                    }
                    return 0;
                }
                if (wp == VK_SPACE && !search_focused_ && focused_tweak_idx_ >= 0) {
                    info_modal_idx_ = focused_tweak_idx_;
                    modal_scroll_y_ = 0.0f;
                    modal_target_scroll_y_ = 0.0f;
                    modal_max_scroll_ = 0.0f;
                    modal_anim_ = 0.0f;
                    request_anim_frame();
                    InvalidateRect(hwnd_, nullptr, FALSE);
                    return 0;
                }
            }
            return 0;
        }

        case WM_CHAR:
            if (update_progress_.load() >= 0.0f) return 0;
            if (cmd_palette_open_) {
                wchar_t ch = static_cast<wchar_t>(wp);
                if (ch == L'\b') {
                    if (!cmd_palette_query_.empty()) {
                        cmd_palette_query_.pop_back();
                        cmd_palette_sel_ = 0;
                        rebuild_palette_results();
                        InvalidateRect(hwnd_, nullptr, FALSE);
                    }
                } else if (ch >= 32 && ch < 127 && cmd_palette_query_.size() < 48) {
                    cmd_palette_query_.push_back(ch);
                    cmd_palette_sel_ = 0;
                    rebuild_palette_results();
                    InvalidateRect(hwnd_, nullptr, FALSE);
                }
                return 0;
            }
            if (info_modal_idx_ < 0 && confirm_modal_idx_ < 0 && prot_confirm_kind_ == 0 && !about_modal_open_ && !log_modal_open_ && !whats_new_modal_open_) {
                wchar_t ch = static_cast<wchar_t>(wp);
                if (ping_host_focused_) {
                    if (ch == L'\r') {
                        ping_host_focused_ = false;
                        std::wstring host = ping_host_input_;
                        if (!host.empty() && !busy_.load()) {
                            run_async(L"Pinging " + host + L"...", [this, host] {
                                engine_.run_ping_monitor(L"Custom", host);
                            });
                        }
                    } else if (ch == L'\b') {
                        if (!ping_host_input_.empty()) ping_host_input_.pop_back();
                    } else if (ch >= 33 && ch < 127 && ping_host_input_.size() < 48) {
                        ping_host_input_.push_back(ch);
                    }
                    InvalidateRect(hwnd_, nullptr, FALSE);
                } else if (repair_search_focused_) {
                    if (ch == L'\b') {
                        if (!repair_query_.empty()) repair_query_.pop_back();
                    } else if (ch >= 32 && ch < 127 && repair_query_.size() < 40) {
                        repair_query_.push_back(ch);
                    }
                    reset_scroll_immediate();
                    InvalidateRect(hwnd_, nullptr, FALSE);
                } else if (search_focused_) {
                    if (ch == L'\b') {
                        if (!search_query_.empty()) search_query_.pop_back();
                    } else if (ch >= 32 && ch < 127 && search_query_.size() < 40) {
                        search_query_.push_back(ch);
                    }
                    reset_scroll_immediate();
                    InvalidateRect(hwnd_, nullptr, FALSE);
                }
            }
            return 0;

        case WM_LBUTTONDOWN: {
            if (update_progress_.load() >= 0.0f) return 0;
            D2D1_POINT_2F p{to_dip(GET_X_LPARAM(lp)), to_dip(GET_Y_LPARAM(lp))};
            if ((info_modal_idx_ >= 0 || whats_new_modal_open_ || log_modal_open_) && modal_max_scroll_ > 1.0f && modal_sb_track_h_ > 0.0f) {
                D2D1_RECT_F grab{modal_sb_thumb_rc_.left - 8.0f, modal_sb_track_top_, modal_sb_thumb_rc_.right + 6.0f, modal_sb_track_top_ + modal_sb_track_h_};
                if (pt_in_rect(p, grab)) {
                    modal_sb_dragging_ = true;
                    modal_sb_active_ms_ = qpc_now_ms();
                    if (p.y >= modal_sb_thumb_rc_.top && p.y <= modal_sb_thumb_rc_.bottom) {
                        modal_sb_drag_offset_y_ = p.y - modal_sb_thumb_rc_.top;
                    } else {
                        modal_sb_drag_offset_y_ = modal_sb_thumb_h_ * 0.5f;
                        float ns = logic::compute_scroll_from_thumb_y(p.y, modal_sb_drag_offset_y_, modal_sb_track_top_, modal_sb_track_h_, modal_sb_thumb_h_, modal_max_scroll_);
                        modal_scroll_y_ = ns;
                        modal_target_scroll_y_ = ns;
                    }
                    SetCapture(hwnd_);
                    request_anim_frame();
                    InvalidateRect(hwnd_, nullptr, FALSE);
                    return 0;
                }
            } else if (info_modal_idx_ < 0 && confirm_modal_idx_ < 0 && prot_confirm_kind_ == 0 && !about_modal_open_ && !log_modal_open_ && !whats_new_modal_open_ && !cmd_palette_open_ &&
                       max_scroll_ > 1.0f && main_sb_track_h_ > 0.0f) {
                D2D1_RECT_F grab{main_sb_thumb_rc_.left - 10.0f, main_sb_track_top_, main_sb_thumb_rc_.right + 8.0f, main_sb_track_top_ + main_sb_track_h_};
                if (pt_in_rect(p, grab)) {
                    main_sb_dragging_ = true;
                    main_sb_active_ms_ = qpc_now_ms();
                    if (p.y >= main_sb_thumb_rc_.top && p.y <= main_sb_thumb_rc_.bottom) {
                        main_sb_drag_offset_y_ = p.y - main_sb_thumb_rc_.top;
                    } else {
                        main_sb_drag_offset_y_ = main_sb_thumb_h_ * 0.5f;
                        float ns = logic::compute_scroll_from_thumb_y(p.y, main_sb_drag_offset_y_, main_sb_track_top_, main_sb_track_h_, main_sb_thumb_h_, max_scroll_);
                        scroll_y_ = ns;
                        target_scroll_y_ = ns;
                    }
                    SetCapture(hwnd_);
                    request_anim_frame();
                    InvalidateRect(hwnd_, nullptr, FALSE);
                    return 0;
                }
            }
            pressed_hit_key_ = 0;
            for (auto it = hits_.rbegin(); it != hits_.rend(); ++it) {
                if (pt_in_rect(p, it->rect)) {
                    pressed_hit_key_ = make_hit_key(it->kind, it->param);
                    request_anim_frame();
                    break;
                }
            }
            return 0;
        }

        case WM_CAPTURECHANGED:
            main_sb_dragging_ = false;
            modal_sb_dragging_ = false;
            pressed_hit_key_ = 0;
            return 0;

        case WM_KILLFOCUS:
            pressed_hit_key_ = 0;
            tooltip_hit_key_ = 0;
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;

        case WM_DISPLAYCHANGE:
            if (!closing_.load() && !busy_.load()) {
                engine_.refresh_monitor_only();
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return 0;

        case WM_POWERBROADCAST:
            if (wp == PBT_APMPOWERSTATUSCHANGE && !closing_.load() && !busy_.load()) {
                engine_.refresh_live_metrics_fast();
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return TRUE;

        case WM_MOUSEMOVE:
            if (!tracking_mouse_) {
                TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, hwnd_, 0};
                TrackMouseEvent(&tme);
                tracking_mouse_ = true;
            }
            mouse_dip_ = {to_dip(GET_X_LPARAM(lp)), to_dip(GET_Y_LPARAM(lp))};
            if (main_sb_dragging_) {
                float ns = logic::compute_scroll_from_thumb_y(mouse_dip_.y, main_sb_drag_offset_y_, main_sb_track_top_, main_sb_track_h_, main_sb_thumb_h_, max_scroll_);
                scroll_y_ = ns;
                target_scroll_y_ = ns;
                main_sb_active_ms_ = qpc_now_ms();
                request_anim_frame();
                return 0;
            }
            if (modal_sb_dragging_) {
                float ns = logic::compute_scroll_from_thumb_y(mouse_dip_.y, modal_sb_drag_offset_y_, modal_sb_track_top_, modal_sb_track_h_, modal_sb_thumb_h_, modal_max_scroll_);
                modal_scroll_y_ = ns;
                modal_target_scroll_y_ = ns;
                modal_sb_active_ms_ = qpc_now_ms();
                request_anim_frame();
                return 0;
            }
            request_anim_frame();
            return 0;

        case WM_MOUSELEAVE:
            tracking_mouse_ = false;
            mouse_dip_ = {-1.0f, -1.0f};
            hovered_hit_key_ = 0;
            tooltip_hit_key_ = 0;
            pressed_hit_key_ = 0;
            hovered_card_idx_ = -1;
            request_anim_frame();
            return 0;

        case WM_MOUSEWHEEL: {
            if (update_progress_.load() >= 0.0f) return 0;
            int delta = GET_WHEEL_DELTA_WPARAM(wp);
            if (info_modal_idx_ >= 0 || whats_new_modal_open_ || log_modal_open_) {
                modal_target_scroll_y_ = logic::clamp_modal_scroll(modal_target_scroll_y_, static_cast<float>(delta) / 120.0f, 58.0f, modal_max_scroll_, 0.0f);
                modal_sb_active_ms_ = qpc_now_ms();
                request_anim_frame();
                return 0;
            }
            if (cmd_palette_open_) {
                if (!cmd_palette_results_.empty()) {
                    int n = static_cast<int>(cmd_palette_results_.size());
                    cmd_palette_sel_ = (cmd_palette_sel_ + (delta < 0 ? 1 : -1) + n) % n;
                    InvalidateRect(hwnd_, nullptr, FALSE);
                }
                return 0;
            }
            if (confirm_modal_idx_ >= 0 || prot_confirm_kind_ != 0 || about_modal_open_) return 0;
            target_scroll_y_ = logic::clamp_scroll(target_scroll_y_, static_cast<float>(delta) / 120.0f, 80.0f, max_scroll_);
            main_sb_active_ms_ = qpc_now_ms();
            request_anim_frame();
            return 0;
        }

        case WM_LBUTTONUP: {
            const uint64_t down_key = pressed_hit_key_;
            pressed_hit_key_ = 0;
            if (main_sb_dragging_ || modal_sb_dragging_) {
                main_sb_dragging_ = false;
                modal_sb_dragging_ = false;
                ReleaseCapture();
                request_anim_frame();
                InvalidateRect(hwnd_, nullptr, FALSE);
                return 0;
            }
            if (update_progress_.load() >= 0.0f) return 0;
            D2D1_POINT_2F p{to_dip(GET_X_LPARAM(lp)), to_dip(GET_Y_LPARAM(lp))};
            if (cmd_palette_open_) {
                for (auto it = hits_.rbegin(); it != hits_.rend(); ++it) {
                    const auto& h = *it;
                    if (!pt_in_rect(p, h.rect)) continue;
                    if (down_key != 0 && down_key != make_hit_key(h.kind, h.param)) break;
                    if (h.kind == 86) { execute_palette_entry(h.param); return 0; }
                    if (h.kind == 87) { close_command_palette(); return 0; }
                }
                if (down_key == 0 && !pt_in_rect(p, modal_rect_)) {
                    close_command_palette();
                }
                return 0;
            }
            if (info_modal_idx_ >= 0 || confirm_modal_idx_ >= 0 || prot_confirm_kind_ != 0 || about_modal_open_ || log_modal_open_ || whats_new_modal_open_) {
                for (auto it = hits_.rbegin(); it != hits_.rend(); ++it) {
                    const auto& h = *it;
                    if (!pt_in_rect(p, h.rect)) continue;
                    if (down_key != make_hit_key(h.kind, h.param)) break;
                    if (h.kind == 12) {
                        info_modal_idx_ = -1;
                        confirm_modal_idx_ = -1;
                        prot_confirm_kind_ = 0;
                        prot_confirm_idx_ = -1;
                        about_modal_open_ = false;
                        log_modal_open_ = false;
                        whats_new_modal_open_ = false;
                        InvalidateRect(hwnd_, nullptr, FALSE);
                        return 0;
                    }
                    if (h.kind == 13 && !busy_.load()) {
                        int idx = confirm_modal_idx_;
                        confirm_modal_idx_ = -1;
                        prot_confirm_kind_ = 0;
                        prot_confirm_idx_ = -1;
                        InvalidateRect(hwnd_, nullptr, FALSE);
                        run_async(L"Creating restore point & applying advanced tweak...", [this, idx] {
                            engine_.create_snapshot();
                            auto r = engine_.apply_one(static_cast<size_t>(idx));
                            if (r.ok && r.reboot_needed) reboot_banner_visible_.store(true);
                        }, true, idx);
                        return 0;
                    }
                    if (h.kind == 14 && !busy_.load()) {
                        int idx = confirm_modal_idx_;
                        confirm_modal_idx_ = -1;
                        prot_confirm_kind_ = 0;
                        prot_confirm_idx_ = -1;
                        InvalidateRect(hwnd_, nullptr, FALSE);
                        run_async(L"Applying advanced tweak...", [this, idx] {
                            auto r = engine_.apply_one(static_cast<size_t>(idx));
                            if (r.ok && r.reboot_needed) reboot_banner_visible_.store(true);
                        }, true, idx);
                        return 0;
                    }
                    if (h.kind == 37 && !busy_.load() && info_modal_idx_ >= 0) {
                        int idx = info_modal_idx_;
                        info_modal_idx_ = -1;
                        modal_scroll_y_ = 0.0f; modal_target_scroll_y_ = 0.0f;
                        auto views = engine_.snapshot_views();
                        if (static_cast<size_t>(idx) < views.size() && views[static_cast<size_t>(idx)].is_optional) {
                            confirm_modal_idx_ = idx; modal_anim_ = 0.0f; request_anim_frame();
                            InvalidateRect(hwnd_, nullptr, FALSE);
                            return 0;
                        }
                        InvalidateRect(hwnd_, nullptr, FALSE);
                        run_async(L"Applying tweak...", [this, idx] {
                            auto r = engine_.apply_one(static_cast<size_t>(idx));
                            if (r.ok && r.reboot_needed) reboot_banner_visible_.store(true);
                        }, true, idx);
                        return 0;
                    }
                    if (h.kind == 38 && !busy_.load() && info_modal_idx_ >= 0) {
                        int idx = info_modal_idx_;
                        info_modal_idx_ = -1;
                        modal_scroll_y_ = 0.0f; modal_target_scroll_y_ = 0.0f;
                        InvalidateRect(hwnd_, nullptr, FALSE);
                        run_async(L"Reverting tweak...", [this, idx] {
                            auto r = engine_.revert_one(static_cast<size_t>(idx));
                            if (r.ok && r.reboot_needed) reboot_banner_visible_.store(true);
                        }, true, idx);
                        return 0;
                    }
                    if (h.kind == 93 && log_modal_open_) {
                        auto lines = engine_.log_lines();
                        std::wstring joined;
                        for (const auto& ln : lines) {
                            joined += ln;
                            joined += L"\r\n";
                        }
                        if (joined.empty()) joined = L"No actions logged yet in this session.";
                        if (copy_wide_text_to_clipboard(hwnd_, joined)) {
                            show_toast(L"Copied " + std::to_wstring(lines.size()) + L" session log line(s) to clipboard", 1);
                        }
                        return 0;
                    }
                    if (h.kind == 94 && log_modal_open_) {
                        std::wstring lp_path = engine_.log_file_path();
                        if (!lp_path.empty()) {
                            ShellExecuteW(nullptr, L"open", L"notepad.exe", (L"\"" + lp_path + L"\"").c_str(), nullptr, SW_SHOWNORMAL);
                        }
                        return 0;
                    }
                    if (h.kind == 99 && !busy_.load() && prot_confirm_kind_ != 0) {
                        int pkind = prot_confirm_kind_;
                        int pidx = prot_confirm_idx_;
                        prot_confirm_kind_ = 0;
                        prot_confirm_idx_ = -1;
                        InvalidateRect(hwnd_, nullptr, FALSE);
                        if (pkind == 1) {
                            run_async(L"Disabling protected startup item...", [this, pidx] {
                                engine_.toggle_startup(static_cast<size_t>(pidx), false);
                            }, true);
                        } else if (pkind == 2) {
                            run_async(L"Removing protected AppX package...", [this, pidx] {
                                engine_.remove_appx_item(static_cast<size_t>(pidx));
                            }, true);
                        }
                        return 0;
                    }
                }
                if (down_key == 0 && !pt_in_rect(p, modal_rect_)) {
                    info_modal_idx_ = -1;
                    confirm_modal_idx_ = -1;
                    prot_confirm_kind_ = 0;
                    prot_confirm_idx_ = -1;
                    about_modal_open_ = false;
                    log_modal_open_ = false;
                    whats_new_modal_open_ = false;
                    InvalidateRect(hwnd_, nullptr, FALSE);
                }
                return 0;
            }

            search_focused_ = false;
            ping_host_focused_ = false;
            repair_search_focused_ = false;
            for (auto it = hits_.rbegin(); it != hits_.rend(); ++it) {
                const auto& h = *it;
                if (!pt_in_rect(p, h.rect)) continue;
                if (down_key != make_hit_key(h.kind, h.param)) {
                    InvalidateRect(hwnd_, nullptr, FALSE);
                    return 0;
                }
                if (h.kind == 23) { search_focused_ = true; InvalidateRect(hwnd_, nullptr, FALSE); return 0; }
                if (h.kind == 24) { search_query_.clear(); filter_mode_ = 0; reset_scroll_immediate(); InvalidateRect(hwnd_, nullptr, FALSE); return 0; }
                if (h.kind == 22) { filter_mode_ = h.param; reset_scroll_immediate(); InvalidateRect(hwnd_, nullptr, FALSE); return 0; }
                if (h.kind == 7)  { ShowWindow(hwnd_, SW_MINIMIZE); return 0; }
                if (h.kind == 73) { ShowWindow(hwnd_, IsZoomed(hwnd_) ? SW_RESTORE : SW_MAXIMIZE); return 0; }
                if (h.kind == 8)  { DestroyWindow(hwnd_); return 0; }
                if (h.kind == 11) { about_modal_open_ = true; modal_anim_ = 0.0f; request_anim_frame(); InvalidateRect(hwnd_, nullptr, FALSE); return 0; }
                if (h.kind == 35) { log_modal_open_ = true; modal_anim_ = 0.0f; modal_scroll_y_ = 0.0f; modal_target_scroll_y_ = 0.0f; modal_max_scroll_ = 0.0f; request_anim_frame(); InvalidateRect(hwnd_, nullptr, FALSE); return 0; }
                if (h.kind == 36) { whats_new_modal_open_ = true; modal_anim_ = 0.0f; modal_scroll_y_ = 0.0f; modal_target_scroll_y_ = 0.0f; modal_max_scroll_ = 0.0f; request_anim_frame(); InvalidateRect(hwnd_, nullptr, FALSE); return 0; }
                if (h.kind == 92) { open_custom_av_list_in_notepad(); show_toast(L"Opened custom_av_names.txt in Notepad", 1); return 0; }
                if (h.kind == 9)  { info_modal_idx_ = h.param; modal_anim_ = 0.0f; request_anim_frame(); modal_scroll_y_ = 0.0f; modal_target_scroll_y_ = 0.0f; modal_max_scroll_ = 0.0f; InvalidateRect(hwnd_, nullptr, FALSE); return 0; }
                if (h.kind == 34) { reboot_banner_visible_.store(false); InvalidateRect(hwnd_, nullptr, FALSE); return 0; }
                if (h.kind == 33) { restart_pc_now(); return 0; }
                if (h.kind == 45) { toast_text_.clear(); request_anim_frame(); InvalidateRect(hwnd_, nullptr, FALSE); return 0; }
                if (h.kind == 77) { engine_.clear_opt_comparison(); InvalidateRect(hwnd_, nullptr, FALSE); return 0; }
                if (h.kind == 82) {
                    expanded_tweak_idx_ = (expanded_tweak_idx_ == h.param) ? -1 : h.param;
                    request_anim_frame();
                    InvalidateRect(hwnd_, nullptr, FALSE);
                    return 0;
                }
                if (h.kind == 83) {
                    mica_backdrop_ = !mica_backdrop_;
                    apply_mica_backdrop();
                    save_ui_settings();
                    spawn_click_pulse(h.rect, mica_backdrop_ ? theme::kGreen : theme::kSubtleText);
                    show_toast(mica_backdrop_
                                   ? L"Windows 11 Mica backdrop enabled (falls back cleanly on Windows 10)"
                                   : L"Mica backdrop disabled (solid Dark Slate)",
                               mica_backdrop_ ? 1 : 0);
                    InvalidateRect(hwnd_, nullptr, FALSE);
                    return 0;
                }
                if (h.kind == 84) {
                    reduced_motion_ = !reduced_motion_;
                    reduced_motion_user_set_ = true;
                    save_ui_settings();
                    show_toast(reduced_motion_
                                   ? L"Reduced Motion enabled (instant UI transitions)"
                                   : L"Reduced Motion disabled (smooth spring animations)",
                               reduced_motion_ ? 0 : 1);
                    request_anim_frame();
                    InvalidateRect(hwnd_, nullptr, FALSE);
                    return 0;
                }
                if (h.kind == 85) {
                    open_command_palette();
                    return 0;
                }
                if (h.kind == 1)  { switch_main_nav(h.param); return 0; }
                if (h.kind == 48) { switch_main_nav(kNavProfiles); return 0; }
                if (h.kind == 39) { switch_sub_tab(h.param); return 0; }
                if (h.kind == 55) {
                    accent_preset_ = std::clamp(h.param, 0, 3);
                    spawn_click_pulse(h.rect, theme::kGreen);
                    theme::apply_accent_preset(accent_preset_);
                    save_ui_settings();
                    show_toast(std::wstring(L"Accent color set to ") + theme::accent_preset_name(accent_preset_), 1);
                    InvalidateRect(hwnd_, nullptr, FALSE);
                    return 0;
                }
                if (h.kind == 59) { ping_host_focused_ = true; InvalidateRect(hwnd_, nullptr, FALSE); return 0; }
                if (h.kind == 65) {
                    auto_reapply_on_launch_ = !auto_reapply_on_launch_;
                    save_ui_settings();
                    show_toast(auto_reapply_on_launch_
                                   ? L"Auto-Reapply on Launch enabled (re-applies drifted tweaks on startup)"
                                   : L"Auto-Reapply on Launch disabled",
                               auto_reapply_on_launch_ ? 1 : 0);
                    InvalidateRect(hwnd_, nullptr, FALSE);
                    return 0;
                }
                if (h.kind == 66) {
                    bool next_adv = (h.param == 0) ? false : (h.param == 1 ? true : !advanced_mode_);
                    if (next_adv == advanced_mode_) return 0;
                    advanced_mode_ = next_adv;
                    if (!advanced_mode_) {
                        if (selected_nav_ == kNavPerf || selected_nav_ == kNavDebloat) {
                            selected_nav_ = kNavHome;
                        } else if (selected_nav_ == kNavTools) {
                            tools_sub_ = 3;
                        }
                        search_query_.clear();
                        filter_mode_ = 0;
                    }
                    view_transition_t_ = 0.0f;
                    reset_scroll_immediate();
                    save_ui_settings();
                    spawn_click_pulse(h.rect, advanced_mode_ ? theme::kAmber : theme::kGreen);
                    show_toast(advanced_mode_
                                   ? L"Advanced Mode: full sidebar & all 70 modules unlocked"
                                   : L"Simple Mode: clean 1-click dashboard active",
                               advanced_mode_ ? 2 : 1);
                    request_anim_frame();
                    InvalidateRect(hwnd_, nullptr, FALSE);
                    return 0;
                }
                if (h.kind == 68) {
                    switch_main_nav(kNavTools);
                    switch_sub_tab(3);
                    return 0;
                }
                if (h.kind == 69) {
                    switch_main_nav(kNavTools);
                    switch_sub_tab(4);
                    return 0;
                }
                if (h.kind == 70) {
                    repair_filter_ = std::clamp(h.param, 0, 4);
                    reset_scroll_immediate();
                    request_anim_frame();
                    InvalidateRect(hwnd_, nullptr, FALSE);
                    return 0;
                }
                if (h.kind == 71) {
                    repair_search_focused_ = true;
                    InvalidateRect(hwnd_, nullptr, FALSE);
                    return 0;
                }
                if (h.kind == 72) {
                    repair_query_.clear();
                    repair_filter_ = 0;
                    reset_scroll_immediate();
                    InvalidateRect(hwnd_, nullptr, FALSE);
                    return 0;
                }
                if (busy_.load()) return 0;

                if (h.kind == 2) {
                    spawn_click_pulse(h.rect, theme::kGreen);
                    int idx = h.param;
                    auto views = engine_.snapshot_views();
                    if (idx >= 0 && static_cast<size_t>(idx) < views.size() && views[static_cast<size_t>(idx)].is_optional) {
                        confirm_modal_idx_ = idx; modal_anim_ = 0.0f; request_anim_frame();
                        InvalidateRect(hwnd_, nullptr, FALSE);
                        return 0;
                    }
                    run_async(L"Applying tweak...", [this, idx] {
                        auto r = engine_.apply_one(static_cast<size_t>(idx));
                        if (r.ok && r.reboot_needed) reboot_banner_visible_.store(true);
                    }, true, idx);
                } else if (h.kind == 3) {
                    spawn_click_pulse(h.rect, theme::kSubtleText);
                    int idx = h.param;
                    run_async(L"Reverting tweak...", [this, idx] {
                        auto r = engine_.revert_one(static_cast<size_t>(idx));
                        if (r.ok && r.reboot_needed) reboot_banner_visible_.store(true);
                    }, true, idx);
                } else if (h.kind == 4) {
                    run_async(L"Creating restore point & snapshot...", [this] { engine_.create_snapshot(); });
                } else if (h.kind == 67) {
                    spawn_click_pulse(h.rect, theme::kGreen);
                    batch_progress_.store(0.02f);
                    { std::lock_guard lock(ui_mtx_); batch_step_label_ = L"Creating restore point..."; }
                    run_async(L"Applying 1-Click Safe Optimization...", [this] {
                        auto r = engine_.apply_balanced_preset([this](size_t cur, size_t tot, const std::wstring& step) {
                            batch_progress_.store(tot > 0 ? static_cast<float>(cur) / static_cast<float>(tot) : 1.0f);
                            { std::lock_guard lock(ui_mtx_); batch_step_label_ = logic::format_batch_progress_label(cur, tot, step); }
                            if (!closing_.load() && hwnd_) PostMessageW(hwnd_, WM_APP_REFRESH, 0, 0);
                        });
                        batch_progress_.store(-1.0f);
                        if (r.ok && r.reboot_needed) reboot_banner_visible_.store(true);
                    }, true, -1, -1, true);
                } else if (h.kind == 74) {
                    spawn_click_pulse(h.rect, theme::kGreen);
                    run_async(L"Applying safe Game Boost optimizations...", [this] {
                        auto r = engine_.apply_safe_game_boost();
                        if (r.ok && r.reboot_needed) reboot_banner_visible_.store(true);
                    }, true, -1, -1, true);
                } else if (h.kind == 75) {
                    spawn_click_pulse(h.rect, theme::kGreen);
                    run_async(L"Applying safe Lag Reduction (TCP & DNS)...", [this] {
                        auto r = engine_.apply_safe_lag_reduction();
                        if (r.ok && r.reboot_needed) reboot_banner_visible_.store(true);
                    }, true, -1, -1, true);
                } else if (h.kind == 5) {
                    spawn_click_pulse(h.rect, theme::kGreen);
                    batch_progress_.store(0.02f);
                    { std::lock_guard lock(ui_mtx_); batch_step_label_ = L"Creating restore point..."; }
                    run_async(L"Applying Vanguard-Safe Gaming preset...", [this] {
                        auto r = engine_.apply_all([this](size_t cur, size_t tot, const std::wstring& step) {
                            batch_progress_.store(tot > 0 ? static_cast<float>(cur) / static_cast<float>(tot) : 1.0f);
                            { std::lock_guard lock(ui_mtx_); batch_step_label_ = logic::format_batch_progress_label(cur, tot, step); }
                            if (!closing_.load() && hwnd_) PostMessageW(hwnd_, WM_APP_REFRESH, 0, 0);
                        });
                        batch_progress_.store(-1.0f);
                        if (r.ok && r.reboot_needed) reboot_banner_visible_.store(true);
                    }, true, -1, -1, true);
                } else if (h.kind == 6) {
                    run_async(L"Reverting all tweaks from snapshot...", [this] {
                        auto r = engine_.revert_all();
                        if (r.ok && r.reboot_needed) reboot_banner_visible_.store(true);
                    });
                } else if (h.kind == 40) {
                    spawn_click_pulse(h.rect, theme::kGreen);
                    Category cat = static_cast<Category>(h.param);
                    run_async(std::wstring(L"Applying ") + category_label(cat) + L"...", [this, cat] {
                        auto r = engine_.apply_category(cat);
                        if (r.ok && r.reboot_needed) reboot_banner_visible_.store(true);
                    }, true, -1, -1, true);
                } else if (h.kind == 41) {
                    Category cat = static_cast<Category>(h.param);
                    run_async(std::wstring(L"Reverting ") + category_label(cat) + L"...", [this, cat] {
                        auto r = engine_.revert_category(cat);
                        if (r.ok && r.reboot_needed) reboot_banner_visible_.store(true);
                    });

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
                    auto st_items = engine_.snapshot_startup();
                    if (idx >= 0 && static_cast<size_t>(idx) < st_items.size() && st_items[static_cast<size_t>(idx)].is_protected) {
                        prot_confirm_kind_ = 1;
                        prot_confirm_idx_ = idx;
                        prot_confirm_name_ = st_items[static_cast<size_t>(idx)].name;
                        prot_confirm_detail_ = st_items[static_cast<size_t>(idx)].detail;
                        modal_anim_ = 0.0f;
                        request_anim_frame();
                        InvalidateRect(hwnd_, nullptr, FALSE);
                    } else {
                        run_async(L"Disabling startup item...", [this, idx] { engine_.toggle_startup(static_cast<size_t>(idx), false); });
                    }
                } else if (h.kind == 16) {
                    int idx = h.param;
                    run_async(L"Enabling startup item...", [this, idx] { engine_.toggle_startup(static_cast<size_t>(idx), true); });
                } else if (h.kind == 17) {
                    run_async(L"Disabling all safe startup items...", [this] { engine_.set_all_safe_startup(false); });
                } else if (h.kind == 18) {
                    run_async(L"Re-enabling all safe startup items...", [this] { engine_.set_all_safe_startup(true); });
                } else if (h.kind == 19) {
                    run_async(L"Scanning startup apps & services...", [this] { engine_.scan_startup(); });

                } else if (h.kind == 25) {
                    int idx = h.param;
                    auto ap_items = engine_.snapshot_appx();
                    if (idx >= 0 && static_cast<size_t>(idx) < ap_items.size() && ap_items[static_cast<size_t>(idx)].is_protected) {
                        prot_confirm_kind_ = 2;
                        prot_confirm_idx_ = idx;
                        prot_confirm_name_ = ap_items[static_cast<size_t>(idx)].name;
                        prot_confirm_detail_ = ap_items[static_cast<size_t>(idx)].full_name;
                        modal_anim_ = 0.0f;
                        request_anim_frame();
                        InvalidateRect(hwnd_, nullptr, FALSE);
                    } else {
                        run_async(L"Removing AppX package...", [this, idx] { engine_.remove_appx_item(static_cast<size_t>(idx)); });
                    }
                } else if (h.kind == 26) {
                    run_async(L"Scanning installed AppX packages...", [this] { engine_.scan_appx(); });
                } else if (h.kind == 27) {
                    int idx = h.param;
                    run_async(L"Disabling scheduled task...", [this, idx] { engine_.toggle_task(static_cast<size_t>(idx), false); });
                } else if (h.kind == 28) {
                    int idx = h.param;
                    run_async(L"Enabling scheduled task...", [this, idx] { engine_.toggle_task(static_cast<size_t>(idx), true); });
                } else if (h.kind == 29) {
                    run_async(L"Scanning scheduled tasks...", [this] { engine_.scan_tasks(); });
                } else if (h.kind == 43) {
                    spawn_click_pulse(h.rect, theme::kAmber);
                    int idx = h.param;
                    run_async(L"Running troubleshooter repair...", [this, idx] {
                        auto r = engine_.run_troubleshooter(static_cast<size_t>(idx));
                        last_repair_ok_.store(r.ok);
                        if (r.ok && r.reboot_needed) reboot_banner_visible_.store(true);
                    }, true, -1, idx, false);
                } else if (h.kind == 44) {
                    engine_.open_windows_restore_ui();
                    InvalidateRect(hwnd_, nullptr, FALSE);
                } else if (h.kind == 46) {
                    spawn_click_pulse(h.rect, theme::kGreen);
                    run_async(L"Re-applying drifted tweaks...", [this] {
                        auto r = engine_.reapply_drifted();
                        if (r.ok && r.reboot_needed) reboot_banner_visible_.store(true);
                    }, true, -1, -1, true);
                } else if (h.kind == 47) {
                    run_async(L"Refreshing live system health...", [this] {
                        engine_.refresh_health();
                    }, false, -1);

                } else if (h.kind == 57) {
                    spawn_click_pulse(h.rect, theme::kGreen);
                    run_async(L"Cleaning GPU shader caches & crash dumps...", [this] {
                        engine_.run_shader_cache_clean();
                    });
                } else if (h.kind == 58) {
                    int idx = std::clamp(h.param, 0, 3);
                    std::wstring lbl = kPingPresets[idx].label;
                    std::wstring host = kPingPresets[idx].host;
                    ping_host_input_ = host;
                    run_async(L"Pinging " + lbl + L" (" + host + L")...", [this, lbl, host] {
                        engine_.run_ping_monitor(lbl, host);
                    });

                } else if (h.kind == 60) {
                    std::wstring host = ping_host_input_;
                    if (host.empty()) {
                        show_toast(L"Enter an IP address or hostname to ping", 2);
                    } else {
                        run_async(L"Pinging " + host + L"...", [this, host] {
                            engine_.run_ping_monitor(L"Custom", host);
                        });
                    }
                } else if (h.kind == 61) {
                    run_async(L"Scanning top background processes...", [this] {
                        engine_.scan_top_processes();
                    }, false, -1);
                } else if (h.kind == 62) {
                    int idx = h.param;
                    run_async(L"Lowering background process priority...", [this, idx] {
                        engine_.lower_process_priority(static_cast<size_t>(idx));
                    });
                } else if (h.kind == 63) {
                    int idx = h.param;
                    run_async(L"Ending background process...", [this, idx] {
                        engine_.kill_background_process(static_cast<size_t>(idx));
                    });
                } else if (h.kind == 64) {
                    bool next_state = !engine_.auto_reapply_logon_enabled();
                    run_async(next_state ? L"Enabling Auto-Reapply logon task..." : L"Removing Auto-Reapply logon task...",
                              [this, next_state] {
                                  engine_.set_auto_reapply_logon(next_state);
                              });
                } else if (h.kind == 76) {
                    spawn_click_pulse(h.rect, theme::kGreen);
                    run_async(L"Switching monitor to max refresh rate...", [this] {
                        engine_.apply_max_refresh_rate();
                    });
                } else if (h.kind == 78) {
                    bool next_state = !engine_.weekly_cleanup_enabled();
                    run_async(next_state ? L"Enabling weekly cache cleanup task..." : L"Removing weekly cache cleanup task...",
                              [this, next_state] {
                                  engine_.set_weekly_cleanup(next_state);
                              });
                } else if (h.kind == 79) {
                    run_async(L"Scanning Steam, Epic, Riot, GOG & Xbox games...", [this] {
                        engine_.scan_installed_games();
                    });
                } else if (h.kind == 80) {
                    int idx = h.param;
                    auto gs = engine_.snapshot_games();
                    if (idx >= 0 && static_cast<size_t>(idx) < gs.size()) {
                        bool next_en = !gs[static_cast<size_t>(idx)].high_perf_gpu;
                        run_async(L"Updating Windows GPU preference...", [this, idx, next_en] {
                            engine_.toggle_game_high_perf_gpu(static_cast<size_t>(idx), next_en);
                        });
                    }
                } else if (h.kind == 81) {
                    int idx = h.param;
                    auto gs = engine_.snapshot_games();
                    if (idx >= 0 && static_cast<size_t>(idx) < gs.size()) {
                        bool next_en = !gs[static_cast<size_t>(idx)].high_cpu_prio;
                        run_async(L"Updating IFEO CPU priority...", [this, idx, next_en] {
                            engine_.toggle_game_high_cpu_prio(static_cast<size_t>(idx), next_en);
                        });
                    }
                } else if (h.kind == 88) {
                    wchar_t buf[MAX_PATH]{};
                    OPENFILENAMEW ofn{};
                    ofn.lStructSize = sizeof(ofn);
                    ofn.hwndOwner = hwnd_;
                    ofn.lpstrFilter = L"Game Executables (*.exe)\0*.exe\0All Files (*.*)\0*.*\0";
                    ofn.lpstrFile = buf;
                    ofn.nMaxFile = MAX_PATH;
                    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
                    if (GetOpenFileNameW(&ofn)) {
                        std::wstring path(buf);
                        run_async(L"Adding custom game executable...", [this, path] {
                            engine_.add_custom_game(path);
                        });
                    }
                } else if (h.kind == 89) {
                    int idx = h.param;
                    auto gs = engine_.snapshot_games();
                    if (idx >= 0 && static_cast<size_t>(idx) < gs.size()) {
                        bool next_en = !gs[static_cast<size_t>(idx)].disable_fso;
                        run_async(L"Updating Fullscreen Optimizations flag...", [this, idx, next_en] {
                            engine_.toggle_game_disable_fso(static_cast<size_t>(idx), next_en);
                        });
                    }
                } else if (h.kind == 90) {
                    wchar_t buf[MAX_PATH] = L"FuckWindowsBai-Profile.json";
                    OPENFILENAMEW ofn{};
                    ofn.lStructSize = sizeof(ofn);
                    ofn.hwndOwner = hwnd_;
                    ofn.lpstrFilter = L"JSON Profile (*.json)\0*.json\0All Files (*.*)\0*.*\0";
                    ofn.lpstrFile = buf;
                    ofn.nMaxFile = MAX_PATH;
                    ofn.lpstrDefExt = L"json";
                    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
                    if (GetSaveFileNameW(&ofn)) {
                        std::wstring path(buf);
                        run_async(L"Exporting tweak profile...", [this, path] {
                            engine_.export_profile_to_file(path);
                        });
                    }
                } else if (h.kind == 91) {
                    wchar_t buf[MAX_PATH]{};
                    OPENFILENAMEW ofn{};
                    ofn.lStructSize = sizeof(ofn);
                    ofn.hwndOwner = hwnd_;
                    ofn.lpstrFilter = L"JSON Profile (*.json)\0*.json\0All Files (*.*)\0*.*\0";
                    ofn.lpstrFile = buf;
                    ofn.nMaxFile = MAX_PATH;
                    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
                    if (GetOpenFileNameW(&ofn)) {
                        std::wstring path(buf);
                        run_async(L"Importing tweak profile...", [this, path] {
                            auto r = engine_.import_profile_from_file(path);
                            if (r.ok && r.reboot_needed) reboot_banner_visible_.store(true);
                        }, true);
                    }
                } else if (h.kind == 95) {
                    run_async(L"Throttling background hogs (EcoQoS)...", [this] {
                        engine_.throttle_background_hogs();
                    }, true);
                } else if (h.kind == 96) {
                    run_async(L"Restoring background process priorities...", [this] {
                        engine_.restore_background_hogs();
                    }, true);
                } else if (h.kind == 97) {
                    int idx = h.param;
                    run_async(L"Boosting Standby RAM, DNS & EcoQoS for game...", [this, idx] {
                        engine_.boost_game(static_cast<size_t>(idx));
                    }, true);
                } else if (h.kind == 98) {
                    int idx = h.param;
                    auto gs = engine_.snapshot_games();
                    if (idx >= 0 && static_cast<size_t>(idx) < gs.size()) {
                        bool next_en = !gs[static_cast<size_t>(idx)].defender_excluded;
                        run_async(L"Updating Windows Defender folder exclusion...", [this, idx, next_en] {
                            engine_.toggle_game_defender_excl(static_cast<size_t>(idx), next_en);
                        }, true);
                    }
                }
                return 0;
            }
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }

        case WM_TIMER:
            if (wp == kHealthTimerId) {
                const bool any_modal_now = (info_modal_idx_ >= 0 || confirm_modal_idx_ >= 0 || prot_confirm_kind_ != 0 ||
                                            about_modal_open_ || log_modal_open_ || whats_new_modal_open_ || cmd_palette_open_);
                const bool metrics_visible = (advanced_mode_ || selected_nav_ == kNavTools || selected_nav_ == kNavProfiles);
                if (!closing_.load() && !busy_.load() && !anim_running_ &&
                    !main_sb_dragging_ && !modal_sb_dragging_ && !any_modal_now &&
                    metrics_visible && update_progress_.load() < 0.0f &&
                    hwnd_ && IsWindowVisible(hwnd_) && !IsIconic(hwnd_)) {
                    engine_.refresh_live_metrics_fast();
                    InvalidateRect(hwnd_, nullptr, FALSE);
                }
            }
            return 0;

        case WM_APP_REFRESH:
            cached_tweak_on_ = engine_.snapshot_tweak_applied_flags();
            if (wp == 1) {
                if (pending_flash_idx_ >= 0) {
                    flash_tweak_idx_ = pending_flash_idx_;
                    flash_start_ms_ = qpc_now_ms();
                    pending_flash_idx_ = -1;
                }
                if (pending_repair_flash_idx_ >= 0) {
                    flash_repair_idx_ = pending_repair_flash_idx_;
                    repair_flash_start_ms_ = qpc_now_ms();
                    if (last_repair_ok_.load()) {
                        completed_repairs_.insert(flash_repair_idx_);
                    }
                    pending_repair_flash_idx_ = -1;
                }
                if (pending_batch_flash_.exchange(false)) {
                    batch_flash_start_ms_ = qpc_now_ms();
                }
                if (pending_toast_on_done_.exchange(false)) {
                    std::wstring toast_msg = engine_.last_log();
                    show_toast(toast_msg, logic::classify_toast_kind(toast_msg));
                }
            }
            request_anim_frame();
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
            capture_window_geometry();
            save_ui_settings();
            closing_.store(true);
            anim_running_ = false;
            KillTimer(hwnd_, kHealthTimerId);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd_, msg, wp, lp);
}

} // namespace maxopt
