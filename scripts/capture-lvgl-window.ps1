[CmdletBinding()]
param(
    [string]$Executable,
    [string]$CapturePath,
    [switch]$Start,
    [switch]$StopAfterCapture,
    [int]$ClientWidth = 0,
    [int]$ClientHeight = 0
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

if (!$Executable) {
    $Executable = Join-Path $PSScriptRoot '..\build\inkora-lvgl\apps\desktop\lvgl\aether_inkora_lvgl.exe'
}
if (!$CapturePath) {
    $CapturePath = Join-Path $PSScriptRoot '..\build\inkora-lvgl-window.png'
}
$inspect = Join-Path $PSScriptRoot 'inspect-inkora.ps1'
if (-not (Test-Path -LiteralPath $inspect -PathType Leaf)) {
    throw "Shared capture script was not found: $inspect"
}

& $inspect `
    -Executable $Executable `
    -WorkingDirectory (Split-Path -Parent ([IO.Path]::GetFullPath($Executable))) `
    -CapturePath $CapturePath `
    -Start:$Start `
    -StopAfterCapture:$StopAfterCapture `
    -ClientWidth $ClientWidth `
    -ClientHeight $ClientHeight
