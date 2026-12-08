# FuckWindows

Native C++20 Vanguard-Safe Windows 10/11 gaming optimizer and debloater.

## Features
- **Vanguard-Safe Guardrails:** Never touches TPM, Secure Boot, HVCI/VBS, `bcdedit` integrity flags, `vgc`/`vgk`, Defender, EventLog, BFE, Store, or Gaming Services.
- **Snapshot & Rollback:** Saves original registry values, service start types, and power scheme GUID to `%ProgramData%\FuckWindows\snapshots\` and creates a Windows Restore Point before applying changes.
- **Power & Scheduler:** Custom high-performance power scheme (0% core parking, PCIe ASPM off, USB suspend off) and `Win32PrioritySeparation = 0x26`.
- **PCIe MSI Mode:** Enables `MSISupported = 1` on PCIe GPU, NIC, and USB xHCI controllers.
- **MMCSS & Active NIC Tuning:** Disables network throttling, raises `Tasks\Games` priority, sets `TcpAckFrequency = 1` and `TCPNoDelay = 1`, and disables EEE / Interrupt Moderation / Power Saving where supported.
- **Telemetry, Services, Tasks & Safe AppX:** Disables non-essential telemetry services/tasks, Game DVR, Copilot, Widgets, Bing Start search, and removes inbox consumer AppX bloat while keeping Game Mode ON and Store/Gaming components intact.
- **Standby RAM Purge:** On-demand standby list purge via `NtSetSystemInformation`.

## Building on GitHub Actions
Push this repository to GitHub:
- Every push to `main` builds `FuckWindows.exe` and uploads a downloadable `.zip` in the **Actions** tab.
- Pushing a version tag (for example `v1.0.0`) automatically builds and publishes a **GitHub Release** with `FuckWindows-v1.0.0-win64.zip` and `SHA256SUMS.txt`.
