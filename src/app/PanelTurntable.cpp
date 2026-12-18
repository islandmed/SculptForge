// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// File > Export > Turntable video...: the model turned once round (360 degrees) into ONE file, an MP4 or a looping GIF, or
// PNG frames for an editor (docs/guide/exporting.md). The plan (core/TurntablePlan.h) fixes the frames; ai/TurntableOutput.h
// writes them (an MP4 through the system's own H.264 encoder on Windows / macOS / iPad, else ffmpeg as Export timelapse; a GIF
// through ffmpeg; without it, Export timelapse's "needs ffmpeg" dialog, or PNG frames in a folder for a command or script).
//
// Smooth playback: every frame is drawn offline at its exact angle (360 * k / N), never from the live view or the clock,
// with the full mesh (never the coarse orbit view), the same anti-aliasing and lighting every frame, at a constant rate.
// Cost: nothing while the window is closed; a running export draws a few frames a screen frame under a modal with Stop,
// and never while a stroke runs (the modal blocks the canvas).
#include "app/App.h"
#include "ai/OsVideoEncoder.h"
#include "ai/Process.h"
#include "ai/TurntableOutput.h"
#include "app/I18n.h"
#include "app/Theme.h"
#include "app/Ui.h"
#include "core/TurntablePlan.h"
#include "core/Utf8Path.h"

#include <IconsLucide.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>

namespace sf {

namespace {

namespace fs = std::filesystem;

fs::path fsPathOf(const std::string& p) { return fs::path(std::u8string(p.begin(), p.end())); }
std::string utf8Of(const fs::path& p) {
    const auto s = p.u8string();
    return std::string(s.begin(), s.end());
}
double nowSec() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

} // namespace

struct TurntableUi {
    // The window
    bool openRequested = false;
    TurntableOptions options;
    bool savePng = false;       // PNG frames for an editor instead of a video / GIF
    char path[1024] = "";
    bool pathEdited = false;
    // The running export
    bool running = false, cancelled = false;
    bool windowShown = false;   // the options window was drawn this frame (UI test value)
    bool runningShown = false;  // the progress modal is open (closed explicitly the frame after the export ends)
    TurntablePlan plan;
    ai::TurntableOutput out;
    std::string target;
    Camera camera;
    float yaw0 = 0.0f;
    int frame = 0;
    std::vector<uint8_t> rgba, white;
    double startedAt = 0.0, renderSeconds = 0.0;
    // The last result, shown until closed when it has something to act on
    ai::TurntableDone done;
    bool resultOpen = false;
    double lastMsPerFrame = 0.0;
};

namespace {

// A row of labelled buttons, the chosen one in the accent colour (a radio dot is too faint on the dark look: ui-ux.md "visible at a
// glance"). `disabled` greys one that can't be chosen now. True when the choice changed.
float g_rowIndent = 0.0f; // where a row that breaks starts its next line (the label column)
float g_rowRight = 1e9f; // the screen x a row of choices may reach (the window's width, capped to the screen: a phone is narrow)
bool choiceRow(const char* id, std::initializer_list<const char*> labels, int& value, int disabled = -1) {
    bool changed = false;
    int i = 0;
    ImGui::PushID(id);
    for (const char* label : labels) {
        if (i) {
            const float w = ImGui::CalcTextSize(label).x + 2.0f * ImGui::GetStyle().FramePadding.x;
            if (ImGui::GetItemRectMax().x + ImGui::GetStyle().ItemSpacing.x + w <= g_rowRight) ImGui::SameLine();
            else ImGui::SetCursorPosX(g_rowIndent); // (else the next line, under the first button)
        }
        const bool on = value == i;
        ImGui::BeginDisabled(i == disabled);
        if (on) {
            ImGui::PushStyleColor(ImGuiCol_Button, theme::accent);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, theme::accentHover);
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.08f, 0.08f, 0.08f, 1.0f));
        }
        if (ImGui::Button(label) && !on) {
            value = i;
            changed = true;
        }
        if (on) ImGui::PopStyleColor(3);
        ImGui::EndDisabled();
        ++i;
    }
    ImGui::PopID();
    return changed;
}

