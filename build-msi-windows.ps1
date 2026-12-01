[CmdletBinding()]
param([string]$MsysRoot = 'C:\msys64')
$ErrorActionPreference = 'Stop'
& (Join-Path $PSScriptRoot 'build-windows.ps1') -Msi -MsysRoot $MsysRoot
