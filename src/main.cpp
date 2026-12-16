// leebayouk
#include "core/engine.hpp"
#include "core/privilege.hpp"
#include "core/pure_logic.hpp"
#include "core/win_raii.hpp"
#include "ui/window.hpp"

#include <windows.h>
#include <objbase.h>

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR cmd_line, int) {
    const std::wstring args = cmd_line ? cmd_line : L"";
    const bool cli_reapply  = maxopt::logic::has_cli_flag(args, L"--reapply-drifted") ||
                              maxopt::logic::has_cli_flag(args, L"--reapply");
    const bool cli_balanced = maxopt::logic::has_cli_flag(args, L"--balanced");
    const bool cli_clean      = maxopt::logic::has_cli_flag(args, L"--clean");
    const bool cli_revert_all = maxopt::logic::has_cli_flag(args, L"--revert-all");

    if (cli_reapply || cli_balanced || cli_clean || cli_revert_all) {
        maxopt::UniqueHandle mutex(CreateMutexW(nullptr, TRUE, L"Local\\FuckWindowsBai_SilentCli"));
        if (GetLastError() == ERROR_ALREADY_EXISTS) return 0;
        if (!maxopt::is_process_elevated()) return 1;

        HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        if (FAILED(hr)) return 1;

        maxopt::enable_default_privileges();
        {
            maxopt::OptimizerEngine engine;
            engine.inspect_all();
            if (cli_reapply && engine.drifted_count() > 0) {
                engine.reapply_drifted();
            }
            if (cli_balanced) {
                engine.apply_balanced_preset();
            }
            if (cli_clean) {
                engine.run_shader_cache_clean();
            }
            if (cli_revert_all) {
                engine.revert_all();
            }
        }
        CoUninitialize();
        return 0;
    }

    maxopt::UniqueHandle mutex(CreateMutexW(nullptr, TRUE, L"Local\\FuckWindowsBai_SafeGaming_Instance"));
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        if (HWND existing = FindWindowW(L"FuckWindowsBaiMainWindow", nullptr)) {
            if (IsIconic(existing)) ShowWindow(existing, SW_RESTORE);
            SetForegroundWindow(existing);
        }
        return 0;
    }

    if (!maxopt::is_process_elevated()) {
        MessageBoxW(nullptr, L"FuckWindowsBai requires Administrator privileges to tune power plans, PCIe MSI mode, and services.",
                    L"FuckWindowsBai", MB_OK | MB_ICONERROR);
        return 1;
    }

    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(hr)) return 1;

    maxopt::enable_default_privileges();

    maxopt::OptimizerEngine engine;
    maxopt::MainWindow win(engine);
    int code = 1;
    if (win.create(inst)) {
        code = win.run();
    }

    CoUninitialize();
    return code;
}
