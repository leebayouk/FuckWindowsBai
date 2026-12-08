#include "core/privilege.hpp"
#include "core/win_raii.hpp"

namespace maxopt {

bool is_process_elevated() {
    HANDLE raw = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &raw)) return false;
    UniqueHandle token(raw);
    TOKEN_ELEVATION elev{};
    DWORD size = sizeof(elev);
    if (!GetTokenInformation(token.h, TokenElevation, &elev, size, &size)) return false;
    return elev.TokenIsElevated != 0;
}

bool enable_privilege(const wchar_t* privilege_name) {
    HANDLE raw = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &raw)) return false;
    UniqueHandle token(raw);

    LUID luid{};
    if (!LookupPrivilegeValueW(nullptr, privilege_name, &luid)) return false;

    TOKEN_PRIVILEGES tp{};
    tp.PrivilegeCount = 1;
    tp.Privileges[0].Luid = luid;
    tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;

    if (!AdjustTokenPrivileges(token.h, FALSE, &tp, sizeof(tp), nullptr, nullptr)) return false;
    return GetLastError() == ERROR_SUCCESS;
}

void enable_default_privileges() {
    enable_privilege(SE_DEBUG_NAME);
    enable_privilege(SE_PROF_SINGLE_PROCESS_NAME);
    enable_privilege(SE_INC_BASE_PRIORITY_NAME);
    enable_privilege(SE_TAKE_OWNERSHIP_NAME);
    enable_privilege(SE_BACKUP_NAME);
    enable_privilege(SE_RESTORE_NAME);
    enable_privilege(SE_SECURITY_NAME);
}

} // namespace maxopt
