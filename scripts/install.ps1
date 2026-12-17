#Requires -Version 5.1
<#
.SYNOPSIS
Installs or uninstalls SteamVR Joystick Toggle on Windows.

.DESCRIPTION
Copies steamvr-joystick-toggle.exe, actions\,
steamvr-joystick-toggle.vrmanifest, and (when built) the optional
sjt_joystick_toggle virtual controller driver to an install directory.
The driver is opt-in: with -Driver it is registered with vrpathreg when a
SteamVR runtime is found; without it only the driver files are installed.
#>
[CmdletBinding()]
param(
    [string]$Prefix = '',
    [switch]$Build,
    [switch]$Driver,
    [switch]$Uninstall,
    [switch]$Purge,
    [switch]$Help
)

$ErrorActionPreference = 'Stop'
$Prog = 'steamvr-joystick-toggle'
$DriverName = 'sjt_joystick_toggle'
$ScriptName = 'install.ps1'
$Root = Split-Path -Parent $PSScriptRoot
$BuildDir = Join-Path $Root 'build'

function Find-VrPathReg {
    # Returns the full path to vrpathreg.exe, or $null when no SteamVR
    # runtime with the tool could be located.
    foreach ($cmd in @('vrpathreg', 'vrpathreg.exe')) {
        $found = Get-Command $cmd -ErrorAction SilentlyContinue
        if ($found) { return $found.Source }
    }

    $steamRoots = @()
    foreach ($regRoot in @(
            'HKLM:\SOFTWARE\Valve\Steam',
            'HKLM:\SOFTWARE\WOW6432Node\Valve\Steam',
            'HKCU:\SOFTWARE\Valve\Steam')) {
        if (Test-Path $regRoot) {
            $installPath = (Get-ItemProperty -Path $regRoot -ErrorAction SilentlyContinue).InstallPath
            if (-not [string]::IsNullOrWhiteSpace($installPath)) {
                $steamRoots += $installPath
            }
        }
    }
    foreach ($base in @("${env:ProgramFiles(x86)}\Steam", "$env:ProgramFiles\Steam")) {
        if (-not [string]::IsNullOrWhiteSpace($base) -and (Test-Path $base)) {
            $steamRoots += $base
        }
    }

    foreach ($steamRoot in $steamRoots) {
        foreach ($sub in @(
                'steamapps\common\SteamVR\bin\win64\vrpathreg.exe',
                'steamapps\common\SteamVR\bin\win32\vrpathreg.exe')) {
            $candidate = Join-Path $steamRoot $sub
            if (Test-Path -LiteralPath $candidate -PathType Leaf) {
                return $candidate
            }
        }
    }
    return $null
}

function Remove-ConfigIfPurge {
    # Removes the user config directory when -Purge is given. Mirrors the
    # config discovery in src/core/paths.cpp: %APPDATA%\steamvr-joystick-toggle.
    if (-not $Purge) { return }
    $cfgBase = $env:APPDATA
    if ([string]::IsNullOrWhiteSpace($cfgBase)) {
        if (-not [string]::IsNullOrWhiteSpace($env:USERPROFILE)) {
            $cfgBase = Join-Path $env:USERPROFILE 'AppData\Roaming'
        }
    }
    if ([string]::IsNullOrWhiteSpace($cfgBase)) { return }
    $cfgDir = Join-Path $cfgBase 'steamvr-joystick-toggle'
    if (Test-Path -LiteralPath $cfgDir) {
        Remove-Item -LiteralPath $cfgDir -Recurse -Force
        Write-Host "Removed config $cfgDir"
    }
    else {
        Write-Host "No config directory to remove ($cfgDir)."
    }
}

function Show-Usage {
    @"
Usage: .\scripts\install.ps1 [options]

Installs $Prog.exe plus actions\,
steamvr-joystick-toggle.vrmanifest, and (when built) the optional
$DriverName virtual controller driver into the install directory.

If a SteamVR runtime is found, the driver directory is also registered
with vrpathreg so SteamVR loads it automatically.

Options:
  -Prefix DIR    Install directory
                 (default: %LOCALAPPDATA%\Programs\SteamVRJoystickToggle)
  -Build         Build first with CMake in $BuildDir
  -Uninstall     Remove the install directory (config file is kept)
  -Purge         With -Uninstall: also remove the config directory
                 (%APPDATA%\steamvr-joystick-toggle)
  -Help          Show this help and exit

Examples:
  .\scripts\install.ps1 -Build
  .\scripts\install.ps1 -Prefix 'D:\Apps\SteamVRJoystickToggle'
  .\scripts\install.ps1 -Uninstall
"@ | Write-Host
}

