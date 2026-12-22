; Lomax Plus - instalator (NSIS 3, Unicode) - Herbaciarz
; Buduje: installer/build_installer.sh  ->  build/LomaxPlus-<wersja>-Setup.exe
; Instalator nie zawiera plikow gry: naklada latke na LOMAX.EXE wskazanej gry.

!ifndef VERSION
  !define VERSION "0.6.6"
!endif
!ifndef ROOT
  !define ROOT ".."
!endif

Unicode true
SetCompressor /SOLID lzma
Name "Lomax Plus ${VERSION}"
OutFile "${ROOT}\build\LomaxPlus-${VERSION}-Setup.exe"
InstallDir "$PROGRAMFILES32\Psygnosis\Lomax"
RequestExecutionLevel admin
BrandingText "Lomax Plus ${VERSION} - Herbaciarz"
ShowInstDetails show

VIProductVersion "${VERSION}.0"
VIAddVersionKey "ProductName" "Lomax Plus"
VIAddVersionKey "FileDescription" "Lomax Plus - instalator latki do The Adventures of Lomax"
VIAddVersionKey "FileVersion" "${VERSION}"
VIAddVersionKey "LegalCopyright" "Herbaciarz (latka); The Adventures of Lomax (c) 1996 Psygnosis"

!include "MUI2.nsh"
!include "LogicLib.nsh"

!define MUI_ABORTWARNING
; grafika: ikona i logo Lomax Plus (installer/gfx)
!define MUI_ICON "${ROOT}\installer\gfx\lomaxplus.ico"
!define MUI_UNICON "${ROOT}\installer\gfx\lomaxplus.ico"
!define MUI_WELCOMEFINISHPAGE_BITMAP "${ROOT}\installer\gfx\welcome.bmp"
!define MUI_HEADERIMAGE
!define MUI_HEADERIMAGE_RIGHT
!define MUI_HEADERIMAGE_BITMAP "${ROOT}\installer\gfx\header.bmp"
!define MUI_WELCOMEPAGE_TITLE "$(T_WelcomeTitle)"
!define MUI_WELCOMEPAGE_TEXT "$(T_WelcomeText)"
!define MUI_DIRECTORYPAGE_TEXT_TOP "$(T_DirTop)"
!define MUI_DIRECTORYPAGE_TEXT_DESTINATION "$(T_DirDest)"
!define MUI_FINISHPAGE_RUN "$INSTDIR\LOMAX_PLUS.EXE"
!define MUI_FINISHPAGE_RUN_TEXT "$(T_Run)"
!define MUI_FINISHPAGE_SHOWREADME "$INSTDIR\LomaxPlus_CZYTAJ.txt"
!define MUI_FINISHPAGE_SHOWREADME_TEXT "$(T_Readme)"
!define MUI_FINISHPAGE_SHOWREADME_NOTCHECKED

!insertmacro MUI_PAGE_WELCOME
!define MUI_PAGE_HEADER_TEXT "$(T_DirHead)"
!define MUI_PAGE_HEADER_SUBTEXT "$(T_DirSub)"
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "Polish"
!insertmacro MUI_LANGUAGE "English"
!insertmacro MUI_RESERVEFILE_LANGDLL

