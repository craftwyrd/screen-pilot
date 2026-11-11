# Current Monitor Desktop Design

## Goal

Build a lightweight Windows tray utility in C that binds `Win+Shift+D`. The hotkey shows the desktop only on the monitor currently under the mouse pointer. Pressing the same hotkey again on that monitor restores exactly the windows minimized by the preceding invocation for that monitor.

## Scope

The first version provides:

- A native, console-free Win32 executable with no third-party or managed runtime dependency.
- A global `Win+Shift+D` hotkey.
- Monitor selection based on the mouse pointer at the moment the hotkey is received.
- Independent minimize/restore state for every monitor.
- A notification-area icon with `Start with Windows` and `Exit` commands.
- Per-user startup registration that does not require administrator rights.
- A command-line build script for the installed MinGW-w64 toolchain.

The first version does not provide a settings window, configurable shortcuts, automatic updates, an installer, animations, or persistence of pending restore batches across process restarts.

## User Interaction

The utility starts directly in the notification area and displays no main window.

When the user presses `Win+Shift+D`:

1. Read the current cursor position with `GetCursorPos`.
2. Resolve the monitor under that point with `MonitorFromPoint`.
3. Find that monitor's independent state by its display device name.
4. Prune closed windows and windows that are no longer minimized from the stored batch.
5. If the monitor has a non-empty pending batch, restore that batch.
6. Otherwise, enumerate and minimize the eligible windows assigned to that monitor, recording the resulting batch.

Moving the pointer to another monitor operates on that monitor's state and does not alter pending batches for other monitors.

The notification-area context menu contains:

- `Start with Windows`: checked when the current executable is registered in the current user's Run key. Selecting it toggles the setting.
- `Exit`: unregisters the hotkey, removes the notification icon, and terminates the process. It does not restore pending batches automatically.

Starting a second instance in the same Windows session exits immediately so that only one process owns the global hotkey and tray icon. The process uses a `Local\\CurrentMonitorDesktop.Singleton` named mutex; separate interactive sessions may each run their own instance.

## Window Assignment

`EnumWindows` supplies top-level windows in Z order. Each candidate is assigned to exactly one monitor by geometric overlap:

1. Obtain the extended frame rectangle through `DwmGetWindowAttribute(DWMWA_EXTENDED_FRAME_BOUNDS)`; fall back to `GetWindowRect` if DWM data is unavailable.
2. Intersect that rectangle with every attached monitor rectangle.
3. Select the monitor with the largest intersection area.
4. If multiple monitors have the same largest non-zero area, select the one containing the window rectangle's center point. If the center is not on one of the tied monitors, use the first tied monitor returned by monitor enumeration.

"Visible area" in this design means geometric screen coverage. It does not subtract portions covered by other windows.

Only windows assigned to the cursor's target monitor are included.

## Window Eligibility

A window is eligible only when all of the following are true:

- It is a top-level window and `IsWindowVisible` is true.
- It is not already minimized.
- It has a non-empty screen rectangle.
- It is not cloaked according to `DWMWA_CLOAKED` when that attribute is available.
- It is not owned by this utility's process.
- It is not the handle returned by `GetShellWindow`, nor a top-level Explorer shell window whose class is `Progman`, `WorkerW`, `Shell_TrayWnd`, or `Shell_SecondaryTrayWnd`. Class-name exclusions are applied only to windows owned by the shell process, avoiding accidental exclusion of unrelated applications that reuse a class name.
- It is not a `WS_EX_TOOLWINDOW` utility window unless it also has `WS_EX_APPWINDOW`.

Owned dialogs and ordinary application windows remain eligible. Windows that reject or ignore a minimize request are removed from the batch during later pruning and are never force-terminated.

## Minimize And Restore Semantics

For each target monitor, the utility records an ordered array of window handles. The array follows the top-to-bottom order returned by `EnumWindows`.

Minimization uses `ShowWindowAsync(hwnd, SW_MINIMIZE)` so an unresponsive application cannot block the utility's message loop. Eligible handles are recorded before the requests are issued because the API return value describes prior visibility rather than final success. A short delayed prune removes handles that did not become minimized.

Restoration processes the stored array from bottom to top using `ShowWindowAsync(hwnd, SW_RESTORE)`. Restoring the formerly frontmost window last best preserves the previous foreground ordering without globally rearranging unrelated windows. The utility may request foreground activation for the formerly frontmost restored window, but failure is acceptable because Windows restricts foreground changes.

After issuing restore requests, a short delayed verification removes handles that are no longer minimized. Handles that still exist and remain minimized stay in the monitor's pending batch, so another hotkey press retries them. If all restores succeed, the batch becomes empty and the next press starts a new minimize cycle.

Before restoration, each handle must still exist and still be minimized. Closed windows are discarded. A window manually restored by the user is discarded and will not be restored later even if the user subsequently minimizes it again.

A `SetWinEventHook` subscription for `EVENT_SYSTEM_MINIMIZEEND` removes manually restored windows from pending batches promptly. Defensive pruning also runs at every hotkey activation in case an event was missed.

