; Installer. Called by build.ps1 with /DVERSION, /DSTAGE and /DOUTFILE.
!include "MUI2.nsh"

!define UNINSTKEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\Stitchly2D"

Name "Stitchly2D ${VERSION}"
OutFile "${OUTFILE}"
InstallDir "$PROGRAMFILES64\Stitchly2D"
RequestExecutionLevel admin
SetCompressor /SOLID lzma

!insertmacro MUI_PAGE_LICENSE "${STAGE}\LICENSE"
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"
!insertmacro MUI_LANGUAGE "German"

Section
    SetShellVarContext all
    SetRegView 64
    SetOutPath "$INSTDIR"
    File /r "${STAGE}\*"
    WriteUninstaller "$INSTDIR\uninstall.exe"
    CreateDirectory "$SMPROGRAMS\Stitchly2D"
    CreateShortcut "$SMPROGRAMS\Stitchly2D\Stitchly2D.lnk" "$INSTDIR\stitchly2d.exe"
    CreateShortcut "$SMPROGRAMS\Stitchly2D\Guider.lnk" "$INSTDIR\guider.exe"
    CreateShortcut "$SMPROGRAMS\Stitchly2D\Yarnbox.lnk" "$INSTDIR\yarnbox.exe"
    WriteRegStr HKLM "${UNINSTKEY}" "DisplayName" "Stitchly2D"
    WriteRegStr HKLM "${UNINSTKEY}" "DisplayVersion" "${VERSION}"
    WriteRegStr HKLM "${UNINSTKEY}" "DisplayIcon" "$INSTDIR\stitchly2d.exe"
    WriteRegStr HKLM "${UNINSTKEY}" "UninstallString" '"$INSTDIR\uninstall.exe"'
SectionEnd

Section "Uninstall"
    SetShellVarContext all
    SetRegView 64
    ; only remove the folder's content if it is our installation
    IfFileExists "$INSTDIR\stitchly2d.exe" 0 done
    RMDir /r "$INSTDIR"
    RMDir /r "$SMPROGRAMS\Stitchly2D"
    DeleteRegKey HKLM "${UNINSTKEY}"
  done:
SectionEnd