TurntableOptions currentOptions(const TurntableUi& ui) {
    TurntableOptions o = ui.options;
    o.framesOnly = ui.savePng;
    return o;
}

// The name offered: beside the project (or in the Videos folder), the format's extension; a name the user typed stays.
void defaultPath(TurntableUi& ui, const fs::path& project) {
    if (ui.pathEdited && ui.path[0]) return;
    const char* ext = ui.options.format == TurntableFormat::Gif ? ".gif" : ".mp4";
    fs::path p;
    if (!project.empty()) p = fs::path(project).replace_extension().string() + std::string("-turntable") + ext;
    else if (const char* v = SDL_GetUserFolder(SDL_FOLDER_VIDEOS)) p = fsPathOf(v) / (std::string("sculptforge-turntable") + ext);
    else p = std::string("sculptforge-turntable") + ext;
    std::snprintf(ui.path, sizeof ui.path, "%s", utf8Of(p).c_str());
}

} // namespace

void App::registerTurntableUi() {
    turntable_ = std::make_shared<TurntableUi>();
    using T = ParamSpec::Type;
    commands_.add(
        {"turntable_video",
         "Turn the visible Parts once round (360 degrees) into ONE file: an MP4 or a looping GIF (by the name), or PNG frames. "
         "The camera keeps the view's tilt and starts from its angle, the whole model framed; every frame is drawn offline at "
         "an exact step (360 / frames degrees) with the full mesh, so it plays smoothly and loops with no repeated picture. "
         "Runs in the background (wait=true: until it is written). An MP4 needs nothing on Windows and macOS (the system's "
         "encoder); a GIF, and an MP4 on Linux, need ffmpeg: without it the PNG frames are written to a folder and the message "
         "says how to make the video.",
         {{"path", T::String, "Output file: .mp4 (H.264) or .gif.", true},
          {"seconds", T::Number, "Length of one turn, 2 to 30 (default 6).", false},
          {"size", T::Number, "Pixels on the long side: MP4 480 to 2160 (default 1080), GIF 240 to 960 (default 640).", false},
          {"fps", T::Number, "MP4: 30 (default) or 60. GIF: 25 (default), 20 or 10.", false},
          {"shape", T::String, "wide (16:9, default), square or tall (9:16).", false},
          {"background", T::String, "dark (the viewport, default), light or transparent (GIF and PNG frames).", false},
          {"ease", T::Bool, "Ease in/out: slow at the start of the turn (default off: even speed).", false},
          {"frames_only", T::Bool, "Write PNG frames to a folder beside the name instead of a video.", false},
          {"wait", T::Bool, "Return when the file is written (default: start it and return).", false}},
         [this](Document&, const Args& a) -> CommandResult {
             TurntableOptions o;
             const std::string path = argString(a, "path");
             if (path.empty()) return {false, "turntable_video: path is required"};
             if (!turntableFormatForPath(path, o.format)) return {false, "turntable_video: the name must end in .mp4 or .gif"};
             o.seconds = argNumber(a, "seconds", 6.0);
             o.size = int(std::lround(argNumber(a, "size", 0)));
             o.fps = int(std::lround(argNumber(a, "fps", 0)));
             const std::string shape = argString(a, "shape", "wide"), bg = argString(a, "background", "dark");
             if (shape == "square") o.shape = TurntableShape::Square;
             else if (shape == "tall") o.shape = TurntableShape::Tall;
             else if (shape != "wide") return {false, "turntable_video: shape is wide, square or tall"};
             if (bg == "light") o.background = TurntableBackground::Light;
             else if (bg == "transparent") o.background = TurntableBackground::Transparent;
             else if (bg != "dark") return {false, "turntable_video: background is dark, light or transparent"};
             o.ease = argBool(a, "ease", false);
             o.framesOnly = argBool(a, "frames_only", false);
             CommandResult r = startTurntable(o, path);
             if (!r.ok || !argBool(a, "wait", false)) return r;
             while (turntable_->running) turntableStep(0.0);
             return {turntable_->done.ok, turntable_->done.message + (turntable_->done.command.empty() ? std::string() : " Command: " + turntable_->done.command)};
         }});
    actions_.add([&] {
        Action a;
        a.id = "file.export_turntable";
        a.label = "Turntable video...";
        a.icon = ICON_LC_FILM;
        a.palette = "File > Export";
        a.description = "Turn the model once round into an MP4 video or a looping GIF (or PNG frames for an editor).";
        a.run = [this] { turntable_->openRequested = true; };
        a.enabled = [this] { return !turntable_->running && sceneBounds().valid(); };
        a.command = "turntable_video";
        return a;
    }());
}

