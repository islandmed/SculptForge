// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/NativeDialog.h"

#include "app/OpenUrl.h"
#include "app/PickedFile.h"
#include "app/Support.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string_view>

#include <filesystem>

#if defined(__ANDROID__) || defined(SF_IOS)
#include <chrono>
#include <vector>
#endif
#ifdef __ANDROID__
#include <SDL3/SDL_system.h>
#include <jni.h>
#endif

namespace sf::dialogs {

namespace {

SaveNamer g_namer = nullptr;
void* g_namerApp = nullptr;
std::string g_namerTestFolder; // (main thread only)
std::atomic<bool> g_scripted{false};
std::atomic<int> g_requested{0};
std::atomic<int> g_lastKind{int(Kind::None)};
std::mutex g_mutex;
std::string g_answer;
bool g_haveAnswer = false;
std::atomic<const char*> g_pickedNote{nullptr}; // (a constant text: takePickedNote)

const char* kindName(Kind k) {
    switch (k) {
    case Kind::OpenFile: return "open file";
    case Kind::SaveFile: return "save file";
    case Kind::OpenFolder: return "open folder";
    case Kind::Message: return "message box";
    case Kind::Url: return "open url";
    default: return "none";
    }
}

// Logs and counts the request; true when it must not open (then CALLBACK, if any, has been answered).
bool intercept(Kind kind, SDL_DialogFileCallback callback, void* userdata) {
    if (!suppressed()) return false;
    ++g_requested;
    g_lastKind = int(kind);
    std::string answer;
    {
        std::lock_guard lock(g_mutex);
        if (g_haveAnswer) answer = std::exchange(g_answer, std::string());
        g_haveAnswer = false;
    }
    SDL_Log("dialog requested: %s (none opens here: %s)", kindName(kind),
            !callback ? "not shown" : answer.empty() ? "cancelled" : answer.c_str());
    if (callback) {
        const char* const cancelled[] = {nullptr};
        const char* const chosen[] = {answer.c_str(), nullptr};
        callback(userdata, answer.empty() ? cancelled : chosen, -1);
    }
    return true;
}

std::string firstExtension(const SDL_DialogFileFilter* filters, int nfilters) {
    if (nfilters < 1 || !filters || !filters[0].pattern) return {};
    std::string p = filters[0].pattern;
    p = p.substr(0, p.find(';'));
    return p == "*" ? std::string() : p;
}

// The suggested name for a save with no picker: the caller's, else Untitled with the format's extension.
std::string suggestedName(const char* defaultLocation, const std::string& ext) {
    std::string name;
    if (defaultLocation && *defaultLocation) { // (UTF-8 both ways: a name in any script)
        const std::string_view loc(defaultLocation);
        const auto u8 = std::filesystem::path(std::u8string(loc.begin(), loc.end())).filename().u8string();
        name.assign(u8.begin(), u8.end());
    }
    if (name.empty()) name = "Untitled" + (ext.empty() ? std::string() : "." + ext);
    return name;
}

#if defined(__ANDROID__) || defined(SF_IOS)

// Where Save writes without a picker: the app's own Projects folder (Android), Documents (iPad).
std::string projectsDir() {
#ifdef __ANDROID__
    return androidProjectsDir();
#else
    return iosDocumentsDir();
#endif
}
#endif

#ifdef __ANDROID__
// Android (android/README.md): the system document picker answers content:// URIs, which the app's file code can't
// open. Each picked file is copied (SDL reads content URIs) into the app's own storage first and the app gets that
// copy. Saving needs no picker: projects go to the app's Projects folder (androidProjectsDir), where Recent files and
// a USB cable find them. (M2: export to any folder through the picker.)
std::string fileNameOf(const std::string& uri) {
    std::string name = uri.substr(uri.find_last_of('/') + 1);
    std::string out; // percent-decoded ("primary%3ADownload%2Fbust.sfproj")
    for (size_t i = 0; i < name.size(); ++i) {
        if (name[i] == '%' && i + 2 < name.size()) {
            out += char(std::strtol(name.substr(i + 1, 2).c_str(), nullptr, 16));
            i += 2;
        } else out += name[i];
    }
    if (const size_t cut = out.find_last_of("/:"); cut != std::string::npos) out = out.substr(cut + 1);
    return out;
}

bool copyIn(const char* from, const std::filesystem::path& to) {
    SDL_IOStream* in = SDL_IOFromFile(from, "rb");
    if (!in) return false;
    SDL_IOStream* out = SDL_IOFromFile(to.string().c_str(), "wb");
    bool ok = out != nullptr;
    char buf[1 << 16];
    for (size_t n; ok && (n = SDL_ReadIO(in, buf, sizeof buf)) > 0;) ok = SDL_WriteIO(out, buf, n) == n;
    ok = ok && SDL_GetIOStatus(in) == SDL_IO_STATUS_EOF; // (0 bytes is also what a lost connection gives: half a cloud file is no file)
    SDL_CloseIO(in);
    if (out) ok = SDL_CloseIO(out) && ok;
    return ok;
}

// The name the offering app shows for the file ("" = it gives none): the address itself often has only a number.
std::string shownNameOf(const char* uri) {
    auto* env = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
    jobject activity = static_cast<jobject>(SDL_GetAndroidActivity());
    if (!env || !activity) return {};
    std::string name;
    jclass cls = env->GetObjectClass(activity);
    jmethodID get = cls ? env->GetStaticMethodID(cls, "pickedName", "(Ljava/lang/String;)[B") : nullptr;
    jstring juri = get ? env->NewStringUTF(uri) : nullptr;
    auto answer = juri ? static_cast<jbyteArray>(env->CallStaticObjectMethod(cls, get, juri)) : nullptr;
    if (env->ExceptionCheck()) {
        env->ExceptionClear();
        answer = nullptr;
    }
    if (answer) {
        name.resize(size_t(env->GetArrayLength(answer)));
        env->GetByteArrayRegion(answer, 0, jsize(name.size()), reinterpret_cast<jbyte*>(name.data()));
        env->DeleteLocalRef(answer);
    }
    if (juri) env->DeleteLocalRef(juri);
    if (cls) env->DeleteLocalRef(cls);
    env->DeleteLocalRef(activity);
    return name;
}

struct PickedCopy {
    SDL_DialogFileCallback callback;
    void* userdata;
    std::string patterns; // every ending the dialog opens ("obj;glb;*")
};

// One picked file into `dir` under a name that says its kind (PickedFile.h); "" = refused, with the reason for the app to show.
std::string takeIn(const char* uri, const std::filesystem::path& dir, const std::string& patterns, const std::vector<std::string>& taken) {
    std::error_code ec;
    const std::filesystem::path incoming = dir / kPickedIncoming;
    if (!copyIn(uri, incoming)) {
        SDL_Log("Couldn't copy %s: %s", uri, SDL_GetError());
        std::filesystem::remove(incoming, ec);
        g_pickedNote = kPickedUnread;
        return {};
    }
    std::vector<uint8_t> head(kPickedHeadBytes);
    size_t got = 0;
    if (SDL_IOStream* in = SDL_IOFromFile(incoming.string().c_str(), "rb")) {
        got = SDL_ReadIO(in, head.data(), head.size());
        SDL_CloseIO(in);
    }
    head.resize(got);
    std::string shown = shownNameOf(uri);
    if (shown.empty()) shown = fileNameOf(uri);
    const PickedFile file = pickedFile(shown, head, uint64_t(std::filesystem::file_size(incoming, ec)), patterns);
    if (file.refusal) {
        SDL_Log("Picked file refused: %s", file.refusal);
        std::filesystem::remove(incoming, ec);
        g_pickedNote = file.refusal;
        return {};
    }
    if (const KeptFile kept = keepPicked(incoming, dir, file.name, taken); !kept.path.empty()) {
        if (kept.note) g_pickedNote = kept.note;
        return kept.path;
    }
    SDL_Log("Couldn't keep the picked file %s", file.name.c_str());
    std::filesystem::remove(incoming, ec);
    g_pickedNote = kPickedUnread;
    return {};
}

void SDLCALL copyPicked(void* userdata, const char* const* uris, int filter) {
    PickedCopy* p = static_cast<PickedCopy*>(userdata);
    std::vector<std::string> local;
    if (uris) {
        std::error_code ec;
        const std::filesystem::path dir = std::filesystem::path(SDL_GetAndroidInternalStoragePath()) / "Opened";
        std::filesystem::create_directories(dir, ec);
        for (int i = 0; uris[i]; ++i)
            if (std::string path = takeIn(uris[i], dir, p->patterns, local); !path.empty()) local.push_back(std::move(path));
    }
    std::vector<const char*> list;
    for (const std::string& l : local) list.push_back(l.c_str());
    list.push_back(nullptr);
    p->callback(p->userdata, uris ? list.data() : nullptr, filter);
    delete p;
}
#endif

} // namespace

#ifdef __ANDROID__
std::string androidProjectsDir() {
    const char* ext = SDL_GetAndroidExternalStoragePath(); // (app-specific: no storage permission)
    std::filesystem::path dir = std::filesystem::path(ext ? ext : SDL_GetAndroidInternalStoragePath()) / "Projects";
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    return dir.string();
}
#endif

void setSaveNamer(SaveNamer namer, void* app) {
    g_namer = namer;
    g_namerApp = app;
}

void setSaveNamerTest(std::string folder) { g_namerTestFolder = std::move(folder); }

void answerSaveName(const SaveNameRequest& request, const std::string& path) {
    if (!request.callback) return;
    const char* const cancelled[] = {nullptr};
    const char* const chosen[] = {path.c_str(), nullptr};
    if (!path.empty()) SDL_Log("Saving to %s", path.c_str());
    request.callback(request.userdata, path.empty() ? cancelled : chosen, path.empty() ? -1 : 0);
}

bool suppressed() {
    if (g_scripted) return true;
    if (const char* e = std::getenv("SF_NO_DIALOGS"); e && *e && std::strcmp(e, "0") != 0) return true;
    const char* driver = SDL_GetCurrentVideoDriver();
    if (!driver) driver = SDL_GetHint(SDL_HINT_VIDEO_DRIVER);
    if (!driver) driver = std::getenv("SDL_VIDEO_DRIVER");
    return driver && (std::strcmp(driver, "offscreen") == 0 || std::strcmp(driver, "dummy") == 0);
}

// A script starts counting from zero: the warm UI pool runs many scripts in one process (tools/test/warm_ui.py), so a
// request left over from the previous script must not show up in the next one's dialogs_requested.
void setScripted(bool on) {
    g_scripted = on;
    g_namerTestFolder.clear(); // (the next script starts with the desktop's own way)
    if (on) {
        g_requested = 0;
        g_lastKind = int(Kind::None);
        std::lock_guard<std::mutex> lock(g_mutex);
        g_answer.clear();
        g_haveAnswer = false;
    }
}

void answerNext(std::string path) {
    std::lock_guard lock(g_mutex);
    g_answer = std::move(path);
    g_haveAnswer = true;
}

int requested() { return g_requested; }
void setPickedNote(const char* text) { g_pickedNote = text; }
const char* takePickedNote() { return g_pickedNote.exchange(nullptr); }
Kind lastKind() { return Kind(g_lastKind.load()); }

void openFile(SDL_DialogFileCallback callback, void* userdata, SDL_Window* window, const SDL_DialogFileFilter* filters,
              int nfilters, const char* defaultLocation, bool allowMany, const char* title) {
    if (intercept(Kind::OpenFile, callback, userdata)) return;
#ifdef __ANDROID__
    std::string patterns;
    for (int i = 0; filters && i < nfilters; ++i) patterns += std::string(i ? ";" : "") + filters[i].pattern;
    auto* copy = new PickedCopy{callback, userdata, std::move(patterns)};
    SDL_ShowOpenFileDialog(copyPicked, copy, window, filters, nfilters, nullptr, allowMany);
    (void)title;
    return;
#elif defined(SF_IOS)
    iosOpenFile(callback, userdata, window, filters, nfilters, allowMany);
    (void)defaultLocation, (void)title;
#else
    if (!title) {
        SDL_ShowOpenFileDialog(callback, userdata, window, filters, nfilters, defaultLocation, allowMany);
        return;
    }
    const SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetPointerProperty(props, SDL_PROP_FILE_DIALOG_FILTERS_POINTER, const_cast<SDL_DialogFileFilter*>(filters));
    SDL_SetNumberProperty(props, SDL_PROP_FILE_DIALOG_NFILTERS_NUMBER, nfilters);
    SDL_SetPointerProperty(props, SDL_PROP_FILE_DIALOG_WINDOW_POINTER, window);
    SDL_SetStringProperty(props, SDL_PROP_FILE_DIALOG_LOCATION_STRING, defaultLocation);
    SDL_SetBooleanProperty(props, SDL_PROP_FILE_DIALOG_MANY_BOOLEAN, allowMany);
    SDL_SetStringProperty(props, SDL_PROP_FILE_DIALOG_TITLE_STRING, title);
    SDL_ShowFileDialogWithProperties(SDL_FILEDIALOG_OPENFILE, callback, userdata, props);
    SDL_DestroyProperties(props);
#endif
}

void saveFile(SDL_DialogFileCallback callback, void* userdata, SDL_Window* window, const SDL_DialogFileFilter* filters,
              int nfilters, const char* defaultLocation) {
    if (g_namer && !g_namerTestFolder.empty()) { // (a UI test: the phone's sheet, here)
        const std::string ext = firstExtension(filters, nfilters);
        ++g_requested;
        g_lastKind = int(Kind::SaveFile);
        g_namer(g_namerApp, SaveNameRequest{callback, userdata, g_namerTestFolder, g_namerTestFolder,
                                            suggestedName(defaultLocation, ext), ext});
        return;
    }
    if (intercept(Kind::SaveFile, callback, userdata)) return;
#if defined(__ANDROID__) || defined(SF_IOS)
    const std::string ext = firstExtension(filters, nfilters);
    std::string name = suggestedName(defaultLocation, ext);
    if (g_namer) {
#ifdef SF_IOS
        const std::string where = "On My iPad > SculptForge";
#else
        const std::string where = "SculptForge > Projects";
#endif
        g_namer(g_namerApp, SaveNameRequest{callback, userdata, projectsDir(), where, name, ext});
        (void)window;
        return;
    }
    std::filesystem::path path = std::filesystem::path(projectsDir()) / name;
    std::error_code ec;
    if (std::filesystem::exists(path, ec)) { // never over another project: "bust-1731340000.sfproj"
        const auto t = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch());
        path.replace_filename(path.stem().string() + "-" + std::to_string(t.count()) + path.extension().string());
    }
    const std::string chosen = path.string();
    const char* const list[] = {chosen.c_str(), nullptr};
    SDL_Log("Saving to %s (the app's projects folder)", chosen.c_str());
    callback(userdata, list, 0);
    (void)window;
#else
    SDL_ShowSaveFileDialog(callback, userdata, window, filters, nfilters, defaultLocation);
#endif
}

