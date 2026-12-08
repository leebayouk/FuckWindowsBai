cmake_minimum_required(VERSION 3.22)
project(FuckWindows VERSION 1.3.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(FuckWindows WIN32
    app.manifest
    assets/app.rc
    src/main.cpp
    src/core/privilege.cpp
    src/core/snapshot.cpp
    src/core/updater.cpp
    src/core/engine.cpp
    src/tweaks/power_tweak.cpp
    src/tweaks/msi_tweak.cpp
    src/tweaks/mmcss_tweak.cpp
    src/tweaks/nic_tweak.cpp
    src/tweaks/tcp_qos_tweak.cpp
    src/tweaks/gpu_input_tweak.cpp
    src/tweaks/service_tweak.cpp
    src/tweaks/task_tweak.cpp
    src/tweaks/shell_tweak.cpp
    src/tweaks/visual_edge_tweak.cpp
    src/tweaks/appx_tweak.cpp
    src/tweaks/svchost_tweak.cpp
    src/tweaks/memory_tweak.cpp
    src/tweaks/cleanup_tweak.cpp
    src/tweaks/kernel_io_tweak.cpp
    src/ui/window.cpp
)

target_include_directories(FuckWindows PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

target_compile_definitions(FuckWindows PRIVATE
    UNICODE
    _UNICODE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
)

if (MSVC)
    target_compile_options(FuckWindows PRIVATE /W4 /permissive- /Zc:__cplusplus /utf-8)
    target_link_options(FuckWindows PRIVATE /MANIFESTUAC:NO)
endif()

target_link_libraries(FuckWindows PRIVATE
    d2d1
    dwrite
    dwmapi
    powrprof
    setupapi
    taskschd
    winhttp
    advapi32
    ole32
    oleaut32
    iphlpapi
    ws2_32
    shell32
    user32
    gdi32
)

enable_testing()
add_executable(FuckWindowsTests tests/unit_tests.cpp)
target_include_directories(FuckWindowsTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
if (MSVC)
    target_compile_options(FuckWindowsTests PRIVATE /W4 /permissive- /Zc:__cplusplus /utf-8)
endif()
add_test(NAME FuckWindowsUnitTests COMMAND FuckWindowsTests)
