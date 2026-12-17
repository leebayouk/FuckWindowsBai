#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class BloatwareAvRemoverTweak : public ITweak {
public:
    std::wstring id() const override { return L"bloatware_av_remove"; }
    std::wstring name() const override { return L"Uninstall Bloatware Antivirus (360 Total Security, McAfee, Avast, AVG, Norton)"; }
    std::wstring description() const override {
        return L"Detects heavy third-party bloatware AVs (including 360 Total Security), runs their official uninstallers safely, cleans leftover startup/folders, and lets Windows Defender take over.";
    }
    std::wstring what_it_does() const override {
        return L"Scans Windows Uninstall registry keys and 360 install paths for resource-heavy bloatware AVs (360 Total Security, McAfee, Norton, Avast, AVG, Avira, Kaspersky, Bitdefender, Webroot, Trend Micro, Panda, Comodo, IObit, CCleaner, ByteFence, RAV, Segurazo, TotalAV, plus custom names in %ProgramData%\\FuckWindowsBai\\custom_av_names.txt), launches their official uninstallers first so kernel drivers unload safely, cleans leftover Run keys and folders, and writes a Safe Mode cleanup script if 360 Self-Protection blocks removal.";
    }
    std::wstring on_enable_info() const override {
        return L"Runs the official uninstaller for each detected bloatware AV (silent for MSI installers; interactive prompt for 360 Total Security since it has no silent switch), cleans leftover startup entries and folders, and generates a Safe Mode helper script if kernel self-protection blocks deletion. Windows Security/Defender resumes automatically after reboot.";
    }
    std::wstring on_disable_info() const override {
        return L"Uninstalled third-party antivirus suites are not automatically reinstalled; Windows Security provides built-in protection by default.";
    }
    std::wstring safety_note() const override {
        return L"OPTIONAL / ON-DEMAND (Vanguard-Safe). Strictly protects Windows Defender, Riot Vanguard, EAC, and BattlEye. Always runs the vendor uninstaller first so kernel minifilter drivers unload cleanly without BSODs. Reboot recommended after removal.";
    }
    Category category() const override { return Category::AppsDebloat; }
    bool requires_reboot() const override { return true; }
    bool is_optional() const override { return true; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
