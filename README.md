# Current Monitor Desktop

A lightweight native Windows utility that toggles the desktop only on the monitor under the mouse pointer.

## Use

1. Run `dist\current-monitor-desktop.exe`.
2. Move the mouse pointer onto the target monitor.
3. Press `Win+Shift+D` to minimize the ordinary application windows assigned to that monitor.
4. Press `Win+Shift+D` again on the same monitor to restore that monitor's recorded batch.

Every press checks the target monitor's current visible windows first. If a new window is open there, that window is minimized and becomes the current restore batch. Restoration happens only when the target monitor is already clear of visible application windows.

Each monitor keeps an independent restore batch. A window spanning multiple monitors belongs to the monitor containing the largest part of its frame.

Right-click the notification-area icon to enable `Start with Windows` or exit the utility. Startup registration is per-user and does not require administrator rights.

## Build

Requirements: MinGW-w64 GCC and GNU `windres` on `PATH`.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build.ps1 -Release
```

The script runs the logic tests first and creates:

`dist\current-monitor-desktop.exe`

Run only the tests with:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build.ps1 -TestOnly
```

## Notes

- Pending restore batches are kept only in memory and are cleared when the utility exits.
- Windows that were already minimized are left unchanged.
- Windows restored manually after a toggle are removed from the pending batch.
- Some elevated application windows cannot be controlled by a non-elevated utility because of Windows integrity-level restrictions.
