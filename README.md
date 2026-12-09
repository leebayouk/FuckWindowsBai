# FuckWindowsBai

Native C++20 Windows 10/11 debloater and max gaming optimizer with Vanguard-Safe defaults, live PCI GPU vendor auto-filtering (NVIDIA-only / AMD-only), deep Custom-OS process reduction, Daily Apps optimization (Discord, Steam, Chrome/Brave/Edge, Spotify, Riot/Epic), full JSON + Restore Point rollback, and GitHub auto-updater.

## Navigation & Feature Overview (57 Modules + Live Tools)

1. **Dashboard (`Ctrl+1`):** Hardware telemetry strip, safe optimization progress bar, one-click `Apply Safe Preset`, `Revert All`, `Restore Point`, `Game Booster`, `Auto-Purge`, global search (`Ctrl+F`), and `Changed` / `Reboot` audit filters.
2. **Performance (`Ctrl+2`):**
   - **CPU & Kernel:** High-Performance Power Plan, CPU Aggressive Boost Ramp & P-Core Scheduling, MMCSS Gaming Priority, Kernel RAM Resident / Power Throttling Off / Fast Startup Off, Global Timer Resolution, BCD Dynamic Tick Off, Competitive Game IFEO Priority, optional Spectre/Meltdown & C-State controls.
   - **GPU & Input (Auto-Filtered by Installed GPU):** PCIe MSI Mode, Per-Device IRQ CPU Core Affinity, HAGS + MPO-Off + DXGI Fullscreen, **NVIDIA** (P-State Lock + DPC + Telemetry, PowerMizer Max Perf + VRAM Refresh + Mid-Preemption Off, optional Deep Preemption/HDCP/VBlank) **OR AMD** (ULPS Off + FlipQueue=1 + ShaderCache + Anti-Lag, Deep Sleep Off + PCIe ASPM Off + Large Pages + Polaris Tessellation, optional Deep DMA/GFXOFF/Clock-Gating), Raw Input & HID Queue, StickyKeys/FilterKeys Traps Off & Fast Shutdown, USB Power-Save Off, Audio Subsystem Latency.
   - **Network:** Active NIC Low-Latency Tuning, TCP/IP & QoS Reserve Removal, NIC RSC/LSO & NetBIOS Off, Multi-Core RSS & TCP Retransmit, NDU Driver Leak Off & AFD Fast UDP Gaming Path, Live ICMP DNS Benchmark, One-Click Network Stack Reset.
   - **Memory & Storage:** Svchost Process Consolidation, Standby RAM Purge, SSD TRIM / 8.3 Off / Hibernation Off, NVMe/SATA Link Sleep Off & NTFS Pool / Prefetch Off, Temp + NVIDIA/AMD/DirectX Shader Cache Cleaner, optional Memory Compression Off (16 GB+ guarded).
3. **Debloat (`Ctrl+3`):**
   - **MS Apps & Shell:** Consumer AppX Strip, Game DVR/Copilot/Recall Policies, Edge/OneDrive Strip, Visual Effects Gaming Preset (ClearType preserved), Privacy/Ads/Spotlight Strip, Classic Context Menu & Explorer Snappiness, optional Xbox Overlay & Microsoft Store/Gaming Services removers.
   - **Services & Tasks:** Telemetry Services, Deep 16-Service Strip, **Ultra Custom-OS Process Strip** (12 per-user svchost templates + active `_xxxxx` instances + 22 discovery/sensor/VM daemons + prelaunch locks), ETW AutoLoggers & WER Off, SysMain, WSearch, 15 Telemetry Tasks, optional Xbox Services, Print Spooler, Bluetooth/Biometrics. Uses 3-stage SCM + elevated registry ownership fallback to handle locked services.
   - **Defender & Updates:** Defender Low-CPU Gaming Mode & Exclusions, optional Defender Disabler/Remover, optional Windows Update Disabler.
   - **Daily Apps:** Discord Gaming Optimizer, Steam Low-RAM & WebHelper Strip, Chromium Browsers Debloat (Chrome, Brave, Edge), Spotify Lightweight Mode, Riot Client & Epic Games Launcher Clean Exit, and Daily App Cache Cleaner.
4. **Live Tools (`Ctrl+4`):** Startup Manager (Autoruns), AppX Package Browser, Scheduled Task Manager, and Troubleshooter & Repair (9 one-click fixes + System Restore).
5. **Profiles & Backups (`Ctrl+5`):** Portable JSON Profile Export/Import, System Restore Points, Live Game Booster & Auto-Purge Standby RAM controls, and Persistent Session Action Log.

Every tweak card includes a scrollable 4-section `?` guide (`What It Does`, `When Enabled`, `When Disabled`, `Safety & Vanguard`), and the footer includes a **What's New** modal showing the 3 most recent releases.

## Building on GitHub Actions
Push this repository to `https://github.com/leebayouk/FuckWindowsBai`:
- Every push to `main` compiles `FuckWindowsBai.exe`, runs all CTest unit tests, and uploads a downloadable `.zip` in the **Actions** tab.
- Pushing a version tag (for example `v2.5.1`) automatically builds, tests, and publishes a **GitHub Release** with `FuckWindowsBai-v2.5.1-win64.zip` and `SHA256SUMS.txt`.
