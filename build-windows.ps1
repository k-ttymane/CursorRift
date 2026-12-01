# Native Windows build, using installed MSYS2 tools. No WSL or WiX required.
[CmdletBinding()]
param([switch]$Msi,[string]$MsysRoot = 'C:\msys64')
$ErrorActionPreference = 'Stop'
$bash = Join-Path $MsysRoot 'usr\bin\bash.exe'
if (!(Test-Path -LiteralPath $bash)) { throw 'MSYS2 not found; install it and the packages in README.md or pass -MsysRoot.' }
$names = @('MSYSTEM','MSYS2_PATH_TYPE','CHERE_INVOKING')
$old = @{}
foreach ($name in $names) { $old[$name] = [Environment]::GetEnvironmentVariable($name,'Process') }
Push-Location -LiteralPath $PSScriptRoot
try {
    $env:MSYSTEM = 'UCRT64'
    $env:MSYS2_PATH_TYPE = 'minimal'
    $env:CHERE_INVOKING = '1'
    if ($Msi) {
        & $bash -lc 'set -e; bash build-msi.sh'
    } else {
        & $bash -lc 'set -e; bash test.sh; bash build.sh'
    }
    if ($LASTEXITCODE -ne 0) { throw "CursorRift build failed (exit $LASTEXITCODE)." }
} finally {
    foreach ($name in $names) { [Environment]::SetEnvironmentVariable($name,$old[$name],'Process') }
    Pop-Location
}