function Fail([string]$Message) {
    [Console]::Error.WriteLine("$ScriptName`: $Message")
    exit 1
}

if ($Help) {
    Show-Usage
    exit 0
}

if ([string]::IsNullOrWhiteSpace($Prefix)) {
    $base = $env:LOCALAPPDATA
    if ([string]::IsNullOrWhiteSpace($base)) {
        if ([string]::IsNullOrWhiteSpace($env:USERPROFILE)) {
            Fail 'cannot determine %LOCALAPPDATA%; pass -Prefix DIR'
        }
        $base = Join-Path $env:USERPROFILE 'AppData\Local'
    }
    $Prefix = Join-Path $base 'Programs\SteamVRJoystickToggle'
}
$InstallDir = $Prefix.Trim()
if ([string]::IsNullOrWhiteSpace($InstallDir)) {
    Fail 'install directory must not be empty'
}

if ($Build -and $Uninstall) {
    Fail '-Build and -Uninstall cannot be used together'
}

if ($Uninstall) {
    try {
        $full = [System.IO.Path]::GetFullPath($InstallDir)
    } catch {
        Fail "invalid install directory: $InstallDir"
    }
    $rootPath = [System.IO.Path]::GetPathRoot($full)
    $fullTrim = $full.TrimEnd([System.IO.Path]::DirectorySeparatorChar, [System.IO.Path]::AltDirectorySeparatorChar)
    $rootTrim = $rootPath.TrimEnd([System.IO.Path]::DirectorySeparatorChar, [System.IO.Path]::AltDirectorySeparatorChar)
    if ($fullTrim -eq $rootTrim) {
        Fail "refusing to uninstall a filesystem root: $full"
    }
    if (-not (Test-Path -LiteralPath $InstallDir)) {
        Write-Host "Not installed at $InstallDir; nothing to remove."
        Remove-ConfigIfPurge
        exit 0
    }
    $exePath = Join-Path $InstallDir "$Prog.exe"
    if (-not (Test-Path -LiteralPath $exePath -PathType Leaf)) {
        Fail "$InstallDir does not contain $Prog.exe; refusing to remove it"
    }
    $installedDriver = Join-Path $InstallDir "driver\$DriverName"
    if (Test-Path -LiteralPath (Join-Path $installedDriver 'driver.vrdrivermanifest') -PathType Leaf) {
        $vrpathreg = Find-VrPathReg
        if ($vrpathreg) {
            & $vrpathreg removedriver $installedDriver 2>$null | Out-Null
            if ($LASTEXITCODE -eq 0) {
                Write-Host "Unregistered driver $DriverName from vrpathreg"
            }
            else {
                Write-Warning "vrpathreg removedriver failed; check $installedDriver"
            }
        }
    }
    Remove-Item -LiteralPath $InstallDir -Recurse -Force
    if ($Purge) {
        Remove-ConfigIfPurge
        Write-Host "Removed $InstallDir and the config."
    }
    else {
        Write-Host "Removed $InstallDir (config files were kept)."
    }
    exit 0
}

if ($Build) {
    $cmake = Get-Command cmake -ErrorAction SilentlyContinue
    if (-not $cmake) {
        Fail 'cmake not found in PATH; install CMake 3.20+'
    }
    Write-Host "Configuring and building in $BuildDir..."
    & cmake -S $Root -B $BuildDir -DCMAKE_BUILD_TYPE=Release
    if ($LASTEXITCODE -ne 0) {
        exit $LASTEXITCODE
    }
    & cmake --build $BuildDir --config Release
    if ($LASTEXITCODE -ne 0) {
        exit $LASTEXITCODE
    }
}

