// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The one way the app opens a system dialog (file, folder, message box) or hands a URL to the desktop (browser,
// file manager). tests/check_native_dialogs.py fails the build's
// tests if any other source calls SDL_Show*Dialog, SDL_Show*MessageBox or SDL_OpenURL.
//
// No native dialog ever opens under a UI test (--ui-test / --ui-serve scripts), the offscreen or dummy video driver
// (agents, CI) or SF_NO_DIALOGS=1: SDL's portal dialogs open on the desktop even with no window of ours there. The
// request is logged ("dialog requested: open file") and counted (UI tests: dialogs_requested, dialog_kind), and the
// callback gets the path a script queued (dialog_answer PATH) or a cancel.
#pragma once

#include <SDL3/SDL.h>

#include <string>

namespace sf::dialogs {

enum class Kind { None, OpenFile, SaveFile, OpenFolder, Message, Url };

void openFile(SDL_DialogFileCallback callback, void* userdata, SDL_Window* window, const SDL_DialogFileFilter* filters,
              int nfilters, const char* defaultLocation, bool allowMany, const char* title = nullptr);
void saveFile(SDL_DialogFileCallback callback, void* userdata, SDL_Window* window, const SDL_DialogFileFilter* filters,
              int nfilters, const char* defaultLocation);
void openFolder(SDL_DialogFileCallback callback, void* userdata, SDL_Window* window, const char* defaultLocation,
                bool allowMany);
bool message(SDL_MessageBoxFlags flags, const char* title, const char* text, SDL_Window* window);
// A question with two buttons: 1 = `first` (Return), 0 = `second` (Escape or the window's close), -1 = no dialog was
// shown (suppressed as above, or the platform couldn't).
int choose(const char* title, const char* text, const char* first, const char* second, SDL_Window* window);
bool openUrl(const char* url); // false when suppressed (callers say it couldn't open), as SDL_OpenURL

// Opens the folder holding PATH in the file manager with the file selected where the OS allows (Finder, Explorer;
// Linux file managers get the folder). PATH goes as an argument, never through a shell. Under a test or the offscreen
// driver nothing launches: the path is logged and kept (lastRevealed). False: it couldn't start, or Android (none).
bool showInFolder(const std::string& path);
bool canShowInFolder(); // false on Android: no file manager to hand a path to (the button is hidden)
std::string lastRevealed(); // the path the last suppressed showInFolder was asked for ("" none), for UI tests

#ifdef __ANDROID__
std::string androidProjectsDir(); // where projects are saved on Android (NativeDialog.cpp)
#endif
bool suppressed();           // no native dialog now (see above)
void setScripted(bool on);   // a UI test script is running (Demo::loadScript)
void answerNext(std::string path); // the next suppressed dialog answers PATH ("" = cancel)
int requested();             // suppressed requests so far
Kind lastKind();

} // namespace sf::dialogs
