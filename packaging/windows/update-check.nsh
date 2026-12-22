; SculptForge installer: the "Check for updates once a day" and "Show SculptForge on Discord" boxes (an NSIS page,
; included through CPACK_NSIS_DEFINES in CMakeLists.txt). Writes bin\installer.json ({"check_updates": true|false,
; "discord_presence": true|false}). The app applies the update choice once per installer run and keeps Edit >
; Preferences > Updates in step (core/UpdateCheck.h, applyInstallerChoice); the Discord choice only counts for a new
; install (no settings yet): a saved one is never changed. A silent install (/S) shows no page: update checks on,
; Discord off unless /DISCORD=1 is given (docs/guide/installing.md). The uninstaller removes the file.
!include nsDialogs.nsh
!include LogicLib.nsh
!include FileFunc.nsh

Var SfUpdateBox
Var SfUpdateState
Var SfDiscordBox
Var SfDiscordState

Function SfUpdatePage
  !insertmacro MUI_HEADER_TEXT "Updates and Discord" "Two things you can turn off."
  nsDialogs::Create 1018
  Pop $0
  ${If} $0 == error
    Abort
  ${EndIf}
  ${NSD_CreateLabel} 0 0 100% 36u "Once a day SculptForge asks sculptforge.app which version is newest. It sends nothing about you or your work (the request carries your IP address, as any web request does). There is no telemetry and no crash upload."
  Pop $0
  ${NSD_CreateCheckbox} 0 44u 100% 12u "Check for updates once a day"
  Pop $SfUpdateBox
  ${If} $SfUpdateState == 0
    ${NSD_Uncheck} $SfUpdateBox
  ${Else}
    ${NSD_Check} $SfUpdateBox
  ${EndIf}
  ${NSD_CreateCheckbox} 0 62u 100% 12u "Show SculptForge on Discord"
  Pop $SfDiscordBox
  ${If} $SfDiscordState == 0
    ${NSD_Uncheck} $SfDiscordBox
  ${Else}
    ${NSD_Check} $SfDiscordBox
  ${EndIf}
  ${NSD_CreateLabel} 0 76u 100% 24u "Discord gets the app name, start time and Sculpting, Painting or Idle, and shows it on your profile. New installs only: a saved setting is kept."
  Pop $0
  ${NSD_CreateLabel} 0 108u 100% 24u "Change either later in Edit > Preferences (Updates, Integrations). Privacy policy: https://sculptforge.app/privacy.html"
  Pop $0
  ${NSD_OnBack} SfUpdatePageLeave ; (Back keeps the boxes as they are too)
  nsDialogs::Show
FunctionEnd

Function SfUpdatePageLeave
  ${NSD_GetState} $SfUpdateBox $SfUpdateState
  ${NSD_GetState} $SfDiscordBox $SfDiscordState
FunctionEnd

; Inside the install section, after the files are in place.
!macro SfWriteInstallerJson
  ${If} ${Silent}
    ${GetParameters} $1
    ClearErrors
    ${GetOptions} $1 "/DISCORD=" $SfDiscordState
    ClearErrors ; (no /DISCORD: GetOptions leaves the error flag set)
  ${EndIf}
  CreateDirectory '$INSTDIR\bin'
  FileOpen $0 '$INSTDIR\bin\installer.json' w
  ${If} $SfUpdateState == 0
    FileWrite $0 '{$\"check_updates$\": false, '
  ${Else}
    FileWrite $0 '{$\"check_updates$\": true, '
  ${EndIf}
  ${If} $SfDiscordState == 1
    FileWrite $0 '$\"discord_presence$\": true}$\r$\n'
  ${Else}
    FileWrite $0 '$\"discord_presence$\": false}$\r$\n'
  ${EndIf}
  FileClose $0
!macroend

; Inside the uninstall section.
!macro SfRemoveInstallerJson
  Delete '$INSTDIR\bin\installer.json'
!macroend
