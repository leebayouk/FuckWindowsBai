# FuckWindowsBai

Native C++20 Windows 10/11 debloater and max gaming optimizer with Vanguard-Safe defaults, full JSON + Restore Point rollback, Startup Manager (Autoruns), NVIDIA/AMD GPU latency tuning, DNS benchmarking, custom profile export/import, and built-in GitHub auto-updater.

## Categories (32 Modules + Startup Manager)
1. **MS Apps Debloat:** Consumer/Office/Teams AppX strip, optional Xbox Overlay/Phone Link strip, Copilot/Recall/Game DVR/Telemetry policies (Game Mode ON), Edge Background Boost & OneDrive strip, Classic Context Menu & Explorer Snappiness, optional Microsoft Store & Gaming Services remover.
2. **Services & Tasks:** Telemetry/Diagnostic services, Deep 16-service custom-OS strip, SysMain (SSD), Windows Search Indexer, optional Print Spooler & Bluetooth/Biometrics, 15 background telemetry scheduled tasks.
3. **Defender & Updates:** Defender Low-CPU Gaming Mode & game folder exclusions, optional Windows Defender Disabler/Remover, optional Windows Update Disabler.
4. **CPU, Power & Kernel:** Custom High-Performance Power Plan & `Win32PrioritySeparation = 0x26`, MMCSS Gaming Priority, Kernel RAM Resident / Power Throttling Off / Fast Startup Off, Global Timer Resolution, Competitive Game High-Priority IFEO presets.
5. **GPU & Input Latency:** PCIe MSI Mode, Per-Device Interrupt CPU Core Affinity (off Core 0), HAGS + MPO-Off + DXGI Fullscreen Opts, NVIDIA GTX 1050 Ti / 1650 P-State & DPC tuning, AMD RX 580 / Polaris ULPS-Off & FlipQueue=1 tuning, Mouse/Keyboard Raw Input & HID Queue Tuning, USB Power Management Off.
6. **Network:** Active NIC Low-Latency Tuning (`TCPNoDelay`, `TcpAckFrequency`, EEE/Interrupt Moderation Off), TCP/IP Stack & QoS Reserve Removal, NIC RSC/LSO & NetBIOS Off, Live ICMP DNS Benchmark & Fastest DNS Switcher, One-Click Network Stack Reset & Flush.
7. **Memory & Storage:** Svchost Process Consolidation, Standby RAM List Purge, SSD TRIM / 8.3 Names Off / Hibernation Off, Temp + NVIDIA/AMD/DirectX Shader Cache & Crash Dumps Cleaner.
8. **Startup Manager (Autoruns):** View and toggle all Registry Run apps and Auto-Start services (including `System / AC` tagged entries), with bulk **Disable All Safe** protection.

## Building on GitHub Actions
Push this repository to `https://github.com/leebayouk/FuckWindowsBai`:
- Every push to `main` compiles `FuckWindowsBai.exe`, runs CTest unit tests, and uploads a downloadable `.zip` in the **Actions** tab.
- Pushing a version tag (for example `v2.1.0`) automatically builds, tests, and publishes a **GitHub Release** with `FuckWindowsBai-v2.1.0-win64.zip` and `SHA256SUMS.txt`.
