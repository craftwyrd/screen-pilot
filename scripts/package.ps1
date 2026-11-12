param(
    [Parameter(Mandatory = $true)]
    [ValidatePattern('^[A-Za-z0-9][A-Za-z0-9._-]*$')]
    [string]$Version
)

$ErrorActionPreference = 'Stop'

$projectRoot = Split-Path -Parent $PSScriptRoot
$distDir = Join-Path $projectRoot 'dist'
$applicationExe = Join-Path $distDir 'screen-pilot.exe'
if (-not (Test-Path -LiteralPath $applicationExe -PathType Leaf)) {
    throw 'Build the release first with scripts/build.ps1 -Release.'
}

$archiveName = "screen-pilot-$Version-windows-x64.zip"
$archivePath = Join-Path $distDir $archiveName
Compress-Archive -LiteralPath $applicationExe, (Join-Path $projectRoot 'README.md') `
    -DestinationPath $archivePath -CompressionLevel Optimal -Force

$checksums = foreach ($path in @($applicationExe, $archivePath)) {
    $hash = (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash.ToLowerInvariant()
    "$hash  $(Split-Path -Leaf $path)"
}
$checksums | Set-Content -LiteralPath (Join-Path $distDir 'SHA256SUMS.txt') -Encoding ascii

Write-Output "Packaged $archivePath"
