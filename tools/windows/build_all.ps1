# Copyright (c) 2026 Prism Browser Contributors.
# SPDX-License-Identifier: MIT OR Apache-2.0
#
# One-shot Windows build helper: C++20 engine + prismd daemon + Flutter app.
#
# Usage (PowerShell, from repository root):
#   .\tools\windows\build_all.ps1            # build engine, daemon, self-test, Flutter app
#   .\tools\windows\build_all.ps1 -NativeOnly
#   .\tools\windows\build_all.ps1 -Run       # build then launch the Studio app
#
# Requirements: MSYS2 (https://www.msys2.org/) with the UCRT64 toolchain, and
# Flutter 3.24+ on PATH (or set FLUTTER_ROOT).

[CmdletBinding()]
param(
    [switch]$NativeOnly,
    [switch]$Run,
    [string]$FlutterRoot = $env:FLUTTER_ROOT
)

$ErrorActionPreference = "Stop"

$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path
Write-Host "==> Repository: $RepoRoot" -ForegroundColor Cyan

function Find-Msys2 {
    $candidates = @($env:MSYS2_ROOT, "C:\msys64", "C:\tools\msys64") | Where-Object { $_ }
    foreach ($c in $candidates) {
        $bash = Join-Path $c "usr\bin\bash.exe"
        if (Test-Path $bash) { return $c }
    }
    throw "MSYS2 not found. Install it with 'winget install MSYS2.MSYS2' or set MSYS2_ROOT."
}

function Invoke-Msys2 {
    param([string]$Command)
    & $script:MsysBash -lc $Command
    if ($LASTEXITCODE -ne 0) { throw "MSYS2 command failed: $Command" }
}

$MsysRoot = Find-Msys2
$script:MsysBash = Join-Path $MsysRoot "usr\bin\bash.exe"

# Convert the Windows repo path to an MSYS2 path (/g/prism/... style).
$drive = $RepoRoot.Substring(0, 1).ToLower()
$repoPath = "/" + $drive + ($RepoRoot.Substring(2) -replace '\\', '/')

Write-Host "==> Building C++20 engine (prism_engine.dll)" -ForegroundColor Cyan
Invoke-Msys2 "export PATH=/ucrt64/bin:`$PATH; cd '$repoPath'; make -C engine/ffi all"

Write-Host "==> Building native daemon (prismd.exe)" -ForegroundColor Cyan
Invoke-Msys2 "export PATH=/ucrt64/bin:`$PATH; cd '$repoPath'; make -C daemon all"

Write-Host "==> Running prismd --self-test" -ForegroundColor Cyan
Invoke-Msys2 "export PATH=/ucrt64/bin:`$PATH; cd '$repoPath/daemon'; ./prismd --self-test"

# Keep a prism_engine.dll next to prismd.exe for local daemon runs.
$engineDll = Join-Path $RepoRoot "engine\ffi\prism_engine.dll"
$daemonDir = Join-Path $RepoRoot "daemon"
if (Test-Path $engineDll) {
    Copy-Item $engineDll (Join-Path $daemonDir "prism_engine.dll") -Force
    # Compatibility aliases expected by the POSIX-oriented dev/CI test harness
    # (existence checks only; PE images load regardless of file extension).
    Copy-Item $engineDll (Join-Path $RepoRoot "engine\ffi\libprism_engine.so") -Force
}
$daemonExe = Join-Path $daemonDir "prismd.exe"
if (Test-Path $daemonExe) {
    Copy-Item $daemonExe (Join-Path $daemonDir "prismd") -Force
}

if ($NativeOnly) {
    Write-Host "==> Native build complete (skipping Flutter)." -ForegroundColor Green
    exit 0
}

if (-not $FlutterRoot) {
    $flutterCmd = Get-Command flutter -ErrorAction SilentlyContinue
    if ($flutterCmd) {
        $FlutterRoot = Split-Path (Split-Path $flutterCmd.Source -Parent) -Parent
    } elseif (Test-Path "C:\flutter") {
        $FlutterRoot = "C:\flutter"
    } else {
        throw "Flutter SDK not found. Set FLUTTER_ROOT or add flutter to PATH."
    }
}
$Flutter = Join-Path $FlutterRoot "bin\flutter.bat"
if (-not (Test-Path $Flutter)) { throw "flutter.bat not found under $FlutterRoot" }

$AppDir = Join-Path $RepoRoot "app"
Write-Host "==> flutter pub get" -ForegroundColor Cyan
Push-Location $AppDir
try {
    & $Flutter pub get
    if ($LASTEXITCODE -ne 0) { throw "flutter pub get failed" }

    Write-Host "==> flutter build windows --release" -ForegroundColor Cyan
    & $Flutter build windows --release
    if ($LASTEXITCODE -ne 0) { throw "flutter build windows failed" }

    if ($Run) {
        $exe = Join-Path $AppDir "build\windows\x64\runner\Release\prism_studio.exe"
        if (Test-Path $exe) {
            Write-Host "==> Launching $exe" -ForegroundColor Green
            Start-Process $exe
        } else {
            Write-Warning "Built app not found at $exe"
        }
    }
} finally {
    Pop-Location
}

Write-Host "==> Done. App bundle: app\build\windows\x64\runner\Release\" -ForegroundColor Green
