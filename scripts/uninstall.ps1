#Requires -Version 5.1
<#
.SYNOPSIS
Dedicated uninstaller for SteamVR Joystick Toggle on Windows.

.DESCRIPTION
Removes the installed binary, actions\, manifest, and the optional driver
(unregistering the driver from vrpathreg when a SteamVR runtime is found).
Config files are kept unless -Purge is given.
#>
[CmdletBinding()]
param(
    [string]$Prefix = '',
    [switch]$Purge,
    [switch]$Help
)

$ErrorActionPreference = 'Stop'
$ScriptName = 'uninstall.ps1'
# install.ps1 lives next to this script.
$Root = $PSScriptRoot

if ($Help) {
    @"
Usage: .\scripts\uninstall.ps1 [options]

Uninstalls SteamVR Joystick Toggle: removes the installed binary,
actions\, .vrmanifest, and the optional driver (unregistering the driver
from vrpathreg when a SteamVR runtime is found). Config files are kept
unless -Purge is given.

Options:
  -Prefix DIR    Install directory to remove from
                 (default: %LOCALAPPDATA%\Programs\SteamVRJoystickToggle)
  -Purge         Also remove the config directory
                 (%APPDATA%\steamvr-joystick-toggle)
  -Help          Show this help and exit

Examples:
  .\scripts\uninstall.ps1
  .\scripts\uninstall.ps1 -Purge
"@ | Write-Host
    exit 0
}

# Splat by name (hashtable) so install.ps1's named-only parameters bind
# correctly; array splatting would pass these positionally.
$installerArgs = @{ Uninstall = $true }
if (-not [string]::IsNullOrWhiteSpace($Prefix)) {
    $installerArgs['Prefix'] = $Prefix
}
if ($Purge) {
    $installerArgs['Purge'] = $true
}

$installer = Join-Path $Root 'install.ps1'
& $installer @installerArgs
exit $LASTEXITCODE
