#include "core/task_manager.hpp"
#include "core/pure_logic.hpp"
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

namespace {
bool run_schtasks_as_system_helper(ITaskService* svc, const std::wstring& args) {
    if (!svc || args.empty()) return false;

    ComPtr<ITaskFolder> root;
    BstrGuard rg(L"\\");
    if (FAILED(svc->GetFolder(rg, root.put())) || !root) return false;

    constexpr const wchar_t* kHelperName = L"FuckWindowsBai_TaskToggleHelper";
    BstrGuard hname(kHelperName);

    ComPtr<ITaskDefinition> def;
    if (FAILED(svc->NewTask(0, def.put())) || !def) return false;

    ComPtr<IPrincipal> principal;
    if (SUCCEEDED(def->get_Principal(principal.put())) && principal) {
        principal->put_UserId(BstrGuard(L"SYSTEM"));
        principal->put_LogonType(TASK_LOGON_SERVICE_ACCOUNT);
        principal->put_RunLevel(TASK_RUNLEVEL_HIGHEST);
    }

    ComPtr<ITaskSettings> settings;
    if (SUCCEEDED(def->get_Settings(settings.put())) && settings) {
        settings->put_DisallowStartIfOnBatteries(VARIANT_FALSE);
        settings->put_StopIfGoingOnBatteries(VARIANT_FALSE);
        settings->put_Hidden(VARIANT_TRUE);
        settings->put_ExecutionTimeLimit(BstrGuard(L"PT30S"));
    }

    ComPtr<IActionCollection> actions;
    if (FAILED(def->get_Actions(actions.put())) || !actions) return false;
    ComPtr<IAction> base_act;
    if (FAILED(actions->Create(TASK_ACTION_EXEC, base_act.put())) || !base_act) return false;
    ComPtr<IExecAction> exec_act;
    if (FAILED(base_act->QueryInterface(IID_IExecAction, reinterpret_cast<void**>(exec_act.put()))) || !exec_act) return false;
    exec_act->put_Path(BstrGuard(L"schtasks.exe"));
    exec_act->put_Arguments(BstrGuard(args.c_str()));

    VARIANT user_var{};
    VariantInit(&user_var);
    user_var.vt = VT_BSTR;
    user_var.bstrVal = SysAllocString(L"SYSTEM");
    VARIANT empty{};
    VariantInit(&empty);

    ComPtr<IRegisteredTask> helper;
    HRESULT hr = root->RegisterTaskDefinition(
        hname, def.ptr, TASK_CREATE_OR_UPDATE, user_var, empty,
        TASK_LOGON_SERVICE_ACCOUNT, empty, helper.put());
    VariantClear(&user_var);
    if (FAILED(hr) || !helper) return false;

    bool ran = false;
    ComPtr<IRunningTask> running;
    if (SUCCEEDED(helper->Run(empty, running.put()))) {
        ran = true;
        for (int i = 0; i < 45; ++i) {
            Sleep(100);
            TASK_STATE st = TASK_STATE_UNKNOWN;
            if (SUCCEEDED(helper->get_State(&st)) && st != TASK_STATE_RUNNING && st != TASK_STATE_QUEUED) {
                break;
            }
        }
    }

    root->DeleteTask(hname, 0);
    return ran;
}
} // namespace

bool ScheduledTaskManager::set_task_enabled_by_path(const std::wstring& folder_path, const std::wstring& task_name,
                                                    bool enable, std::wstring& msg_out) {
    ComPtr<ITaskService> svc;
    if (!connect_ts(svc)) {
        msg_out = L"Task Scheduler COM connect failed";
        return false;
    }
    ComPtr<ITaskFolder> folder;
    BstrGuard fg(folder_path.c_str());
    if (FAILED(svc->GetFolder(fg, folder.put())) || !folder) {
        msg_out = L"Task folder not accessible: " + folder_path;
        return false;
    }
    ComPtr<IRegisteredTask> task;
    BstrGuard tg(task_name.c_str());
    if (FAILED(folder->GetTask(tg, task.put())) || !task) {
        msg_out = L"Task not found: " + task_name;
        return false;
    }

    if (SUCCEEDED(task->put_Enabled(enable ? VARIANT_TRUE : VARIANT_FALSE))) {
        msg_out = (enable ? L"Enabled task: " : L"Disabled task: ") + task_name;
        return true;
    }

    // Fallback for SYSTEM-owned tasks (e.g. \Microsoft\Windows\UpdateOrchestrator\Report policies):
    // run schtasks.exe /Change via a one-shot NT AUTHORITY\SYSTEM helper task and verify state.
    std::wstring args = logic::build_schtasks_toggle_args(folder_path, task_name, enable);
    if (run_schtasks_as_system_helper(svc.ptr, args)) {
        ComPtr<IRegisteredTask> check_task;
        if (SUCCEEDED(folder->GetTask(tg, check_task.put())) && check_task) {
            VARIANT_BOOL cur_en = enable ? VARIANT_FALSE : VARIANT_TRUE;
            if (SUCCEEDED(check_task->get_Enabled(&cur_en)) && ((cur_en != VARIANT_FALSE) == enable)) {
                msg_out = (enable ? L"Enabled task (via SYSTEM): " : L"Disabled task (via SYSTEM): ") + task_name;
                return true;
            }
        }
    }

    msg_out = L"Access denied modifying task (locked by TrustedInstaller/OS): " + task_name;
    return false;
}

