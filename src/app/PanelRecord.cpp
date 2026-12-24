// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// File > Record video...: the app's window, or only the 3D view, to an MP4 while you work (docs/guide/exporting.md;
// ai/ScreenRecorder.h encodes). A Stop recording button stays on screen; it is not in the video. The frames are read
// back from what this window drew, so nothing else on the screen can get in, and there is no sound. Cost: nothing while
// not recording; recording, one read-back per video frame.
#include "app/App.h"
#include "ai/OsVideoEncoder.h"
#include "ai/Process.h"
#include "ai/ScreenRecorder.h"
#include "app/ChoiceRow.h"
#include "app/I18n.h"
#include "app/NativeDialog.h"
#include "app/Theme.h"
#include "app/Ui.h"
#include "core/Utf8Path.h"
#include "render/GL.h"

#include <IconsLucide.h>
#include <imgui_impl_opengl3.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <future>
#include <mutex>
#include <vector>

namespace sf {

namespace assets {
extern const unsigned char appIcon[]; // the cube app icon (BrandMark.cpp)
extern const unsigned long long appIcon_size;
} // namespace assets

namespace {

namespace fs = std::filesystem;

constexpr int kRecordMaxSide = 1920; // (a shareable size: text stays readable, the file stays small)

// The system dialogs answer on their own thread.
std::mutex g_pickMutex;
std::string g_pickedFolder, g_pickedLogo;

void SDLCALL onFolderPicked(void*, const char* const* files, int) {
    if (!files || !files[0]) return;
    std::lock_guard lock(g_pickMutex);
    g_pickedFolder = files[0];
}
void SDLCALL onLogoPicked(void*, const char* const* files, int) {
    if (!files || !files[0]) return;
    std::lock_guard lock(g_pickMutex);
    g_pickedLogo = files[0];
}

bool loadLogo(const std::string& file, Image& out, std::string& error) {
    if (file.empty()) return Image::decode(assets::appIcon, size_t(assets::appIcon_size), out, error);
    Image whole;
    if (!Image::load(file, whole, error)) return false;
    out = whole.downscaled(512);
    return true;
}

} // namespace

struct RecordUi {
    bool openRequested = false, windowShown = false;
    ai::ScreenRecorder recorder;
    double startedAt = 0.0;             // ImGui's clock (frame time: real in the window, scripted in UI tests)
    bool viewOnly = false;              // fixed for the running recording
    ImDrawList* stopList = nullptr;     // the Stop button's, drawn after the frame is read
    std::string note;                   // under the window's choices: why it could not start
    long frames = 0;                    // of the last or running recording
    int width = 0, height = 0;
    bool saved = false;
    bool stopAsked = false;  // Stop, or the encoder gave up: finished once no stroke is in the way
    bool savedFirst = false; // the sculpt was on disk when the video was finished (UI tests)
    std::vector<float> grabMs; // what reading each frame took
    ai::RecordFrame pending;   // asked of the GPU (empty rgba: none)
    ai::RecordFrame copying;   // being copied out of the driver's memory, off this thread (empty rgba: none)
    double pendingAt = 0.0, copyingAt = 0.0;
    std::future<void> copy;
};

bool App::recordingVideo() const { return record_ && record_->recorder.running(); }

void App::registerRecordUi() {
#ifndef __ANDROID__
    record_ = std::make_shared<RecordUi>();
    actions_.add([&] {
        Action a;
        a.id = "file.record";
        a.label = "Record video...";
        a.icon = ICON_LC_VIDEO;
        a.palette = "File";
        a.description = "Record the app window, or only the 3D view, to an MP4 while you work. No sound.";
        a.run = [this] { record_->openRequested = true; };
        a.enabled = [this] { return !recordingVideo(); };
        return a;
    }());
    actions_.add([&] {
        Action a;
        a.id = "file.record_stop";
        a.label = "Stop recording";
        a.icon = ICON_LC_SQUARE;
        a.palette = "File";
        a.description = "Stop recording and save the video.";
        a.run = [this] { record_->stopAsked = true; };
        a.enabled = [this] { return recordingVideo(); };
        return a;
    }());
#endif
}

void App::startRecording() {
    if (!record_ || recordingVideo()) return;
    RecordUi& ui = *record_;
    ui.note.clear();
    std::string folder = uiPrefs_.recordFolder;
    if (folder.empty()) {
#ifdef SF_IOS
        folder = dialogs::iosDocumentsDir();
#else
        const char* videos = SDL_GetUserFolder(SDL_FOLDER_VIDEOS);
        if (videos) folder = pathToUtf8(pathFromUtf8(videos) / "SculptForge");
        else folder = configDir_;
#endif
    }
    int fbW = 0, fbH = 0;
    SDL_GetWindowSizeInPixels(window_, &fbW, &fbH);
    if (options_.uiTest.size()) fbW = int(ImGui::GetIO().DisplaySize.x), fbH = int(ImGui::GetIO().DisplaySize.y); // (tests draw into a capture)
    if (uiPrefs_.recordViewOnly) {
        const Renderer::Viewport v = canvasViewportOf(wholeCanvasRect(), fbW, fbH);
        if (v.w > 0) fbW = v.w, fbH = v.h;
    }
    ai::VideoEncoderSpec spec;
    const std::time_t now = std::time(nullptr);
    std::tm when{};
#if defined(_WIN32)
    localtime_s(&when, &now);
#else
    localtime_r(&now, &when);
#endif
    spec.output = ai::recordPath(folder, when);
    ai::recordSize(fbW, fbH, kRecordMaxSide, spec.width, spec.height);
    spec.fps = uiPrefs_.recordFps;
    spec.what = "recording";
    spec.outputArgs = {"-c:v", "libx264", "-preset", "veryfast", "-crf", "23", "-pix_fmt", "yuv420p", "-movflags", "+faststart"};
    spec.osEncoder = true;
    spec.bitsPerPixel = 0.1; // (menus and text need more than a turning model)
    spec.log = [](const std::string& m) { SDL_Log("Record video: %s", m.c_str()); };
    autosaveNow(); // the sculpt is on disk before anything touches the video (an encoder inside the app could take it down)
    Image logo;
    std::string error;
    if (uiPrefs_.recordLogo && !loadLogo(uiPrefs_.recordLogoFile, logo, error)) {
        status_ = ui.note = std::string(tr("The logo image can't be read: ")) + error;
        ui.openRequested = true;
        return;
    }
    if (!ui.recorder.start(spec, std::move(logo), ai::LogoCorner(uiPrefs_.recordLogoCorner), error)) {
        status_ = ui.note = error;
        ui.openRequested = true;
        return;
    }
    ui.viewOnly = uiPrefs_.recordViewOnly;
    ui.startedAt = ImGui::GetTime();
    ui.width = spec.width, ui.height = spec.height;
    ui.frames = 0;
    ui.saved = false;
    ui.stopAsked = false;
    ui.pending = {};
    renderer_.endReadback(); // (a recording stopped on the way to the background left its buffers)
    ui.grabMs.clear();
    ui.pending = {};
    status_ = tr("Recording. Stop recording saves the video.");
    viewportToast_.clear(); // (the last "Video saved: <path>" would be filmed: the path carries the account's name)
    viewportToastUntil_ = 0.0;
    redrawIn(0.0);
}

namespace {
bool takeFrame(RecordUi& ui, Renderer& renderer, bool wait);
void pushCopied(RecordUi& ui);
}

void App::stopRecording(bool takeLast) {
    if (!recordingVideo()) return;
    RecordUi& ui = *record_;
    const double seconds = std::max(0.0, ImGui::GetTime() - ui.startedAt);
    // The last frames asked for are waited for and written; then the read-back's buffers go. Not on the way to the
    // background: iPadOS ends an app that touches the GPU there, so only the frame already copied is written.
    if (takeLast) {
        takeFrame(ui, renderer_, true); // (maps the one asked for, if any)
        pushCopied(ui);
        renderer_.endReadback();
    } else {
        pushCopied(ui);
    }
    ui.pending = {};
    std::string error;
    // (every caller has saved: finishing can take a while, and the app may be ended while it waits)
    ui.savedFirst = !doc_.dirty() || autosaveRevision_ == doc_.undo.revision() * 1000003u + doc_.splatsVersion;
    if (!ui.grabMs.empty()) {
        std::sort(ui.grabMs.begin(), ui.grabMs.end());
        SDL_Log("Record video: grab ms median %.2f p95 %.2f, %zu frames at %dx%d", double(ui.grabMs[ui.grabMs.size() / 2]),
                double(ui.grabMs[ui.grabMs.size() * 95 / 100]), ui.grabMs.size(), ui.width, ui.height);
    }
    ui.saved = ui.recorder.stop(seconds, error);
    ui.frames = ui.recorder.framesQueued();
    SDL_Log("Record video: %ld frames, %ld held from the one before; encoder thread ms median %.2f p95 %.2f", ui.frames,
            ui.recorder.framesHeld(), double(ui.recorder.workMs(0.5)), double(ui.recorder.workMs(0.95)));
    ui.stopList = nullptr;
    status_ = ui.saved ? std::string(tr("Video saved: ")) + ui.recorder.path() : error;
    SDL_Log("%s", status_.c_str());
    toastInViewport(status_, 8.0);
}

namespace {

// The frame whose copy is done, on to the encoder.
void pushCopied(RecordUi& ui) {
    if (ui.copying.rgba.empty()) return;
    ui.copy.wait();
    ui.recorder.push(std::move(ui.copying), ui.copyingAt);
    ui.copying = {};
    ui.frames = ui.recorder.framesQueued();
}

// Moves the read-back on: the frame copied since the last call goes to the encoder, and the one the GPU has finished is
// mapped and copied by another thread (a mapped buffer is slow to read: 8 ms a frame on a PC with an RTX 3060).
// False: the GPU is not there yet (only without `wait`), so nothing new can be asked for.
bool takeFrame(RecordUi& ui, Renderer& renderer, bool wait) {
    if (!ui.copying.rgba.empty()) {
        pushCopied(ui);
        renderer.unmapReadback();
    }
    if (ui.pending.rgba.empty()) return true;
    const uint8_t* data = nullptr;
    const Renderer::Readback got = renderer.mapReadback(ui.pending.rgba.size(), wait, data);
    if (got == Renderer::Readback::NotReady) return false;
    if (got == Renderer::Readback::Mapped) {
        ui.copying = std::move(ui.pending);
        ui.copyingAt = ui.pendingAt;
        ui.copy = std::async(std::launch::async, [data, to = ui.copying.rgba.data(), n = ui.copying.rgba.size()] { std::memcpy(to, data, n); });
    }
    ui.pending = {};
    return true;
}

// Asks for a rectangle of what is drawn (framebuffer pixels, y from the bottom) with the pointer as it is now. It is
// copied out at the next calls: a read-back that doesn't wait for the GPU, two frames late.
void grab(RecordUi& ui, Renderer& renderer, int x, int y, int w, int h, int fbH, float pixels) {
    const auto start = std::chrono::steady_clock::now();
    const bool had = !ui.pending.rgba.empty() || !ui.copying.rgba.empty();
    const bool free = takeFrame(ui, renderer, false); // (still on the GPU: this frame is skipped, never waited for)
    const double seconds = ImGui::GetTime() - ui.startedAt;
    // (the frame Start was pressed in still shows the window of choices: the next one is the first)
    const bool wanted = free && w > 0 && h > 0 && seconds > 0.0 && ui.recorder.wants(seconds);
    if (wanted) {
        // Shrunk to the video's size on the GPU first: a 4K window is 33 MB a frame, the video 8.
        const float k = std::min(1.0f, std::min(float(ui.width) / float(w), float(ui.height) / float(h)));
        ai::RecordFrame& f = ui.pending;
        f.width = std::max(1, int(std::lround(float(w) * k))), f.height = std::max(1, int(std::lround(float(h) * k)));
        f.rgba = ui.recorder.buffer(size_t(f.width) * size_t(f.height) * 4);
        unsigned from = renderer.readableFramebuffer();
        int rx = x, ry = y;
        if (f.width != w || f.height != h) from = renderer.shrunkFramebuffer(from, x, y, w, h, f.width, f.height), rx = ry = 0;
        renderer.startReadback(from, rx, ry, f.width, f.height);
        ui.recorder.asked(seconds);
        ui.pendingAt = seconds;
        const ImGuiIO& io = ImGui::GetIO();
        if (ImGui::IsMousePosValid(&io.MousePos)) {
            f.pointerX = (io.MousePos.x * pixels - float(x)) * k;
            f.pointerY = (io.MousePos.y * pixels - float(fbH - y - h)) * k;
            f.pointerRadius = 9.0f * pixels * k;
            f.pressed = io.MouseDown[0] || io.MouseDown[1] || io.MouseDown[2];
        }
    }
    if (had || wanted) ui.grabMs.push_back(std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - start).count());
}

} // namespace

