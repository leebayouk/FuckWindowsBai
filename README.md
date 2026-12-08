# FuckWindowsBai

Native C++20 Windows 10/11 debloater and max gaming optimizer with Vanguard-Safe defaults, optional Windows Defender & Windows Update controls, full JSON + Restore Point rollback, and built-in GitHub auto-updater.

## Categories (27 Modules)
1. **MS Apps Debloat:** Consumer/Office/Teams AppX strip, optional Xbox Overlay/Phone Link strip, Copilot/Recall/Game DVR/Telemetry policies (Game Mode kept ON), Edge Background Boost & OneDrive strip.
2. **Services & Tasks:** Telemetry/Diagnostic services, Deep 16-service custom-OS strip, SysMain (SSD), Windows Search Indexer, optional Print Spooler & Bluetooth/Biometrics, 15 background telemetry scheduled tasks.
3. **Defender & Updates:** Defender Low-CPU Gaming Mode & game folder exclusions (keeps Defender ON), optional Windows Defender Disabler/Remover (requires Tamper Protection OFF), optional Windows Update Disabler (policies, services, tasks).
4. **CPU, Power & Kernel:** Custom High-Performance Power Plan & `Win32PrioritySeparation = 0x26`, MMCSS Gaming Priority, Kernel RAM Resident / Power Throttling Off / Fast Startup Off, Global Timer Resolution (`GlobalTimerResolutionRequests = 1`), Competitive Game High-Priority IFEO presets.
5. **GPU & Input Latency:** PCIe MSI Mode (GPU/NIC/USB xHCI), HAGS + MPO-Off + DXGI Fullscreen Opts, Mouse/Keyboard Raw Input & HID Queue Tuning, USB Power Management & Selective Suspend Off.
6. **Network:** Active NIC Low-Latency Tuning (`TCPNoDelay`, `TcpAckFrequency`, EEE/Interrupt Moderation Off), TCP/IP Stack & QoS Reserve Removal, Active NIC RSC/LSO & NetBIOS Overhead Off.
7. **Memory & Storage:** Svchost Process Consolidation, Standby RAM List Purge (`NtSetSystemInformation`), SSD TRIM / 8.3 Names Off / Hibernation Off, Temp / DirectX Shader Cache / Crash Dumps Cleaner.

## Building on GitHub Actions
Push this repository to `https://github.com/leebayouk/FuckWindowsBai`:
- Every push to `main` compiles `FuckWindowsBai.exe`, runs CTest unit tests, and uploads a downloadable `.zip` in the **Actions** tab.
- Pushing a version tag (for example `v2.0.0`) automatically builds, tests, and publishes a **GitHub Release** with `FuckWindowsBai-v2.0.0-win64.zip` and `SHA256SUMS.txt`.
