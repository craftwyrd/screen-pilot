# Current Monitor Desktop Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Build a console-free, single-executable Windows C utility that toggles only the windows belonging to the monitor under the mouse with `Win+Shift+D`, with independent restore batches and tray/startup controls.

**Architecture:** A single hidden Win32 message window owns the hotkey, tray icon, display-change message, and a timer used for delayed pruning. `desktop_toggle` owns all per-monitor in-memory batches and keeps Win32 calls behind small helpers so geometry/state decisions can be tested. Startup registration and tray commands are isolated from window enumeration.

**Tech Stack:** C17, Unicode Win32 API, MinGW-w64 GCC, `user32`, `shell32`, `dwmapi`, `advapi32`, `gdi32`, and a small console test executable for pure helpers.

---

### Task 1: Create the project skeleton and pure geometry/state tests

**Files:**
- Create: `include/geometry.h`
- Create: `src/geometry.c`
- Create: `tests/logic_tests.c`
- Create: `scripts/build.ps1`
- Create: `README.md`

- [ ] **Step 1: Write failing tests for rectangle overlap, tie-breaking, monitor state lookup, pruning, and restore order**

  The test executable should use a small fake window status table and assert that the target monitor is selected by largest intersection area, ties use the window center, state entries are independent by device name, stale handles are pruned, and restore traversal is reverse order.

- [ ] **Step 2: Run the tests and verify they fail because the helper API is absent**

  Run `powershell -ExecutionPolicy Bypass -File scripts/build.ps1 -TestOnly` after the skeleton exists. Expected result: compilation failure naming the missing helper functions.

- [ ] **Step 3: Implement the minimal portable helpers**

  `geometry.c` provides rectangle area/intersection and monitor-choice helpers. Keep monitor state and pruning helpers in the test file initially only if needed to isolate pure behavior; production state will move into `desktop_toggle.c` in the next task.

- [ ] **Step 4: Run the tests and verify they pass**

  Expected result: all named logic tests pass with no warnings.

### Task 2: Implement monitor-aware window batching

**Files:**
- Create: `include/desktop_toggle.h`
- Create: `src/desktop_toggle.c`
- Modify: `include/geometry.h`
- Modify: `src/geometry.c`
- Modify: `tests/logic_tests.c`

- [ ] **Step 1: Add failing tests for eligibility, monitor assignment, independent batches, and retry-on-failed-restore behavior**

  Test injected window records rather than real HWND calls. Include shell/tool/hidden/minimized exclusions, largest-area assignment, windows manually restored between hotkeys, and failed restore handles remaining pending.

- [ ] **Step 2: Run the focused tests and verify the new expectations fail**

  Run `powershell -ExecutionPolicy Bypass -File scripts/build.ps1 -TestOnly`; expected failures identify unimplemented batch operations.

- [ ] **Step 3: Implement production batch/state APIs**

  Add monitor state keyed by `MONITORINFOEXW.szDevice`, `EnumWindows` candidate filtering, DWM bounds fallback, geometric assignment, `ShowWindowAsync` calls, delayed pruning, and the out-of-context WinEvent hook callback that posts pruning back to the message window.

- [ ] **Step 4: Run all logic tests and verify they pass**

  Keep all pure decisions injectable; no test should require a visible desktop.

### Task 3: Implement startup registration and tray integration

**Files:**
- Create: `include/autostart.h`
- Create: `src/autostart.c`
- Create: `include/tray.h`
- Create: `src/tray.c`
- Create: `include/win32_util.h`
- Create: `src/win32_util.c`
- Modify: `tests/logic_tests.c`

- [ ] **Step 1: Add failing tests for command quoting, normalized path equality, and toggle state decisions**

- [ ] **Step 2: Run the focused tests and verify they fail**

- [ ] **Step 3: Implement current-user Run-key operations and notification-area menu helpers**

  Use wide APIs, quote the absolute executable path, compare paths case-insensitively after removing one quote pair and normalizing, and keep menu state unchanged when registry writes fail.

- [ ] **Step 4: Run all tests and verify they pass**

### Task 4: Wire the hidden message window and global hotkey

**Files:**
- Create: `src/hotkey.c`
- Create: `src/main.c`
- Create: `resources/app.rc`
- Modify: `scripts/build.ps1`
- Modify: `README.md`

- [ ] **Step 1: Implement the single-instance mutex and hidden window class**

  Use `Local\\CurrentMonitorDesktop.Singleton`; a second instance exits without touching the first instance.

- [ ] **Step 2: Register `Win+Shift+D`, tray callbacks, `TaskbarCreated`, display-change handling, and timers**

  Route hotkey activation through cursor-to-monitor resolution and the monitor batch API. Recreate the tray icon after Explorer restarts.

- [ ] **Step 3: Build the release executable**

  Run `powershell -ExecutionPolicy Bypass -File scripts/build.ps1 -Release`; expected output is `dist/current-monitor-desktop.exe` with no console subsystem.

- [ ] **Step 4: Run the test executable and inspect the PE subsystem/imports**

  Run the logic tests and verify the release binary is present, x64, and imports only the expected Windows system DLLs.

### Task 5: Manual smoke verification and handoff

**Files:**
- Modify: `README.md`

- [ ] **Step 1: Launch the release executable in the desktop session**

  Verify the tray icon appears and no console window opens.

- [ ] **Step 2: Exercise two-monitor minimize/restore behavior**

  Confirm cursor-selected independent monitor batches, cross-screen majority-area assignment, retry of still-minimized windows, and exclusion of newly opened windows.

- [ ] **Step 3: Exercise startup and Explorer recovery**

  Toggle startup from the tray menu and restart Explorer to confirm the icon is recreated.

- [ ] **Step 4: Record build and test commands in the README**

  Include the generated executable path and known limitations such as state being in-memory only.
