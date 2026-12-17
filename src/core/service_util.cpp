#include "core/service_util.hpp"
#include "core/privilege.hpp"
#include "core/pure_logic.hpp"
#include "core/win_raii.hpp"

#include <aclapi.h>
#include <vector>

namespace maxopt::service_util {

namespace {
struct UniqueSid {
    PSID sid = nullptr;
    ~UniqueSid() { if (sid) FreeSid(sid); }
    UniqueSid() = default;
    UniqueSid(const UniqueSid&) = delete;
    UniqueSid& operator=(const UniqueSid&) = delete;
};

struct LocalMemGuard {
    void* ptr = nullptr;
    explicit LocalMemGuard(void* p = nullptr) : ptr(p) {}
    ~LocalMemGuard() { if (ptr) LocalFree(ptr); }
    LocalMemGuard(const LocalMemGuard&) = delete;
    LocalMemGuard& operator=(const LocalMemGuard&) = delete;
};

std::wstring service_reg_subkey(const wchar_t* service_name) {
    return std::wstring(L"SYSTEM\\CurrentControlSet\\Services\\") + service_name;
}

bool service_reg_key_exists(const wchar_t* subkey) {
    HKEY raw = nullptr;
    LONG rc = RegOpenKeyExW(HKEY_LOCAL_MACHINE, subkey, 0, KEY_QUERY_VALUE, &raw);
    if (rc == ERROR_SUCCESS) {
        RegCloseKey(raw);
        return true;
    }
    return rc == ERROR_ACCESS_DENIED;
}

void try_stop_service_best_effort(SC_HANDLE scm, const wchar_t* service_name) {
    if (!scm) return;
    UniqueScHandle sh(OpenServiceW(scm, service_name, SERVICE_STOP));
    if (!sh) return;
    SERVICE_STATUS st{};
    ControlService(sh.h, SERVICE_CONTROL_STOP, &st);
}
} // namespace

std::optional<DWORD> query_service_start_type(const wchar_t* service_name) {
    if (!service_name || !service_name[0]) return std::nullopt;

    UniqueScHandle scm(OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT));
    if (scm) {
        UniqueScHandle svc(OpenServiceW(scm.h, service_name, SERVICE_QUERY_CONFIG));
        if (svc) {
            DWORD needed = 0;
            QueryServiceConfigW(svc.h, nullptr, 0, &needed);
            if (needed > 0) {
                std::vector<BYTE> buf(needed);
                auto* cfg = reinterpret_cast<QUERY_SERVICE_CONFIGW*>(buf.data());
                if (QueryServiceConfigW(svc.h, cfg, needed, &needed)) {
                    return cfg->dwStartType;
                }
            }
        }
    }

    auto key = service_reg_subkey(service_name);
    return reg::read_dword(HKEY_LOCAL_MACHINE, key.c_str(), L"Start");
}

LONG grant_admins_registry_key_access(HKEY root, const wchar_t* subkey) {
    enable_privilege(SE_TAKE_OWNERSHIP_NAME);
    enable_privilege(SE_RESTORE_NAME);
    enable_privilege(SE_BACKUP_NAME);
    enable_privilege(SE_SECURITY_NAME);

    SID_IDENTIFIER_AUTHORITY nt_auth = SECURITY_NT_AUTHORITY;
    UniqueSid admin_sid;
    if (!AllocateAndInitializeSid(&nt_auth, 2, SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_ADMINS,
                                  0, 0, 0, 0, 0, 0, &admin_sid.sid)) {
        return static_cast<LONG>(GetLastError());
    }

    HKEY owner_raw = nullptr;
    LONG rc = RegOpenKeyExW(root, subkey, 0, WRITE_OWNER, &owner_raw);
    if (rc != ERROR_SUCCESS) {
        rc = RegCreateKeyExW(root, subkey, 0, nullptr, REG_OPTION_BACKUP_RESTORE, WRITE_OWNER, nullptr, &owner_raw, nullptr);
    }
    if (rc != ERROR_SUCCESS) return rc;

    {
        UniqueHKey owner_key(owner_raw);
        DWORD sec_rc = SetSecurityInfo(owner_key.k, SE_REGISTRY_KEY, OWNER_SECURITY_INFORMATION,
                                       admin_sid.sid, nullptr, nullptr, nullptr);
        if (sec_rc != ERROR_SUCCESS) return static_cast<LONG>(sec_rc);
    }

    HKEY dac_raw = nullptr;
    rc = RegOpenKeyExW(root, subkey, 0, READ_CONTROL | WRITE_DAC, &dac_raw);
    if (rc != ERROR_SUCCESS) {
        rc = RegCreateKeyExW(root, subkey, 0, nullptr, REG_OPTION_BACKUP_RESTORE, READ_CONTROL | WRITE_DAC, nullptr, &dac_raw, nullptr);
    }
    if (rc != ERROR_SUCCESS) return rc;
    UniqueHKey dac_key(dac_raw);

    PACL old_dacl = nullptr;
    PSECURITY_DESCRIPTOR sd_raw = nullptr;
    DWORD sec_rc = GetSecurityInfo(dac_key.k, SE_REGISTRY_KEY, DACL_SECURITY_INFORMATION,
                                   nullptr, nullptr, &old_dacl, nullptr, &sd_raw);
    LocalMemGuard sd_guard(sd_raw);
    if (sec_rc != ERROR_SUCCESS) return static_cast<LONG>(sec_rc);

    EXPLICIT_ACCESSW ea{};
    ea.grfAccessPermissions = KEY_ALL_ACCESS;
    ea.grfAccessMode = GRANT_ACCESS;
    ea.grfInheritance = NO_INHERITANCE;
    ea.Trustee.TrusteeForm = TRUSTEE_IS_SID;
    ea.Trustee.TrusteeType = TRUSTEE_IS_GROUP;
    ea.Trustee.ptstrName = static_cast<LPWSTR>(admin_sid.sid);

    PACL new_dacl_raw = nullptr;
    sec_rc = SetEntriesInAclW(1, &ea, old_dacl, &new_dacl_raw);
    LocalMemGuard dacl_guard(new_dacl_raw);
    if (sec_rc != ERROR_SUCCESS) return static_cast<LONG>(sec_rc);

    sec_rc = SetSecurityInfo(dac_key.k, SE_REGISTRY_KEY, DACL_SECURITY_INFORMATION,
                             nullptr, nullptr, new_dacl_raw, nullptr);
    return static_cast<LONG>(sec_rc);
}

