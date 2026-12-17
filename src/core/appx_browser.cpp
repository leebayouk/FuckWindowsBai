#include "core/appx_browser.hpp"
#include "core/pure_logic.hpp"
#include "core/win_raii.hpp"

#include <algorithm>

namespace maxopt {

namespace {
bool run_ps_out(const std::wstring& ps_cmd, std::string& stdout_out, DWORD& exit_code) {
    SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
    HANDLE rpipe = nullptr, wpipe = nullptr;
    if (!CreatePipe(&rpipe, &wpipe, &sa, 0)) return false;
    UniqueHandle hread(rpipe), hwrite(wpipe);
    SetHandleInformation(hread.h, HANDLE_FLAG_INHERIT, 0);

    std::wstring cmdline = L"powershell.exe -NoProfile -NonInteractive -ExecutionPolicy Bypass -Command \"" + ps_cmd + L"\"";
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = hwrite.h;
    si.hStdError = hwrite.h;

    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, cmdline.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        return false;
    }
    UniqueHandle hproc(pi.hProcess), hthread(pi.hThread);
    hwrite.reset();

    char buf[1024];
    DWORD read = 0;
    stdout_out.clear();
    while (ReadFile(hread.h, buf, sizeof(buf), &read, nullptr) && read > 0) {
        stdout_out.append(buf, read);
    }

    if (WaitForSingleObject(hproc.h, 60000) != WAIT_OBJECT_0) return false;
    GetExitCodeProcess(hproc.h, &exit_code);
    return true;
}

std::wstring utf8_to_wide(const std::string& s) {
    if (s.empty()) return {};
    int sz = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (sz <= 0) return {};
    std::wstring out(static_cast<size_t>(sz), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), sz);
    return out;
}
} // namespace

void AppxBrowser::scan() {
    items_.clear();
    std::string out;
    DWORD code = 1;
    std::wstring cmd =
        L"Get-AppxPackage | Where-Object { -not $_.IsFramework -and -not $_.NonRemovable } | "
        L"Sort-Object Name | ForEach-Object { \"$($_.Name)`t$($_.PackageFullName)\" }";
    if (!run_ps_out(cmd, out, code) || code != 0) return;

    size_t pos = 0;
    while (pos < out.size()) {
        size_t nl = out.find('\n', pos);
        std::string line = (nl == std::string::npos) ? out.substr(pos) : out.substr(pos, nl - pos);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        size_t tab = line.find('\t');
        if (tab != std::string::npos) {
            std::wstring name = utf8_to_wide(line.substr(0, tab));
            std::wstring full = utf8_to_wide(line.substr(tab + 1));
            if (!name.empty() && !full.empty()) {
                AppxItem item;
                item.name = name;
                item.full_name = full;
                item.is_protected = logic::is_protected_appx_package(name);
                items_.push_back(std::move(item));
            }
        }
        if (nl == std::string::npos) break;
        pos = nl + 1;
    }

    // Sort removable apps first, protected last
    std::stable_sort(items_.begin(), items_.end(), [](const AppxItem& a, const AppxItem& b) {
        return (!a.is_protected && b.is_protected);
    });
    for (size_t i = 0; i < items_.size(); ++i) items_[i].index = i;
}

bool AppxBrowser::remove_item(size_t index, std::wstring& msg_out) {
    if (index >= items_.size()) {
        msg_out = L"Invalid AppX package index";
        return false;
    }
    const auto item = items_[index];
    std::wstring safe_full = logic::ps_escape_single_quoted(item.full_name);
    std::wstring safe_name = logic::ps_escape_single_quoted(item.name);
    std::wstring cmd =
        L"Remove-AppxPackage -Package '" + safe_full + L"' -ErrorAction SilentlyContinue; "
        L"Get-AppxProvisionedPackage -Online | Where-Object { $_.DisplayName -eq '" + safe_name +
        L"' } | Remove-AppxProvisionedPackage -Online -ErrorAction SilentlyContinue | Out-Null";

    std::string out;
    DWORD code = 1;
    if (!run_ps_out(cmd, out, code)) {
        msg_out = L"Failed to run PowerShell to remove " + item.name;
        return false;
    }
    items_.erase(items_.begin() + static_cast<ptrdiff_t>(index));
    for (size_t i = 0; i < items_.size(); ++i) items_[i].index = i;
    msg_out = L"Removed AppX package: " + item.name;
    return true;
}

} // namespace maxopt
