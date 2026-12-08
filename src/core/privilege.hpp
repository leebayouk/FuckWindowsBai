#pragma once

namespace maxopt {

bool is_process_elevated();
bool enable_privilege(const wchar_t* privilege_name);
void enable_default_privileges();

} // namespace maxopt
