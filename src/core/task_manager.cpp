#include "core/task_manager.hpp"
#include "core/win_raii.hpp"

#include <taskschd.h>

namespace maxopt {

namespace {
constexpr const wchar_t* kTaskFolders[] = {
    L"\\",
    L"\\Microsoft\\Windows\\Application Experience",
    L"\\Microsoft\\Windows\\Customer Experience Improvement Program",
    L"\\Microsoft\\Windows\\Feedback\\Siuf",
    L"\\Microsoft\\Windows\\Windows Error Reporting",
    L"\\Microsoft\\Windows\\Maps",
    L"\\Microsoft\\Windows\\Maintenance",
    L"\\Microsoft\\Windows\\DiskDiagnostic",
    L"\\Microsoft\\Windows\\UpdateOrchestrator"
};

bool connect_ts(ComPtr<ITaskService>& out) {
    if (FAILED(CoCreateInstance(CLSID_TaskScheduler, nullptr, CLSCTX_INPROC_SERVER, IID_ITaskService,
                                reinterpret_cast<void**>(out.put()))) || !out) return false;
    VARIANT empty{};
    VariantInit(&empty);
    return SUCCEEDED(out->Connect(empty, empty, empty, empty));
}
} // namespace

void ScheduledTaskManager::scan() {
    items_.clear();
    ComPtr<ITaskService> svc;
    if (!connect_ts(svc)) return;

    for (const wchar_t* fpath : kTaskFolders) {
        ComPtr<ITaskFolder> folder;
        BstrGuard fg(fpath);
        if (FAILED(svc->GetFolder(fg, folder.put())) || !folder) continue;

        ComPtr<IRegisteredTaskCollection> coll;
        if (FAILED(folder->GetTasks(TASK_ENUM_HIDDEN, coll.put())) || !coll) continue;

        LONG count = 0;
        coll->get_Count(&count);
        for (LONG i = 1; i <= count; ++i) {
            VARIANT idx{};
            idx.vt = VT_I4;
            idx.lVal = i;
            ComPtr<IRegisteredTask> task;
            if (FAILED(coll->get_Item(idx, task.put())) || !task) continue;

            BSTR bname = nullptr;
            if (FAILED(task->get_Name(&bname)) || !bname) continue;
            std::wstring name(bname);
            SysFreeString(bname);

            VARIANT_BOOL en = VARIANT_TRUE;
            task->get_Enabled(&en);

            ScheduledTaskItem item;
            item.folder = fpath;
            item.name = std::move(name);
            item.enabled = (en != VARIANT_FALSE);
            items_.push_back(std::move(item));
        }
    }

    for (size_t i = 0; i < items_.size(); ++i) items_[i].index = i;
}

bool ScheduledTaskManager::set_enabled(size_t index, bool enable, std::wstring& msg_out) {
    if (index >= items_.size()) {
        msg_out = L"Invalid scheduled task index";
        return false;
    }
    ComPtr<ITaskService> svc;
    if (!connect_ts(svc)) {
        msg_out = L"Task Scheduler COM connect failed";
        return false;
    }
    auto& item = items_[index];
    ComPtr<ITaskFolder> folder;
    BstrGuard fg(item.folder.c_str());
    if (FAILED(svc->GetFolder(fg, folder.put())) || !folder) {
        msg_out = L"Task folder not accessible: " + item.folder;
        return false;
    }
    ComPtr<IRegisteredTask> task;
    BstrGuard tg(item.name.c_str());
    if (FAILED(folder->GetTask(tg, task.put())) || !task) {
        msg_out = L"Task not found: " + item.name;
        return false;
    }
    if (FAILED(task->put_Enabled(enable ? VARIANT_TRUE : VARIANT_FALSE))) {
        msg_out = L"Access denied modifying task: " + item.name;
        return false;
    }
    item.enabled = enable;
    msg_out = (enable ? L"Enabled task: " : L"Disabled task: ") + item.name;
    return true;
}

} // namespace maxopt
