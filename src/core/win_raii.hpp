#pragma once

#include <windows.h>
#include <setupapi.h>
#include <oleauto.h>
#include <shlobj.h>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace maxopt {

struct UniqueHandle {
    HANDLE h = nullptr;
    UniqueHandle() = default;
    explicit UniqueHandle(HANDLE handle) : h(handle) {}
    ~UniqueHandle() { reset(); }
    UniqueHandle(const UniqueHandle&) = delete;
    UniqueHandle& operator=(const UniqueHandle&) = delete;
    UniqueHandle(UniqueHandle&& o) noexcept : h(std::exchange(o.h, nullptr)) {}
    UniqueHandle& operator=(UniqueHandle&& o) noexcept {
        if (this != &o) { reset(); h = std::exchange(o.h, nullptr); }
        return *this;
    }
    void reset(HANDLE nh = nullptr) {
        if (h && h != INVALID_HANDLE_VALUE) CloseHandle(h);
        h = nh;
    }
    explicit operator bool() const { return h && h != INVALID_HANDLE_VALUE; }
};

struct UniqueHKey {
    HKEY k = nullptr;
    UniqueHKey() = default;
    explicit UniqueHKey(HKEY key) : k(key) {}
    ~UniqueHKey() { reset(); }
    UniqueHKey(const UniqueHKey&) = delete;
    UniqueHKey& operator=(const UniqueHKey&) = delete;
    UniqueHKey(UniqueHKey&& o) noexcept : k(std::exchange(o.k, nullptr)) {}
    UniqueHKey& operator=(UniqueHKey&& o) noexcept {
        if (this != &o) { reset(); k = std::exchange(o.k, nullptr); }
        return *this;
    }
    void reset(HKEY nk = nullptr) {
        if (k) RegCloseKey(k);
        k = nk;
    }
    explicit operator bool() const { return k != nullptr; }
};

struct UniqueScHandle {
    SC_HANDLE h = nullptr;
    UniqueScHandle() = default;
    explicit UniqueScHandle(SC_HANDLE handle) : h(handle) {}
    ~UniqueScHandle() { reset(); }
    UniqueScHandle(const UniqueScHandle&) = delete;
    UniqueScHandle& operator=(const UniqueScHandle&) = delete;
    UniqueScHandle(UniqueScHandle&& o) noexcept : h(std::exchange(o.h, nullptr)) {}
    UniqueScHandle& operator=(UniqueScHandle&& o) noexcept {
        if (this != &o) { reset(); h = std::exchange(o.h, nullptr); }
        return *this;
    }
    void reset(SC_HANDLE nh = nullptr) {
        if (h) CloseServiceHandle(h);
        h = nh;
    }
    explicit operator bool() const { return h != nullptr; }
};

struct UniqueDevInfo {
    HDEVINFO h = INVALID_HANDLE_VALUE;
    UniqueDevInfo() = default;
    explicit UniqueDevInfo(HDEVINFO handle) : h(handle) {}
    ~UniqueDevInfo() { reset(); }
    UniqueDevInfo(const UniqueDevInfo&) = delete;
    UniqueDevInfo& operator=(const UniqueDevInfo&) = delete;
    void reset(HDEVINFO nh = INVALID_HANDLE_VALUE) {
        if (h != INVALID_HANDLE_VALUE) SetupDiDestroyDeviceInfoList(h);
        h = nh;
    }
    explicit operator bool() const { return h != INVALID_HANDLE_VALUE; }
};

template <typename T>
struct ComPtr {
    T* ptr = nullptr;
    ComPtr() = default;
    explicit ComPtr(T* p) : ptr(p) {}
    ~ComPtr() { reset(); }
    ComPtr(const ComPtr&) = delete;
    ComPtr& operator=(const ComPtr&) = delete;
    ComPtr(ComPtr&& o) noexcept : ptr(std::exchange(o.ptr, nullptr)) {}
    ComPtr& operator=(ComPtr&& o) noexcept {
        if (this != &o) { reset(); ptr = std::exchange(o.ptr, nullptr); }
        return *this;
    }
    void reset(T* np = nullptr) {
        if (ptr) ptr->Release();
        ptr = np;
    }
    T** put() { reset(); return &ptr; }
    T* operator->() const { return ptr; }
    explicit operator bool() const { return ptr != nullptr; }
};

struct BstrGuard {
    BSTR s = nullptr;
    explicit BstrGuard(const wchar_t* text) : s(SysAllocString(text)) {}
    ~BstrGuard() { if (s) SysFreeString(s); }
    BstrGuard(const BstrGuard&) = delete;
    BstrGuard& operator=(const BstrGuard&) = delete;
    operator BSTR() const { return s; }
};