ServiceOpResult set_service_start_type(const wchar_t* service_name, DWORD target_start, bool stop_if_disabling) {
    if (!service_name || !service_name[0]) {
        return {false, true, false, false, ERROR_INVALID_PARAMETER, L"Empty service name"};
    }

    const std::wstring reg_key = service_reg_subkey(service_name);
    UniqueScHandle scm(OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT));
    DWORD last_err = ERROR_SUCCESS;

    if (scm) {
        UniqueScHandle svc;
        if (stop_if_disabling && target_start == SERVICE_DISABLED) {
            svc.reset(OpenServiceW(scm.h, service_name, SERVICE_CHANGE_CONFIG | SERVICE_STOP));
            if (svc) {
                SERVICE_STATUS st{};
                ControlService(svc.h, SERVICE_CONTROL_STOP, &st);
            }
        }
        if (!svc) {
            svc.reset(OpenServiceW(scm.h, service_name, SERVICE_CHANGE_CONFIG));
        }

        if (svc) {
            if (ChangeServiceConfigW(svc.h, SERVICE_NO_CHANGE, target_start, SERVICE_NO_CHANGE,
                                     nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr)) {
                return {true, false, false, false, ERROR_SUCCESS, L"Updated via Service Control Manager"};
            }
            last_err = GetLastError();
        } else {
            last_err = GetLastError();
        }
    } else {
        last_err = GetLastError();
    }

    if (!logic::should_attempt_registry_fallback(static_cast<unsigned long>(last_err)) &&
        !service_reg_key_exists(reg_key.c_str())) {
        return {false, true, false, false, last_err, L"Service not installed on this SKU"};
    }

    if (!service_reg_key_exists(reg_key.c_str())) {
        return {false, true, false, false, ERROR_FILE_NOT_FOUND, L"Service registry key not present"};
    }

    LONG reg_rc = reg::write_dword(HKEY_LOCAL_MACHINE, reg_key.c_str(), L"Start", target_start);
    if (reg_rc == ERROR_SUCCESS) {
        if (stop_if_disabling && target_start == SERVICE_DISABLED) {
            try_stop_service_best_effort(scm.h, service_name);
        }
        return {true, false, true, false, ERROR_SUCCESS, L"Updated via service registry (reboot applies cleanly)"};
    }

    if (logic::is_access_denied_code(static_cast<unsigned long>(reg_rc)) &&
        !logic::is_protected_service_name(service_name)) {
        LONG acl_rc = grant_admins_registry_key_access(HKEY_LOCAL_MACHINE, reg_key.c_str());
        if (acl_rc == ERROR_SUCCESS) {
            reg_rc = reg::write_dword(HKEY_LOCAL_MACHINE, reg_key.c_str(), L"Start", target_start);
            if (reg_rc == ERROR_SUCCESS) {
                if (stop_if_disabling && target_start == SERVICE_DISABLED) {
                    try_stop_service_best_effort(scm.h, service_name);
                }
                return {true, false, true, false, ERROR_SUCCESS, L"Updated via elevated ownership & registry (reboot required)"};
            }
        }
    }

    bool locked = logic::is_access_denied_code(static_cast<unsigned long>(reg_rc));
    std::wstring detail = locked
        ? L"Locked by Windows Tamper Protection or kernel PPL (turn off Tamper Protection if modifying Defender)"
        : reg::format_win32_error(static_cast<DWORD>(reg_rc));
    return {false, false, false, locked, static_cast<DWORD>(reg_rc), detail};
}

} // namespace maxopt::service_util
