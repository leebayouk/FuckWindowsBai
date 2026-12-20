cmake_minimum_required(VERSION 3.22)
project(FuckWindowsBai VERSION 3.9.2 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(FuckWindowsBai WIN32
    app.manifest
    assets/app.rc
    src/main.cpp
    src/core/privilege.cpp
    src/core/service_util.cpp
    src/core/snapshot.cpp
    src/core/updater.cpp
    src/core/startup_manager.cpp
    src/core/appx_browser.cpp
    src/core/task_manager.cpp
    src/core/troubleshooter.cpp
    src/core/action_log.cpp
    src/core/sys_info.cpp
    src/core/live_inspector.cpp
    src/core/game_scanner.cpp
    src/core/engine.cpp
    src/tweaks/power_tweak.cpp
    src/tweaks/cpu_deep_tweak.cpp
    src/tweaks/msi_tweak.cpp
    src/tweaks/affinity_tweak.cpp
    src/tweaks/mmcss_tweak.cpp
    src/tweaks/nic_tweak.cpp
    src/tweaks/tcp_qos_tweak.cpp
    src/tweaks/dns_rsc_tweak.cpp
    src/tweaks/net_advanced_tweak.cpp
    src/tweaks/net_deep_tweak.cpp
    src/tweaks/dns_bench_tweak.cpp
    src/tweaks/net_reset_tweak.cpp
    src/tweaks/gpu_input_tweak.cpp
    src/tweaks/gpu_vendor_tweak.cpp
    src/tweaks/responsiveness_tweak.cpp
    src/tweaks/audio_tweak.cpp
    src/tweaks/usb_audio_tweak.cpp
    src/tweaks/bcd_tweak.cpp
    src/tweaks/cpu_mitigation_tweak.cpp
    src/tweaks/service_tweak.cpp
    src/tweaks/process_strip_tweak.cpp
    src/tweaks/task_tweak.cpp
    src/tweaks/wer_etw_tweak.cpp
    src/tweaks/defender_tweak.cpp
    src/tweaks/update_tweak.cpp
    src/tweaks/shell_tweak.cpp
    src/tweaks/visual_edge_tweak.cpp
    src/tweaks/visual_perf_tweak.cpp
    src/tweaks/explorer_tweak.cpp
    src/tweaks/privacy_ads_tweak.cpp
    src/tweaks/appx_tweak.cpp
    src/tweaks/store_remove_tweak.cpp
    src/tweaks/av_bloat_tweak.cpp
    src/tweaks/daily_apps_tweak.cpp
    src/tweaks/svchost_tweak.cpp
    src/tweaks/memory_tweak.cpp
    src/tweaks/mem_comp_tweak.cpp
    src/tweaks/storage_tweak.cpp
    src/tweaks/storage_io_tweak.cpp
    src/tweaks/cleanup_tweak.cpp
    src/tweaks/kernel_io_tweak.cpp
    src/tweaks/ifeo_timer_tweak.cpp
    src/tweaks/modern_gaming_tweak.cpp
    src/ui/window_core.cpp
    src/ui/window_render.cpp
    src/ui/window_modals.cpp
)

target_include_directories(FuckWindowsBai PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

target_compile_definitions(FuckWindowsBai PRIVATE
    UNICODE
    _UNICODE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
)

if (MSVC)
    target_compile_options(FuckWindowsBai PRIVATE
        /W4 /permissive- /Zc:__cplusplus /utf-8
        $<$<CONFIG:Release>:/O2 /Oi /Ot /GL>
    )
    target_link_options(FuckWindowsBai PRIVATE
        /MANIFESTUAC:NO
        $<$<CONFIG:Release>:/LTCG /OPT:REF /OPT:ICF>
    )
endif()

target_link_libraries(FuckWindowsBai PRIVATE
    d2d1
    d3d11
    dxgi
    windowscodecs
    dwrite
    dwmapi
    powrprof
    setupapi
    taskschd
    winhttp
    bcrypt
    advapi32
    ole32
    oleaut32
    iphlpapi
    ws2_32
    shell32
    comdlg32
    user32
    gdi32
)

enable_testing()
add_executable(FuckWindowsBaiTests tests/unit_tests.cpp)
target_include_directories(FuckWindowsBaiTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
if (MSVC)
    target_compile_options(FuckWindowsBaiTests PRIVATE /W4 /permissive- /Zc:__cplusplus /utf-8)
endif()
add_test(NAME FuckWindowsBaiUnitTests COMMAND FuckWindowsBaiTests)
