; Turn Stick Off - shared definitions and helpers for the Windows installers
; (setup.nsi and the standalone uninstaller). Included by both scripts; do
; not compile directly.

!ifndef APP_NAME
  !define APP_NAME "Turn Stick Off"
!endif
!ifndef APP_VERSION
  !define APP_VERSION "0.1.0"
!endif
!define PROG "steamvr-joystick-toggle"
!define DRIVER "sjt_joystick_toggle"
!define REG_KEY "Software\TurnStickOff"
!define UNINST_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\TurnStickOff"
!define MENU_DIR "$SMPROGRAMS\Turn Stick Off"

Var VrPathReg          ; FindVrPathReg result ("" when not found)
Var FL_Out             ; StrFirstLine result

Function .onInit
  ; Restore the last used install directory, if any. The setup installer
  ; writes it; the generated and standalone uninstallers rely on it too.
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

; The full uninstall sequence, used by the generated Uninstall.exe (the
; setup installer's "Uninstall" section) and by the standalone uninstaller.
!macro RunUninstallSteps
  ; Deregister the driver (best effort; mirrors scripts/uninstall.ps1).
  Call FindVrPathReg
  StrCmp $VrPathReg "" _rus_nodriver
  DetailPrint "Unregistering driver with $VrPathReg"
  nsExec::Exec '"$VrPathReg" removedriver "$INSTDIR\${DRIVER}"'
  Pop $R0
  _rus_nodriver:

  Delete "$INSTDIR\${PROG}.exe"
  Delete "$INSTDIR\${PROG}.vrmanifest"
  RMDir /r "$INSTDIR\actions"
  RMDir /r "$INSTDIR\driver"
  Delete "${MENU_DIR}\${APP_NAME}.lnk"
  Delete "${MENU_DIR}\Uninstall.lnk"
  RMDir "${MENU_DIR}"
  RMDir "$INSTDIR"

  DeleteRegKey HKCU "${UNINST_KEY}"
  DeleteRegKey HKCU "${REG_KEY}"

  ; The app config directory (%APPDATA%\steamvr-joystick-toggle) is kept on
  ; purpose, matching scripts/uninstall.ps1 (its --purge removes it).
!macroend