void openFolder(SDL_DialogFileCallback callback, void* userdata, SDL_Window* window, const char* defaultLocation,
                bool allowMany) {
    if (intercept(Kind::OpenFolder, callback, userdata)) return;
#if defined(__ANDROID__) || defined(SF_IOS)
    // No folder picker the app's file code can use (content:// trees, security-scoped folders): as a cancel, for now.
    SDL_Log("dialog requested: open folder (not on this device yet)");
    const char* const cancelled[] = {nullptr};
    callback(userdata, cancelled, -1);
    (void)window, (void)defaultLocation, (void)allowMany;
#else
    SDL_ShowOpenFolderDialog(callback, userdata, window, defaultLocation, allowMany);
#endif
}

bool message(SDL_MessageBoxFlags flags, const char* title, const char* text, SDL_Window* window) {
    if (intercept(Kind::Message, nullptr, nullptr)) return false;
    return SDL_ShowSimpleMessageBox(flags, title, text, window);
}

int choose(const char* title, const char* text, const char* first, const char* second, SDL_Window* window) {
    if (intercept(Kind::Message, nullptr, nullptr)) return -1;
    SDL_MessageBoxButtonData buttons[2] = {};
    buttons[0].flags = SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT;
    buttons[0].buttonID = 0;
    buttons[0].text = second;
    buttons[1].flags = SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT;
    buttons[1].buttonID = 1;
    buttons[1].text = first;
    SDL_MessageBoxData data = {};
    data.flags = SDL_MESSAGEBOX_INFORMATION;
    data.window = window;
    data.title = title;
    data.message = text;
    data.numbuttons = 2;
    data.buttons = buttons;
    int id = -1;
    if (!SDL_ShowMessageBox(&data, &id)) return -1;
    return id == 1 ? 1 : 0;
}

bool openUrl(const char* url) {
    if (intercept(Kind::Url, nullptr, nullptr)) {
        SDL_Log("  (url: %s)", url ? url : "");
        return false;
    }
    if (!url) return SDL_OpenURL(url);
    if (!kSiteMembershipShown && membershipPurchaseLink(url)) { // (the iPad: no way to buy from the app, Support.h)
        SDL_Log("open url: %s is not opened on this device (memberships are on the website)", url);
        return false;
    }
    { // the same URL at most once per 2 s (a double click, a key repeat, two handlers for one button)
        static sf::opener::Debounce debounce;
        static std::mutex mutex;
        const double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
        std::lock_guard lock(mutex);
        if (!debounce.allow(url, now)) {
            SDL_Log("open url: %s again within 2 s, once is enough", url);
            return true;
        }
    }
#if defined(__linux__) && !defined(__ANDROID__)
    // The browser gets the environment the app was started with (no AppImage paths, no test-run XDG folders), detached.
    if (sf::opener::launch(url)) return true;
#endif
    return SDL_OpenURL(url);
}

} // namespace sf::dialogs
