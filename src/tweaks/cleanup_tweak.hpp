#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class TempCacheCleanupTweak : public ITweak {
public:
    std::wstring id() const override { return L"temp_shader_cleanup"; }
    std::wstring name() const override { return L"Clean Temp Files, DirectX Shader Cache & Crash Dumps"; }
    std::wstring description() const override {
        return L"Removes stale files from %TEMP%, Windows\\Temp, D3DSCache, and CrashDumps to free disk space and clear corrupt shaders.";
    }
    std::wstring what_it_does() const override {
        return L"Scans user %TEMP%, C:\\Windows\\Temp, %LOCALAPPDATA%\\D3DSCache, and %LOCALAPPDATA%\\CrashDumps, deleting unlocked temporary and cached shader files while safely skipping any files currently in use.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Never touches game installs, saves, or configs. Note: games will rebuild fresh DirectX shaders on next launch (normal brief warmup).";
    }
    Category category() const override { return Category::MemoryCleanup; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