bool ScheduledTaskManager::set_enabled(size_t index, bool enable, std::wstring& msg_out) {
    if (index >= items_.size()) {
        msg_out = L"Invalid scheduled task index";
        return false;
    }
    auto& item = items_[index];
    if (!set_task_enabled_by_path(item.folder, item.name, enable, msg_out)) {
        return false;
    }
    item.enabled = enable;
    return true;
}


namespace {
constexpr const wchar_t* kAutoReapplyTaskName   = L"FuckWindowsBai_AutoReapply";
constexpr const wchar_t* kWeeklyCleanupTaskName = L"FuckWindowsBai_WeeklyCleanup";

bool is_fwb_task_enabled(const wchar_t* task_name) {
    ComPtr<ITaskService> svc;
    if (!connect_ts(svc)) return false;

    ComPtr<ITaskFolder> root;
    BstrGuard rg(L"\\");
    if (FAILED(svc->GetFolder(rg, root.put())) || !root) return false;

    ComPtr<IRegisteredTask> task;
    BstrGuard tg(task_name);
    if (FAILED(root->GetTask(tg, task.put())) || !task) return false;

    VARIANT_BOOL en = VARIANT_FALSE;
    return SUCCEEDED(task->get_Enabled(&en)) && (en != VARIANT_FALSE);
}

bool set_fwb_scheduled_task(const wchar_t* task_name, bool enable, const std::wstring& exe_path,
                            const wchar_t* cli_args, const wchar_t* description, bool weekly,
                            const wchar_t* ok_on_msg, const wchar_t* ok_off_msg, std::wstring& msg_out) {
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

    BstrGuard tname(task_name);
    if (!enable) {
        HRESULT hr = root->DeleteTask(tname, 0);
        if (SUCCEEDED(hr) || hr == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND)) {
            msg_out = ok_off_msg;
            return true;
        }
        msg_out = L"Failed to remove scheduled task";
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
        reg_info->put_Description(BstrGuard(description));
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
    if (weekly) {
        ComPtr<ITrigger> base_trig;
        if (FAILED(triggers->Create(TASK_TRIGGER_WEEKLY, base_trig.put())) || !base_trig) {
            msg_out = L"Failed to create weekly trigger";
            return false;
        }
        ComPtr<IWeeklyTrigger> wt;
        if (SUCCEEDED(base_trig->QueryInterface(IID_IWeeklyTrigger, reinterpret_cast<void**>(wt.put()))) && wt) {
            wt->put_StartBoundary(BstrGuard(L"2026-01-04T03:00:00"));
            wt->put_WeeksInterval(1);
            wt->put_DaysOfWeek(1);
            wt->put_Enabled(VARIANT_TRUE);
        }
    } else {
        ComPtr<ITrigger> base_trig;
        if (FAILED(triggers->Create(TASK_TRIGGER_LOGON, base_trig.put())) || !base_trig) {
            msg_out = L"Failed to create logon trigger";
            return false;
        }
        ComPtr<ILogonTrigger> lt;
        if (SUCCEEDED(base_trig->QueryInterface(IID_ILogonTrigger, reinterpret_cast<void**>(lt.put()))) && lt) {
            lt->put_Delay(BstrGuard(L"PT30S"));
            lt->put_Enabled(VARIANT_TRUE);
        }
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
    exec_act->put_Arguments(BstrGuard(cli_args));

    VARIANT empty{};
    VariantInit(&empty);
    ComPtr<IRegisteredTask> registered;
    HRESULT hr = root->RegisterTaskDefinition(
        tname, def.ptr, TASK_CREATE_OR_UPDATE, empty, empty,
        TASK_LOGON_INTERACTIVE_TOKEN, empty, registered.put());
    if (FAILED(hr)) {
        msg_out = L"Failed to register scheduled task";
        return false;
    }

    msg_out = ok_on_msg;
    return true;
}
} // namespace

bool ScheduledTaskManager::is_auto_reapply_task_enabled() {
    return is_fwb_task_enabled(kAutoReapplyTaskName);
}

bool ScheduledTaskManager::set_auto_reapply_task(bool enable, const std::wstring& exe_path, std::wstring& msg_out) {
    return set_fwb_scheduled_task(
        kAutoReapplyTaskName, enable, exe_path, L"--reapply-drifted",
        L"One-shot logon check that silently re-applies FuckWindowsBai baseline tweaks if Windows Update reset them, then exits.",
        false,
        L"Auto-Reapply at Logon enabled (runs silently 30s after logon and exits)",
        L"Auto-Reapply at Logon disabled (scheduled task removed)",
        msg_out);
}

bool ScheduledTaskManager::is_weekly_cleanup_task_enabled() {
    return is_fwb_task_enabled(kWeeklyCleanupTaskName);
}

bool ScheduledTaskManager::set_weekly_cleanup_task(bool enable, const std::wstring& exe_path, std::wstring& msg_out) {
    return set_fwb_scheduled_task(
        kWeeklyCleanupTaskName, enable, exe_path, L"--clean",
        L"Weekly one-shot FuckWindowsBai task that clears stale GPU shader caches and crash dumps, then exits.",
        true,
        L"Weekly Cache Cleanup enabled (runs silently once a week via Task Scheduler)",
        L"Weekly Cache Cleanup disabled (scheduled task removed)",
        msg_out);
}

} // namespace maxopt
