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


namespace {
constexpr const wchar_t* kAutoReapplyTaskName = L"FuckWindowsBai_AutoReapply";
} // namespace

bool ScheduledTaskManager::is_auto_reapply_task_enabled() {
    ComPtr<ITaskService> svc;
    if (!connect_ts(svc)) return false;

    ComPtr<ITaskFolder> root;
    BstrGuard rg(L"\\");
    if (FAILED(svc->GetFolder(rg, root.put())) || !root) return false;

    ComPtr<IRegisteredTask> task;
    BstrGuard tg(kAutoReapplyTaskName);
    if (FAILED(root->GetTask(tg, task.put())) || !task) return false;

    VARIANT_BOOL en = VARIANT_FALSE;
    if (FAILED(task->get_Enabled(&en))) return false;
    return en != VARIANT_FALSE;
}

bool ScheduledTaskManager::set_auto_reapply_task(bool enable, const std::wstring& exe_path, std::wstring& msg_out) {
    ComPtr<ITaskService> svc;
    if (!connect_ts(svc)) {
        msg_out = L"Task Scheduler COM connect failed";
        return false;
    }

    ComPtr<ITaskFolder> root;
    BstrGuard rg(L"\\");
    if (FAILED(svc->GetFolder(rg, root.put())) || !root) {
        msg_out = L"Root task folder not accessible";
        return false;
    }

    BstrGuard tname(kAutoReapplyTaskName);
    if (!enable) {
        HRESULT hr = root->DeleteTask(tname, 0);
        if (SUCCEEDED(hr) || hr == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND)) {
            msg_out = L"Auto-Reapply at Logon disabled (scheduled task removed)";
            return true;
        }
        msg_out = L"Failed to remove Auto-Reapply scheduled task";
        return false;
    }

    if (exe_path.empty()) {
        msg_out = L"Could not resolve FuckWindowsBai executable path";
        return false;
    }

    ComPtr<ITaskDefinition> def;
    if (FAILED(svc->NewTask(0, def.put())) || !def) {
        msg_out = L"Failed to create scheduled task definition";
        return false;
    }

    ComPtr<IRegistrationInfo> reg_info;
    if (SUCCEEDED(def->get_RegistrationInfo(reg_info.put())) && reg_info) {
        reg_info->put_Author(BstrGuard(L"FuckWindowsBai"));
        reg_info->put_Description(BstrGuard(L"One-shot logon check that silently re-applies FuckWindowsBai baseline tweaks if Windows Update reset them, then exits."));
    }

    ComPtr<IPrincipal> principal;
    if (SUCCEEDED(def->get_Principal(principal.put())) && principal) {
        principal->put_RunLevel(TASK_RUNLEVEL_HIGHEST);
        principal->put_LogonType(TASK_LOGON_INTERACTIVE_TOKEN);
    }

    ComPtr<ITaskSettings> settings;
    if (SUCCEEDED(def->get_Settings(settings.put())) && settings) {
        settings->put_DisallowStartIfOnBatteries(VARIANT_FALSE);
        settings->put_StopIfGoingOnBatteries(VARIANT_FALSE);
        settings->put_StartWhenAvailable(VARIANT_TRUE);
        settings->put_ExecutionTimeLimit(BstrGuard(L"PT5M"));
    }

    ComPtr<ITriggerCollection> triggers;
    if (FAILED(def->get_Triggers(triggers.put())) || !triggers) {
        msg_out = L"Failed to access task trigger collection";
        return false;
    }
    ComPtr<ITrigger> base_trig;
    if (FAILED(triggers->Create(TASK_TRIGGER_LOGON, base_trig.put())) || !base_trig) {
        msg_out = L"Failed to create logon trigger";
        return false;
    }
    ComPtr<ILogonTrigger> logon_trig;
    if (SUCCEEDED(base_trig->QueryInterface(IID_ILogonTrigger, reinterpret_cast<void**>(logon_trig.put()))) && logon_trig) {
        logon_trig->put_Delay(BstrGuard(L"PT30S"));
        logon_trig->put_Enabled(VARIANT_TRUE);
    }

    ComPtr<IActionCollection> actions;
    if (FAILED(def->get_Actions(actions.put())) || !actions) {
        msg_out = L"Failed to access task action collection";
        return false;
    }
    ComPtr<IAction> base_act;
    if (FAILED(actions->Create(TASK_ACTION_EXEC, base_act.put())) || !base_act) {
        msg_out = L"Failed to create exec action";
        return false;
    }
    ComPtr<IExecAction> exec_act;
    if (FAILED(base_act->QueryInterface(IID_IExecAction, reinterpret_cast<void**>(exec_act.put()))) || !exec_act) {
        msg_out = L"Failed to configure exec action";
        return false;
    }
    exec_act->put_Path(BstrGuard(exe_path.c_str()));
    exec_act->put_Arguments(BstrGuard(L"--reapply-drifted"));

    VARIANT empty{};
    VariantInit(&empty);
    ComPtr<IRegisteredTask> registered;
    HRESULT hr = root->RegisterTaskDefinition(
        tname, def.ptr, TASK_CREATE_OR_UPDATE, empty, empty,
        TASK_LOGON_INTERACTIVE_TOKEN, empty, registered.put());
    if (FAILED(hr)) {
        msg_out = L"Failed to register Auto-Reapply logon task";
        return false;
    }

    msg_out = L"Auto-Reapply at Logon enabled (runs silently 30s after logon and exits)";
    return true;
}

} // namespace maxopt
