; ToneVocal VST3 installer (Windows 64-bit)
Unicode true
!include "MUI2.nsh"
!include "x64.nsh"

!define APPNAME   "ToneVocal"
!define COMPANY   "Creators Virtual"
!define VERSION   "1.0.0"
!define UNINSTKEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\${APPNAME}"
!ifndef BUNDLE
  !define BUNDLE "..\build-win\ToneVocal_artefacts\Release\VST3\ToneVocal.vst3"
!endif

Name "${APPNAME} ${VERSION}"
OutFile "ToneVocal-${VERSION}-Win64-Setup.exe"
InstallDir "$COMMONFILES64\VST3"
RequestExecutionLevel admin
SetCompressor /SOLID lzma
VIProductVersion "${VERSION}.0"
VIAddVersionKey "ProductName" "${APPNAME}"
VIAddVersionKey "CompanyName" "${COMPANY}"
VIAddVersionKey "FileVersion" "${VERSION}"
VIAddVersionKey "FileDescription" "${APPNAME} VST3 Installer"
VIAddVersionKey "LegalCopyright" "${COMPANY}"

!define MUI_ABORTWARNING
!define MUI_FINISHPAGE_TEXT "ToneVocal was installed to:$\r$\n$INSTDIR\ToneVocal.vst3$\r$\n$\r$\nIn Studio One 5: Options > Locations > VST Plug-Ins > make sure this folder is listed, then restart Studio One. ToneVocal appears under Effects > Creators Virtual."
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

Function .onInit
  ${IfNot} ${RunningX64}
    MessageBox MB_ICONSTOP "ToneVocal requires 64-bit Windows."
    Abort
  ${EndIf}
  SetRegView 64
FunctionEnd

Section "Install"
  RMDir /r "$INSTDIR\ToneVocal.vst3"
  SetOutPath "$INSTDIR"
  File /r "${BUNDLE}"
  CreateDirectory "$PROGRAMFILES64\${COMPANY}\${APPNAME}"
  WriteUninstaller "$PROGRAMFILES64\${COMPANY}\${APPNAME}\Uninstall.exe"
  WriteRegStr HKLM "${UNINSTKEY}" "DisplayName" "${APPNAME} (VST3)"
  WriteRegStr HKLM "${UNINSTKEY}" "DisplayVersion" "${VERSION}"
  WriteRegStr HKLM "${UNINSTKEY}" "Publisher" "${COMPANY}"
  WriteRegStr HKLM "${UNINSTKEY}" "InstallLocation" "$INSTDIR\ToneVocal.vst3"
  WriteRegStr HKLM "${UNINSTKEY}" "UninstallString" '"$PROGRAMFILES64\${COMPANY}\${APPNAME}\Uninstall.exe"'
  WriteRegDWORD HKLM "${UNINSTKEY}" "NoModify" 1
  WriteRegDWORD HKLM "${UNINSTKEY}" "NoRepair" 1
SectionEnd

Function un.onInit
  SetRegView 64
FunctionEnd

Section "Uninstall"
  ReadRegStr $0 HKLM "${UNINSTKEY}" "InstallLocation"
  StrCmp $0 "" 0 +2
    StrCpy $0 "$COMMONFILES64\VST3\ToneVocal.vst3"
  RMDir /r "$0"
  DeleteRegKey HKLM "${UNINSTKEY}"
  Delete "$INSTDIR\Uninstall.exe"
  RMDir "$INSTDIR"
  RMDir "$PROGRAMFILES64\${COMPANY}"
SectionEnd
