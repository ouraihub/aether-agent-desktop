[CmdletBinding()]
param(
    [string]$Executable,
    [string]$WorkingDirectory = '',
    [string]$CapturePath,
    [switch]$Start,
    [switch]$StopAfterCapture,
    [int]$ClientWidth = 0,
    [int]$ClientHeight = 0
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

if (-not ('InkoraCaptureNative' -as [type])) {
    Add-Type @'
using System;
using System.Runtime.InteropServices;
using System.Text;

public static class InkoraCaptureNative {
    [StructLayout(LayoutKind.Sequential)]
    public struct RECT {
        public int Left;
        public int Top;
        public int Right;
        public int Bottom;
    }

    [StructLayout(LayoutKind.Sequential)]
    public struct POINT {
        public int X;
        public int Y;
    }

    public delegate bool EnumWindowsCallback(IntPtr window, IntPtr data);

    [DllImport("user32.dll")]
    public static extern bool EnumWindows(EnumWindowsCallback callback, IntPtr data);

    [DllImport("user32.dll")]
    public static extern uint GetWindowThreadProcessId(IntPtr window, out uint processId);

    [DllImport("user32.dll")]
    public static extern bool IsWindowVisible(IntPtr window);

    [DllImport("user32.dll")]
    public static extern bool GetWindowRect(IntPtr window, out RECT rect);

    [DllImport("user32.dll")]
    public static extern bool GetClientRect(IntPtr window, out RECT rect);

    [DllImport("user32.dll")]
    public static extern bool ClientToScreen(IntPtr window, ref POINT point);

    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    public static extern int GetWindowTextLength(IntPtr window);

    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    public static extern int GetWindowText(IntPtr window, StringBuilder text, int capacity);

    [DllImport("user32.dll")]
    public static extern bool SetForegroundWindow(IntPtr window);

    [DllImport("user32.dll")]
    public static extern bool BringWindowToTop(IntPtr window);

    [DllImport("user32.dll")]
    public static extern bool ShowWindow(IntPtr window, int command);

    [DllImport("user32.dll")]
    public static extern bool SetWindowPos(
        IntPtr window, IntPtr insertAfter, int x, int y, int width, int height, uint flags);

    [DllImport("user32.dll")]
    public static extern bool PrintWindow(IntPtr window, IntPtr dc, uint flags);

    [DllImport("user32.dll")]
    public static extern uint GetDpiForWindow(IntPtr window);

    [DllImport("user32.dll")]
    public static extern IntPtr SetThreadDpiAwarenessContext(IntPtr dpiContext);

    [DllImport("user32.dll")]
    public static extern bool PostMessage(IntPtr window, uint msg, IntPtr w, IntPtr l);
}
'@
}
Add-Type -AssemblyName System.Drawing

if (($ClientWidth -lt 0) -or ($ClientHeight -lt 0) -or
    (($ClientWidth -eq 0) -xor ($ClientHeight -eq 0))) {
    throw 'ClientWidth and ClientHeight must both be zero or both be positive.'
}
if (($ClientWidth -gt 0) -and ($ClientHeight -gt 0) -and
    (($ClientWidth -lt 64) -or ($ClientHeight -lt 64))) {
    throw "Requested client size is too small: ${ClientWidth}x${ClientHeight}."
}

if (!$Executable) { $Executable = Join-Path $PSScriptRoot '..\dist\inkora.exe' }
if (!$CapturePath) { $CapturePath = Join-Path $PSScriptRoot '..\build\inkora-window.png' }
$exePath = [IO.Path]::GetFullPath($Executable)
if (-not (Test-Path -LiteralPath $exePath -PathType Leaf)) {
    throw "Executable was not found: $exePath"
}
if ([string]::IsNullOrWhiteSpace($WorkingDirectory)) {
    $workPath = Split-Path -Parent $exePath
} else {
    $workPath = [IO.Path]::GetFullPath($WorkingDirectory)
}
if (-not (Test-Path -LiteralPath $workPath -PathType Container)) {
    throw "Working directory was not found: $workPath"
}
$captureFile = [IO.Path]::GetFullPath($CapturePath)

function Get-ProcessImagePath([System.Diagnostics.Process]$Candidate) {
    try {
        return $Candidate.MainModule.FileName
    } catch {
        return $null
    }
}

function Find-TargetProcess([string]$Path) {
    $name = [IO.Path]::GetFileNameWithoutExtension($Path)
    foreach ($candidate in @(Get-Process -Name $name -ErrorAction SilentlyContinue)) {
        $candidatePath = Get-ProcessImagePath $candidate
        if (($null -ne $candidatePath) -and
            [StringComparer]::OrdinalIgnoreCase.Equals(
                [IO.Path]::GetFullPath($candidatePath), $Path)) {
            return $candidate
        }
    }
    return $null
}

function Get-WindowTitle([IntPtr]$Window) {
    $length = [InkoraCaptureNative]::GetWindowTextLength($Window)
    $builder = New-Object System.Text.StringBuilder ([Math]::Max(1, $length + 1))
    [void][InkoraCaptureNative]::GetWindowText($Window, $builder, $builder.Capacity)
    return $builder.ToString()
}

function Find-TargetWindow([int]$ProcessId) {
    $windows = New-Object System.Collections.Generic.List[object]
    $callback = [InkoraCaptureNative+EnumWindowsCallback]{
        param($candidate, $data)
        $candidatePid = [uint32]0
        [void][InkoraCaptureNative]::GetWindowThreadProcessId(
            $candidate, [ref]$candidatePid)
        if (($candidatePid -eq [uint32]$data.ToInt64()) -and
            [InkoraCaptureNative]::IsWindowVisible($candidate)) {
            $windowRect = New-Object InkoraCaptureNative+RECT
            $clientRect = New-Object InkoraCaptureNative+RECT
            if ([InkoraCaptureNative]::GetWindowRect($candidate, [ref]$windowRect) -and
                [InkoraCaptureNative]::GetClientRect($candidate, [ref]$clientRect)) {
                $windowWidth = $windowRect.Right - $windowRect.Left
                $windowHeight = $windowRect.Bottom - $windowRect.Top
                $clientWidth = $clientRect.Right - $clientRect.Left
                $clientHeight = $clientRect.Bottom - $clientRect.Top
                # Ignore owner/tool surfaces such as the common 15x15 bootstrap window.
                if (($windowWidth -ge 64) -and ($windowHeight -ge 64) -and
                    ($clientWidth -ge 64) -and ($clientHeight -ge 64)) {
                    $windows.Add([pscustomobject]@{
                        Handle = $candidate
                        Area = [int64]$clientWidth * [int64]$clientHeight
                    })
                }
            }
        }
        return $true
    }
    [void][InkoraCaptureNative]::EnumWindows($callback, [IntPtr]$ProcessId)
    return $windows | Sort-Object Area -Descending | Select-Object -First 1
}

function Get-WindowMetrics([IntPtr]$Window) {
    $windowRect = New-Object InkoraCaptureNative+RECT
    $clientRect = New-Object InkoraCaptureNative+RECT
    $clientOrigin = New-Object InkoraCaptureNative+POINT
    if (-not [InkoraCaptureNative]::GetWindowRect($Window, [ref]$windowRect)) {
        throw 'GetWindowRect failed.'
    }
    if (-not [InkoraCaptureNative]::GetClientRect($Window, [ref]$clientRect)) {
        throw 'GetClientRect failed.'
    }
    if (-not [InkoraCaptureNative]::ClientToScreen($Window, [ref]$clientOrigin)) {
        throw 'ClientToScreen failed.'
    }
    $windowWidth = $windowRect.Right - $windowRect.Left
    $windowHeight = $windowRect.Bottom - $windowRect.Top
    $clientWidth = $clientRect.Right - $clientRect.Left
    $clientHeight = $clientRect.Bottom - $clientRect.Top
    $clientX = $clientOrigin.X - $windowRect.Left
    $clientY = $clientOrigin.Y - $windowRect.Top
    if (($windowWidth -le 0) -or ($windowHeight -le 0) -or
        ($clientWidth -le 0) -or ($clientHeight -le 0)) {
        throw "Invalid window/client metrics: window ${windowWidth}x${windowHeight}, client ${clientWidth}x${clientHeight}."
    }
    if (($clientX -lt 0) -or ($clientY -lt 0) -or
        ($clientX + $clientWidth -gt $windowWidth) -or
        ($clientY + $clientHeight -gt $windowHeight)) {
        throw 'Client rectangle is outside the window rectangle.'
    }
    $dpi = [InkoraCaptureNative]::GetDpiForWindow($Window)
    if ($dpi -eq 0) { throw 'GetDpiForWindow failed.' }
    return [pscustomobject]@{
        Window = $windowRect
        Client = $clientRect
        Origin = $clientOrigin
        WindowWidth = $windowWidth
        WindowHeight = $windowHeight
        ClientX = $clientX
        ClientY = $clientY
        ClientWidth = $clientWidth
        ClientHeight = $clientHeight
        Dpi = $dpi
    }
}

function Test-UsableFrame([System.Drawing.Bitmap]$Bitmap) {
    if (($Bitmap.Width -lt 64) -or ($Bitmap.Height -lt 64)) {
        throw "Captured client frame is too small: $($Bitmap.Width)x$($Bitmap.Height)."
    }
    $stepX = [Math]::Max(1, [int]($Bitmap.Width / 64))
    $stepY = [Math]::Max(1, [int]($Bitmap.Height / 64))
    $first = $null
    $different = 0
    $samples = 0
    $minimum = 255
    $maximum = 0
    for ($y = 0; $y -lt $Bitmap.Height; $y += $stepY) {
        for ($x = 0; $x -lt $Bitmap.Width; $x += $stepX) {
            $pixel = $Bitmap.GetPixel($x, $y)
            $value = [int](($pixel.R + $pixel.G + $pixel.B) / 3)
            $minimum = [Math]::Min($minimum, $value)
            $maximum = [Math]::Max($maximum, $value)
            $argb = $pixel.ToArgb()
            if ($null -eq $first) { $first = $argb }
            elseif ($argb -ne $first) { $different++ }
            $samples++
        }
    }
    if (($samples -eq 0) -or (($different -eq 0) -and ($maximum -eq $minimum)) -or
        (($maximum - $minimum) -le 1 -and $different -lt [Math]::Max(1, [int]($samples / 100)))) {
        throw 'Captured client frame is blank.'
    }
}

function Close-OwnedProcess([System.Diagnostics.Process]$OwnedProcess) {
    try {
        if ($OwnedProcess.HasExited) { return $true }
        $target = Find-TargetWindow $OwnedProcess.Id
        if ($null -eq $target) { return $false }
        if (-not [InkoraCaptureNative]::PostMessage(
                $target.Handle, 0x10, [IntPtr]::Zero, [IntPtr]::Zero)) { return $false }
        return $OwnedProcess.WaitForExit(5000)
    } catch {
        return $false
    }
    return $false
}

$process = Find-TargetProcess $exePath
$ownedProcess = $false
if ($null -eq $process) {
    if (-not $Start) {
        throw "No running process was found for $exePath. Re-run with -Start."
    }
    $process = Start-Process -FilePath $exePath -WorkingDirectory $workPath -PassThru
    $ownedProcess = $true
}
$stopAttempted = $false
$previousDpiContext = [IntPtr]::Zero
try {
    # Use physical monitor coordinates and restore the host thread's prior context below.
    $previousDpiContext = [InkoraCaptureNative]::SetThreadDpiAwarenessContext([IntPtr](-4))
    $windowRecord = $null
    $deadline = [DateTime]::UtcNow.AddSeconds($(if ($ownedProcess) { 20 } else { 5 }))
    while ($null -eq $windowRecord) {
        if ($process.HasExited) { throw "Process exited before a window appeared: PID=$($process.Id)" }
        $windowRecord = Find-TargetWindow $process.Id
        if ($null -eq $windowRecord) {
            if ([DateTime]::UtcNow -ge $deadline) {
                throw "No visible top-level window (at least 64x64) found for PID $($process.Id)."
            }
            Start-Sleep -Milliseconds 150
        }
    }

    $window = $windowRecord.Handle
    [void][InkoraCaptureNative]::ShowWindow($window, 9)
    [void][InkoraCaptureNative]::BringWindowToTop($window)
    [void][InkoraCaptureNative]::SetForegroundWindow($window)
    Start-Sleep -Milliseconds $(if ($ownedProcess) { 1100 } else { 250 })
    $metrics = Get-WindowMetrics $window

    if ($ClientWidth -gt 0) {
        for ($attempt = 0; $attempt -lt 3; $attempt++) {
            if (($metrics.ClientWidth -eq $ClientWidth) -and
                ($metrics.ClientHeight -eq $ClientHeight)) { break }
            $outerWidth = $metrics.WindowWidth + $ClientWidth - $metrics.ClientWidth
            $outerHeight = $metrics.WindowHeight + $ClientHeight - $metrics.ClientHeight
            $flags = [uint32]0x0014 # SWP_NOZORDER | SWP_NOACTIVATE
            if (-not [InkoraCaptureNative]::SetWindowPos(
                    $window, [IntPtr]::Zero, $metrics.Window.Left, $metrics.Window.Top,
                    $outerWidth, $outerHeight, $flags)) {
                throw 'SetWindowPos failed while applying the requested client size.'
            }
            Start-Sleep -Milliseconds 100
            $metrics = Get-WindowMetrics $window
        }
        if (($metrics.ClientWidth -ne $ClientWidth) -or
            ($metrics.ClientHeight -ne $ClientHeight)) {
            throw "Could not obtain exact physical client size ${ClientWidth}x${ClientHeight}; actual $($metrics.ClientWidth)x$($metrics.ClientHeight)."
        }
    }

    $outerBitmap = New-Object System.Drawing.Bitmap($metrics.WindowWidth, $metrics.WindowHeight)
    $graphics = [System.Drawing.Graphics]::FromImage($outerBitmap)
    try {
        $dc = $graphics.GetHdc()
        try {
            $printed = [InkoraCaptureNative]::PrintWindow($window, $dc, 2)
        } finally {
            $graphics.ReleaseHdc($dc)
        }
        if (-not $printed) { throw 'PrintWindow failed.' }
        $clientBitmap = $outerBitmap.Clone(
            [System.Drawing.Rectangle]::new(
                $metrics.ClientX, $metrics.ClientY,
                $metrics.ClientWidth, $metrics.ClientHeight),
            [System.Drawing.Imaging.PixelFormat]::Format24bppRgb)
        try {
            Test-UsableFrame $clientBitmap
            New-Item -ItemType Directory -Force -Path (Split-Path -Parent $captureFile) | Out-Null
            $clientBitmap.Save($captureFile, [System.Drawing.Imaging.ImageFormat]::Png)
        } finally {
            $clientBitmap.Dispose()
        }
    } finally {
        $graphics.Dispose()
        $outerBitmap.Dispose()
    }

    $title = Get-WindowTitle $window
    Write-Output "PID=$($process.Id)"
    Write-Output "HWND=0x$($window.ToInt64().ToString('X'))"
    Write-Output "TITLE=$title"
    Write-Output "OWNED=$ownedProcess"
    Write-Output "WINDOW_RECT=$($metrics.Window.Left),$($metrics.Window.Top),$($metrics.Window.Right),$($metrics.Window.Bottom)"
    Write-Output "CLIENT_RECT=$($metrics.Origin.X),$($metrics.Origin.Y),$($metrics.ClientWidth),$($metrics.ClientHeight)"
    Write-Output "CLIENT_SIZE=$($metrics.ClientWidth)x$($metrics.ClientHeight)"
    Write-Output "DPI=$($metrics.Dpi)"
    Write-Output "PRINTED=$printed"
    Write-Output "CAPTURE=$captureFile"

    if ($StopAfterCapture -and $ownedProcess) {
        $stopAttempted = $true
        $closed = Close-OwnedProcess $process
        Write-Output "CLOSED=$closed"
        if (-not $closed) { throw "Owned PID $($process.Id) did not close gracefully." }
    } elseif ($StopAfterCapture) {
        Write-Output 'CLOSED=False (existing user process left running)'
    }
} finally {
    if ($StopAfterCapture -and $ownedProcess -and (-not $stopAttempted)) {
        [void](Close-OwnedProcess $process)
    }
    if ($previousDpiContext -ne [IntPtr]::Zero) {
        [void][InkoraCaptureNative]::SetThreadDpiAwarenessContext($previousDpiContext)
    }
}
