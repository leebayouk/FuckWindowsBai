<div align="center">

# FuckWindowsBai

**Native C++20 Windows 10/11 Gaming Optimizer, Debloater & Live System Troubleshooter**

*Zero bloatware. Zero Electron overhead. Vanguard-Safe by default. 100% reversible.*

[![Latest Release](https://img.shields.io/github/v/release/leebayouk/FuckWindowsBai?style=flat-square&color=22c55e)](https://github.com/leebayouk/FuckWindowsBai/releases/latest)
[![Platform](https://img.shields.io/badge/Platform-Windows%2010%20%2F%2011%20x64-1f2937?style=flat-square)](https://github.com/leebayouk/FuckWindowsBai/releases)
[![Language](https://img.shields.io/badge/C%2B%2B-20%20%7C%20Direct2D-1f2937?style=flat-square)](CMakeLists.txt)
[![Anti-Cheat](https://img.shields.io/badge/Anti--Cheat-Vanguard%20%26%20EAC%20Safe-22c55e?style=flat-square)](#safety--reversibility)

<br />

<img src="assets/preview.png" alt="FuckWindowsBai UI Preview" width="900" />

</div>

---

## Why FuckWindowsBai?

Most Windows "optimizers" are either opaque batch scripts with no undo button or heavy web-wrapped apps that hog RAM themselves. **FuckWindowsBai** is a single, standalone native C++20 Direct2D executable built for competitive gamers who want lower latency, higher 1% lows, fewer background processes, and instant recovery if anything ever needs to be rolled back.

- **Lightweight Native UI:** Hardware-accelerated D3D11 + DXGI 1.2 Flip-Model Direct2D interface with VSync QPC animations (smooth scroll, slim auto-fading draggable scrollbars, smooth progress bars, hover fades, modal scale-in), zero idle CPU, and green/amber/red status indicators.
- **57 Targeted Modules + Live Tools:** Covers CPU scheduling, GPU vendor-specific latency (auto-filtered via live PCI detection for NVIDIA or AMD), NIC/TCP tuning, RAM/storage I/O, Windows debloating, and Daily Apps (Discord, Steam, Chrome/Brave/Edge, Spotify, Riot/Epic).
- **14 One-Click Troubleshooter Repairs:** Instantly restore Snip & Sketch (`Win+Shift+S`), Discord/Steam/Spotify video playback, Microsoft Store/Xbox, audio, network/Winsock, Windows Update, GPU/MPO/HAGS, USB power, Defender, or VALORANT `VAN -81` / Riot Vanguard (`vgc`).
- **Full Snapshot & Rollback:** Every registry value, service start type, and app config is snapshotted before modification, with Windows System Restore Point creation and JSON profile export/import.
- **Built-In Auto-Updater:** Checks GitHub Releases with an automatic rate-limit-free fallback, animated download progress overlay, and safe `.old` binary swap.

---

## Feature Overview

| Section | Shortcut | What's Included |
| :--- | :---: | :--- |
| **Performance** | `Ctrl+1` | **CPU & Kernel** (Power Plan, Boost Ramp, MMCSS, Timer Resolution, BCD, IFEO) · **GPU & Input** (Live PCI NVIDIA/AMD tuning, MSI Mode, Input Latency, Audio/USB) · **Network** (NIC Offloads, TCP/QoS, AFD/NDU, DNS Benchmark) · **Memory & Storage** (Standby Purge, Compression, NVMe Sleep Off, Temp Cleanup) |
| **Debloat** | `Ctrl+2` | **MS Apps & Shell** (Telemetry, Copilot, Ads, Visuals, Explorer) · **Services & Tasks** (Ultra Process Strip, Scheduled Tasks, WER/ETW, 3-stage Access-Denied service fallback) · **Defender & Updates** (Optional manual controls) · **Daily Apps** (Discord Clean Exit, Steam WebHelper, Chromium Policies, Spotify, Riot/Epic, App Cache Cleaner) |
| **Live Tools** | `Ctrl+3` | **One-Time Run Tools** (Startup Manager, AppX Browser, Scheduled Tasks, 14-Fix Troubleshooter), **Live System Health Readout**, and **Monitor** (GPU Shader Cache & Crash-Dump Cleaner, Live Ping & Jitter Monitor, Top Background RAM Inspector) · **Startup Manager** · **AppX Browser** · **Task Manager** · **Troubleshooter** (14 one-click repairs + System Restore) |
| **Profiles & Backups** | `Ctrl+4` | Hardware telemetry strip, **Safe Gaming Optimization** progress bar, **Apply Safe Preset**, **Revert All**, **Audit Changed**, **Hardware-Aware Smart Preset**, **Tweak Drift Detector & Auto-Reapply** (post-Windows-Update recovery, top-bar Drift pill, optional one-shot logon task & launch auto-reapply), **Accent Color Presets**, JSON Profile Export/Import, System Restore Point, and Session Log |

### Keyboard Shortcuts

| Shortcut | Action |
| :---: | :--- |
| `Ctrl+1` – `Ctrl+4` | Switch between **Performance**, **Debloat**, **Live Tools**, and **Profiles & Backups** |
| `Ctrl+F` | Focus global top-bar search across all 57 modules |
| `Up` / `Down` / `Enter` / `Space` | Navigate visible tweak cards, apply focused tweak, or open its `?` guide |
| `Esc` | Clear search/filter view or close any open modal |

---

## Quick Start

1. Download **`FuckWindowsBai-v2.9.2-win64.zip`** from the [Releases](https://github.com/leebayouk/FuckWindowsBai/releases/latest) page.
2. Extract `FuckWindowsBai.exe` to any folder and run it (Administrator elevation is requested automatically).
3. *(Recommended)* Open **Profiles & Backups (`Ctrl+4`)** and click **Create Restore Point**.
4. Click **Apply Safe Preset** or tune individual categories under **Performance** and **Debloat**. Click **`?`** on any card for a full 4-section guide (What It Does, When Enabled, When Disabled, Safety & Vanguard).

---

## Safety & Reversibility

- **Vanguard, EAC & BattlEye Safe:** Default recommended tweaks never disable `vgc`/`vgk`, kernel integrity, or required anti-cheat services. Optional aggressive tweaks are clearly flagged in amber (`Caution`) and excluded from **Apply Safe Preset**.
- **Snip & Sketch & Daily Apps Protected:** `CaptureService` (`Win+Shift+S`), `cbdhsvc` (Clipboard History), and Discord Hardware Acceleration (for smooth clip playback) are preserved automatically.
- **One-Click Undo:** Every tweak has an individual **Revert** button, every sub-tab has **Revert Category**, and **Profiles & Backups** includes **Revert All Tweaks** from your saved snapshot.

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

*Built with C++20, Win32, Direct2D & DirectWrite · Automated builds & unit tests via GitHub Actions*

</div>
