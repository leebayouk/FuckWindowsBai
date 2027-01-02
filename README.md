<div align="center">

# FuckWindowsBai

**Native C++20 Windows 10/11 Gaming Optimizer, EcoQoS Game Booster & 32-Fix Troubleshooter**

*One-time run. Zero background residency. Zero Electron overhead. Vanguard, EAC & BattlEye Safe. 100% reversible.*

[![Latest Release](https://img.shields.io/github/v/release/leebayouk/FuckWindowsBai?style=flat-square&color=22c55e)](https://github.com/leebayouk/FuckWindowsBai/releases/latest)
[![Platform](https://img.shields.io/badge/Platform-Windows%2010%20%2F%2011%20x64-1f2937?style=flat-square)](https://github.com/leebayouk/FuckWindowsBai/releases)
[![Engine](https://img.shields.io/badge/C%2B%2B20-Win32%20%7C%20D3D11%20DXGI%20Direct2D-1f2937?style=flat-square)](CMakeLists.txt)
[![Anti-Cheat](https://img.shields.io/badge/Anti--Cheat-Vanguard%20%7C%20EAC%20%7C%20BattlEye%20Safe-22c55e?style=flat-square)](#safety--reversibility)

<br />

<img src="assets/preview.png" alt="FuckWindowsBai v4.1.0 UI Preview" width="900" />

</div>

---

## Why FuckWindowsBai?

Most Windows optimizers are either opaque batch scripts with no rollback or bloated web-wrapped apps that stay resident in RAM. **FuckWindowsBai** is a single, standalone native C++20 executable built to run on demand, apply boot-safe gaming and responsiveness optimizations, boost active game sessions, and exit cleanly with zero background tray processes.

- **D3D11 DXGI Flip-Model UI:** Dark Slate Direct2D + DirectWrite interface with VSync QPC frame timing, 0% idle CPU, **Simple Mode** (clean 4-tab view) & **Advanced Mode** (full 6-tab suite), optional Windows 11 Mica backdrop, Reduced Motion support, `Ctrl+K` Command Palette, native cursor feedback, 380ms tooltip dwell delay, and 4 accent themes.
- **70 Boot-Safe Optimization Modules:** Covers CPU scheduling, kernel latency, live PCI-filtered NVIDIA & AMD GPU tuning, physical-only NIC/TCP/DNS tuning (virtual/VPN adapters automatically skipped), RAM & NVMe I/O, Windows debloating, Daily Apps (Discord, Steam, Chrome/Brave/Edge, Spotify, Riot/Epic), and an on-demand **Bloatware Antivirus Uninstaller** (360 Total Security, McAfee, Avast, AVG, Norton, plus custom names via `custom_av_names.txt`).
- **Active Game Booster & Per-Game Optimizer:** Scans Steam, Epic, Riot, GOG, Xbox, and Custom `.exe` titles. Offers 1-click **Boost Game** (Standby RAM purge, DNS flush, EcoQoS background hog throttling, and live High+HighQoS priority boost without auto-launching), **High-Perf GPU**, **IFEO High CPU & I/O Priority** (including PUBG `TslGame.exe`), **Disable Fullscreen Optimizations**, and **Windows Defender Folder Exclusions**, while strictly sparing Discord, IDM, OBS/RecBai, and anti-cheats.
- **Hardware-Aware Safety Guards:** Automatically detects battery laptops, 8 GB / 16 GB / 32 GB+ RAM tiers, and SSD vs. HDD storage so one-click presets skip tweaks that hurt battery life, low-RAM stability, or mechanical drives.
- **32 One-Click Troubleshooter Repairs:** Instantly recover Settings -> Devices crash, Snip & Sketch (`Win+Shift+S`), Discord/Steam/Spotify video playback, AMD RX 580 / DX12 FSR 3 Frame Generation, Microsoft Store/Xbox, Audio, Network/Winsock, Wi-Fi/Hotspot, Clock/NTP, Sleep/Power Plans, Xbox Game Bar, Notifications, OneDrive, Context Menu, Webcam/Mic privacy, Pagefile/OOM, Disk/NVMe, VPN/Firewall/LAN, RDP/WMI, Mouse/Keyboard defaults, Icon/Thumb cache, GPU/MPO/HAGS, USB power, Defender, VALORANT `VAN -81` / Riot Vanguard (`vgc`), Easy Anti-Cheat (`EAC`) / BattlEye, Steam/Riot/Epic launchers, and DISM + SFC.
- **Exact Rollback, Drift Recovery & Verified Auto-Updater:** Snapshots `REG_DWORD`, `REG_SZ`, and `REG_BINARY` values, service start types, and app configs (auto-rotating the 10 newest snapshots), exports/imports portable `.json` tweak profiles, tracks post-Windows-Update drift (`--reapply-drifted`), and verifies GitHub Release updates via Windows CNG **SHA-256** (`SHA256SUMS.txt`) before installing.

---

## Feature Overview

| Section | Mode | What's Included |
| :--- | :---: | :--- |
| **Home** | Simple & Advanced | **1-Click Safe Optimization** (Balanced Gaming Preset with Before vs. After comparison), **Game Boost**, **Lag Reduction**, **Cache Clean**, and **Live Game Booster (EcoQoS)** with **Throttle Hogs** & **Restore Prio** |
| **Performance** | Advanced | **CPU & Kernel** (Power Plan, Boost Ramp, MMCSS, Timer Resolution, BCD, IFEO for PUBG/VALORANT/CS2/Dota 2, Mitigations) · **GPU & Input** (Live PCI NVIDIA/AMD tuning, Safe MSI Mode, IRQ Affinity, Input/Audio/USB latency) · **Network** (Physical NIC Offloads, CUBIC/TCP/QoS, RSC/LSO, RSS, AFD/NDU, DNS Benchmark, Stack Reset) · **Memory & Storage** (Svchost, Standby Purge, Compression, NVMe Sleep Off, TRIM, Temp & Unreal Crash Cleanup) |
| **Debloat** | Advanced | **MS Apps & Shell** (Consumer AppX, Bloatware AV Remover + Custom AV List, Copilot/Recall, Ads, Visuals, Explorer Folder Auto-Discovery Fix & Classic Context Menu) · **Services & Tasks** (Telemetry Services, Deep Service Strip, Ultra Process Strip, Scheduled Tasks, WER/ETW) · **Defender & Updates** (Gaming Exclusions + optional manual controls) · **Daily Apps** (Discord Clean Exit, Steam WebHelper, Chromium Policies, Spotify, Riot/Epic, App Cache Cleaner) |
| **System Tools** | Simple (Repairs) & Advanced (All 6) | **Startup** (Task Manager synced with confirmation prompts on `System / AC` items) · **AppX** (Store package browser with confirmation prompts on `Protected` packages) · **Tasks** (Scheduled Task toggles) · **Repairs** (32 one-click fixes + System Restore) · **Monitor** (Display Refresh Rate Fix, SMBIOS RAM Speed/Dual-Channel & VBS/HVCI Bottleneck Check, Vanguard/FACEIT/EAC/BattlEye detection, Game Drive Health, GPU/PUBG/Unreal Shader & Crash Cleaner with MB preview, 4-sample ICMP Ping & Jitter sparkline, Top Background RAM Inspector + EcoQoS Throttler) · **Games** (Per-Game Optimizer with **Boost Game**, GPU, CPU, FSO & Defender Exclusions) |
| **Restore & Presets** | Simple & Advanced | **Restore Stock Windows** & **Selective Undo** · **Create / Open System Restore Point** · **Balanced & Competitive Presets** · **Export / Import Custom Profiles (`.json`)** · **Tweak Drift Detector & Re-Apply Drifted** |
| **Settings** | Simple & Advanced | **Simple / Advanced Mode** · **4 Accent Color Presets** (Emerald, Steel Blue, Amber, Monochrome) · **Win11 Mica Backdrop** & **Reduced Motion** · **Scheduled Maintenance** (Auto-Reapply Logon, Auto-Reapply Launch, Weekly Cache Clean) · **CNG SHA-256 Auto-Updater**, **Scrollable Session Log**, **Edit Custom AV List**, and **What's New** |

### Keyboard Shortcuts & CLI

| Input | Action |
| :---: | :--- |
| `Ctrl+1` – `Ctrl+6` | Switch sidebar tabs (`Ctrl+1`–`Ctrl+4` in Simple Mode; `Ctrl+1`–`Ctrl+6` in Advanced Mode) |
| `Ctrl+K` | Open Quick Command Palette (jump to any tweak, repair, game, profile, or EcoQoS action) |
| `Ctrl+F` | Focus global top-bar search across all 70 modules |
| `Ctrl+V` / `Ctrl+Backspace` | Paste into or clear any search, ping host, or Command Palette input |
| `Up` / `Down` / `Enter` / `Space` | Navigate visible tweak cards, apply/revert focused tweak, expand inline details, or scroll modals (`PgUp`/`PgDn`/`Home`/`End`) |
| `Esc` | Clear search/filter view or close any open modal |
| `FuckWindowsBai.exe --reapply-drifted` | Headless one-shot run: inspects live system, re-applies drifted baseline tweaks, logs results, and exits |
| `FuckWindowsBai.exe --balanced` / `--clean` / `--revert-all` | Headless CLI presets for Balanced Optimization, shader/temp cleanup, or full snapshot rollback |

---

## Quick Start

1. Download **`FuckWindowsBai-v4.1.0-win64.zip`** from the [Releases](https://github.com/leebayouk/FuckWindowsBai/releases/latest) page.
2. Extract `FuckWindowsBai.exe` to any folder and run it (Administrator elevation is requested automatically).
3. Click **Start 1-Click Safe Optimization** on **Home** (a Restore Point and local rollback snapshot are created automatically), or switch to **Advanced Mode** to tune individual categories and configure per-game optimizations.
4. Before launching PUBG, VALORANT, or other FPS games, click **Throttle Hogs** on **Home** (or **Boost Game** under **System Tools -> Games**) to free Standby RAM and put background browsers/updaters into EcoQoS without closing Discord or IDM. Click **Restore Prio** when done.

---

## Safety & Reversibility

- **Boot-Loop & Corruption Hardened:** PCIe MSI Mode skips legacy USB (`EHCI`/`OHCI`/`UHCI`) and Basic Display adapters; `TrustedInstaller` ACL takeover is blocked on boot-critical and protected Windows services; Temp cleanup skips files modified within the last 60 minutes; and Explorer/OneDrive repairs relaunch non-elevated via shell token duplication.
- **Vanguard, EAC & BattlEye Safe:** Default recommended tweaks never disable `vgc`/`vgk`, `EasyAntiCheat`, `EasyAntiCheat_EOS`, `BEService`, kernel integrity, TPM, or Secure Boot. Optional aggressive tweaks and protected Startup/AppX overrides require explicit confirmation.
- **Daily Workflow Protected:** `DevicesFlowUserSvc` / `CDPSvc` (Windows Settings -> Devices), `CaptureService` (`Win+Shift+S`), `cbdhsvc` (Clipboard History), `W32Time`, `Winmgmt`, and Discord Hardware Acceleration (for smooth clip playback) are preserved automatically.
- **One-Click Undo:** Every tweak has an individual toggle, every sub-tab has **Revert Category**, **Restore & Presets** offers **Selective Undo**, **Restore Stock Windows**, and **Open System Restore** (`rstrui.exe`), and CLI `--revert-all` works offline from any admin prompt.

---

## Building from Source

Requires **Windows 10/11**, **CMake 3.22+**, and **Visual Studio 2022+ (MSVC C++20)**.

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

Output binary: `build\Release\FuckWindowsBai.exe` (built with `/O2 /Oi /Ot /GL` and `/LTCG /OPT:REF /OPT:ICF`, validated by 518 C++20 unit tests).

---

<div align="center">

*Built with C++20, Win32, D3D11 DXGI Flip-Model, Direct2D, DirectWrite & Windows CNG · Automated MSVC builds & unit tests via GitHub Actions*

</div>
