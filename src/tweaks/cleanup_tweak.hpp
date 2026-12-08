#pragma once
#include "core/tweak_base.hpp"

namespace maxopt {

class TempCacheCleanupTweak : public ITweak {
public:
    std::wstring id() const override { return L"temp_shader_cleanup"; }
    std::wstring name() const override { return L"Clean Temp, NVIDIA/AMD/DirectX Shader Caches & Crash Dumps"; }
    std::wstring description() const override {
        return L"Removes stale files from %TEMP%, Windows\\Temp, D3DSCache, NVIDIA DXCache/GLCache, AMD DxCache/GLCache, and CrashDumps.";
    }
    std::wstring what_it_does() const override {
        return L"Scans %TEMP%, C:\\Windows\\Temp, %LOCALAPPDATA%\\D3DSCache, %LOCALAPPDATA%\\NVIDIA\\DXCache, %LOCALAPPDATA%\\NVIDIA\\GLCache, %LOCALAPPDATA%\\NVIDIA Corporation\\NV_Cache, %LOCALAPPDATA%\\AMD\\DxCache, %LOCALAPPDATA%\\AMD\\GLCache, and %LOCALAPPDATA%\\CrashDumps, deleting unlocked stale files while skipping symlinks and in-use files.";
    }
    std::wstring safety_note() const override {
        return L"100% Vanguard-Safe. Never touches game installs, saves, or configs. Games will compile fresh GPU shaders on next launch (normal brief warmup, fixes stale-driver stutter).";
    }
    Category category() const override { return Category::MemoryStorage; }

    TweakState inspect(std::wstring& detail_out) override;
    TweakResult apply(SnapshotManager& snap) override;
    TweakResult revert(SnapshotManager& snap) override;
};

} // namespace maxopt
