// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/SoftKeyboard.h"

#include <SDL3/SDL.h>
#include <imgui.h>
#ifdef __ANDROID__
#include <jni.h>
#endif

#include <algorithm>
#include <atomic>
#include <cstdint>

namespace sf::softkb {

namespace {
std::atomic<float> gTestTop{-1.0f}; // < 0: no test value

#ifdef SF_IOS
void setImeData(ImGuiContext*, ImGuiViewport* viewport, ImGuiPlatformImeData* data) {
    SDL_Window* window = SDL_GetWindowFromID(SDL_WindowID(intptr_t(viewport->PlatformHandle)));
    if (!window) return;
    switch (imeStep(SDL_TextInputActive(window), data->WantVisible)) {
    case ImeStep::Start:
        SDL_SetTextInputArea(window, nullptr, 0); // no area: SDL leaves the view where it is
        iosTextFieldNoScribble(window);           // (before the field takes focus: a Pencil tap brings the keyboard too)
        SDL_StartTextInput(window);
        break;
    case ImeStep::Stop:
        SDL_StopTextInput(window);
        break;
    case ImeStep::None:
        break;
    }
}
#endif

#ifdef __ANDROID__
// SculptForgeActivity.keyboardHeight(): SDL says only that the keyboard shows, not how tall it is.
float androidKeyboardPx() {
    JNIEnv* env = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
    jobject activity = static_cast<jobject>(SDL_GetAndroidActivity());
    if (!env || !activity) return 0.0f;
    jclass cls = env->GetObjectClass(activity); // (the activity's own class: no class loader needed)
    jmethodID height = cls ? env->GetStaticMethodID(cls, "keyboardHeight", "()I") : nullptr;
    const jint px = height ? env->CallStaticIntMethod(cls, height) : 0;
    if (env->ExceptionCheck()) env->ExceptionClear();
    if (cls) env->DeleteLocalRef(cls);
    env->DeleteLocalRef(activity);
    return float(px);
}
#endif
} // namespace

void install(ImGuiPlatformIO& platformIo) {
#ifdef SF_IOS
    platformIo.Platform_SetImeDataFn = setImeData;
#else
    (void)platformIo;
#endif
}

float keyboardTop(SDL_Window* window) {
    if (const float t = gTestTop; t >= 0.0f) return t;
#ifdef SF_IOS
    const float points = window ? iosKeyboardTopPoints(window) : 0.0f;
    return points > 0.0f ? points * SDL_GetWindowPixelDensity(window) : 0.0f;
#elif defined(__ANDROID__)
    const float keyboard = androidKeyboardPx();
    int w = 0, h = 0;
    if (keyboard <= 0.0f || !window || !SDL_GetWindowSizeInPixels(window, &w, &h)) return 0.0f;
    return std::max(float(h) - keyboard, 1.0f);
#else
    (void)window;
    return 0.0f;
#endif
}

void setTestKeyboardTop(float px) { gTestTop = px > 0.0f ? px : -1.0f; }

} // namespace sf::softkb