LangString T_WelcomeTitle ${LANG_POLISH} "Instalacja Lomax Plus ${VERSION}"
LangString T_WelcomeTitle ${LANG_ENGLISH} "Lomax Plus ${VERSION} setup"
LangString T_WelcomeText ${LANG_POLISH} "Nieoficjalna łatka do The Adventures of Lomax (PC):$\r$\n16:9 / 16:10, polska wersja językowa, filtry CRT i ostre piksele, OpenGL / Vulkan, zapis stanu, pad i menu w grze.$\r$\n$\r$\nPotrzebna jest zainstalowana gra (LOMAX.EXE z 1997-04-03, wersja z polskim instalatorem albo angielska). Oryginalny LOMAX.EXE zostaje bez zmian – powstanie LOMAX_PLUS.EXE i skrót $\"Lomax Plus$\" na pulpicie."
LangString T_WelcomeText ${LANG_ENGLISH} "Unofficial patch for The Adventures of Lomax (PC):$\r$\n16:9 / 16:10, Polish language, CRT and sharp-pixel filters, OpenGL / Vulkan, save states, gamepad and in-game menu.$\r$\n$\r$\nThe game must be installed (LOMAX.EXE dated 1997-04-03, Polish-installer or English release). The original LOMAX.EXE is not modified - LOMAX_PLUS.EXE and a $\"Lomax Plus$\" desktop shortcut are created."
LangString T_DirTop ${LANG_POLISH} "Wskaż folder, w którym jest zainstalowana gra (ten z plikiem LOMAX.EXE i folderem WORLDS). Przycisk Zainstaluj włączy się, gdy w folderze będzie LOMAX.EXE."
LangString T_DirTop ${LANG_ENGLISH} "Choose the folder where the game is installed (the one containing LOMAX.EXE and the WORLDS folder). Install becomes active once LOMAX.EXE is found."
LangString T_DirHead ${LANG_POLISH} "Folder gry"
LangString T_DirHead ${LANG_ENGLISH} "Game folder"
LangString T_DirSub ${LANG_POLISH} "Wskaż, gdzie jest zainstalowana gra The Adventures of Lomax."
LangString T_DirSub ${LANG_ENGLISH} "Choose where The Adventures of Lomax is installed."
LangString T_DirDest ${LANG_POLISH} "Folder gry The Adventures of Lomax"
LangString T_DirDest ${LANG_ENGLISH} "The Adventures of Lomax game folder"
LangString T_Run ${LANG_POLISH} "Uruchom Lomax Plus"
LangString T_Run ${LANG_ENGLISH} "Start Lomax Plus"
LangString T_Readme ${LANG_POLISH} "Pokaż opis (CZYTAJ)"
LangString T_Readme ${LANG_ENGLISH} "Show readme"
LangString T_Patching ${LANG_POLISH} "Nakładanie łatki na LOMAX.EXE..."
LangString T_Patching ${LANG_ENGLISH} "Patching LOMAX.EXE..."
LangString E_2 ${LANG_POLISH} "Nie znaleziono LOMAX.EXE w wybranym folderze."
LangString E_2 ${LANG_ENGLISH} "LOMAX.EXE was not found in the selected folder."
LangString E_3 ${LANG_POLISH} "Ta wersja LOMAX.EXE nie jest obsługiwana.$\r$\nPotrzebny jest LOMAX.EXE z 1997-04-03 (wersja z polskim instalatorem albo angielska), bez innych modyfikacji."
LangString E_3 ${LANG_ENGLISH} "This LOMAX.EXE version is not supported.$\r$\nLOMAX.EXE dated 1997-04-03 (Polish-installer or English release) without other modifications is required."
LangString E_4 ${LANG_POLISH} "Nie można zapisać plików w folderze gry (brak uprawnień albo gra jest uruchomiona)."
LangString E_4 ${LANG_ENGLISH} "Cannot write to the game folder (no permission, or the game is running)."
LangString E_X ${LANG_POLISH} "Nakładanie łatki nie powiodło się (kod $0)."
LangString E_X ${LANG_ENGLISH} "Patching failed (code $0)."
LangString S_Uninst ${LANG_POLISH} "Odinstaluj Lomax Plus"
LangString S_Uninst ${LANG_ENGLISH} "Uninstall Lomax Plus"
LangString S_Readme ${LANG_POLISH} "Lomax Plus - opis"
LangString S_Readme ${LANG_ENGLISH} "Lomax Plus - readme"

Function .onInit
  !insertmacro MUI_LANGDLL_DISPLAY
FunctionEnd

; Dalej tylko wtedy, gdy w folderze jest LOMAX.EXE
Function .onVerifyInstDir
  IfFileExists "$INSTDIR\LOMAX.EXE" +2
    Abort
FunctionEnd