New windows opened after a batch was minimized are not affected when that batch is restored.

## Monitor State

Each state entry contains:

- The monitor device name from `MONITORINFOEXW.szDevice`.
- A dynamically sized array of recorded `HWND` values.
- The count and capacity of that array.

Device names are used instead of raw `HMONITOR` handles because handles may change after a display configuration update. On `WM_DISPLAYCHANGE`, monitor geometry is read again on demand; pending batches remain keyed by device name so resolution changes and temporary reconnects can retain state when Windows keeps the same device name.

State is in memory only. Exiting or restarting the utility clears all pending batches.

## Process Architecture

The implementation is split into focused C modules:

- `main.c`: process entry point, single-instance mutex, hidden message window, message loop, startup and shutdown orchestration.
- `hotkey.c/.h`: global hotkey registration and dispatch.
- `desktop_toggle.c/.h`: per-monitor state, window enumeration, eligibility, monitor assignment, minimize/restore behavior, and WinEvent pruning.
- `tray.c/.h`: notification icon, context menu, and menu command dispatch.
- `autostart.c/.h`: current-user Run-key read and update operations.
- `win32_util.c/.h`: small shared Win32 helpers such as executable path retrieval and error formatting where needed.

There is one hidden top-level message window owned by the process. It receives `WM_HOTKEY`, notification-area callbacks, `WM_COMMAND`, `WM_DISPLAYCHANGE`, and the registered `TaskbarCreated` message used to recreate the tray icon after Explorer restarts.

All mutable state is owned by the message-loop thread. The WinEvent callback is registered out of context and delivers events through that thread's message queue, avoiding shared-state locks.

## Hotkey And Error Handling

The hotkey is registered with `RegisterHotKey` using `MOD_WIN | MOD_SHIFT | MOD_NOREPEAT` and virtual key `D`.

If registration fails, the utility shows one concise error dialog explaining that `Win+Shift+D` is unavailable, then exits. It does not run silently without its core function.

Other recoverable failures follow these rules:

- A tray icon creation failure shows an error and exits.
- A single window query or minimize/restore failure skips that window and continues.
- A startup registry write failure shows an error and leaves the menu check state unchanged.
- Failure to restore foreground focus does not show an error.
- Allocation failure aborts the current toggle operation without discarding an existing valid restore batch; a concise error is shown at most once for that activation.

## Startup Registration

The startup command is stored under:

`HKCU\Software\Microsoft\Windows\CurrentVersion\Run`

The value name is `CurrentMonitorDesktop`, and the data is the current executable's absolute path surrounded by quotes. Enabling startup creates or updates the value. Disabling startup removes only that named value. Registry access uses wide-character Win32 APIs.

The menu is checked only when the stored command resolves to the current executable path. Comparison removes one surrounding quote pair, expands environment variables when present, obtains normalized absolute paths with `GetFullPathNameW`, and compares case-insensitively. It does not require the target to exist. If the executable has moved, selecting the unchecked command rewrites the value to the new location.

## Build And Packaging

The project targets C17 and Unicode Win32 APIs. The build uses the available MinGW-w64 GCC toolchain and links only Windows system libraries, including `user32`, `shell32`, `dwmapi`, `advapi32`, and `gdi32` when required.

The release executable uses the Windows subsystem so no console window appears. A PowerShell build script produces a single executable in `dist/`. Debug builds retain symbols and warnings; release builds enable size optimization and strip symbols.

## Verification

Automated tests cover pure logic extracted from Win32 operations:

- Rectangle intersection area and cross-monitor ownership.
- Tie-breaking by window center.
- Independent state selection for multiple monitor device names.
- Batch pruning decisions for closed, restored, and still-minimized windows through injected status callbacks.
- Restore traversal order.
- Startup command quoting and equality checks.

The test executable is a console program compiled from the same C modules with Win32 calls behind small injectable function tables where needed.

Manual acceptance checks cover behavior that requires a real desktop session:

1. With two monitors containing different windows, trigger on monitor A and verify only A's assigned windows minimize.
2. Trigger on monitor B and verify A remains unchanged while B minimizes.
3. Trigger again on A and verify only A's recorded batch restores.
4. Place one window across both monitors and verify it follows the monitor containing the greater geometric area.
5. Restore one recorded window manually, minimize it manually again, then trigger the hotkey and verify the utility does not restore that window.
6. Open a new window after showing the desktop and verify restoring the batch leaves the new window unchanged.
7. Verify minimized-before-toggle windows remain minimized.
8. Verify maximized windows return maximized.
9. Toggle startup, sign out and back in, and verify the utility starts once.
10. Restart Explorer and verify the tray icon is recreated.
11. Launch a second copy and verify it exits without disrupting the running instance.
12. Close the utility through the tray menu and verify the hotkey is released.

## Success Criteria

The implementation is complete when it builds into one console-free executable, passes automated logic tests, and satisfies all manual acceptance checks on a Windows multi-monitor desktop without requiring administrator rights or an external runtime.
