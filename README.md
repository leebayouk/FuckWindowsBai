<div align="center">

# FuckWindowsBai

**Native C++20 Windows 10/11 Gaming Optimizer, Debloater & 32-Fix Troubleshooter**

*One-time run. Zero background residency. Zero Electron overhead. Vanguard & EAC Safe. 100% reversible.*

[![Latest Release](https://img.shields.io/github/v/release/leebayouk/FuckWindowsBai?style=flat-square&color=22c55e)](https://github.com/leebayouk/FuckWindowsBai/releases/latest)
[![Platform](https://img.shields.io/badge/Platform-Windows%2010%20%2F%2011%20x64-1f2937?style=flat-square)](https://github.com/leebayouk/FuckWindowsBai/releases)
[![Engine](https://img.shields.io/badge/C%2B%2B20-Win32%20%7C%20D3D11%20DXGI%20Direct2D-1f2937?style=flat-square)](CMakeLists.txt)
[![Anti-Cheat](https://img.shields.io/badge/Anti--Cheat-Vanguard%20%26%20EAC%20Safe-22c55e?style=flat-square)](#safety--reversibility)

<br />

<img src="assets/preview.png" alt="FuckWindowsBai UI Preview" width="900" />

</div>

---

## Why FuckWindowsBai?

Most Windows optimizers are either opaque batch scripts with no rollback or bloated web-wrapped apps that stay resident in RAM. **FuckWindowsBai** is a single, standalone native C++20 executable designed to run on demand, apply clean system-level gaming and latency optimizations, and exit cleanly with zero background threads or tray processes.

- **D3D11 DXGI Flip-Model UI:** Sharp-cornered tactical Dark Slate Direct2D + DirectWrite interface with VSync QPC frame timing, 0% idle CPU, tactile button press & click pulses, laser apply scanners, completion light-sweeps with animated vector checkmarks, smooth tab glide transitions, and 4 accent themes.
- **70 Targeted Optimization Modules:** Covers CPU scheduling, kernel latency, vendor-specific GPU tuning (auto-filtered via live PCI detection for NVIDIA or AMD), NIC/TCP tuning, RAM/storage I/O, Windows debloating, and Daily Apps (Discord, Steam, Chrome/Brave/Edge, Spotify, Riot/Epic).
- **Hardware-Aware Smart Preset:** Automatically detects battery-powered laptops, 8 GB RAM systems, and SSD/NVMe drives so one-click optimization skips tweaks that hurt battery life or low-RAM stability.
- **32 One-Click Troubleshooter Repairs:** Instantly recover Settings -> Devices crash, Snip & Sketch (`Win+Shift+S`), Discord/Steam/Spotify video playback, Microsoft Store/Xbox, Audio, Network/Winsock, Wi-Fi/Hotspot, Clock/NTP, Sleep/Power Plans, Xbox Game Bar, Notifications, OneDrive, Context Menu, Webcam/Mic privacy, Pagefile/OOM, Disk/NVMe, VPN/Firewall/LAN, RDP/WMI, Mouse/Keyboard defaults, Icon/Thumb cache, GPU/MPO/HAGS, USB power, Defender, VALORANT `VAN -81` / Riot Vanguard (`vgc`), Easy Anti-Cheat (`EAC`)/BattlEye, Steam/Riot/Epic launchers, and DISM + SFC.
- **Post-Windows-Update Drift Recovery:** Tracks your applied baseline (`applied_baseline.json`), flags Windows Update resets with a top-bar amber `Drift: N` pill, and supports one-click **Re-Apply Drifted**, **Auto-Reapply on Launch**, or an optional one-shot **Auto-Reapply at Logon** scheduled task (`FuckWindowsBai.exe --reapply-drifted`) that silently restores drifted tweaks and exits immediately.
- **Full Snapshot Rollback & Built-In Auto-Updater:** Snapshots registry values, service start types, and app configs before changes, supports Windows System Restore Points, and updates directly from GitHub Releases with an animated progress overlay.

---

## Feature Overview

| Section | Shortcut | What's Included |
| :--- | :---: | :--- |
| **Performance** | `Ctrl+1` | **CPU & Kernel** (Power Plan, Boost Ramp, MMCSS, Timer Resolution, BCD, IFEO, Mitigations) · **GPU & Input** (Live PCI NVIDIA/AMD tuning, MSI Mode, IRQ Affinity, Input/Audio/USB latency) · **Network** (NIC Offloads, TCP/QoS, RSC/LSO, RSS, AFD/NDU, DNS Benchmark, Stack Reset) · **Memory & Storage** (Svchost, Standby Purge, Compression, NVMe Sleep Off, TRIM, Temp Cleanup) |
| **Debloat** | `Ctrl+2` | **MS Apps & Shell** (Consumer AppX, Copilot, Ads, Visuals, Explorer, Classic Context Menu) · **Services & Tasks** (Telemetry Services, Ultra Process Strip, Scheduled Tasks, WER/ETW) · **Defender & Updates** (Gaming Exclusions + optional manual controls) · **Daily Apps** (Discord Clean Exit, Steam WebHelper, Chromium Policies, Spotify, Riot/Epic, App Cache Cleaner) |
| **System Tools** | `Ctrl+3` | **Live System Health Readout** (Timer Resolution via `NtQueryTimerResolution`, Free RAM, Active Power Plan, Process Count) · **Startup** (Task Manager synced) · **AppX** (Store package browser) · **Tasks** (Scheduled Task toggles) · **Repairs** (32 one-click troubleshooter fixes + System Restore) · **Monitor** (GPU Shader Cache & Crash-Dump Cleaner, 4-sample ICMP Ping & Jitter Monitor, Top Background RAM Inspector) |
| **Profiles & Backups** | `Ctrl+4` | **Hardware-Aware Smart Preset** & **Safe Gaming Optimization** progress bar · **Tweak Drift Detector & Auto-Reapply** (Re-Apply Drifted, Auto-Reapply at Logon, Auto-Reapply on Launch) · **Accent Color Presets** (Emerald, Steel Blue, Amber, Monochrome) · **System Restore & Rollback Snapshots** · **Persistent Session Action Log** |

### Keyboard Shortcuts & CLI

| Input | Action |
| :---: | :--- |
| `Ctrl+1` – `Ctrl+5` | Switch between **Quick Start**, **Performance**, **Debloat**, **System Tools**, and **Profiles & Backups** |
| `Ctrl+K` | Open Quick Command Palette (jump to any tweak, repair, game, or booster action) |
| `Ctrl+F` | Focus global top-bar search across all modules |
| `Up` / `Down` / `Enter` / `Space` | Navigate visible tweak cards, apply focused tweak, or open its `?` guide |
| `Esc` | Clear search/filter view or close any open modal |
| `FuckWindowsBai.exe --reapply-drifted` | Headless one-shot run: inspects live system, re-applies any drifted baseline tweaks, logs results, and exits immediately |
| `FuckWindowsBai.exe --balanced` / `--clean` / `--revert-all` | Headless CLI presets for Balanced Optimization, shader/temp cleanup, or full snapshot rollback |

---

## Quick Start

1. Download **`FuckWindowsBai-v3.9.7-win64.zip`** from the [Releases](https://github.com/leebayouk/FuckWindowsBai/releases/latest) page.
2. Extract `FuckWindowsBai.exe` to any folder and run it (Administrator elevation is requested automatically).
3. *(Recommended)* Open **Profiles & Backups (`Ctrl+4`)** and click **Create Restore Point**.
4. Click **Apply Safe Preset** or tune individual categories under **Performance** and **Debloat**. Click **`?`** on any card for a full 4-section guide (What It Does, When Enabled, When Disabled, Safety & Requirements).
5. *(Optional)* Enable **Auto-Reapply at Logon** under **Profiles & Backups** to automatically restore your baseline if a Windows Update resets any applied tweaks.

---

## Safety & Reversibility

- **Vanguard, EAC & BattlEye Safe:** Default recommended tweaks never disable `vgc`/`vgk`, `EasyAntiCheat`, `BEService`, kernel integrity, TPM, or Secure Boot. Optional aggressive tweaks are flagged in amber (`Caution`), excluded from **Apply Safe Preset**, and require confirmation.
- **Daily Workflow Protected:** `DevicesFlowUserSvc` / `CDPSvc` (Windows Settings -> Devices), `CaptureService` (`Win+Shift+S`), `cbdhsvc` (Clipboard History), `W32Time`, `Winmgmt`, and Discord Hardware Acceleration (for smooth clip playback) are preserved automatically.
- **One-Click Undo:** Every tweak has an individual **Revert** button, every sub-tab has **Revert Category**, and **Profiles & Backups** includes **Revert All Tweaks** plus **Open System Restore** (`rstrui.exe`).

---

## Building from Source

Requires **Windows 10/11**, **CMake 3.22+**, and **Visual Studio 2022 (MSVC C++20)**.

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

Output binary: `build\Release\FuckWindowsBai.exe`

---

<div align="center">

*Built with C++20, Win32, D3D11 DXGI Flip-Model, Direct2D & DirectWrite · Automated MSVC builds & unit tests via GitHub Actions*

</div>