void App::recordAfterSwap() {
    if (recordingVideo()) renderer_.fenceReadback();
}

void App::recordGrabView(int fbW, int fbH) {
    if (!recordingVideo() || !record_->viewOnly) return;
    Renderer::Viewport v = canvasViewportOf(wholeCanvasRect(), fbW, fbH);
    if (v.w <= 0) v.x = v.y = 0, v.w = fbW, v.h = fbH;
    grab(*record_, renderer_, v.x, v.y, v.w, v.h, fbH, float(fbW) / std::max(1.0f, ImGui::GetIO().DisplaySize.x));
}

void App::recordRenderUi(int fbW, int fbH) {
    ImDrawData* all = ImGui::GetDrawData();
    if (!recordingVideo() || record_->viewOnly || !all) {
        ImGui_ImplOpenGL3_RenderDrawData(all);
        return;
    }
    // Everything but the Stop button, then the frame is read, then the button.
    ImDrawData under = *all, stop = *all;
    under.CmdLists.clear();
    stop.CmdLists.clear();
    for (ImDrawList* list : all->CmdLists) (list == record_->stopList ? stop : under).CmdLists.push_back(list);
    auto count = [](ImDrawData& d) {
        d.CmdListsCount = d.CmdLists.Size;
        d.TotalVtxCount = d.TotalIdxCount = 0;
        for (const ImDrawList* l : d.CmdLists) d.TotalVtxCount += l->VtxBuffer.Size, d.TotalIdxCount += l->IdxBuffer.Size;
    };
    count(under), count(stop);
    ImGui_ImplOpenGL3_RenderDrawData(&under);
    grab(*record_, renderer_, 0, 0, fbW, fbH, fbH, float(fbW) / std::max(1.0f, ImGui::GetIO().DisplaySize.x));
    ImGui_ImplOpenGL3_RenderDrawData(&stop);
}