Section "Lomax Plus" SecMain
  SectionIn RO
  InitPluginsDir
  SetOutPath "$PLUGINSDIR"
  File "${ROOT}\build\lomaxplus_patcher.exe"
  File "${ROOT}\patch\lomax-plus.bin"
  File "${ROOT}\translation\GAME_PL.txt"

  DetailPrint "$(T_Patching)"
  nsExec::Exec '"$PLUGINSDIR\lomaxplus_patcher.exe" "$INSTDIR" "$PLUGINSDIR\lomax-plus.bin" "$PLUGINSDIR\GAME_PL.txt"'
  Pop $0
  ${If} $0 != 0
    ${If} $0 == 2
      MessageBox MB_ICONSTOP "$(E_2)"
    ${ElseIf} $0 == 3
      MessageBox MB_ICONSTOP "$(E_3)"
    ${ElseIf} $0 == 4
      MessageBox MB_ICONSTOP "$(E_4)"
    ${Else}
      MessageBox MB_ICONSTOP "$(E_X)"
    ${EndIf}
    Abort
  ${EndIf}
  DetailPrint "LOMAX_PLUS.EXE OK"

  SetOutPath "$INSTDIR"
  File "/oname=LomaxPlus_CZYTAJ.txt" "${ROOT}\docs\CZYTAJ.txt"
  File "${ROOT}\build\LOMAXPLUS_AUDIO.DLL"
  File "/oname=LomaxPlus.ico" "${ROOT}\installer\gfx\lomaxplus.ico"
  CreateDirectory "$INSTDIR\MUSIC"
  WriteUninstaller "$INSTDIR\LomaxPlus_Odinstaluj.exe"

  ; skroty: pulpit i menu Start (folder roboczy = folder gry)
  SetShellVarContext current
  CreateShortCut "$DESKTOP\Lomax Plus.lnk" "$INSTDIR\LOMAX_PLUS.EXE" "" "$INSTDIR\LomaxPlus.ico" 0 SW_SHOWNORMAL "" "Lomax Plus"
  CreateDirectory "$SMPROGRAMS\Lomax Plus"
  CreateShortCut "$SMPROGRAMS\Lomax Plus\Lomax Plus.lnk" "$INSTDIR\LOMAX_PLUS.EXE" "" "$INSTDIR\LomaxPlus.ico" 0
  CreateShortCut "$SMPROGRAMS\Lomax Plus\$(S_Readme).lnk" "$INSTDIR\LomaxPlus_CZYTAJ.txt"
  CreateShortCut "$SMPROGRAMS\Lomax Plus\$(S_Uninst).lnk" "$INSTDIR\LomaxPlus_Odinstaluj.exe"

  ; wpis w "Aplikacje i funkcje"
  !define UKEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\LomaxPlus"
  WriteRegStr HKLM "${UKEY}" "DisplayName" "Lomax Plus ${VERSION}"
  WriteRegStr HKLM "${UKEY}" "DisplayVersion" "${VERSION}"
  WriteRegStr HKLM "${UKEY}" "Publisher" "Herbaciarz"
  WriteRegStr HKLM "${UKEY}" "DisplayIcon" "$INSTDIR\LomaxPlus.ico"
  WriteRegStr HKLM "${UKEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKLM "${UKEY}" "URLInfoAbout" "https://github.com/eHerbaciarz/lomax-plus"
  WriteRegStr HKLM "${UKEY}" "UninstallString" '"$INSTDIR\LomaxPlus_Odinstaluj.exe"'
  WriteRegDWORD HKLM "${UKEY}" "NoModify" 1
  WriteRegDWORD HKLM "${UKEY}" "NoRepair" 1
SectionEnd

Function un.onInit
  !insertmacro MUI_UNGETLANGUAGE
FunctionEnd

Section "Uninstall"
  Delete "$INSTDIR\LOMAX_PLUS.EXE"
  Delete "$INSTDIR\LomaxPlus_CZYTAJ.txt"
  Delete "$INSTDIR\LOMAXPLUS_AUDIO.DLL"
  Delete "$INSTDIR\LomaxPlus.ico"
  RMDir "$INSTDIR\MUSIC"
  ; przywroc oryginalny GAME.TXT
  IfFileExists "$INSTDIR\GAME_ORIG.TXT" 0 +3
    Delete "$INSTDIR\GAME.TXT"
    Rename "$INSTDIR\GAME_ORIG.TXT" "$INSTDIR\GAME.TXT"
  SetShellVarContext current
  Delete "$DESKTOP\Lomax Plus.lnk"
  RMDir /r "$SMPROGRAMS\Lomax Plus"
  DeleteRegKey HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\LomaxPlus"
  Delete "$INSTDIR\LomaxPlus_Odinstaluj.exe"
  ; zapisy stanu (SAVESTATE_*.LMX), log i ustawienia zostaja
SectionEnd
