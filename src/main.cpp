// leebayouk
#include "core/engine.hpp"
#include "core/privilege.hpp"
#include "core/win_raii.hpp"
#include "ui/window.hpp"

#include <windows.h>
#include <objbase.h>

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int) {
    maxopt::UniqueHandle mutex(CreateMutexW(nullptr, TRUE, L"Local\\FuckWindowsBaiBai_SafeGaming_Instance"));
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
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