void App::drawRecordUi() {
    if (!record_) return;
    RecordUi& ui = *record_;
    ui.windowShown = false;
    ui.stopList = nullptr;
    const float sc = uiScale_;
    if (recordingVideo()) {
        if (ui.recorder.failed()) ui.stopAsked = true; // (stopRecording says why)
        // Not under a stroke still being drawn or worked off: the sculpt is saved first, then the video is finished.
        if (ui.stopAsked && drag_ != Drag::Stroke && !doc_.sculptor.strokeActive() && !strokesWaiting()) {
            if (!autosaveNow() && doc_.dirty()) SDL_Log("Record video: the sculpt could not be autosaved before finishing");
            stopRecording();
            return;
        }
        redrawIn(1.0 / double(std::max(1, uiPrefs_.recordFps))); // (an idle app draws no frames: the video needs them)
        const CanvasRect c = wholeCanvasRect();
        // The canvas's top corner away from the corner gizmo: the toasts and notes keep the middle.
        const bool left = uiPrefs_.showAxes && uiPrefs_.cornerPosition == 1;
        const float inset = 12.0f * sc;
        float top = c.y + timelineTopInset_ + 8.0f * sc;
        // Never on the 2027 preview's "Show panels" / "Tool" tab, the way back to a hidden shelf: below it.
        if (!left && uiPrefs_.preview2027 && p27_.shelvesTab) top = std::max(top, p27_.shelvesTabBottom + 8.0f * sc);
        ImGui::SetNextWindowPos(ImVec2(left ? c.x + inset : c.x + c.w - inset, top), ImGuiCond_Always,
                                ImVec2(left ? 0.0f : 1.0f, 0.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        const bool open = ImGui::Begin("##record_stop", nullptr,
                                       ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings |
                                           ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoBackground);
        ImGui::PopStyleVar(2);
        if (open) {
            ui.stopList = ImGui::GetWindowDrawList();
            const int secs = int(ImGui::GetTime() - ui.startedAt);
            char label[128];
            std::snprintf(label, sizeof label, "%s %s  %d:%02d###record.stop", ICON_LC_SQUARE, tr("Stop recording"), secs / 60, secs % 60);
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.78f, 0.13f, 0.13f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.90f, 0.20f, 0.18f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.65f, 0.08f, 0.08f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 1, 1, 1));
            if (ImGui::Button(label, ImVec2(0, std::max(ImGui::GetFrameHeight(), 44.0f * sc)))) ui.stopAsked = true;
            ImGui::PopStyleColor(4);
            ui::HelpText("Stop recording", nullptr, "Stop and save the video. This button is not in the video.", "File");
        }
        ImGui::End();
        return;
    }

    {
        std::string folder, logo;
        {
            std::lock_guard lock(g_pickMutex);
            folder.swap(g_pickedFolder);
            logo.swap(g_pickedLogo);
        }
        if (!folder.empty()) uiPrefs_.recordFolder = folder;
        if (!logo.empty()) {
            Image image;
            std::string error;
            if (loadLogo(logo, image, error)) {
                uiPrefs_.recordLogoFile = logo;
                ui.note.clear();
            } else ui.note = std::string(tr("The logo image can't be read: ")) + error;
        }
    }
    if (ui.openRequested) {
        ui.openRequested = false;
        ImGui::OpenPopup("###record.window");
    }
    if (!ImGui::IsPopupOpen("###record.window")) return; // (nothing is drawn while it is closed)
    const ImVec2 screen = ImGui::GetMainViewport()->Size;
    const float fit = std::max(200.0f, screen.x - 40.0f * sc);
    ImGui::SetNextWindowSizeConstraints(ImVec2(0, 0), ImVec2(fit, std::max(200.0f, screen.y - 40.0f * sc)));
    ui.windowShown = ImGui::BeginPopupModal(tr("Record video###record.window"), nullptr, ImGuiWindowFlags_AlwaysAutoResize);
    if (!ui.windowShown) return;
    const float W = std::min(540.0f * sc, fit - 2.0f * ImGui::GetStyle().WindowPadding.x);
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + W);
    g_rowRight = ImGui::GetCursorScreenPos().x + W;
    g_rowIndent = 110.0f * sc; // (wider when a translated label needs it: French "Frame rate")
    for (const char* label : {tr("Record"), tr("Frame rate"), tr("Folder"), tr("Position"), tr("Image")})
        g_rowIndent = std::max(g_rowIndent, ImGui::GetStyle().WindowPadding.x + ImGui::CalcTextSize(label).x + ImGui::GetStyle().ItemSpacing.x);
    ImGui::TextUnformatted(tr("A video of what you do, saved on this computer. No sound."));
    ImGui::Spacing();
    int area = uiPrefs_.recordViewOnly ? 1 : 0;
    ImGui::TextUnformatted(tr("Record"));
    ImGui::SameLine(g_rowIndent);
    if (choiceRow("area", {tr("Whole app window"), tr("3D view only")}, area)) uiPrefs_.recordViewOnly = area == 1;
    int fps = uiPrefs_.recordFps >= 45 ? 1 : 0;
    ImGui::TextUnformatted(tr("Frame rate"));
    ImGui::SameLine(g_rowIndent);
    if (choiceRow("fps", {"30", "60"}, fps)) uiPrefs_.recordFps = fps == 1 ? 60 : 30;
    ImGui::TextUnformatted(tr("Folder"));
    ImGui::SameLine(g_rowIndent);
    ImGui::PushID("folder");
    if (ImGui::Button(tr("Choose..."))) dialogs::openFolder(onFolderPicked, nullptr, window_, nullptr, false);
    ImGui::PopID();
    ImGui::SameLine();
    ImGui::TextDisabled("%s", uiPrefs_.recordFolder.empty() ? tr("Videos > SculptForge") : uiPrefs_.recordFolder.c_str());
    ImGui::Spacing();
    ImGui::Checkbox("##record.logo", &uiPrefs_.recordLogo);
    ImGui::SameLine();
    ImGui::TextUnformatted(tr("Logo in a corner"));
    if (ImGui::IsItemClicked()) uiPrefs_.recordLogo = !uiPrefs_.recordLogo;
    if (uiPrefs_.recordLogo) {
        ImGui::TextUnformatted(tr("Position"));
        ImGui::SameLine(g_rowIndent);
        choiceRow("corner", {tr("Top left"), tr("Top right"), tr("Bottom left"), tr("Bottom right")}, uiPrefs_.recordLogoCorner);
        ImGui::TextUnformatted(tr("Image"));
        ImGui::SameLine(g_rowIndent);
        ImGui::PushID("logo");
        if (ImGui::Button(tr("Choose image..."))) {
            static const SDL_DialogFileFilter filters[] = {{"PNG, JPG", "png;jpg;jpeg"}};
            dialogs::openFile(onLogoPicked, nullptr, window_, filters, 1, nullptr, false);
        }
        ImGui::PopID();
        ImGui::SameLine();
        ImGui::TextDisabled("%s", uiPrefs_.recordLogoFile.empty() ? tr("SculptForge logo") : fileNameUtf8(uiPrefs_.recordLogoFile).c_str());
        if (!uiPrefs_.recordLogoFile.empty()) {
            ImGui::SetCursorPosX(g_rowIndent);
            if (ImGui::Button(tr("Use the SculptForge logo"))) uiPrefs_.recordLogoFile.clear();
        }
    }
    if (!ui.note.empty()) ImGui::TextColored(ImVec4(0.95f, 0.45f, 0.35f, 1), "%s", ui.note.c_str());
    ImGui::Spacing();
    if (ImGui::Button(tr("Start recording"))) {
        ImGui::CloseCurrentPopup();
#if !defined(SF_IOS)
        if (ai::findFfmpegExe().empty() && !ai::osVideoEncoderAvailable())
            openFfmpegNeeded("recording", [this] { startRecording(); }, nullptr, nullptr);
        else
#endif
            startRecording();
    }
    ImGui::SameLine();
    if (ImGui::Button(tr("Cancel")) || (ImGui::IsKeyPressed(ImGuiKey_Escape) && !ImGui::IsAnyItemActive())) ImGui::CloseCurrentPopup();
    ImGui::PopTextWrapPos();
    ImGui::EndPopup();
}

double App::recordTestValue(const std::string& name) {
    if (name.rfind("record", 0) != 0) return std::nan("");
    if (name == "recording") return recordingVideo() ? 1.0 : 0.0;
    if (name == "record_window") return record_ && record_->windowShown ? 1.0 : 0.0;
    if (name == "record_frames") return record_ ? double(record_->frames) : 0.0;
    if (name == "record_width") return record_ ? double(record_->width) : 0.0;
    if (name == "record_height") return record_ ? double(record_->height) : 0.0;
    if (name == "record_saved") return record_ && record_->saved ? 1.0 : 0.0;
    if (name == "record_saved_first") return record_ && record_->savedFirst ? 1.0 : 0.0;
    if (name == "record_old_message") return viewportToast_.find(tr("Video saved: ")) != std::string::npos ? 1.0 : 0.0;
    return std::nan("");
}

} // namespace sf
