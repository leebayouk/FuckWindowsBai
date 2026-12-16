#include "tweaks/audio_tweak.hpp"
#include "core/snapshot.hpp"
#include "core/win_raii.hpp"

#include <vector>

namespace maxopt {

namespace {
constexpr wchar_t kAudioDuckKey[] = L"Software\\Microsoft\\Multimedia\\Audio";
constexpr wchar_t kAudioClassRoot[] =
    L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e96c-e325-11ce-bfc1-08002be10318}";

std::vector<std::wstring> find_audio_power_keys() {
    std::vector<std::wstring> out;
    HKEY raw = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, kAudioClassRoot, 0, KEY_ENUMERATE_SUB_KEYS, &raw) != ERROR_SUCCESS) return out;
    UniqueHKey root(raw);

    wchar_t sub[64]{};
    for (DWORD i = 0; ; ++i) {
        DWORD len = 64;
        if (RegEnumKeyExW(root.k, i, sub, &len, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
        if (len != 4 || sub[0] < L'0' || sub[0] > L'9') continue;
        std::wstring pkey = std::wstring(kAudioClassRoot) + L"\\" + sub + L"\\PowerSettings";
        HKEY p_raw = nullptr;
        if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, pkey.c_str(), 0, KEY_QUERY_VALUE, &p_raw) == ERROR_SUCCESS) {
            RegCloseKey(p_raw);
            out.push_back(std::move(pkey));
        }
    }
    return out;
}

LONG write_bin_4(HKEY root, const wchar_t* subkey, const wchar_t* val, BYTE b0, BYTE b1, BYTE b2, BYTE b3) {
    HKEY raw = nullptr;
    LONG rc = RegCreateKeyExW(root, subkey, 0, nullptr, REG_OPTION_NON_VOLATILE, KEY_SET_VALUE, nullptr, &raw, nullptr);
    if (rc != ERROR_SUCCESS) return rc;
    UniqueHKey key(raw);
    const BYTE data[4] = {b0, b1, b2, b3};
    return RegSetValueExW(key.k, val, 0, REG_BINARY, data, 4);
}
} // namespace

TweakState AudioLatencyTweak::inspect(std::wstring& detail_out) {
    auto duck = reg::read_dword(HKEY_CURRENT_USER, kAudioDuckKey, L"UserDuckingPreference");
    bool duck_off = (duck && *duck == 3);
    auto pkeys = find_audio_power_keys();
    detail_out = std::wstring(duck_off ? L"Ducking disabled" : L"Default ducking") +
                 L" | " + std::to_wstring(pkeys.size()) + L" audio PowerSettings key(s)";
    return duck_off ? TweakState::Applied : TweakState::Default;
}

TweakResult AudioLatencyTweak::apply(SnapshotManager& snap) {
    snap.record_reg_dword(HKEY_CURRENT_USER, kAudioDuckKey, L"UserDuckingPreference");
    reg::write_dword(HKEY_CURRENT_USER, kAudioDuckKey, L"UserDuckingPreference", 3);

    size_t tuned = 0;
    for (const auto& pk : find_audio_power_keys()) {
        snap.record_reg_binary(HKEY_LOCAL_MACHINE, pk.c_str(), L"ConservationIdleTime");
        snap.record_reg_binary(HKEY_LOCAL_MACHINE, pk.c_str(), L"PerformanceIdleTime");
        snap.record_reg_binary(HKEY_LOCAL_MACHINE, pk.c_str(), L"IdlePowerState");
        if (write_bin_4(HKEY_LOCAL_MACHINE, pk.c_str(), L"ConservationIdleTime", 0xFF, 0xFF, 0xFF, 0xFF) == ERROR_SUCCESS &&
            write_bin_4(HKEY_LOCAL_MACHINE, pk.c_str(), L"PerformanceIdleTime", 0xFF, 0xFF, 0xFF, 0xFF) == ERROR_SUCCESS) {
            write_bin_4(HKEY_LOCAL_MACHINE, pk.c_str(), L"IdlePowerState", 0x00, 0x00, 0x00, 0x00);
            ++tuned;
        }
    }
    return {true, tuned > 0, L"Audio ducking disabled and " + std::to_wstring(tuned) + L" audio power-save key(s) disabled"};
}

TweakResult AudioLatencyTweak::revert(SnapshotManager& snap) {
    auto rec = snap.find_reg(HKEY_CURRENT_USER, kAudioDuckKey, L"UserDuckingPreference");
    if (rec && rec->existed) reg::write_dword(HKEY_CURRENT_USER, kAudioDuckKey, L"UserDuckingPreference", rec->dword_val);
    else reg::write_dword(HKEY_CURRENT_USER, kAudioDuckKey, L"UserDuckingPreference", 1);

    for (const auto& pk : find_audio_power_keys()) {
        auto restore_bin = [&](const wchar_t* val, BYTE b0, BYTE b1, BYTE b2, BYTE b3) {
            if (auto r = snap.find_reg(HKEY_LOCAL_MACHINE, pk.c_str(), val); r && r->existed && !r->bin_val.empty()) {
                reg::write_binary(HKEY_LOCAL_MACHINE, pk.c_str(), val, r->bin_val);
            } else {
                write_bin_4(HKEY_LOCAL_MACHINE, pk.c_str(), val, b0, b1, b2, b3);
            }
        };
        restore_bin(L"ConservationIdleTime", 0x0A, 0x00, 0x00, 0x00);
        restore_bin(L"PerformanceIdleTime", 0x0A, 0x00, 0x00, 0x00);
        restore_bin(L"IdlePowerState", 0x03, 0x00, 0x00, 0x00);
    }
    return {true, false, L"Restored Windows Audio ducking and idle power defaults"};
}

} // namespace maxopt
