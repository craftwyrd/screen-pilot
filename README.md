# Screen Pilot

<p align="center">
  <img src="resources/screen-pilot.webp" alt="Screen Pilot" width="192">
</p>

<p align="center">A small, native Windows utility for showing and restoring the desktop one monitor at a time.</p>

Screen Pilot uses the mouse pointer to choose a monitor, then toggles the ordinary application windows assigned to that monitor. It stays in the notification area, works without administrator privileges, and keeps each monitor's restore state independent.

## Features

- Toggle the desktop on the monitor under the mouse pointer with `Win+Shift+D`.
- Restore exactly the windows minimized by the preceding toggle on that monitor.
- Keep separate minimize and restore batches for every connected monitor.
- Assign windows spanning multiple monitors to the monitor containing the largest part of the window.
- Ignore windows that were already minimized before the toggle.
- Remove windows from a pending restore batch when they are restored manually.
- Run from the notification area with an optional per-user `Start with Windows` setting.
- Use a single console-free executable with no external runtime dependency.

## Quick start

1. Download or build `screen-pilot.exe`.
2. Run it. The application starts in the notification area and does not open a main window.
3. Move the pointer to the monitor you want to control.
4. Press `Win+Shift+D` to minimize eligible application windows on that monitor.
5. Press `Win+Shift+D` again on the same monitor to restore the recorded batch.

Right-click the notification-area icon to enable or disable `Start with Windows`, or to exit the application.

### Behavior details

On every hotkey press, Screen Pilot checks the target monitor's current visible windows first. If any eligible windows are present, they become the new restore batch. If the monitor is already clear, Screen Pilot restores its pending batch instead.

The restore batches are held in memory only. Exiting the application clears them. Some elevated windows cannot be controlled by a non-elevated process because of Windows integrity-level restrictions.

## Build from source

### Requirements

- Windows
- MinGW-w64 GCC
- GNU `windres`
- Both compiler tools available on `PATH`

From the repository root, run:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build.ps1 -Release
```

The script runs the platform-independent logic tests first, then creates:

```text
dist\screen-pilot.exe
```

To compile and run only the logic tests:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build.ps1 -TestOnly
```

The desktop smoke test in `tests/desktop_smoke.c` is a separate Windows integration test. Run it with Screen Pilot active on a suitable multi-monitor desktop.

## How it works

The application owns a hidden Win32 message window. It registers the global hotkey, watches for display changes, manages the notification-area icon, and receives restore notifications. When the hotkey is pressed, the application:

1. Reads the current pointer position.
2. Resolves the monitor under the pointer.
3. Enumerates eligible top-level application windows.
4. Assigns each window to one monitor by geometric overlap.
5. Minimizes or restores the selected monitor's batch.

Monitor state is keyed by the Windows display device name, so pending batches can survive changes to monitor handles during display reconfiguration.

## Project layout

| Path | Purpose |
| --- | --- |
| `src/` | Win32 application code and platform-independent behavior |
| `include/` | Public headers shared by application modules and tests |
| `resources/` | Application manifest, icon, and Windows resource script |
| `scripts/build.ps1` | Test and Release build entry point |
| `tests/` | Logic tests and the desktop smoke test |
| `docs/superpowers/` | Design notes and implementation plans |

## Contributing

Keep changes focused and compatible with the existing C17/MinGW-w64 build. Before opening a pull request, run:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build.ps1 -TestOnly
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build.ps1 -Release
```

Changes involving window enumeration, hotkeys, or monitor behavior should also be checked with the desktop smoke test on a multi-monitor Windows desktop.

## License

This repository does not currently include a license file. Add a license before distributing Screen Pilot or accepting external contributions under defined terms.
