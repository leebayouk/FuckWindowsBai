#include "tweaks/task_tweak.hpp"
#include "core/win_raii.hpp"

#include <taskschd.h>

namespace maxopt {

namespace {
struct TaskTarget {
    const wchar_t* folder;
    const wchar_t* name;
};

constexpr TaskTarget kTelemetryTasks[] = {
    {L"\\Microsoft\\Windows\\Application Experience", L"Microsoft Compatibility Appraiser"},
    {L"\\Microsoft\\Windows\\Application Experience", L"ProgramDataUpdater"},
    {L"\\Microsoft\\Windows\\Application Experience", L"StartupAppTask"},
    {L"\\Microsoft\\Windows\\Customer Experience Improvement Program", L"Consolidator"},
    {L"\\Microsoft\\Windows\\Customer Experience Improvement Program", L"UsbCeip"},
    {L"\\Microsoft\\Windows\\Customer Experience Improvement Program", L"KernelCeipTask"},
    {L"\\Microsoft\\Windows\\Feedback\\Siuf", L"DmClient"},
    {L"\\Microsoft\\Windows\\Feedback\\Siuf", L"DmClientOnScenarioDownload"},
    {L"\\Microsoft\\Windows\\Windows Error Reporting", L"QueueReporting"},
    {L"\\Microsoft\\Windows\\DiskDiagnostic", L"Microsoft-Windows-DiskDiagnosticDataCollector"},
    {L"\\Microsoft\\Windows\\Maps", L"MapsUpdateTask"},
    {L"\\Microsoft\\Windows\\Maps", L"MapsToastTask"},
    {L"\\Microsoft\\Windows\\Maintenance", L"WinSAT"},
    {L"\\Microsoft\\Windows\\NetTrace", L"GatherNetworkInfo"},
    {L"\\Microsoft\\Windows\\Autochk", L"Proxy"}
};

bool connect_task_service(ComPtr<ITaskService>& out) {
    HRESULT hr = CoCreateInstance(CLSID_TaskScheduler, nullptr, CLSCTX_INPROC_SERVER, IID_ITaskService,
                                  reinterpret_cast<void**>(out.put()));
    if (FAILED(hr) || !out) return false;
    VARIANT empty{};
    VariantInit(&empty);
    hr = out->Connect(empty, empty, empty, empty);
    return SUCCEEDED(hr);
}
} // namespace

TweakState TelemetryTasksTweak::inspect(std::wstring& detail_out) {
    ComPtr<ITaskService> svc;
    if (!connect_task_service(svc)) {
        detail_out = L"Task Scheduler COM connect failed";
        return TweakState::Error;
    }

    size_t found = 0;
    size_t disabled = 0;
    for (const auto& t : kTelemetryTasks) {
        ComPtr<ITaskFolder> folder;
        BstrGuard fpath(t.folder);
        if (FAILED(svc->GetFolder(fpath, folder.put())) || !folder) continue;

        ComPtr<IRegisteredTask> task;
        BstrGuard tname(t.name);
        if (FAILED(folder->GetTask(tname, task.put())) || !task) continue;

        ++found;
        VARIANT_BOOL enabled = VARIANT_TRUE;
        if (SUCCEEDED(task->get_Enabled(&enabled)) && enabled == VARIANT_FALSE) {
            ++disabled;
        }
    }

    if (found == 0) {
        detail_out = L"No target telemetry/diagnostic tasks present";
        return TweakState::Applied;
    }
    detail_out = std::to_wstring(disabled) + L"/" + std::to_wstring(found) + L" background tasks disabled";
    if (disabled == found) return TweakState::Applied;
    if (disabled > 0) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult TelemetryTasksTweak::apply(SnapshotManager&) {
    ComPtr<ITaskService> svc;
    if (!connect_task_service(svc)) return {false, false, L"Failed to connect to Task Scheduler"};

    size_t changed = 0;
    for (const auto& t : kTelemetryTasks) {
        ComPtr<ITaskFolder> folder;
        BstrGuard fpath(t.folder);
        if (FAILED(svc->GetFolder(fpath, folder.put())) || !folder) continue;

        ComPtr<IRegisteredTask> task;
        BstrGuard tname(t.name);
        if (FAILED(folder->GetTask(tname, task.put())) || !task) continue;

        if (SUCCEEDED(task->put_Enabled(VARIANT_FALSE))) ++changed;
    }
    return {true, false, L"Disabled " + std::to_wstring(changed) + L" background telemetry/diagnostic task(s)"};
}

TweakResult TelemetryTasksTweak::revert(SnapshotManager&) {
    ComPtr<ITaskService> svc;
    if (!connect_task_service(svc)) return {false, false, L"Failed to connect to Task Scheduler"};

    size_t restored = 0;
    for (const auto& t : kTelemetryTasks) {
        ComPtr<ITaskFolder> folder;
        BstrGuard fpath(t.folder);
        if (FAILED(svc->GetFolder(fpath, folder.put())) || !folder) continue;

        ComPtr<IRegisteredTask> task;
        BstrGuard tname(t.name);
        if (FAILED(folder->GetTask(tname, task.put())) || !task) continue;

        if (SUCCEEDED(task->put_Enabled(VARIANT_TRUE))) ++restored;
    }
    return {true, false, L"Re-enabled " + std::to_wstring(restored) + L" scheduled task(s)"};
}

} // namespace maxopt