bool App::turntableBusy() const { return turntable_ && turntable_->running; }

CommandResult App::startTurntable(const TurntableOptions& options, const std::string& path) {
    TurntableUi& ui = *turntable_;
    if (ui.running) return {false, "A turntable is already being made"};
    const AABB bounds = sceneBounds();
    if (!bounds.valid()) return {false, "There is nothing to turn: the scene has no visible Part"};
    const TurntablePlan plan = planTurntable(options);
    if (!plan.ok) return {false, plan.error};
    std::string error;
    ui.plan = plan;
    ui.target = path;
    ui.cancelled = false;
    if (!ui.out.begin(plan, path, error, [](const std::string& m) { SDL_Log("%s", m.c_str()); })) {
        ui.done = {};
        ui.done.message = error;
        ui.resultOpen = true;
        status_ = error;
        return {false, error};
    }
    applyViewEffects();
    syncScene();
    // The whole model framed for a full turn (the timelapse's framing); the view's tilt, from the view's angle.
    ui.camera = Camera::turntable(bounds, float(plan.width) / float(plan.height), camera_.yaw, camera_.pitch);
    ui.yaw0 = camera_.yaw;
    ui.frame = 0;
    ui.renderSeconds = 0.0;
    ui.startedAt = nowSec();
    ui.running = true;
    ui.done = {};
    status_ = "Making the turntable...";
    wakeMainLoop();
    return {true, "Turntable started: " + std::to_string(plan.frames) + " frames, " + std::to_string(plan.width) + " x " +
                      std::to_string(plan.height) + (plan.note.empty() ? std::string() : " (" + plan.note + ")")};
}

// One frame, drawn offline at its own angle. The view's look (shading, environment, effects) with the full mesh, no dimming,
// no grid, a flat background where one is asked for. Transparent: the frame over black and over white, then matted.
bool App::renderTurntableFrame(int frame, std::string& err) {
    TurntableUi& ui = *turntable_;
    const TurntablePlan& plan = ui.plan;
    RenderSettings settings = renderSettings_;
    settings.dimInactive = false;
    settings.motionProxy = false;
    settings.stroking = false;
    settings.fullDetail = true;
    settings.floorGrid = false;
    settings.environmentBackground = settings.environmentBackground && plan.options.background == TurntableBackground::Dark;
    Camera cam = ui.camera;
    cam.yaw = ui.yaw0 + float(turntableAngle(plan, frame));
    auto flat = [&](float v) {
        settings.gradientBackground = false;
        settings.environmentBackground = false;
        settings.backgroundColor = glm::vec3(v);
    };
    if (plan.options.background == TurntableBackground::Light) flat(0.93f);
    if (plan.transparent()) {
        flat(0.0f);
        if (!renderer_.renderToImage(cam, plan.width, plan.height, settings, ui.rgba, err)) return false;
        flat(1.0f);
        if (!renderer_.renderToImage(cam, plan.width, plan.height, settings, ui.white, err)) return false;
        turntableMatte(ui.rgba.data(), ui.white.data(), size_t(plan.width) * size_t(plan.height), ui.rgba.data());
        return true;
    }
    if (!renderer_.renderToImage(cam, plan.width, plan.height, settings, ui.rgba, err)) return false;
    for (size_t i = 3; i < ui.rgba.size(); i += 4) ui.rgba[i] = 255;
    return true;
}

