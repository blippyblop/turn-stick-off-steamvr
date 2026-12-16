; Turn Stick Off - SteamVR thumbstick toggle
;
; Windows installer built with NSIS. Ships the prebuilt binaries: the addon
; executable, its actions/ manifest + default bindings, the overlay app
; manifest, and the optional virtual-controller driver.
;
; Build from the repo root, after staging the windows bundle (the same
; layout as turn-stick-off-steamvr-windows-x64.zip):
;
;   makensis /DSTAGE="dist\turn-stick-off-steamvr-windows-x64" ^
;            /DOUTFILE="dist\turn-stick-off-steamvr-setup-x64.exe" ^
;            installer\windows\setup.nsi
;
; The GitHub Actions workflow (build.yml) does exactly this on every push.
;
; Silent install/uninstall:  setup.exe /S   |   Uninstall.exe /S
; The app config directory (%APPDATA%\steamvr-joystick-toggle) is kept on
; uninstall, matching scripts/uninstall.ps1 (use its --purge to remove it).

!ifndef STAGE
  !error "STAGE is not defined. Build with: makensis /DSTAGE=<staged bundle dir> /DOUTFILE=<output exe> installer\windows\setup.nsi"
!endif

!ifndef OUTFILE
  !define OUTFILE "turn-stick-off-steamvr-setup-x64.exe"
!endif

!ifndef APP_VERSION
  !define APP_VERSION "0.1.0"
!endif

!define APP_NAME "Turn Stick Off"
!define PROG "steamvr-joystick-toggle"
!define DRIVER "sjt_joystick_toggle"
!define REG_KEY "Software\TurnStickOff"
!define UNINST_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\TurnStickOff"

!include "MUI2.nsh"

Unicode True
Name "${APP_NAME}"
OutFile "${OUTFILE}"
InstallDir "$LOCALAPPDATA\Programs\TurnStickOff"
RequestExecutionLevel user
SetCompressor /SOLID lzma

VIProductVersion "${APP_VERSION}.0"
VIAddVersionKey "ProductName" "${APP_NAME}"
VIAddVersionKey "ProductVersion" "${APP_VERSION}"
VIAddVersionKey "FileVersion" "${APP_VERSION}"
VIAddVersionKey "FileDescription" "${APP_NAME}: SteamVR thumbstick toggle installer"
VIAddVersionKey "CompanyName" "blippyblop"

!define MUI_FINISHPAGE_RUN "$INSTDIR\${PROG}.exe"
!define MUI_FINISHPAGE_RUN_TEXT "Launch ${APP_NAME}"
!define MUI_FINISHPAGE_TEXT "${APP_NAME} has been installed to:$\r$\n$INSTDIR$\r$\n$\r$\nIf SteamVR was running, restart it so the optional virtual-controller driver is loaded."

!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

; ---------------------------------------------------------------------------
; Helpers
; ---------------------------------------------------------------------------

Var VrPathReg          ; FindVrPathReg result ("" when not found)
Var FL_Out             ; StrFirstLine result

Function .onInit
  ; Restore the last used install directory, if any.
  StrCpy $R0 ""
  ReadRegStr $R0 HKCU "${REG_KEY}" "InstallDir"
  StrCmp $R0 "" +2
  StrCpy $INSTDIR $R0
FunctionEnd

; Extract the text of the first line. In: $R0. Out: $FL_Out.
Function StrFirstLine
  StrCpy $FL_Out ""
  StrCpy $R1 0
  StrLen $R3 $R0
  _sfl_loop:
  StrCmp $R1 $R3 _sfl_done
  StrCpy $R2 $R0 1 $R1
  StrCmp $R2 "$\r" _sfl_done
  StrCmp $R2 "$\n" _sfl_done
  StrCpy $FL_Out "$FL_Out$R2"
  IntOp $R1 $R1 + 1
  Goto _sfl_loop
  _sfl_done:
FunctionEnd

; Locate vrpathreg.exe -> $VrPathReg ("" when not found). Candidates:
; Steam's registry install path, well-known SteamVR locations, then PATH
; (the same sources scripts/install.ps1 uses).
Function FindVrPathReg
  StrCpy $VrPathReg ""
  StrCpy $R0 ""

  ; 1) Steam's registry install path (HKLM first, then HKCU; both common
  ;    value names).
  ReadRegStr $R0 HKLM "SOFTWARE\Valve\Steam" "SteamPath"
  Call _fvr_try_stem
  ReadRegStr $R0 HKLM "SOFTWARE\Valve\Steam" "InstallPath"
  Call _fvr_try_stem
  ReadRegStr $R0 HKCU "SOFTWARE\Valve\Steam" "SteamPath"
  Call _fvr_try_stem
  ReadRegStr $R0 HKCU "SOFTWARE\Valve\Steam" "InstallPath"
  Call _fvr_try_stem
  StrCmp $VrPathReg "" 0 _fvr_done

  ; 2) Well-known SteamVR locations.
  Push "$PROGRAMFILES32\Steam\steamapps\common\SteamVR\bin\win64\vrpathreg.exe"
  Push "$PROGRAMFILES32\Steam\steamapps\common\SteamVR\bin\win32\vrpathreg.exe"
  Push "$PROGRAMFILES\Steam\steamapps\common\SteamVR\bin\win64\vrpathreg.exe"
  Push "$LOCALAPPDATA\Steam\steamapps\common\SteamVR\bin\win64\vrpathreg.exe"
  _fvr_next:
  StrCmp $VrPathReg "" 0 _fvr_done
  Pop $R0
  IfErrors _fvr_done
  StrCmp $R0 "" _fvr_done
  IfFileExists "$R0" 0 _fvr_next
  StrCpy $VrPathReg $R0
  Goto _fvr_next
  _fvr_done:

  ; 3) PATH fallback.
  StrCmp $VrPathReg "" 0 _fvr_end
  nsExec::ExecToStack '"$SYSDIR\where.exe" vrpathreg.exe'
  Pop $R0
  Pop $R1
  StrCmp $R0 "0" 0 _fvr_end
  StrCpy $R0 $R1
  Call StrFirstLine
  StrCmp $FL_Out "" _fvr_end
  IfFileExists "$FL_Out" 0 _fvr_end
  StrCpy $VrPathReg $FL_Out
  _fvr_end:
