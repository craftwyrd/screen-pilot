# Repository Guidelines

## Project Structure

This is a native Windows utility written in C. Application code is in `src/`, public headers are in `include/`, Windows resources and the manifest are in `resources/`, and the PowerShell build is in `scripts/build.ps1`. Tests live in `tests/`: `logic_tests.c` covers platform-independent logic and `desktop_smoke.c` exercises the running Windows application. Design notes and implementation plans are under `docs/superpowers/`. Generated output goes to `build/` and `dist/`.

## Build, Test, and Development

Install MinGW-w64 GCC and GNU `windres`, and make both available on `PATH`. Run commands from the repository root:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build.ps1 -TestOnly
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build.ps1 -Release
```

`-TestOnly` compiles and runs the logic tests. `-Release` runs those tests first, then builds `dist\screen-pilot.exe`. The desktop smoke test is a separate Windows integration test and requires the utility to be running; it is not invoked by these script options.

## Coding Style

Use C17, four-space indentation, and keep the build warning-clean: it enables `-Wall -Wextra -Wpedantic -Werror`. Follow existing naming: `snake_case` functions and variables, `Dt`-prefixed types, and `dt_`-prefixed project functions. Put declarations in matching headers under `include/`; keep Windows API integration in the existing application modules. Use wide-character Windows APIs where the surrounding code does.

## Testing Guidelines

Add focused cases to `tests/logic_tests.c`, using `test_<behavior>` names and the existing `EXPECT_*` helpers. Run `-TestOnly` after logic changes. For changes to window enumeration, hotkeys, or monitor behavior, also run `desktop_smoke.c` on Windows with the application active and a suitable multi-monitor setup.

## Commits and Pull Requests

The repository history currently contains only an initial commit, so no commit convention is established. Use a short imperative subject that names the change. Pull requests should explain user-visible behavior, summarize implementation choices, list the tests run, and include screenshots only when they clarify a visible change. Link related issues when available.

## Configuration and Safety

Keep startup registration per-user and avoid requiring elevation. Do not commit generated executables from `build/` or `dist/`; see `.gitignore`.
