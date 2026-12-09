param(
    [switch]$Release,
    [switch]$TestOnly
)

$ErrorActionPreference = 'Stop'

$projectRoot = Split-Path -Parent $PSScriptRoot
$buildDir = Join-Path $projectRoot 'build'
$distDir = Join-Path $projectRoot 'dist'

New-Item -ItemType Directory -Force -Path $buildDir | Out-Null

$commonFlags = @(
    '-std=c17',
    '-Wall',
    '-Wextra',
    '-Wpedantic',
    '-Werror',
    "-I$(Join-Path $projectRoot 'include')"
)

$testExe = Join-Path $buildDir 'logic-tests.exe'
$testSources = @(
    (Join-Path $projectRoot 'tests\logic_tests.c'),
    (Join-Path $projectRoot 'src\geometry.c'),
    (Join-Path $projectRoot 'src\batch.c'),
    (Join-Path $projectRoot 'src\desktop_logic.c'),
    (Join-Path $projectRoot 'src\autostart.c'),
    (Join-Path $projectRoot 'src\toggle_state.c'),
    (Join-Path $projectRoot 'src\pin_logic.c'),
    (Join-Path $projectRoot 'src\pin_icon.c')
)

& gcc @commonFlags @testSources '-ladvapi32' '-o' $testExe
if ($LASTEXITCODE -ne 0) {
    exit $LASTEXITCODE
}

& $testExe
if ($LASTEXITCODE -ne 0) {
    exit $LASTEXITCODE
}

if ($TestOnly) {
    exit 0
}

if ($Release) {
    New-Item -ItemType Directory -Force -Path $distDir | Out-Null

    $resourceObject = Join-Path $buildDir 'app-resource.o'
    Push-Location (Join-Path $projectRoot 'resources')
    try {
        & windres '-O' 'coff' 'app.rc' $resourceObject
        if ($LASTEXITCODE -ne 0) {
            exit $LASTEXITCODE
        }
    } finally {
        Pop-Location
    }

    $applicationSources = @(
        (Join-Path $projectRoot 'src\main.c'),
        (Join-Path $projectRoot 'src\geometry.c'),
        (Join-Path $projectRoot 'src\batch.c'),
        (Join-Path $projectRoot 'src\desktop_logic.c'),
        (Join-Path $projectRoot 'src\toggle_state.c'),
        (Join-Path $projectRoot 'src\desktop_toggle.c'),
        (Join-Path $projectRoot 'src\autostart.c'),
        (Join-Path $projectRoot 'src\hotkey.c'),
        (Join-Path $projectRoot 'src\tray.c'),
        (Join-Path $projectRoot 'src\pin_logic.c'),
        (Join-Path $projectRoot 'src\pin_icon.c'),
        (Join-Path $projectRoot 'src\window_pin.c'),
        (Join-Path $projectRoot 'src\win32_util.c'),
        $resourceObject
    )
    $applicationExe = Join-Path $distDir 'screen-pilot.exe'
    $releaseFlags = @('-Os', '-s', '-municode', '-mwindows')
    $libraries = @('-ldwmapi', '-ladvapi32', '-lshell32', '-luser32', '-lgdi32')

    & gcc @commonFlags @releaseFlags @applicationSources @libraries '-o' $applicationExe
    if ($LASTEXITCODE -ne 0) {
        exit $LASTEXITCODE
    }

    Write-Output "Built $applicationExe"
}
