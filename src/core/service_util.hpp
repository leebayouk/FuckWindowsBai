#pragma once

#include <windows.h>
#include <optional>
#include <string>

namespace maxopt::service_util {

struct ServiceOpResult {
    bool ok = false;
    bool not_installed = false;
    bool used_registry_fallback = false;
    bool access_denied_locked = false;
    DWORD win32_error = ERROR_SUCCESS;
    std::wstring detail;
};

std::optional<DWORD> query_service_start_type(const wchar_t* service_name);
LONG grant_admins_registry_key_access(HKEY root, const wchar_t* subkey);
ServiceOpResult set_service_start_type(const wchar_t* service_name, DWORD target_start, bool stop_if_disabling = true);

} // namespace maxopt::service_util
