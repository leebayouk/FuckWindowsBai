# FuckWindowsBai

Native C++20 Windows 10/11 debloater and max gaming optimizer with Vanguard-Safe defaults, live PCI GPU vendor auto-filtering (NVIDIA-only / AMD-only), deep Custom-OS process reduction, Daily Apps optimization, 14 one-click Troubleshooter repairs, full JSON + Restore Point rollback, animated action feedback, and a GitHub auto-updater with progress overlay.

## Navigation & Feature Overview (57 Modules + Live Tools)

1. **Performance (`Ctrl+1`):**
   - **CPU & Kernel:** High-Performance Power Plan, CPU Aggressive Boost Ramp & P-Core Scheduling, MMCSS Gaming Priority, Kernel RAM Resident / Power Throttling Off / Fast Startup Off, Global Timer Resolution, BCD Dynamic Tick Off, Competitive Game IFEO Priority, optional Spectre/Meltdown & C-State controls.
   - **GPU & Input (Auto-Filtered by Installed GPU):** PCIe MSI Mode, Per-Device IRQ CPU Core Affinity, HAGS + MPO-Off + DXGI Fullscreen, **NVIDIA** (P-State Lock + DPC + Telemetry, PowerMizer Max Perf + VRAM Refresh + Mid-Preemption Off, optional Deep Preemption/HDCP/VBlank) **OR AMD** (ULPS Off + FlipQueue=1 + ShaderCache + Anti-Lag, Deep Sleep Off + PCIe ASPM Off + Large Pages + Polaris Tessellation, optional Deep DMA/GFXOFF/Clock-Gating), Raw Input & HID Queue, StickyKeys/FilterKeys Traps Off & Fast Shutdown, USB Power-Save Off, Audio Subsystem Latency.
   - **Network:** Active NIC Low-Latency Tuning, TCP/IP & QoS Reserve Removal, NIC RSC/LSO & NetBIOS Off, Multi-Core RSS & TCP Retransmit, NDU Driver Leak Off & AFD Fast UDP Gaming Path, Live ICMP DNS Benchmark, One-Click Network Stack Reset.
   - **Memory & Storage:** Svchost Process Consolidation, Standby RAM Purge, SSD TRIM / 8.3 Off / Hibernation Off, NVMe/SATA Link Sleep Off & NTFS Pool / Prefetch Off, Temp + NVIDIA/AMD/DirectX Shader Cache Cleaner, optional Memory Compression Off (16 GB+ guarded).
2. **Debloat (`Ctrl+2`):**
   - **MS Apps & Shell:** Consumer AppX Strip, Game DVR/Copilot/Recall Policies (Snip & Sketch `Win+Shift+S` preserved), Edge/OneDrive Strip, Visual Effects Gaming Preset (ClearType preserved), Privacy/Ads/Spotlight Strip, Classic Context Menu & Explorer Snappiness, optional Xbox Overlay & Microsoft Store/Gaming Services removers.
   - **Services & Tasks:** Telemetry Services, Deep 16-Service Strip, **Ultra Custom-OS Process Strip** (11 per-user svchost templates + active `_xxxxx` instances + 22 discovery/sensor/VM daemons + prelaunch locks; `CaptureService` and `cbdhsvc` protected), ETW AutoLoggers & WER Off, SysMain, WSearch, 15 Telemetry Tasks, optional Xbox Services, Print Spooler, Bluetooth/Biometrics. Uses 3-stage SCM + elevated registry ownership fallback.
   - **Defender & Updates:** Defender Low-CPU Gaming Mode & Exclusions, optional Defender Disabler/Remover, optional Windows Update Disabler.
   - **Daily Apps:** Discord Gaming Optimizer (Clean Exit & Startup Off, Hardware Acceleration preserved for smooth clips), Steam Low-RAM & WebHelper Strip, Chromium Browsers Debloat (Chrome, Brave, Edge), Spotify Lightweight Mode, Riot Client & Epic Games Launcher Clean Exit, and Daily App Cache Cleaner.
3. **Live Tools (`Ctrl+3`):**
   - **Live Background Guard:** Quick toggles for `Game Booster`, `Auto-Purge RAM`, and `Purge Standby Now`.
   - **Startup Manager (Autoruns)**, **AppX Package Browser**, **Scheduled Task Manager**, and **Troubleshooter & Repair** (14 one-click repairs for Snip & Sketch, Discord/Spotify/Steam clips, Store/Xbox, Explorer/Search, Audio, Network, Windows Update, Printer/BT/Hello, DISM+SFC, GPU/MPO/HAGS, USB/Controller power, ClearType/Visuals, Defender Security, and Riot Vanguard/BCD).
4. **Profiles & Backups (`Ctrl+4`):** Hardware telemetry & Safe Gaming Optimization progress bar, `Apply Safe Preset`, `Revert All Tweaks`, `Audit Changed`, Portable JSON Profile Export/Import, System Restore Points, and Persistent Session Action Log.

Use **`Ctrl+F`** from anywhere to search globally across all categories or filter by `Changed`, `Reboot`, and `Optional`.

## Building on GitHub Actions
Push this repository to `https://github.com/leebayouk/FuckWindowsBai`:
- Every push to `main` compiles `FuckWindowsBai.exe`, runs all CTest unit tests, and uploads a downloadable `.zip` in the **Actions** tab.
- Pushing a version tag (for example `v2.5.3`) automatically builds, tests, and publishes a **GitHub Release** with `FuckWindowsBai-v2.5.3-win64.zip` and `SHA256SUMS.txt`.