FunctionEnd

; Internal: try a Steam root ($R0) for win64/win32 vrpathreg.exe.
Function _fvr_try_stem
  StrCmp $VrPathReg "" 0 _fvr_stem_ret
  StrCmp $R0 "" _fvr_stem_ret
  IfFileExists "$R0\steamapps\common\SteamVR\bin\win64\vrpathreg.exe" 0 +2
  StrCpy $VrPathReg "$R0\steamapps\common\SteamVR\bin\win64\vrpathreg.exe"
  Return
  IfFileExists "$R0\steamapps\common\SteamVR\bin\win32\vrpathreg.exe" 0 +2
  StrCpy $VrPathReg "$R0\steamapps\common\SteamVR\bin\win32\vrpathreg.exe"
  _fvr_stem_ret:
  Return
FunctionEnd

; ---------------------------------------------------------------------------
; Install
; ---------------------------------------------------------------------------

Section "${APP_NAME}"
  DetailPrint "Installing ${APP_NAME} to $INSTDIR"

  SetOutPath "$INSTDIR"
  File "${STAGE}\${PROG}.exe"
  File "${STAGE}\${PROG}.vrmanifest"

  CreateDirectory "$INSTDIR\actions"
  SetOutPath "$INSTDIR\actions"
  File "${STAGE}\actions\*.*"

  CreateDirectory "$INSTDIR\driver"
  SetOutPath "$INSTDIR\driver"
  File /r "${STAGE}\driver\"

  ; Start menu shortcut.
  CreateDirectory "$SMPROGRAMS\Turn Stick Off"
  CreateShortCut "$SMPROGRAMS\Turn Stick Off\${APP_NAME}.lnk" "$INSTDIR\${PROG}.exe"

  ; Uninstaller + registry entries.
  WriteUninstaller "$INSTDIR\Uninstall.exe"
  WriteRegStr HKCU "${REG_KEY}" "InstallDir" "$INSTDIR"
  WriteRegStr HKCU "${UNINST_KEY}" "DisplayName" "${APP_NAME}"
  WriteRegStr HKCU "${UNINST_KEY}" "DisplayVersion" "${APP_VERSION}"
  WriteRegStr HKCU "${UNINST_KEY}" "Publisher" "blippyblop"
  WriteRegStr HKCU "${UNINST_KEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKCU "${UNINST_KEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
  WriteRegStr HKCU "${UNINST_KEY}" "QuietUninstallString" '"$INSTDIR\Uninstall.exe" /S'
  WriteRegDWORD HKCU "${UNINST_KEY}" "NoModify" 1
  WriteRegDWORD HKCU "${UNINST_KEY}" "NoRepair" 1

  ; Optional driver: register it with vrpathreg when a SteamVR runtime is
  ; present (best effort; mirrors scripts/install.ps1).
  Call FindVrPathReg
  StrCmp $VrPathReg "" _inst_no_runtime
  DetailPrint "Registering driver with $VrPathReg"
  nsExec::ExecToStack '"$VrPathReg" adddriver "$INSTDIR\driver\${DRIVER}"'
  Pop $R0
  Pop $R1
  StrCmp $R0 "0" _inst_reg_done
  DetailPrint "vrpathreg adddriver failed ($R0): $R1"
  MessageBox MB_OK|MB_ICONEXCLAMATION "Driver registration failed.$\r$\n$\r$\nRegister it manually:$\r$\nvrpathreg adddriver $INSTDIR\driver\${DRIVER}" /SD IDOK
  Goto _inst_reg_done
  _inst_no_runtime:
  DetailPrint "vrpathreg not found; skipping driver registration"
  MessageBox MB_OK|MB_ICONINFORMATION "No SteamVR runtime found, so the optional virtual-controller driver was not registered.$\r$\n$\r$\nAfter installing SteamVR, register it with:$\r$\nvrpathreg adddriver $INSTDIR\driver\${DRIVER}" /SD IDOK
  _inst_reg_done:
SectionEnd

; ---------------------------------------------------------------------------
; Uninstall
; ---------------------------------------------------------------------------

Section "Uninstall"
  ; Deregister the driver (best effort; mirrors scripts/uninstall.ps1).
  Call FindVrPathReg
  StrCmp $VrPathReg "" _uninst_done
  DetailPrint "Unregistering driver with $VrPathReg"
  nsExec::Exec '"$VrPathReg" removedriver "$INSTDIR\driver\${DRIVER}"'
  Pop $R0
  _uninst_done:

  Delete "$INSTDIR\${PROG}.exe"
  Delete "$INSTDIR\${PROG}.vrmanifest"
  RMDir /r "$INSTDIR\actions"
  RMDir /r "$INSTDIR\driver"
  Delete "$SMPROGRAMS\Turn Stick Off\${APP_NAME}.lnk"
  RMDir "$SMPROGRAMS\Turn Stick Off"
  RMDir "$INSTDIR"

  DeleteRegKey HKCU "${UNINST_KEY}"
  DeleteRegKey HKCU "${REG_KEY}"

  ; The app config directory (%APPDATA%\steamvr-joystick-toggle) is kept on
  ; purpose, matching scripts/uninstall.ps1 (its --purge removes it).
SectionEnd