$exeCandidates = @(
    (Join-Path (Join-Path $BuildDir 'Release') "$Prog.exe"),
    (Join-Path (Join-Path $BuildDir 'RelWithDebInfo') "$Prog.exe"),
    (Join-Path $BuildDir "$Prog.exe"),
    (Join-Path (Join-Path $BuildDir 'Debug') "$Prog.exe"),
    # Flat bundle layout (e.g. an artifact\ release folder) with no build\.
    (Join-Path $Root "$Prog.exe")
)
$sourceExe = $null
foreach ($candidate in $exeCandidates) {
    if (Test-Path -LiteralPath $candidate -PathType Leaf) {
        $sourceExe = $candidate
        break
    }
}
if ($null -eq $sourceExe) {
    Fail "built executable not found under $BuildDir; run with -Build or build first"
}

$sourceActions = Join-Path $Root 'actions'
if (-not (Test-Path -LiteralPath (Join-Path $sourceActions 'actions.json') -PathType Leaf)) {
    Fail "actions.json not found in $sourceActions"
}
$sourceManifest = Join-Path $Root "$Prog.vrmanifest"
if (-not (Test-Path -LiteralPath $sourceManifest -PathType Leaf)) {
    Fail "$Prog.vrmanifest not found at $sourceManifest"
}

New-Item -ItemType Directory -Force -Path $InstallDir | Out-Null
Copy-Item -LiteralPath $sourceExe -Destination (Join-Path $InstallDir "$Prog.exe") -Force

$destActions = Join-Path $InstallDir 'actions'
if (Test-Path -LiteralPath $destActions) {
    Remove-Item -LiteralPath $destActions -Recurse -Force
}
Copy-Item -LiteralPath $sourceActions -Destination $destActions -Recurse -Force
Copy-Item -LiteralPath $sourceManifest -Destination (Join-Path $InstallDir "$Prog.vrmanifest") -Force

# Optional virtual controller driver: install it when it was built, then
# register its directory with vrpathreg so SteamVR loads it.
$sourceDriver = Join-Path $BuildDir "driver\$DriverName"
if (-not (Test-Path -LiteralPath (Join-Path $sourceDriver 'driver.vrdrivermanifest') -PathType Leaf)) {
    # Flat bundle layout (e.g. an artifact\ release folder) with no build\.
    # Require a manifest AND a platform binary so the resource-only driver
    # sources in the repo tree are not mistaken for a built driver.
    $altDriver = Join-Path $Root "driver\$DriverName"
    $altBin = @(Get-ChildItem -LiteralPath (Join-Path $altDriver 'bin') -Recurse -File -ErrorAction SilentlyContinue)
    if ((Test-Path -LiteralPath (Join-Path $altDriver 'driver.vrdrivermanifest') -PathType Leaf) -and
        ($altBin.Count -gt 0)) {
        $sourceDriver = $altDriver
    }
}
$destDriver = Join-Path $InstallDir "driver\$DriverName"
$driverInstalled = $false
$driverRegistered = $false
if (Test-Path -LiteralPath (Join-Path $sourceDriver 'driver.vrdrivermanifest') -PathType Leaf) {
    if (Test-Path -LiteralPath $destDriver) {
        Remove-Item -LiteralPath $destDriver -Recurse -Force
    }
    Copy-Item -LiteralPath $sourceDriver -Destination $destDriver -Recurse -Force
    $driverInstalled = $true
    if ($Driver) {
        $vrpathreg = Find-VrPathReg
        if ($vrpathreg) {
            & $vrpathreg adddriver $destDriver 2>$null | Out-Null
            $driverRegistered = ($LASTEXITCODE -eq 0)
            if (-not $driverRegistered) {
                Write-Warning "vrpathreg adddriver failed; register manually: `n  $($vrpathreg) adddriver $destDriver"
            }
        }
    }
}

Write-Host "Installed $Prog"
Write-Host "  executable: $(Join-Path $InstallDir "$Prog.exe")"
Write-Host "  actions:    $destActions"
Write-Host "  manifest:   $(Join-Path $InstallDir "$Prog.vrmanifest")"
if ($driverInstalled) {
    Write-Host "  driver:     $destDriver"
    if ($driverRegistered) {
        Write-Host "  registered: $DriverName via vrpathreg (restart SteamVR to load it)"
    }
    elseif (-not $Driver) {
        Write-Host "  note: not registered with SteamVR (optional; re-run with"
        Write-Host "        -Driver, or: vrpathreg adddriver $destDriver)"
    }
    else {
        Write-Host "  note: vrpathreg not found or failed; if SteamVR does not pick"
        Write-Host "        the driver up, register it manually:"
        Write-Host "        vrpathreg adddriver $destDriver"
    }
}
