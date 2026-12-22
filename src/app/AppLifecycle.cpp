// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The app going to the background and coming back. SDL hands DID_ENTER_BACKGROUND, DID_ENTER_FOREGROUND and LOW_MEMORY
// to event watchers only, never to the queue the loop reads (SDL_SendAppEvent), and on Android it then waits inside the
// event pump until the app is in front again: a save the loop would do comes too late, Android may end the app before.
// So the watcher saves right there, on SDL's main thread, before SDL's pause goes on; the return (the store and the
// sign-in service asked again) waits for the loop. The iPad keeps its own way: its window is hidden first
// (App::windowVisibilityEvent). Desktop UI tests reach the watcher through the same SDL calls (app_background).
#include "app/App.h"
#include "app/CrashLog.h"
#include "core/MemoryGuard.h"

#include <SDL3/SDL_init.h>
#include <SDL3/SDL_log.h>
#ifdef __ANDROID__
#include <SDL3/SDL_system.h>
#include <jni.h>
#endif

#include <cstdio>
#include <cstdlib>
#include <filesystem>

namespace sf {

namespace {
constexpr uint32_t kPendingBackground = 1u, kPendingForeground = 2u, kPendingLowMemory = 4u;
std::filesystem::path fsPath(const std::string& utf8) { return std::filesystem::path(std::u8string(utf8.begin(), utf8.end())); }
}

bool SDLCALL App::lifecycleWatch(void* self, SDL_Event* e) {
    App& app = *static_cast<App*>(self);
    uint32_t pending = 0;
    if (e->type == SDL_EVENT_TERMINATING) { // Android's onDestroy: the window is gone, nobody can answer a question any more
        if (SDL_IsMainThread()) app.endBySystem();
        return true;
    }
    if (e->type == SDL_EVENT_DID_ENTER_FOREGROUND) app.backgroundSaved_ = false;
    switch (e->type) {
    case SDL_EVENT_DID_ENTER_BACKGROUND:
        pending = kPendingBackground;
        break;
    case SDL_EVENT_DID_ENTER_FOREGROUND:
        pending = kPendingForeground;
        break;
    case SDL_EVENT_LOW_MEMORY: // Android's onTrimMemory (SDLActivity)
        pending = kPendingLowMemory;
        break;
    default:
        return true; // (every queued event passes here too, from any thread: nothing else is touched)
    }
    // SDL calls this on its main thread (Android: in the event pump), which is the app's. Any other thread only leaves a note.
    if (SDL_IsMainThread() && pending != kPendingForeground) {
        if (pending == kPendingBackground) app.backgroundSaved_ = app.saveForBackground();
        trimProcessMemory(); // (Play's memory vitals count the background app's resident memory: give the freed heap back)
    } else {
        app.lifecyclePending_.fetch_or(pending);
    }
    return true;
}

// Android closed the app's window (Back, a free-form window's X, swiped away). SDL also queues a QUIT, whose "Save changes?" would
// wait unseen while the process lived on, and SDL ends a start that finds such a process with System.exit under our running
// threads. So unsaved work is kept for the next start, which restores it without a word, and the process ends here.
void App::endBySystem() {
    settleStrokes(); // (a model's first stroke counts only once it is done)
    if (unsaved()) { // (also a stroke that never ended: no clean end, and no marker)
        bool kept = backgroundSaved_ || saveForBackground(); // (its pause came first, as a rule: written already)
        if (autosaveMinutes_ <= 0 && autosaveNow()) markBackgroundSaved(), kept = true; // (autosave off: this is no interval, it's the only copy)
        SDL_Log("Closed by the system: unsaved work %s", kept ? "kept for the next start" : "NOT saved");
    } else {
        finishProject(); // as any quit with nothing unsaved
        autosavePrefs(true);
        SDL_Log("Closed by the system: nothing unsaved");
    }
#ifdef __ANDROID__
    crashlog::stop(); // (a normal end: the next start reports no crash)
    std::fflush(nullptr);
    std::_Exit(0); // (no static destructors: worker threads still run)
#endif
}

// After every swap; only the first one counts (SculptForgeActivity.firstFrameShown).
void App::firstFrameShown() {
#ifdef __ANDROID__
    static bool told = false;
    if (told) return;
    told = true;
    JNIEnv* env = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
    jobject activity = static_cast<jobject>(SDL_GetAndroidActivity());
    if (!env || !activity) return;
    jclass cls = env->GetObjectClass(activity);
    jmethodID shown = cls ? env->GetMethodID(cls, "firstFrameShown", "()V") : nullptr;
    if (shown) env->CallVoidMethod(activity, shown);
    if (env->ExceptionCheck()) env->ExceptionClear();
    if (cls) env->DeleteLocalRef(cls);
    env->DeleteLocalRef(activity);
#endif
}

void App::lifecycleWatchStart(bool on) {
#ifndef SF_IOS
    if (on && !lifecycleWatching_) lifecycleWatching_ = SDL_AddEventWatch(&App::lifecycleWatch, this);
    if (!on && lifecycleWatching_) SDL_RemoveEventWatch(&App::lifecycleWatch, this), lifecycleWatching_ = false;
#else
    (void)on;
#endif
}

bool App::lifecycleRun() {
    const uint32_t pending = lifecyclePending_.exchange(0);
    if (!pending) return false;
    if (pending & kPendingBackground) saveForBackground();
    if (pending & (kPendingBackground | kPendingLowMemory)) trimProcessMemory();
    if (pending & kPendingForeground) {
        // In front again: an end from here on is a crash until the next background save (the marker is that save's: BackgroundRestore.h).
        std::error_code ec;
        if (!prefDir_.empty()) std::filesystem::remove(fsPath(prefDir_ + "background_saved"), ec);
        setPerfSessionAsleep(false);
        storeForeground(true); // (a Play build: the purchases may have changed meanwhile; PanelStoreMembership.cpp)
    }
    return true;
}

} // namespace sf