namespace reg {

inline std::optional<DWORD> read_dword(HKEY root, const wchar_t* subkey, const wchar_t* value) {
    DWORD data = 0;
    DWORD size = sizeof(data);
    DWORD type = 0;
    if (RegGetValueW(root, subkey, value, RRF_RT_REG_DWORD, &type, &data, &size) == ERROR_SUCCESS) {
        return data;
    }
    return std::nullopt;
}

inline std::optional<std::wstring> read_string(HKEY root, const wchar_t* subkey, const wchar_t* value) {
    constexpr DWORD kFlags = RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ | RRF_NOEXPAND;
    DWORD size = 0;
    if (RegGetValueW(root, subkey, value, kFlags, nullptr, nullptr, &size) != ERROR_SUCCESS || size == 0) {
        return std::nullopt;
    }
    std::wstring out(size / sizeof(wchar_t), L'\0');
    if (RegGetValueW(root, subkey, value, kFlags, nullptr, out.data(), &size) != ERROR_SUCCESS) {
        return std::nullopt;
    }
    while (!out.empty() && out.back() == L'\0') out.pop_back();
    return out;
}

inline LONG write_dword(HKEY root, const wchar_t* subkey, const wchar_t* value, DWORD data) {
    HKEY raw = nullptr;
    LONG rc = RegCreateKeyExW(root, subkey, 0, nullptr, REG_OPTION_NON_VOLATILE, KEY_SET_VALUE, nullptr, &raw, nullptr);
    if (rc != ERROR_SUCCESS) return rc;
    UniqueHKey key(raw);
    return RegSetValueExW(key.k, value, 0, REG_DWORD, reinterpret_cast<const BYTE*>(&data), sizeof(data));
}

inline LONG write_string(HKEY root, const wchar_t* subkey, const wchar_t* value, const std::wstring& data) {
    HKEY raw = nullptr;
    LONG rc = RegCreateKeyExW(root, subkey, 0, nullptr, REG_OPTION_NON_VOLATILE, KEY_SET_VALUE, nullptr, &raw, nullptr);
    if (rc != ERROR_SUCCESS) return rc;
    UniqueHKey key(raw);
    const DWORD bytes = static_cast<DWORD>((data.size() + 1) * sizeof(wchar_t));
    return RegSetValueExW(key.k, value, 0, REG_SZ, reinterpret_cast<const BYTE*>(data.c_str()), bytes);
}

inline std::optional<std::vector<BYTE>> read_binary(HKEY root, const wchar_t* subkey, const wchar_t* value) {
    DWORD size = 0;
    if (RegGetValueW(root, subkey, value, RRF_RT_REG_BINARY, nullptr, nullptr, &size) != ERROR_SUCCESS || size == 0) {
        return std::nullopt;
    }
    std::vector<BYTE> out(size);
    if (RegGetValueW(root, subkey, value, RRF_RT_REG_BINARY, nullptr, out.data(), &size) != ERROR_SUCCESS) {
        return std::nullopt;
    }
    out.resize(size);
    return out;
}

inline LONG write_binary(HKEY root, const wchar_t* subkey, const wchar_t* value, const std::vector<BYTE>& data) {
    HKEY raw = nullptr;
    LONG rc = RegCreateKeyExW(root, subkey, 0, nullptr, REG_OPTION_NON_VOLATILE, KEY_SET_VALUE, nullptr, &raw, nullptr);
    if (rc != ERROR_SUCCESS) return rc;
    UniqueHKey key(raw);
    return RegSetValueExW(key.k, value, 0, REG_BINARY, data.empty() ? nullptr : data.data(), static_cast<DWORD>(data.size()));
}

inline LONG delete_value(HKEY root, const wchar_t* subkey, const wchar_t* value) {
    HKEY raw = nullptr;
    LONG rc = RegOpenKeyExW(root, subkey, 0, KEY_SET_VALUE, &raw);
    if (rc == ERROR_FILE_NOT_FOUND) return ERROR_SUCCESS;
    if (rc != ERROR_SUCCESS) return rc;
    UniqueHKey key(raw);
    rc = RegDeleteValueW(key.k, value);
    return (rc == ERROR_FILE_NOT_FOUND) ? ERROR_SUCCESS : rc;
}

inline std::wstring format_win32_error(DWORD code) {
    if (code == ERROR_SUCCESS) return L"OK";
    wchar_t* buf = nullptr;
    DWORD len = FormatMessageW(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr, code, 0, reinterpret_cast<LPWSTR>(&buf), 0, nullptr);
    std::wstring msg;
    if (len && buf) {
        msg.assign(buf, len);
        while (!msg.empty() && (msg.back() == L'\r' || msg.back() == L'\n' || msg.back() == L' '))
            msg.pop_back();
    } else {
        msg = L"Win32 error " + std::to_wstring(code);
    }
    if (buf) LocalFree(buf);
    return msg;
}

} // namespace reg

namespace str {

inline std::wstring utf8_to_wide(std::string_view s) {
    if (s.empty()) return {};
    int sz = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (sz <= 0) return {};
    std::wstring out(static_cast<size_t>(sz), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), sz);
    return out;
}

inline std::string wide_to_utf8(std::wstring_view w) {
    if (w.empty()) return {};
    int sz = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    if (sz <= 0) return {};
    std::string out(static_cast<size_t>(sz), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), out.data(), sz, nullptr, nullptr);
    return out;
}

} // namespace str

namespace proc {

inline bool run_hidden(std::wstring cmdline, DWORD timeout_ms = 20000) {
    if (cmdline.empty()) return false;
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, cmdline.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        return false;
    }
    UniqueHandle hp(pi.hProcess), ht(pi.hThread);
    if (WaitForSingleObject(hp.h, timeout_ms) != WAIT_OBJECT_0) return false;
    DWORD code = 1;
    GetExitCodeProcess(hp.h, &code);
    return code == 0;
}

inline bool run_hidden_ps(const std::wstring& ps_cmd, DWORD timeout_ms = 30000) {
    return run_hidden(
        L"powershell.exe -NoProfile -NonInteractive -ExecutionPolicy Bypass -Command \"" + ps_cmd + L"\"",
        timeout_ms);
}

} // namespace proc

namespace fs {

inline std::filesystem::path app_data_dir(const wchar_t* subdir = nullptr) {
    std::filesystem::path base;
    wchar_t* prog_data = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_ProgramData, 0, nullptr, &prog_data)) && prog_data) {
        base = std::filesystem::path(prog_data) / L"FuckWindowsBai";
        CoTaskMemFree(prog_data);
    } else {
        base = std::filesystem::current_path();
    }
    if (subdir && subdir[0]) base /= subdir;
    std::error_code ec;
    std::filesystem::create_directories(base, ec);
    return base;
}

} // namespace fs
} // namespace maxopt
