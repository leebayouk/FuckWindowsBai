#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class CustomOsProcessStripTweak : public ITweak {
public:
    std::wstring id() const override { return L"custom_os_proc_strip"; }
    std::wstring name() const override { return L"Ultra Custom-OS Process Strip (Per-User Hosts, Discovery & Prelaunch)"; }
    std::wstring description() const override {
        return L"Disables 11 per-user svchost templates (CDPUserSvc/OneSyncSvc/etc.), 22 discovery/sensor/VM services, and GameBarPresenceWriter/Edge prelaunch. Preserves Snip & Sketch (Win+Shift+S).";
    }
    std::wstring what_it_does() const override {
        return L"Stops and disables 11 safe per-user template services AND their active _xxxxx user-session instances (CDPUserSvc, OneSyncSvc, UserDataSvc, UnistoreSvc, PimIndexMaintenanceSvc, BcastDVRUserService, DevicesFlowUserSvc, PrintWorkflowUserSvc, MessagingService, ConsentUxUserSvc, PenService), disables 22 idle system/UPnP/sensor/Hyper-V-guest services, and blocks GameBarPresenceWriter and Edge prelaunch. Explicitly excludes CaptureService and background UWP lockouts so Snip & Sketch (Win+Shift+S) keeps working.";
    }
    std::wstring on_enable_info() const override {
        return L"Takes effect immediately for stopped services and fully after reboot. Disables 11 safe per-user svchost template services AND their active _xxxxx user-session instances, disables 22 idle discovery/sensor/Hyper-V guest services (using elevated registry ownership automatically if SCM returns Access Denied), and blocks GameBarPresenceWriter/Edge prelaunch. Cuts 15-25 extra background processes while keeping Snip & Sketch (Win+Shift+S), Clipboard History, Audio, Network, Defender, and Store working.";
    }
    std::wstring on_disable_info() const override {
        return L"Restores original start types on all per-user templates and system services and reverts prelaunch keys from your snapshot. Reboot to bring them back.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Preserves Snip & Sketch (CaptureService / Win+Shift+S), Clipboard History (cbdhsvc), Push Notifications, Audio, Networking, Defender, and Store. Pair with Svchost Consolidation and reboot to reach ~45-65 idle processes. Fully reversible.";
    }
    Category category() const override { return Category::ServicesTasks; }
    bool requires_reboot() const override { return true; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