// A few frames (until `budgetSeconds` is spent; 0 = all of them). True while more remain.
bool App::turntableStep(double budgetSeconds) {
    if (!turntable_ || !turntable_->running) return false;
    TurntableUi& ui = *turntable_;
    const auto t0 = std::chrono::steady_clock::now();
    auto finish = [&](bool ok, const std::string& why) {
        ui.running = false;
        if (ui.cancelled) {
            ui.out.cancel();
            status_ = "Turntable stopped";
            ui.done = {};
            lastCommandOk_ = false;
            return false;
        }
        if (!ok) {
            ui.out.cancel();
            ui.done = {};
            ui.done.message = "The turntable couldn't be made: " + why;
        } else {
            ui.done = ui.out.finish();
        }
        if (ui.done.ok) {
            const double perFrame = ui.plan.frames > 0 ? ui.renderSeconds * 1000.0 / ui.plan.frames : 0.0;
            ui.lastMsPerFrame = perFrame;
            SDL_Log("Turntable: %d frames %d x %d, %.1f ms a frame drawn, %.1f s in all", ui.plan.frames, ui.plan.width,
                    ui.plan.height, perFrame, nowSec() - ui.startedAt);
        }
        status_ = ui.done.message;
        lastCommandOk_ = ui.done.ok;
        ui.resultOpen = !ui.done.ok || !ui.done.command.empty() || !ui.done.warning.empty();
        if (ui.done.ok && !ui.resultOpen) toastInViewport(ui.done.message, 6.0);
        return false;
    };
    if (ui.cancelled) return finish(false, "");
    while (ui.frame < ui.plan.frames) {
        std::string err;
        const auto r0 = std::chrono::steady_clock::now();
        if (!renderTurntableFrame(ui.frame, err)) return finish(false, err);
        ui.renderSeconds += std::chrono::duration<double>(std::chrono::steady_clock::now() - r0).count();
        if (!ui.out.write(ui.rgba.data())) return finish(true, ""); // (finish asks the writer why)
        ++ui.frame;
        if (budgetSeconds > 0 && std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() > budgetSeconds) return true;
    }
    return finish(true, "");
}

