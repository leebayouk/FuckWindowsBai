#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class CustomOsProcessStripTweak : public ITweak {
public:
    std::wstring id() const override { return L"custom_os_proc_strip"; }
    std::wstring name() const override { return L"Ultra Custom-OS Process Strip (Per-User Hosts, Discovery & Prelaunch)"; }
    std::wstring description() const override {
        return L"Disables 8 per-user svchost templates (OneSyncSvc/UserDataSvc/etc.), 21 discovery/sensor/VM services, and Edge/TabletTip prelaunch. Preserves Settings -> Devices and Snip & Sketch.";
    }
    std::wstring what_it_does() const override {
        return L"Stops and disables 8 safe per-user template services AND their active _xxxxx user-session instances (OneSyncSvc, UserDataSvc, UnistoreSvc, PimIndexMaintenanceSvc, BcastDVRUserService, PrintWorkflowUserSvc, MessagingService, PenService), disables 21 idle system/UPnP/sensor/Hyper-V-guest services, and blocks Edge and TabletTip prelaunch (without touching WinRT ActivatableClassId keys). Explicitly preserves DevicesFlowUserSvc, CDPSvc/CDPUserSvc, ConsentUxUserSvc, CaptureService, and cbdhsvc so Settings -> Devices and Snip & Sketch keep working.";
    }
    std::wstring on_enable_info() const override {
        return L"Takes effect immediately for stopped services and fully after reboot. Disables 8 safe per-user svchost template services AND their active _xxxxx user-session instances, disables 21 idle discovery/sensor/Hyper-V guest services (using elevated registry ownership automatically if SCM returns Access Denied), and blocks Edge/TabletTip prelaunch. Cuts 12-20 extra background processes while keeping Settings -> Devices, Snip & Sketch (Win+Shift+S), Clipboard History, Audio, Network, Defender, and Store working.";
    }
    std::wstring on_disable_info() const override {
        return L"Restores original start types on all per-user templates, active user instances, and system services and reverts prelaunch keys from your snapshot. Reboot to bring them back.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Preserves Windows Settings -> Devices (DevicesFlowUserSvc, CDPSvc/CDPUserSvc, ConsentUxUserSvc), Snip & Sketch (CaptureService), Clipboard History (cbdhsvc), Push Notifications, Audio, Networking, Defender, and Store. Fully reversible.";
    }
    Category category() const override { return Category::ServicesTasks; }
    bool requires_reboot() const override { return true; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
