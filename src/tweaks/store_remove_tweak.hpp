#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class StoreGamingRemoveTweak : public ITweak {
public:
    std::wstring id() const override { return L"remove_store_gaming"; }
    std::wstring name() const override { return L"Remove Microsoft Store & Gaming Services"; }
    std::wstring description() const override {
        return L"Removes Microsoft Store, StorePurchaseApp, GamingServices, XboxApp/TCUI packages and disables GamingServices & InstallService. Skipped by Apply All.";
    }
    std::wstring what_it_does() const override {
        return L"Removes and deprovisions Microsoft.WindowsStore, Microsoft.StorePurchaseApp, Microsoft.GamingServices, Microsoft.GamingApp, Microsoft.XboxIdentityProvider, and Microsoft.Xbox.TCUI for all users, and disables the GamingServices, GamingServicesNet, and InstallService background services.";
    }
    std::wstring safety_note() const override {
        return L"ADVANCED / OPTIONAL. VALORANT, Steam, and Epic Games do NOT need Microsoft Store or Gaming Services. Warning: Xbox Game Pass and Store-installed apps will stop working until reverted. Revert re-enables the services and runs wsreset -i to restore Microsoft Store.";
    }
    Category category() const override { return Category::AppsDebloat; }
    bool requires_reboot() const override { return true; }
    bool is_optional() const override { return true; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
