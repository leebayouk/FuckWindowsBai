#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class PowerPlanTweak : public ITweak {
public:
    std::wstring id() const override { return L"power_plan"; }
    std::wstring name() const override { return L"FuckWindows High-Performance Power Plan & Scheduler"; }
    std::wstring description() const override {
        return L"Creates a custom power scheme (0% core parking, PCIe ASPM off, USB suspend off) and sets Win32PrioritySeparation = 0x26.";
    }
    Category category() const override { return Category::Power; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
