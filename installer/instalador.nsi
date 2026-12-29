Unicode true
!include "MUI2.nsh"

Name "TRAP VOICE PRO"
OutFile "${SALIDA}"
InstallDir "$COMMONFILES64\VST3"
RequestExecutionLevel admin

!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_TEXT "TRAP VOICE PRO instalado. Abre FL Studio: Options > Manage plugins > Find installed plugins."
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_LANGUAGE "Spanish"

Section
  SetOutPath "$INSTDIR\TRAP VOICE PRO.vst3"
  File /r "${ORIGEN}\*.*"
SectionEnd
