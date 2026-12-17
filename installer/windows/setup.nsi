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
; The uninstall logic lives in common.nsh and is shared with the standalone
; uninstaller (installer/windows/uninstall.nsi).
;
; Silent install/uninstall:  setup.exe /S   |   Uninstall.exe /S
; The app config directory (%APPDATA%\steamvr-joystick-toggle) is kept on
; uninstall, matching scripts/uninstall.ps1 (use its --purge to remove it).

; Must precede every !include: NSIS locks the target charset/stub once any
; data (Var/Function/File) has been emitted. Same for the compressor.
Unicode True
SetCompressor /SOLID lzma

!ifndef STAGE
  !error "STAGE is not defined. Build with: makensis /DSTAGE=<staged bundle dir> /DOUTFILE=<output exe> installer\windows\setup.nsi"
!endif

!ifndef OUTFILE
  !define OUTFILE "turn-stick-off-steamvr-setup-x64.exe"
!endif

!include "common.nsh"
!include "MUI2.nsh"

Name "${APP_NAME}"
OutFile "${OUTFILE}"
InstallDir "$LOCALAPPDATA\Programs\TurnStickOff"
RequestExecutionLevel user

VIProductVersion "${APP_VERSION}.0"
VIAddVersionKey "ProductName" "${APP_NAME}"
VIAddVersionKey "ProductVersion" "${APP_VERSION}"
VIAddVersionKey "FileVersion" "${APP_VERSION}"
VIAddVersionKey "FileDescription" "${APP_NAME}: SteamVR thumbstick toggle installer"
VIAddVersionKey "CompanyName" "blippyblop"
VIAddVersionKey "LegalCopyright" "Copyright (C) blippyblop"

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

  ; Start menu shortcuts.
  CreateDirectory "${MENU_DIR}"
  CreateShortCut "${MENU_DIR}\${APP_NAME}.lnk" "$INSTDIR\${PROG}.exe"
  WriteUninstaller "$INSTDIR\Uninstall.exe"
  CreateShortCut "${MENU_DIR}\Uninstall.lnk" "$INSTDIR\Uninstall.exe"

  ; Registry entries.
  WriteRegStr HKCU "${REG_KEY}" "InstallDir" "$INSTDIR"
  WriteRegStr HKCU "${UNINST_KEY}" "DisplayName" "${APP_NAME}"
  WriteRegStr HKCU "${UNINST_KEY}" "DisplayVersion" "${APP_VERSION}"
  WriteRegStr HKCU "${UNINST_KEY}" "Publisher" "blippyblop"
  WriteRegStr HKCU "${UNINST_KEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKCU "${UNINST_KEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
  WriteRegStr HKCU "${UNINST_KEY}" "QuietUninstallString" '"$INSTDIR\Uninstall.exe" /S'
  WriteRegDWORD HKCU "${UNINST_KEY}" "NoModify" 1
  WriteRegDWORD HKCU "${UNINST_KEY}" "NoRepair" 1

  ; Optional driver: ask before registering (default: no). Its virtual
  ; controllers compete with the physical controllers for the per-hand
  ; "active controller" slot, so this stays opt-in; the app's "mirror stick
  ; state" toggle additionally keeps the driver dormant until enabled.
  MessageBox MB_YESNO|MB_ICONQUESTION "Register the optional virtual-controller driver with SteamVR now?$\r$\n$\r$\nIt mirrors your thumbstick state for titles where the overlay route does not reach, but its virtual controllers can compete with your physical ones for the hand roles.$\r$\n$\r$\nYou can change this later in the Turn Stick Off app." /SD IDNO IDNO _inst_drv_skip
  !insertmacro FvrSearchBody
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
  Goto _inst_reg_done
  _inst_drv_skip:
  DetailPrint "Driver registration skipped (user declined)"
  _inst_reg_done:
SectionEnd

; ---------------------------------------------------------------------------
; Uninstall (the generated Uninstall.exe runs this section)
; ---------------------------------------------------------------------------

Section "Uninstall"
  !insertmacro RunUninstallSteps
SectionEnd
