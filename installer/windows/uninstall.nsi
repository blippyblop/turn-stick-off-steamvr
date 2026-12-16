; Turn Stick Off - standalone Windows uninstaller (NSIS).
;
; Removes an existing installation without needing the setup program:
; deregisters the optional driver with vrpathreg, deletes the installed
; files, the Start-menu shortcuts and the registry entries. The app config
; directory (%APPDATA%\steamvr-joystick-toggle) is kept, matching
; scripts/uninstall.ps1 (its --purge removes it).
;
; The install directory is read from the registry (written by the setup
; installer), falling back to the default per-user location.
;
; Build (no staging needed - the uninstaller carries no files):
;
;   makensis /DOUTFILE="dist\turn-stick-off-steamvr-uninstall-x64.exe" ^
;            installer\windows\uninstall.nsi
;
; The GitHub Actions workflow (build.yml) builds it on every push.
; Silent mode:  turn-stick-off-steamvr-uninstall-x64.exe /S

; Must precede every !include: NSIS locks the target charset/stub once any
; data (Var/Function/File) has been emitted. Same for the compressor.
Unicode True
SetCompressor /SOLID lzma

!ifndef OUTFILE
  !define OUTFILE "turn-stick-off-steamvr-uninstall-x64.exe"
!endif

!include "common.nsh"

Name "${APP_NAME} Uninstaller"
OutFile "${OUTFILE}"
; Fallback when the registry entry is gone; the setup installer's directory
; (written to HKCU\Software\TurnStickOff\InstallDir) takes precedence via
; common.nsh's .onInit.
InstallDir "$LOCALAPPDATA\Programs\TurnStickOff"
RequestExecutionLevel user

VIProductVersion "${APP_VERSION}.0"
VIAddVersionKey "ProductName" "${APP_NAME}"
VIAddVersionKey "ProductVersion" "${APP_VERSION}"
VIAddVersionKey "FileVersion" "${APP_VERSION}"
VIAddVersionKey "FileDescription" "${APP_NAME} uninstaller"
VIAddVersionKey "CompanyName" "blippyblop"
VIAddVersionKey "LegalCopyright" "Copyright (C) blippyblop"

Section "${APP_NAME} Uninstall"
  IfFileExists "$INSTDIR\${PROG}.exe" 0 _su_not_installed

  MessageBox MB_YESNO|MB_ICONQUESTION "Uninstall ${APP_NAME} from:$\r$\n$INSTDIR$\r$\n$\r$\nYour app configuration (%APPDATA%\steamvr-joystick-toggle) is kept." /SD IDYES IDNO _su_cancelled

  !insertmacro RunUninstallSteps
  DetailPrint "Uninstalled ${APP_NAME} from $INSTDIR."
  Goto _su_end

  _su_not_installed:
  MessageBox MB_OK|MB_ICONINFORMATION "${APP_NAME} does not appear to be installed at:$\r$\n$INSTDIR" /SD IDOK
  Goto _su_end

  _su_cancelled:
  DetailPrint "Cancelled; nothing was removed."
  _su_end:
SectionEnd
