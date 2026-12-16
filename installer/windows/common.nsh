; Turn Stick Off - shared definitions and helpers for the Windows installers
; (setup.nsi and the standalone uninstaller). Included by both scripts; do
; not compile directly.
;
; NSIS compiles the installer exe in two parts: everything referenced from
; sections other than "Uninstall" may only use plain functions/labels, and
; the "Uninstall" section may only use "un."-prefixed functions. The shared
; logic below therefore avoids function calls entirely and is delivered as
; macros that can be inserted from any section.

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

Var VrPathReg          ; FvrSearchBody result ("" when not found)

Function .onInit
  ; Restore the last used install directory, if any. The setup installer
  ; writes it; the generated and standalone uninstallers rely on it too.
  StrCpy $R0 ""
  ReadRegStr $R0 HKCU "${REG_KEY}" "InstallDir"
  StrCmp $R0 "" +2
  StrCpy $INSTDIR $R0
FunctionEnd

; Internal: try a Steam root ($R0) for win64/win32 vrpathreg.exe, setting
; $VrPathReg when found and not already set. Pure relative jumps, no labels.
!macro FvrTryStem
  StrCmp $VrPathReg "" 0 +7
  StrCmp $R0 "" +6
  IfFileExists "$R0\steamapps\common\SteamVR\bin\win64\vrpathreg.exe" 0 +3
  StrCpy $VrPathReg "$R0\steamapps\common\SteamVR\bin\win64\vrpathreg.exe"
  Goto +3
  IfFileExists "$R0\steamapps\common\SteamVR\bin\win32\vrpathreg.exe" 0 +2
  StrCpy $VrPathReg "$R0\steamapps\common\SteamVR\bin\win32\vrpathreg.exe"
!macroend

; Locate vrpathreg.exe -> $VrPathReg ("" when not found). Candidates:
; Steam's registry install path, well-known SteamVR locations, then PATH
; (the same sources scripts/install.ps1 uses). Pure instructions + labels,
; no function calls, so this macro can be inserted from any section.
!macro FvrSearchBody
  StrCpy $VrPathReg ""
  StrCpy $R0 ""

  ; 1) Steam's registry install path (HKLM first, then HKCU; both common
  ;    value names).
  ReadRegStr $R0 HKLM "SOFTWARE\Valve\Steam" "SteamPath"
  !insertmacro FvrTryStem
  ReadRegStr $R0 HKLM "SOFTWARE\Valve\Steam" "InstallPath"
  !insertmacro FvrTryStem
  ReadRegStr $R0 HKCU "SOFTWARE\Valve\Steam" "SteamPath"
  !insertmacro FvrTryStem
  ReadRegStr $R0 HKCU "SOFTWARE\Valve\Steam" "InstallPath"
  !insertmacro FvrTryStem

  ; 2) Well-known SteamVR locations (only while nothing was found yet).
  StrCmp $VrPathReg "" 0 _fvr_known
  StrCmp $VrPathReg "" 0 +3
  IfFileExists "$PROGRAMFILES32\Steam\steamapps\common\SteamVR\bin\win64\vrpathreg.exe" 0 +2
  StrCpy $VrPathReg "$PROGRAMFILES32\Steam\steamapps\common\SteamVR\bin\win64\vrpathreg.exe"
  StrCmp $VrPathReg "" 0 +3
  IfFileExists "$PROGRAMFILES32\Steam\steamapps\common\SteamVR\bin\win32\vrpathreg.exe" 0 +2
  StrCpy $VrPathReg "$PROGRAMFILES32\Steam\steamapps\common\SteamVR\bin\win32\vrpathreg.exe"
  StrCmp $VrPathReg "" 0 +3
  IfFileExists "$PROGRAMFILES\Steam\steamapps\common\SteamVR\bin\win64\vrpathreg.exe" 0 +2
  StrCpy $VrPathReg "$PROGRAMFILES\Steam\steamapps\common\SteamVR\bin\win64\vrpathreg.exe"
  StrCmp $VrPathReg "" 0 +3
  IfFileExists "$LOCALAPPDATA\Steam\steamapps\common\SteamVR\bin\win64\vrpathreg.exe" 0 +2
  StrCpy $VrPathReg "$LOCALAPPDATA\Steam\steamapps\common\SteamVR\bin\win64\vrpathreg.exe"
  _fvr_known:

  ; 3) PATH fallback: 'where vrpathreg.exe', first line only.
  StrCmp $VrPathReg "" 0 _fvr_path_done
  nsExec::ExecToStack '"$SYSDIR\where.exe" vrpathreg.exe'
  Pop $R0
  Pop $R1
  StrCmp $R0 "0" 0 _fvr_path_done
  StrCpy $R2 ""
  StrCpy $R3 0
  StrLen $R4 $R1
  _fvr_fl_loop:
  StrCmp $R3 $R4 _fvr_fl_done
  StrCpy $R5 $R1 1 $R3
  StrCmp $R5 "$\r" _fvr_fl_done
  StrCmp $R5 "$\n" _fvr_fl_done
  StrCpy $R2 "$R2$R5"
  IntOp $R3 $R3 + 1
  Goto _fvr_fl_loop
  _fvr_fl_done:
  StrCmp $R2 "" _fvr_path_done
  IfFileExists "$R2" 0 _fvr_path_done
  StrCpy $VrPathReg $R2
  _fvr_path_done:
!macroend

; The full uninstall sequence, used by the generated Uninstall.exe (the
; setup installer's "Uninstall" section) and by the standalone uninstaller.
; Contains no function calls, so it works from both section kinds.
!macro RunUninstallSteps
  !insertmacro FvrSearchBody
  StrCmp $VrPathReg "" _rus_nodriver
  DetailPrint "Unregistering driver with $VrPathReg"
  nsExec::Exec '"$VrPathReg" removedriver "$INSTDIR\driver\${DRIVER}"'
  Pop $R0
  _rus_nodriver:

  Delete "$INSTDIR\${PROG}.exe"
  Delete "$INSTDIR\${PROG}.vrmanifest"
  RMDir /r "$INSTDIR\actions"
  RMDir /r "$INSTDIR\driver"
  Delete "${MENU_DIR}\${APP_NAME}.lnk"
  Delete "${MENU_DIR}\Uninstall.lnk"
  RMDir "${MENU_DIR}"

  ; Delete the generated uninstaller last (the running uninstaller stub has
  ; already copied itself to %TEMP%, so this works even when it is being run
  ; from $INSTDIR), then remove the directory.
  Delete "$INSTDIR\Uninstall.exe"
  RMDir "$INSTDIR"

  DeleteRegKey HKCU "${UNINST_KEY}"
  DeleteRegKey HKCU "${REG_KEY}"

  ; The app config directory (%APPDATA%\steamvr-joystick-toggle) is kept on
  ; purpose, matching scripts/uninstall.ps1 (its --purge removes it).
!macroend
