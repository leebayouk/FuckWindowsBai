#include "tweaks/service_tweak.hpp"
#include "core/pure_logic.hpp"
#include "core/service_util.hpp"
#include "core/snapshot.hpp"

namespace maxopt {

ServiceDebloatTweak::ServiceDebloatTweak(
    std::wstring id, std::wstring name, std::wstring desc,
    std::wstring what, std::wstring on_enable, std::wstring on_disable, std::wstring safety,
    std::vector<std::wstring> services, bool optional)
    : id_(std::move(id)), name_(std::move(name)), desc_(std::move(desc)),
      what_(std::move(what)), on_enable_(std::move(on_enable)), on_disable_(std::move(on_disable)),
      safety_(std::move(safety)), services_(std::move(services)), optional_(optional) {}

bool ServiceDebloatTweak::is_protected_service(const std::wstring& svc) {
    return logic::is_protected_service_name(svc);
}

TweakState ServiceDebloatTweak::inspect(std::wstring& detail_out) {
    size_t present = 0;
    size_t disabled = 0;
    for (const auto& s : services_) {
        auto st = service_util::query_service_start_type(s.c_str());
        if (!st) continue;
        ++present;
        if (*st == SERVICE_DISABLED) ++disabled;
    }

    if (present == 0) {
        detail_out = L"None of these services are installed on this SKU";
        return TweakState::Applied;
    }
    detail_out = std::to_wstring(disabled) + L"/" + std::to_wstring(present) + L" services disabled";
    if (disabled == present) return TweakState::Applied;
    if (disabled > 0) return TweakState::Partial;
    return TweakState::Default;
}

TweakResult ServiceDebloatTweak::apply(SnapshotManager& snap) {
    size_t changed = 0;
    size_t locked = 0;
    bool used_reg = false;
    for (const auto& s : services_) {
        if (is_protected_service(s)) continue;

        auto orig = service_util::query_service_start_type(s.c_str());
        if (!orig) continue;
        snap.record_service(s, *orig);

        auto res = service_util::set_service_start_type(s.c_str(), SERVICE_DISABLED, true);
        if (res.ok) {
            ++changed;
            if (res.used_registry_fallback) used_reg = true;
        } else if (res.access_denied_locked) {
            ++locked;
        }
    }

    std::wstring msg = L"Disabled " + std::to_wstring(changed) + L" service(s)";
    if (used_reg) msg += L" (elevated registry ownership used; reboot recommended)";
    if (locked > 0) msg += L" | " + std::to_wstring(locked) + L" kernel-locked";
    return {changed > 0 || locked == 0, used_reg, msg};
}

TweakResult ServiceDebloatTweak::revert(SnapshotManager& snap) {
    size_t restored = 0;
    bool used_reg = false;
    for (const auto& s : services_) {
        if (is_protected_service(s)) continue;
        if (!service_util::query_service_start_type(s.c_str()).has_value()) continue;
        DWORD target = snap.find_service_start(s).value_or(SERVICE_DEMAND_START);
        if (target == SERVICE_DISABLED) target = SERVICE_DEMAND_START;

        auto res = service_util::set_service_start_type(s.c_str(), target, false);
        if (res.ok) {
            ++restored;
            if (res.used_registry_fallback) used_reg = true;
        }
    }
    return {true, used_reg, L"Restored start type on " + std::to_wstring(restored) + L" service(s)"};
}

} // namespace maxopt