void App::drawTurntableUi() {
    if (!turntable_) return;
    TurntableUi& ui = *turntable_;
    ui.windowShown = false;
    if (turntableFfmpegDialog()) drawFfmpegNeeded(); // (no ffmpeg for a GIF: the steps to get it, PanelTimeline.cpp)
    if (!ui.openRequested && !ui.running && !ui.resultOpen && !ui.runningShown && !ImGui::IsPopupOpen("###turntable.window") &&
        !ImGui::IsPopupOpen("###turntable.result"))
        return; // (nothing is drawn, nothing costs, while it is closed)
    const float sc = uiScale_;
    if (!ui.running && ui.runningShown) { // the export ended: its progress window goes (a modal left open would hold the canvas)
        if (ImGui::BeginPopupModal(tr("Making the turntable###turntable.running"), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
        ui.runningShown = false;
    }
    if (ui.openRequested) {
        ui.openRequested = false;
        defaultPath(ui, doc_.path.empty() ? fs::path() : fsPathOf(doc_.path));
        ImGui::OpenPopup("###turntable.window");
    }
    // A running export: a few frames each screen frame, under a modal with the time so far and Stop.
    if (ui.running) {
        ImGui::OpenPopup("###turntable.running");
        ui.runningShown = true;
        if (ImGui::BeginPopupModal(tr("Making the turntable###turntable.running"), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextUnformatted(ui.out.toFrames() ? ui.out.framesFolder().c_str() : ui.target.c_str());
            ImGui::ProgressBar(float(ui.frame) / float(std::max(1, ui.plan.frames)), ImVec2(380 * sc, 0));
            const int secs = int(nowSec() - ui.startedAt);
            ImGui::Text(tr("Frame %d of %d, %d:%02d so far"), ui.frame, ui.plan.frames, secs / 60, secs % 60);
            if (ImGui::Button(tr("Stop")) || ImGui::IsKeyPressed(ImGuiKey_Escape)) ui.cancelled = true;
            ImGui::EndPopup();
        }
        activeUntil_ = std::max(activeUntil_, double(SDL_GetTicksNS()) * 1e-9 + 0.2);
        const bool stroking = doc_.sculptor.strokeActive() || drag_ == Drag::Stroke || !dabQueue_.empty();
        if (!stroking) turntableStep(0.05);
        return;
    }
    if (ui.resultOpen) {
        ImGui::OpenPopup("###turntable.result");
        ui.resultOpen = false;
    }
    if (ImGui::BeginPopupModal(tr("Turntable video###turntable.result"), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 480.0f * sc);
        ImGui::TextUnformatted(ui.done.message.c_str());
        if (!ui.done.warning.empty()) ImGui::TextUnformatted(ui.done.warning.c_str());
        if (!ui.done.command.empty()) {
            ImGui::Spacing();
            ImGui::TextDisabled("%s", ui.done.command.c_str());
        }
        ImGui::PopTextWrapPos();
        if (!ui.done.command.empty() && ImGui::Button(tr("Copy command"))) ImGui::SetClipboardText(ui.done.command.c_str());
        if (ui.done.command.empty() && !ui.done.ok && ImGui::Button(tr("Copy"))) ImGui::SetClipboardText(ui.done.message.c_str());
        if (!ui.done.command.empty() || !ui.done.ok) ImGui::SameLine();
        if (ImGui::Button(tr("Close")) || ImGui::IsKeyPressed(ImGuiKey_Escape)) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    const ImVec2 screen = ImGui::GetMainViewport()->Size;
    const float fit = std::max(200.0f, screen.x - 40.0f * sc); // never wider than the screen (a 1080 px phone)
    ImGui::SetNextWindowSizeConstraints(ImVec2(0, 0), ImVec2(fit, std::max(200.0f, screen.y - 40.0f * sc)));
    ui.windowShown = ImGui::BeginPopupModal(tr("Turntable video###turntable.window"), nullptr, ImGuiWindowFlags_AlwaysAutoResize);
    if (!ui.windowShown) return;
    TurntableOptions& o = ui.options;
    const bool gif = o.format == TurntableFormat::Gif;
    // One width for the whole window (an auto-sized window's first frame has none): every line wraps at it, every row of choices
    // goes to the next line before it, and it is never wider than the screen.
    const float W = std::min(540.0f * sc, fit - 2.0f * ImGui::GetStyle().WindowPadding.x);
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + W);
    g_rowRight = ImGui::GetCursorScreenPos().x + W;
    g_rowIndent = 110.0f * sc;
    ImGui::TextUnformatted(tr("The model turned once round, from the view's angle and tilt, into one file. Parts you hid stay hidden."));
    ImGui::Spacing();
    int format = gif ? 1 : 0;
    ImGui::TextUnformatted(tr("Format"));
    ImGui::SameLine(110 * sc);
    const bool wasGif = gif;
    choiceRow("format", {tr("MP4 video"), tr("GIF")}, format);
    o.format = format == 1 ? TurntableFormat::Gif : TurntableFormat::Mp4;
    if ((o.format == TurntableFormat::Gif) != wasGif) { // (the size and rate each format starts from)
        o.size = 0;
        o.fps = 0;
        if (o.format == TurntableFormat::Mp4 && o.background == TurntableBackground::Transparent) o.background = TurntableBackground::Dark;
        if (!ui.pathEdited) ui.path[0] = 0;
        else { // (a typed name keeps its folder and stem: only the extension follows the format)
            fs::path p = fsPathOf(ui.path);
            p.replace_extension(o.format == TurntableFormat::Gif ? ".gif" : ".mp4");
            std::snprintf(ui.path, sizeof ui.path, "%s", utf8Of(p).c_str());
        }
        defaultPath(ui, doc_.path.empty() ? fs::path() : fsPathOf(doc_.path));
    }
    const bool nowGif = o.format == TurntableFormat::Gif;
    float seconds = float(o.seconds);
    ImGui::TextUnformatted(tr("Length"));
    ImGui::SameLine(110 * sc);
    ImGui::SetNextItemWidth(std::min(260 * sc, W - 120 * sc));
    if (ImGui::SliderFloat("##turntable_len", &seconds, float(kTurntableMinSeconds), float(kTurntableMaxSeconds), "%.0f s")) o.seconds = std::round(seconds);
    int size = o.size > 0 ? o.size : nowGif ? kTurntableGifDefaultSize : kTurntableMp4DefaultSize;
    ImGui::TextUnformatted(tr("Size"));
    ImGui::SameLine(110 * sc);
    ImGui::SetNextItemWidth(std::min(260 * sc, W - 120 * sc));
    if (ImGui::SliderInt("##turntable_size", &size, nowGif ? kTurntableGifMinSize : kTurntableMinSize,
                         nowGif ? kTurntableGifMaxSize : kTurntableMaxSize, tr("%d px, long side")))
        o.size = std::max(nowGif ? kTurntableGifMinSize : kTurntableMinSize, size / 10 * 10); // (round numbers: 640, not 641)
    int shape = int(o.shape);
    ImGui::TextUnformatted(tr("Shape"));
    ImGui::SameLine(110 * sc);
    choiceRow("shape", {tr("Wide 16:9"), tr("Square"), tr("Tall 9:16")}, shape);
    o.shape = TurntableShape(shape);
    int bg = int(o.background);
    ImGui::TextUnformatted(tr("Background"));
    ImGui::SameLine(110 * sc);
    choiceRow("background", {tr("Dark"), tr("Light"), tr("Transparent")}, bg, !nowGif && !ui.savePng ? 2 : -1);
    o.background = TurntableBackground(bg);
    if (!nowGif && !ui.savePng) ImGui::TextDisabled("%s", tr("Transparent works for a GIF or PNG frames only: an MP4 has no transparency."));
    int fps = o.fps > 0 ? o.fps : nowGif ? kTurntableGifDefaultFps : kTurntableMp4DefaultFps;
    ImGui::TextUnformatted(tr("Frame rate"));
    ImGui::SameLine(110 * sc);
    if (nowGif) {
        int pick = fps >= 25 ? 0 : fps >= 20 ? 1 : 2;
        if (choiceRow("fps", {"25", "20", "10"}, pick)) fps = pick == 0 ? 25 : pick == 1 ? 20 : 10;
        if (ImGui::GetItemRectMax().x + 150.0f * sc < g_rowRight) ImGui::SameLine();
        ImGui::TextDisabled("%s", tr("frames a second"));
        ImGui::TextDisabled("%s", tr("A GIF looks choppier than an MP4: choose MP4 wherever the site accepts it."));
    } else {
        int pick = fps >= 45 ? 1 : 0;
        if (choiceRow("fps", {"30", "60"}, pick)) fps = pick == 1 ? 60 : 30;
        if (ImGui::GetItemRectMax().x + 150.0f * sc < g_rowRight) ImGui::SameLine();
        ImGui::TextDisabled("%s", tr("frames a second"));
    }
    o.fps = fps;
    int ease = o.ease ? 1 : 0;
    ImGui::TextUnformatted(tr("Speed"));
    ImGui::SameLine(110 * sc);
    choiceRow("speed", {tr("Even"), tr("Ease in/out")}, ease);
    o.ease = ease == 1;
    // (a bare box and a wrapping label: a Checkbox label never wraps, and a long translation ran off a phone's edge)
    ImGui::Checkbox("##turntable.png", &ui.savePng);
    ImGui::SameLine();
    ImGui::TextUnformatted(tr("Save PNG frames for an editor instead"));
    if (ImGui::IsItemClicked()) ui.savePng = !ui.savePng;
    if (!nowGif && !ui.savePng && o.background == TurntableBackground::Transparent) o.background = TurntableBackground::Dark; // (no transparency in an MP4)
    const TurntablePlan plan = planTurntable(currentOptions(ui));
    if (plan.ok) {
        ImGui::TextDisabled(tr("%d frames, %d x %d, %.1f degrees apart: a full turn that loops with no repeated picture."), plan.frames,
                            plan.width, plan.height, 360.0 / double(plan.frames));
        if (!plan.note.empty()) ImGui::TextDisabled("%s", plan.note.c_str());
    }
    ImGui::TextUnformatted(tr("File"));
    ImGui::SameLine(110 * sc);
    ImGui::SetNextItemWidth(std::min(420 * sc, W - 120 * sc));
    if (ImGui::InputText("##turntable_path", ui.path, sizeof ui.path)) ui.pathEdited = true;
    std::error_code ec;
    if (ui.path[0] && fs::exists(fsPathOf(ui.path), ec)) ImGui::TextDisabled("%s", tr("A file with this name is replaced."));
    ImGui::Spacing();
    ImGui::BeginDisabled(!plan.ok || !ui.path[0]);
    if (ImGui::Button(tr("Export"), ImVec2(110 * sc, 0))) {
        const TurntableOptions opts = currentOptions(ui);
        const std::string path = ui.path;
        if (ai::TurntableOutput::needsFfmpeg(plan) && ai::findFfmpegExe().empty()) {
            // A GIF (or an MP4 on a system with no H.264 encoder of its own) and no ffmpeg: Export timelapse's dialog with the
            // steps to get it; the turntable goes on from there. Or PNG frames now, or (where the system makes MP4s) an MP4.
            auto start = [this](const TurntableOptions& o, const std::string& p) {
                const CommandResult r = startTurntable(o, p);
                if (!r.ok) status_ = r.message;
            };
            std::function<void()> mp4;
            if (opts.format == TurntableFormat::Gif && ai::osVideoEncoderAvailable())
                mp4 = [this, start, opts, path] {
                    TurntableOptions o = opts;
                    o.format = TurntableFormat::Mp4;
                    o.size = o.fps = 0;
                    if (o.background == TurntableBackground::Transparent) o.background = TurntableBackground::Dark;
                    fs::path p = fsPathOf(path);
                    p.replace_extension(".mp4");
                    turntable_->options = o; // (the window shows what was made next time)
                    std::snprintf(turntable_->path, sizeof turntable_->path, "%s", utf8Of(p).c_str());
                    start(o, utf8Of(p));
                };
            openFfmpegNeeded(opts.format == TurntableFormat::Gif ? "turntable GIF" : "turntable video",
                             [start, opts, path] { start(opts, path); },
                             [start, opts, path] {
                                 TurntableOptions o = opts;
                                 o.framesOnly = true;
                                 start(o, path);
                             },
                             mp4);
        } else {
            const CommandResult r = startTurntable(opts, path);
            if (!r.ok) status_ = r.message;
        }
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    // Esc closes it like the other dialogs (not while the File field is being edited: Esc leaves the field first)
    if (ImGui::Button(tr("Cancel"), ImVec2(110 * sc, 0)) || (ImGui::IsKeyPressed(ImGuiKey_Escape) && !ImGui::IsAnyItemActive()))
        ImGui::CloseCurrentPopup();
    if (!plan.ok) {
        ImGui::SameLine();
        ImGui::TextDisabled("%s", plan.error.c_str());
    }
    ImGui::PopTextWrapPos();
    ImGui::EndPopup();
}

double App::turntableTestValue(const std::string& name) {
    if (!turntable_) return std::nan("");
    const TurntableUi& ui = *turntable_;
    if (name == "turntable_running") return ui.running ? 1.0 : 0.0;
    if (name == "turntable_window") return ui.windowShown ? 1.0 : 0.0;
    if (name == "turntable_frame") return double(ui.frame);
    if (name == "turntable_frames") return double(ui.plan.frames);
    if (name == "turntable_ok") return ui.done.ok ? 1.0 : 0.0;
    if (name == "turntable_ms_per_frame") return ui.lastMsPerFrame;
    if (name == "turntable_bytes") return double(ui.done.bytes);
    if (name == "turntable_frames_written") return ui.done.frames ? 1.0 : 0.0;        // the result is a folder of PNG frames
    if (name == "turntable_os_encoder") return ai::osVideoEncoderAvailable() ? 1.0 : 0.0; // an MP4 needs no ffmpeg here
    if (name == "turntable_ffmpeg_mp4_offered") return turntableFfmpegMp4Offered() ? 1.0 : 0.0;
    if (name == "turntable_ffmpeg_dialog") return turntableFfmpegDialog() && timelapseFfmpegDialogOpen() ? 1.0 : 0.0;
    return std::nan("");
}

} // namespace sf
