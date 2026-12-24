// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Sculpt Timeline strip (docs/guide/timeline.md): every step of the history as a tick along the top (the
// default) or the bottom of the canvas. Drag the scrubber to see the model at any point, click a tick to go there; sculpting from an earlier
// point starts a branch and the old continuation stays as a lane above the track (click it to switch back).
// Right-click a stroke to re-tune its strength. Timelapse renders the history as a turntable video. The data
// side is core/Timeline.h; Help > Benchmark (proof mode) is in ProofMode.cpp.
#include "app/App.h"
#include "ai/OsVideoEncoder.h"
#include "ai/SplatTrainer.h"
#include "ai/VideoEncoder.h"
#include "app/NativeDialog.h"
#include "app/Theme.h"
#include "app/Ui.h"
#include "app/I18n.h"

#include "core/Json.h"
#include "core/Timeline.h"
#include "core/Utf8Path.h"

#include <IconsLucide.h>
#include <imgui_internal.h> // (BringWindowToDisplayFront: the done notice)

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>

namespace sf {

namespace {

std::filesystem::path fsPathOf(const std::string& p) { return std::filesystem::path(std::u8string(p.begin(), p.end())); }
std::string utf8Of(const std::filesystem::path& p) {
    const auto s = p.u8string();
    return std::string(s.begin(), s.end());
}

ImU32 kindColor(Timeline::Kind k, float alpha) {
    switch (k) {
    case Timeline::Kind::Stroke: return theme::u32(theme::rgb(0xc9c9cf), alpha);
    case Timeline::Kind::Mask: return theme::u32(theme::rgb(0x6aa2e8), alpha);
    case Timeline::Kind::Paint: return theme::u32(theme::rgb(0xd77fb3), alpha);
    case Timeline::Kind::Visibility: return theme::u32(theme::rgb(0x8fc07a), alpha);
    case Timeline::Kind::Topology: return theme::u32(theme::rgb(0x4fc3c0), alpha);
    default: return theme::u32(theme::textDim, alpha);
    }
}

const char* kindLabel(Timeline::Kind k) {
    switch (k) {
    case Timeline::Kind::Start: return "Start";
    case Timeline::Kind::Stroke: return "Stroke";
    case Timeline::Kind::Mask: return "Mask";
    case Timeline::Kind::Paint: return "Paint";
    case Timeline::Kind::Visibility: return "Visibility";
    case Timeline::Kind::Topology: return "Topology";
    default: return "Edit";
    }
}

std::string ago(double unixTime) {
    const double now = std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count();
    const double s = std::max(0.0, now - unixTime);
    char buf[64];
    if (s < 60) std::snprintf(buf, sizeof buf, "%.0f s ago", s);
    else if (s < 3600) std::snprintf(buf, sizeof buf, "%.0f min ago", s / 60);
    else std::snprintf(buf, sizeof buf, "%.1f h ago", s / 3600);
    return buf;
}

} // namespace

struct TimelapseJob {
    ai::VideoEncoder encoder;
    std::string path;
    int width = 1920, height = 1080, fps = 30;
    int frame = 0, frames = 0, hold0 = 0, hold1 = 0;
    size_t steps = 0, restore = 0;
    Camera camera;
    float yaw0 = 0.0f;
    std::vector<uint8_t> rgba;
    std::string error;
    bool cancelled = false;
};

struct TimelineUiState {
    bool loaded = false;
    bool visible = true;      // the strip is open (else only its tab shows)
    bool record = true;       // keep a timeline for the history
    bool saveHistory = false; // write <name>.sfhist with the project
    bool compact = true;      // one row: the count, the track and icon buttons (Preferences > Interface > Compact timeline)
    bool dragging = false;
    size_t pendingSeek = SIZE_MAX; // the scrubber's target, applied once a frame
    uint32_t retuneNode = Timeline::kNone;
    float retuneValue = 1.0f;
    std::string message;
    std::string failure;       // why the last export failed: shown in a dialog until closed (a status line scrolls by)
    bool failureOpen = false;
    // Timelapse dialog
    bool timelapseDialog = false;
    int timelapseRes = 0; // 0 = 1080p, 1 = 4K
    float timelapseSeconds = 20.0f;
    char timelapsePath[1024] = "";
    std::string timelapseName; // the name the next export starts from (the default, or Change...'s), and the project
    std::string timelapseFor;  // it was made for: another project gets its own
    std::string timelapseDir; // the last folder a timelapse was saved to (timeline.json); the default name goes there
    std::mutex dialogMutex;   // Change... answers from the dialog's thread
    std::string dialogAnswer;
    bool dialogAnswered = false;
    // The finished video: stays (path, Show in the file manager, Copy path) until dismissed with x or Esc.
    struct Done {
        bool open = false;
        std::string path;
        std::string summary;
    } done;
    std::unique_ptr<TimelapseJob> job;
    // ffmpeg isn't found: a dialog with the steps (install command, or pick a copy), then the export goes on
    bool ffmpegOpen = false;
    std::string ffmpegNote; // what Check again / the pick found ("" = nothing yet)
    bool ffmpegNoteBad = false;
    bool ffmpegClose = false; // a good pick: the export runs, the dialog closes
    bool ffmpegDrawn = false; // the dialog was drawn on the last frame (UI tests: timelapse_ffmpeg_dialog)
    struct { std::string path; int width = 1920, height = 1080, fps = 30; float seconds = 20.0f; } pending; // the export to go on with
    // The same dialog for File > Export > Turntable video (a GIF, or an MP4 where the system has no H.264 encoder): what goes
    // on once ffmpeg is found, and the two ways on without it (PNG frames now; an MP4 where this computer makes one itself).
    bool ffmpegTurntable = false;
    std::function<void()> ffmpegThen, ffmpegFrames, ffmpegMp4;
};

namespace {

// Shortens `text` with "..." to fit `width` (whole UTF-8 characters).
std::string fitText(const std::string& text, float width) {
    if (ImGui::CalcTextSize(text.c_str()).x <= width) return text;
    std::string t = text;
    while (!t.empty() && ImGui::CalcTextSize((t + "...").c_str()).x > width) {
        while (!t.empty() && (static_cast<unsigned char>(t.back()) & 0xC0) == 0x80) t.pop_back();
        if (!t.empty()) t.pop_back();
    }
    return t.empty() ? std::string() : t + "...";
}

// Shortens `text` with "..." in the middle to fit `width`: the folder gives way first, the file name stays whole.
std::string fitMiddle(const std::string& text, float width) {
    if (ImGui::CalcTextSize(text.c_str()).x <= width) return text;
    const size_t cut = text.find_last_of("/\\");
    std::string head = cut == std::string::npos ? std::string() : text.substr(0, cut);
    std::string tail = cut == std::string::npos ? text : text.substr(cut);
    while ((!head.empty() || !tail.empty()) && ImGui::CalcTextSize((head + "..." + tail).c_str()).x > width) {
        if (!head.empty()) {
            while (head.size() > 1 && (static_cast<unsigned char>(head.back()) & 0xC0) == 0x80) head.pop_back();
            head.pop_back(); // (one whole character)
        } else {
            tail.erase(0, 1);
            while (!tail.empty() && (static_cast<unsigned char>(tail.front()) & 0xC0) == 0x80) tail.erase(0, 1);
        }
    }
    return head + "..." + tail;
}

std::string prefsFile(const std::string& configDir) { return configDir.empty() ? std::string() : configDir + "timeline.json"; }

void loadPrefs(TimelineUiState& s, const std::string& configDir, bool deterministic) {
    s.loaded = true;
    if (deterministic) return;
    std::ifstream f(fsPathOf(prefsFile(configDir)));
    if (!f) return;
    std::stringstream ss;
    ss << f.rdbuf();
    Json j;
    std::string err;
    if (!Json::parse(ss.str(), j, err) || !j.isObject()) return;
    s.visible = j["visible"].asBool(s.visible);
    s.record = j["record"].asBool(s.record);
    s.saveHistory = j["save_history"].asBool(s.saveHistory);
    s.compact = j["compact"].asBool(s.compact);
    if (j["ffmpeg"].isString()) ai::setPickedFfmpeg(j["ffmpeg"].asString()); // (Pick ffmpeg: used while the file is there)
    if (j["timelapse_dir"].isString()) s.timelapseDir = j["timelapse_dir"].asString();
}

void savePrefs(const TimelineUiState& s, const std::string& configDir, bool deterministic) {
    if (deterministic || configDir.empty()) return;
    Json j = Json::object();
    j.set("visible", s.visible);
    j.set("record", s.record);
    j.set("save_history", s.saveHistory);
    j.set("compact", s.compact);
    if (const std::string ff = ai::pickedFfmpeg(); !ff.empty()) j.set("ffmpeg", ff);
    if (!s.timelapseDir.empty()) j.set("timelapse_dir", s.timelapseDir);
    std::ofstream f(fsPathOf(prefsFile(configDir)));
    f << j.dump(true);
}

// The ffmpeg the user picked (a native dialog's callback, maybe on another thread), taken by the next frame.
std::mutex g_ffmpegPickMutex;
std::string g_ffmpegPicked;
bool g_ffmpegPickedSet = false;

void SDLCALL onFfmpegPicked(void*, const char* const* files, int) {
    std::lock_guard lock(g_ffmpegPickMutex);
    if (!files || !files[0]) return; // cancelled (or failed): nothing changes
    g_ffmpegPicked = files[0];
    g_ffmpegPickedSet = true;
    wakeMainLoop();
}

} // namespace

// "The timelapse needs ffmpeg" (#off-topic 12-17: a member stuck 3 h on "set SCULPTFORGE_FFMPEG"): the steps for this computer
// in plain words, the install command with a Copy button, a Pick button for a copy they already have (an unzipped download:
// no PATH or environment variable needed), and Check again, which goes on with the export. Remembered for next time.
void App::drawFfmpegNeeded() {
    if (!timelineUi_) return;
    TimelineUiState& s = *timelineUi_;
    auto found = [&](const std::string& exe) {
        s.ffmpegNote = std::string(tr("Found ffmpeg: ")) + exe;
        s.ffmpegNoteBad = false;
        SDL_Log("Timelapse: ffmpeg found: %s", exe.c_str());
        s.message.clear(); // the strip's "needs ffmpeg" (artist-qa 12-17: it stayed during the render)
        if (s.ffmpegTurntable) {
            if (s.ffmpegThen) s.ffmpegThen();
        } else {
            startTimelapse(s.pending.path, s.pending.width, s.pending.height, s.pending.seconds, s.pending.fps);
        }
    };
    {
        std::string picked;
        {
            std::lock_guard lock(g_ffmpegPickMutex);
            if (g_ffmpegPickedSet) picked = g_ffmpegPicked;
            g_ffmpegPickedSet = false;
        }
        if (!picked.empty()) {
            std::string why;
            if (ai::checkFfmpeg(picked, why, configDir_.empty() ? std::string() : configDir_ + "ffmpeg-check")) {
                ai::setPickedFfmpeg(picked);
                savePrefs(s, configDir_, uiConfigDeterministic_);
                s.ffmpegClose = true;
                found(picked);
            } else {
                s.ffmpegNote = why;
                s.ffmpegNoteBad = true;
                SDL_Log("Timelapse: picked ffmpeg refused: %s", why.c_str());
            }
        }
    }
    if (s.ffmpegOpen) {
        s.ffmpegClose = false;
        ImGui::OpenPopup("###timelapse.ffmpeg");
        s.ffmpegOpen = false;
    }
    const float sc = uiScale_;
    s.ffmpegDrawn = false;
    const bool turntable = s.ffmpegTurntable;
    // Never wider than the screen (artist-qa 12-17: a phone held upright, de / ru, pushed Close off the right edge): the text
    // wraps at the width that fits, and a row of buttons breaks onto the next line.
    const ImVec2 screen = ImGui::GetMainViewport()->Size;
    const float fit = std::max(200.0f, screen.x - 40.0f * sc);
    const float wrapW = std::min(500.0f * sc, fit - 2.0f * ImGui::GetStyle().WindowPadding.x);
    ImGui::SetNextWindowSizeConstraints(ImVec2(0, 0), ImVec2(fit, std::max(200.0f, screen.y - 40.0f * sc)));
    if (!ImGui::BeginPopupModal(turntable ? tr("The turntable needs ffmpeg###timelapse.ffmpeg") : tr("The timelapse needs ffmpeg###timelapse.ffmpeg"),
                                nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        if (turntable) { // closed: the dialog goes back to the timelapse (and the turntable's costs nothing while closed)
            s.ffmpegTurntable = false;
            s.ffmpegThen = s.ffmpegFrames = s.ffmpegMp4 = nullptr;
        }
        return;
    }
    s.ffmpegDrawn = true;
    if (s.ffmpegClose) { // a good pick: the export runs, nothing more to say here
        s.ffmpegClose = false;
        s.ffmpegDrawn = false;
        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
        return;
    }
    const std::string command = ai::ffmpegInstallCommand();
#if defined(_WIN32)
    const char* pickLabel = tr("Pick ffmpeg...##timelapse.ff_pick"); // (one label on every system: the steps name ffmpeg.exe)
    const char* step1 = tr("1. Install it: open PowerShell (Start menu, type PowerShell), paste this command and press Enter. It works on "
                        "Windows 10 and 11:");
    const char* step1b = tr("If PowerShell says winget is not recognized, install \"App Installer\" from the Microsoft Store, or use step 2.");
    const char* step2 = tr("2. Or, if you already have ffmpeg (a zip you downloaded and extracted), pick ffmpeg.exe: it is in the zip's "
                        "bin folder. Nothing else to set up.");
#elif defined(__APPLE__)
    const char* pickLabel = tr("Pick ffmpeg...##timelapse.ff_pick");
    const char* step1 = tr("1. Install it: open Terminal (Applications > Utilities), paste this command and press Enter:");
    const char* step1b = tr("This needs Homebrew (brew.sh). No Homebrew? Use step 2.");
    const char* step2 = tr("2. Or, if you already have an ffmpeg program file, pick it. Nothing else to set up.");
#else
    const char* pickLabel = tr("Pick ffmpeg...##timelapse.ff_pick");
    const char* step1 = tr("1. Install it: open a terminal, paste this command and press Enter:");
    const char* step1b = "";
    const char* step2 = tr("2. Or, if you already have an ffmpeg program file (a static build you extracted), pick it. Nothing else to set up.");
#endif
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + wrapW);
    ImGui::TextUnformatted(tr("SculptForge makes the video with ffmpeg, a free video program. It isn't on this computer yet. "
                              "Two ways to get it:"));
    ImGui::Spacing();
    ImGui::TextUnformatted(step1);
    ImGui::Indent(12 * sc);
    ImGui::TextUnformatted(command.c_str()); // (normal colour: the text people copy)
    if (ImGui::Button(tr("Copy command##timelapse.ff_copy"))) {
        ImGui::SetClipboardText(command.c_str());
        s.ffmpegNote = tr("Copied. Paste it, press Enter, wait until it finishes, then press Check again.");
        s.ffmpegNoteBad = false;
    }
    ui::HelpText("Copy command", nullptr, "Copy the install command, to paste in a terminal.", "Export timelapse");
    ImGui::Unindent(12 * sc);
    if (step1b[0]) ImGui::TextDisabled("%s", step1b);
    ImGui::Spacing();
    ImGui::TextUnformatted(step2);
    ImGui::Indent(12 * sc);
    if (ImGui::Button(pickLabel)) {
#if defined(_WIN32)
        static const SDL_DialogFileFilter filters[] = {{"ffmpeg.exe", "exe"}, {"All files", "*"}};
        sf::dialogs::openFile(onFfmpegPicked, nullptr, window_, filters, 2, nullptr, false, "Pick ffmpeg.exe");
#else
        static const SDL_DialogFileFilter filters[] = {{"All files", "*"}};
        sf::dialogs::openFile(onFfmpegPicked, nullptr, window_, filters, 1, nullptr, false, "Pick ffmpeg");
#endif
    }
    ui::HelpText("Pick ffmpeg", nullptr, "Choose the ffmpeg program you already have; SculptForge remembers it.", "Export timelapse");
    ImGui::Unindent(12 * sc);
    ImGui::Spacing();
    ImGui::TextUnformatted(tr("Then press Check again: the export starts. No restart needed."));
    ImGui::PopTextWrapPos();
    if (!s.ffmpegNote.empty()) {
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + wrapW);
        if (s.ffmpegNoteBad) ImGui::TextColored(ImVec4(0.95f, 0.45f, 0.35f, 1), "%s", s.ffmpegNote.c_str());
        else ImGui::TextUnformatted(s.ffmpegNote.c_str());
        ImGui::PopTextWrapPos();
    }
    ImGui::Separator();
    const float rowRight = ImGui::GetCursorScreenPos().x + wrapW;
    auto nextButton = [&](const char* label) { // beside the last one when it fits, else on the next line
        const float w = ImGui::CalcTextSize(label, nullptr, true).x + 2.0f * ImGui::GetStyle().FramePadding.x;
        if (ImGui::GetItemRectMax().x + ImGui::GetStyle().ItemSpacing.x + w <= rowRight) ImGui::SameLine();
    };
    if (ImGui::Button(tr("Check again##timelapse.ff_check"))) {
        if (const std::string exe = ai::findFfmpegExe(); !exe.empty()) {
            ImGui::CloseCurrentPopup();
            found(exe);
        } else {
            s.ffmpegNote = tr("ffmpeg is still not found. If the install just finished, wait a moment and press Check again; "
                              "or pick the program (step 2).");
            s.ffmpegNoteBad = true;
        }
    }
    if (turntable) ui::HelpText("Check again", nullptr, "Look for ffmpeg again and, when it is there, make the turntable.", "Turntable video");
    else ui::HelpText("Check again", nullptr, "Look for ffmpeg again and, when it is there, export the timelapse.", "Export timelapse");
    if (turntable && s.ffmpegMp4) nextButton(tr("Make an MP4 instead##timelapse.ff_mp4"));
    if (turntable && s.ffmpegMp4 && ImGui::Button(tr("Make an MP4 instead##timelapse.ff_mp4"))) { // (this computer makes MP4s itself)
        s.message.clear();
        ImGui::CloseCurrentPopup();
        s.ffmpegMp4();
    }
    if (turntable && s.ffmpegMp4) {
        ui::HelpText("Make an MP4 instead", nullptr, "This computer makes MP4 videos with nothing to install: the same turn as an MP4.", "Turntable video");
    }
    if (turntable && s.ffmpegFrames) nextButton(tr("Save PNG frames instead##timelapse.ff_frames"));
    if (turntable && s.ffmpegFrames && ImGui::Button(tr("Save PNG frames instead##timelapse.ff_frames"))) {
        s.message.clear();
        ImGui::CloseCurrentPopup();
        s.ffmpegFrames();
    }
    if (turntable && s.ffmpegFrames) {
        ui::HelpText("Save PNG frames instead", nullptr, "Write the frames to a folder now, with the command that makes the video from them.", "Turntable video");
    }
    nextButton(tr("Close##timelapse.ff_close"));
    if (ImGui::Button(tr("Close##timelapse.ff_close")) ||
        (ImGui::IsKeyPressed(ImGuiKey_Escape) && !ImGui::IsAnyItemActive())) {
        s.message.clear();
        ImGui::CloseCurrentPopup();
    }
    if (turntable) ui::HelpText("Close", nullptr, "Back to sculpting; File > Export > Turntable video brings this back.", "Turntable video");
    else ui::HelpText("Close", nullptr, "Back to sculpting; Export timelapse brings this back.", "Export timelapse");
    ImGui::EndPopup();
}

void App::registerTimelineUiActions() {
    auto add = [this](const char* id, const char* label, const char* icon, const char* palette, const char* description,
                      std::function<void()> run, std::function<bool()> checked = nullptr) {
        Action a;
        a.id = id;
        a.label = label;
        a.icon = icon;
        a.palette = palette;
        a.description = description;
        a.run = std::move(run);
        a.checked = std::move(checked);
        actions_.add(std::move(a));
    };
    auto ui = [this]() -> TimelineUiState& {
        if (!timelineUi_) timelineUi_ = std::make_shared<TimelineUiState>();
        return *timelineUi_;
    };
    // Before a file named on the command line opens: open_project reads its history into this scene.
    Timeline::historyDocument = &doc_;
    if (!ui().loaded) {
        loadPrefs(ui(), configDir_, uiConfigDeterministic_);
        Timeline::saveWithProject = ui().saveHistory;
    }
    add("view.timeline", "Sculpt Timeline", ICON_LC_HISTORY, "Edit",
        "Show or hide the history strip along the top or bottom of the canvas (Preferences > Interface > Timeline "
        "position): every stroke and operation as a tick. Drag "
        "to see the model at any point, click to go there; sculpting from an earlier point keeps the old "
        "continuation as a branch. Right-click a stroke to change its strength.",
        [this, ui] {
            ui().visible = !ui().visible;
            savePrefs(ui(), configDir_, uiConfigDeterministic_);
        },
        [ui] { return ui().visible; });
    add("view.timeline_top", "Top of viewport", nullptr, "Preferences > Interface",
        "Timeline position: the Sculpt Timeline strip runs along the top of the viewport, below the top shelf and away "
        "from the brushes on the bottom shelf (the default). Saved automatically.",
        [this] { uiPrefs_.timelineTop = true; }, [this] { return uiPrefs_.timelineTop; });
    add("view.timeline_bottom", "Bottom", nullptr, "Preferences > Interface",
        "Timeline position: the Sculpt Timeline strip runs along the bottom of the viewport, above the brush shelf. "
        "Saved automatically.",
        [this] { uiPrefs_.timelineTop = false; }, [this] { return !uiPrefs_.timelineTop; });
    add("view.timeline_compact", "Compact timeline", ICON_LC_FOLD_VERTICAL, "Preferences > Interface",
        "The Sculpt Timeline as one thin row: the step count, the track and icon buttons (the default). Off: the "
        "full strip, with a header row above the track. Saved automatically.",
        [this, ui] {
            ui().compact = !ui().compact;
            savePrefs(ui(), configDir_, uiConfigDeterministic_);
        },
        [ui] { return ui().compact; });
    add("timeline.timelapse", "Export timelapse...", ICON_LC_FILM, "Edit",
        "Render the history of the active Part as a turntable timelapse video (1080p or 4K MP4, no captions).",
        [ui] { ui().timelapseDialog = true; });
    add("help.benchmark", "Benchmark (proof mode)", ICON_LC_GAUGE, "Help",
        "Measure how responsive sculpting is on this computer: the standard scene (a 15 or 33 million triangle head; "
        "Clay small, medium and large, Move, Smooth and a 240 px brush) through the same code a pen uses, with a live "
        "display of frame times and how far the stroke trails the pointer. Writes a video and a JSON result you can "
        "share. Replaces the scene.",
        [this] { startProofMode(); });
}

// The model is framed on where it is across the whole history (a Part moved or scaled part-way, a sculpt that grows), so
// one distance and one centre hold it at every step; nothing of the live camera (zoom, ortho, roll, pan) is used. Leaves
// the history at the step it was.
Camera App::timelapseCamera(Timeline* t, float aspect) {
    const size_t steps = t->cursor();
    AABB bounds = sceneBounds();
    const size_t samples = std::min<size_t>(steps, 24);
    std::string err;
    for (size_t k = 0; k < samples; ++k) {
        const size_t at = samples > 1 ? steps * k / (samples - 1) : 0;
        if (t->seek(doc_, at, &err)) bounds.expand(sceneBounds());
    }
    t->seek(doc_, steps, &err);
    return Camera::turntable(bounds, aspect, camera_.yaw, camera_.pitch);
}

void App::startTimelapse(const std::string& path, int width, int height, float seconds, int fps) {
    if (!timelineUi_) timelineUi_ = std::make_shared<TimelineUiState>();
    TimelineUiState& s = *timelineUi_;
    Timeline* t = Timeline::of(doc_.undo);
    if (!t || t->cursor() == 0) {
        s.message = "There is no history to make a timelapse of (sculpt something first, or open a project saved with its history)";
        status_ = s.message;
        SDL_Log("Timelapse: %s", s.message.c_str());
        return;
    }
    t->sync(doc_);
    auto job = std::make_unique<TimelapseJob>();
    job->path = path;
    job->width = width & ~1;
    job->height = height & ~1;
    job->fps = std::max(fps, 1);
    job->frames = std::max(job->fps * 2, int(std::lround(seconds * float(job->fps))));
    job->hold0 = std::min(job->frames / 6, job->fps * 6 / 10);
    job->hold1 = std::min(job->frames / 4, job->fps * 3 / 2);
    job->steps = t->cursor(); // the history up to what the view shows now
    job->restore = t->cursor();
    job->camera = timelapseCamera(t, float(job->width) / float(std::max(job->height, 1)));
    job->yaw0 = camera_.yaw;
    ai::VideoEncoderSpec spec;
    spec.output = path;
    spec.width = job->width;
    spec.height = job->height;
    spec.fps = job->fps;
    spec.what = "timelapse";
    spec.outputArgs = {"-c:v", "libx264", "-preset", "medium", "-crf", "18", "-pix_fmt", "yuv420p", "-movflags", "+faststart"};
    spec.osEncoder = true; // Windows / macOS: the system's H.264 encoder, nothing to install; ffmpeg elsewhere or if it fails
    spec.log = [](const std::string& m) { SDL_Log("%s", m.c_str()); };
    std::string error;
    if (!job->encoder.start(spec, error)) { // (said once to the log by the encoder)
        status_ = s.message = s.failure = error;
        s.failureOpen = true;
        lastCommandOk_ = false;
        return;
    }
    job->path = spec.output;
    s.job = std::move(job);
    status_ = "Rendering the timelapse...";
}

bool App::timelapseBusy() const { return timelineUi_ && timelineUi_->job; }
bool App::timelapseFfmpegDialogOpen() const { return timelineUi_ && timelineUi_->ffmpegDrawn; }

void App::openFfmpegNeeded(const std::string& what, std::function<void()> then, std::function<void()> framesInstead,
                           std::function<void()> mp4Instead) {
    if (!timelineUi_) timelineUi_ = std::make_shared<TimelineUiState>();
    TimelineUiState& s = *timelineUi_;
    s.ffmpegTurntable = true;
    s.ffmpegThen = std::move(then);
    s.ffmpegFrames = std::move(framesInstead);
    s.ffmpegMp4 = std::move(mp4Instead);
    s.ffmpegNote.clear();
    s.ffmpegOpen = true;
    status_ = ai::VideoEncoder::notFoundMessage(what);
    SDL_Log("%s", status_.c_str());
}

bool App::turntableFfmpegDialog() const { return timelineUi_ && timelineUi_->ffmpegTurntable; }
bool App::turntableFfmpegMp4Offered() const { return turntableFfmpegDialog() && timelineUi_->ffmpegMp4 != nullptr; }

bool App::timelapseStep(double budgetSeconds) {
    if (!timelineUi_ || !timelineUi_->job) return false;
    TimelapseJob& j = *timelineUi_->job;
    Timeline* t = Timeline::of(doc_.undo);
    const auto t0 = std::chrono::steady_clock::now();
    auto finish = [&](bool ok) {
        std::string err;
        if (t) t->seek(doc_, std::min(j.restore, t->path().size() - 1), &err); // back to where the user was
        std::string failure;
        bool saved = false;
        if (j.cancelled) {
            j.encoder.cancel();
            status_ = "Timelapse cancelled";
        } else if (!ok && !j.error.empty()) { // (the frames themselves failed: ffmpeg is stopped, nothing to write)
            j.encoder.cancel();
            failure = "The timelapse couldn't be rendered: " + j.error;
            SDL_Log("%s", failure.c_str());
        } else {
            saved = j.encoder.finish(failure); // (a failure is said once to the log by the encoder)
            if (saved) {
                const std::string summary = std::to_string(j.frames) + " frames, " + std::to_string(j.frames / j.fps) + " s";
                status_ = "Timelapse saved: " + j.path + " (" + summary + ")";
                timelineUi_->done = {true, j.path, summary}; // stays until dismissed (drawTimelapseDone)
            }
        }
        if (!failure.empty()) {
            status_ = failure;
            timelineUi_->failure = failure;
            timelineUi_->failureOpen = true;
        }
        timelineUi_->message = status_;
        lastCommandOk_ = saved;
        timelineUi_->job.reset();
        return false;
    };
    if (!t || j.cancelled) return finish(false);
    while (j.frame < j.frames) {
        // The history plays between the two holds; the camera turns once around the model over the whole video.
        const int sweep = std::max(1, j.frames - j.hold0 - j.hold1);
        const double u = std::clamp(double(j.frame - j.hold0) / double(sweep), 0.0, 1.0);
        const size_t step = std::min(j.steps, size_t(std::lround(u * double(j.steps))));
        std::string err;
        if (step != t->cursor() && !t->seek(doc_, step, &err)) {
            j.error = err;
            return finish(false);
        }
        Camera cam = j.camera;
        cam.yaw = j.yaw0 + 6.2831853f * float(j.frame) / float(j.frames);
        if (!renderTimelapseFrame(cam, j.width, j.height, j.rgba, err)) {
            j.error = err;
            return finish(false);
        }
        for (size_t i = 3; i < j.rgba.size(); i += 4) j.rgba[i] = 255;
        if (!j.encoder.write(j.rgba.data(), j.rgba.size())) return finish(false); // (finish asks the encoder why)
        ++j.frame;
        if (budgetSeconds > 0 && std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() > budgetSeconds)
            return true;
    }
    return finish(true);
}

// One frame as the timelapse renders it: the view's look, every Part at full brightness, the full mesh (never the
// view's coarse levels or proxy, which switch with how long the view has been still and with edits waiting for their
// levels: the history's seeks flipped dense meshes between the two from frame to frame).
bool App::renderTimelapseFrame(const Camera& cam, int width, int height, std::vector<uint8_t>& rgba, std::string& err) {
    RenderSettings settings = renderSettings_;
    settings.dimInactive = false;
    settings.motionProxy = false;
    settings.stroking = false;
    settings.fullDetail = true;
    syncScene();
    return renderer_.renderToImage(cam, width, height, settings, rgba, err);
}

int App::runTimelapseCli() {
    Timeline* t = Timeline::of(doc_.undo);
    if (!t) t = Timeline::attach(doc_).get();
    if (t->cursor() == 0 && t->path().size() > 1) t->seek(doc_, t->path().size() - 1);
    if (t->cursor() == 0) {
        std::fprintf(stderr, "No history to render: open a project saved with its history (<name>.sfhist beside it)\n");
        return 1;
    }
    std::printf("Timelapse: %zu steps, %dx%d, %.0f s\n", t->cursor(), options_.width, options_.height, double(options_.timelapseSeconds));
    std::fflush(stdout);
    startTimelapse(options_.timelapsePath, options_.width, options_.height, options_.timelapseSeconds, std::max(options_.fps, 1));
    if (!timelineUi_ || !timelineUi_->job) {
        std::fprintf(stderr, "%s\n", status_.c_str());
        return 1;
    }
    const std::string backend = timelineUi_->job->encoder.backend();
    const auto t0 = std::chrono::steady_clock::now();
    while (timelapseStep(0.0)) {
    }
    const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::printf("%s\n", status_.c_str());
    std::error_code ec;
    const auto bytes = std::filesystem::file_size(fsPathOf(options_.timelapsePath), ec);
    // (one line for comparisons: which encoder, how long, how big)
    std::printf("Timelapse encoder: %s, %.1f s, %.1f MB\n", backend.c_str(), took, ec ? 0.0 : double(bytes) / 1e6);
    return lastCommandOk_ ? 0 : 1;
}

// The finished timelapse: stays at the bottom of the canvas until dismissed (x, or Esc), so the path is still there
// after the progress box closes and the status line moves on. Show in the file manager opens its folder with the
// file selected where the OS allows; Copy path puts the exact path on the clipboard (on the click only).
void App::drawTimelapseDone() {
    if (!timelineUi_ || !timelineUi_->done.open || hideUi_ || cleanView_) return;
    TimelineUiState::Done& d = timelineUi_->done;
    const float sc = uiScale_;
    const CanvasRect c = wholeCanvasRect();
    // Above the strip when it runs along the bottom of the canvas, else above the canvas's bottom edge.
    const float bottom = !uiPrefs_.timelineTop && timelineStripY_ >= 0.0f ? timelineStripY_ : c.y + c.h;
    ImGui::SetNextWindowPos(ImVec2(c.x + c.w * 0.5f, bottom - 14.0f * sc), ImGuiCond_Always, ImVec2(0.5f, 1.0f));
    ImGui::SetNextWindowBgAlpha(0.96f);
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                                   ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
                                   ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove;
    ui::PushRole(theme::Role::Info);
    const bool began = ImGui::Begin("##timelapse_done", nullptr, flags);
    ui::PopRole();
    bool close = false;
    if (began) {
        ui::RoleStrip(theme::Role::Info);
        if (!ImGui::GetTopMostPopupModal()) ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());
        const float width = std::min(520.0f * sc, std::max(240.0f * sc, c.w - 80.0f * sc));
        ImGui::TextUnformatted(ICON_LC_FILM);
        ImGui::SameLine();
        ImGui::TextUnformatted(tr("Timelapse saved"));
        ImGui::SameLine();
        ImGui::TextDisabled("(%s)", d.summary.c_str());
        ImGui::SameLine(width - ImGui::GetFrameHeight() + ImGui::GetStyle().WindowPadding.x);
        if (ImGui::SmallButton(ICON_LC_X "##timelapse_done.close")) close = true;
        ui::HelpText("Dismiss", nullptr, "Close this notice (Esc does too).", "Export timelapse");
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(fitMiddle(d.path, width).c_str());
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", d.path.c_str());
        if (sf::dialogs::canShowInFolder()) {
#if defined(__APPLE__)
            const char* show = tr("Show in Finder###timelapse_done.show");
#elif defined(_WIN32)
            const char* show = tr("Show in Explorer###timelapse_done.show");
#else
            const char* show = tr("Show in Files###timelapse_done.show");
#endif
            if (ImGui::Button(show) && !sf::dialogs::showInFolder(d.path))
                status_ = "Couldn't open the folder of " + d.path;
            ImGui::SameLine();
        }
        if (ImGui::Button(tr("Copy path"))) ImGui::SetClipboardText(d.path.c_str());
        // Esc closes it like the other notices (not over a dialog, nor while a field is being edited)
        if (ImGui::IsKeyPressed(ImGuiKey_Escape, false) && !ImGui::GetTopMostPopupModal() && !ImGui::IsAnyItemActive()) close = true;
    }
    ImGui::End();
    if (close) d = {};
}

void App::drawTimelineUi() {
    // What the strip covers this frame (set where it is drawn below); framing keeps the model clear of it.
    timelineTopInset_ = 0.0f;
    timelineStripY_ = -1.0f;
    timelineStripW_ = 0.0f;
    timelineStripH_ = 0.0f;
    timelineBandX0_ = timelineBandX1_ = 0.0f;
    timelineDrawn_ = true;
    if (!timelineUi_) timelineUi_ = std::make_shared<TimelineUiState>();
    TimelineUiState& s = *timelineUi_;
    if (!s.loaded) {
        loadPrefs(s, configDir_, uiConfigDeterministic_);
        Timeline::saveWithProject = s.saveHistory;
        Timeline::historyDocument = &doc_;
    }
    if (proof_) drawProofUi();
    if (take_) drawTakeHud(); // (BenchTake.cpp)
    if (s.failureOpen) {
        ImGui::OpenPopup("###timelapse.failed");
        s.failureOpen = false;
    }
    if (ImGui::BeginPopupModal(tr("Export timelapse###timelapse.failed"), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 460.0f * uiScale_);
        ImGui::TextUnformatted(s.failure.c_str());
        ImGui::PopTextWrapPos();
        if (ImGui::Button(tr("Copy"))) ImGui::SetClipboardText(s.failure.c_str());
        ImGui::SameLine();
        if (ImGui::Button(tr("Close")) || ImGui::IsKeyPressed(ImGuiKey_Escape)) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    // Keep a timeline on the active Part's history (each Part's travels with its undo stack).
    Timeline* t = Timeline::of(doc_.undo);
    if (!t && s.record) t = Timeline::attach(doc_).get();
    if (!t) return;
    const bool stroking = doc_.sculptor.strokeActive() || drag_ == Drag::Stroke || !dabQueue_.empty();
    if (!stroking) t->sync(doc_);

    // A running timelapse: a few frames each app frame, under a modal with a progress bar.
    if (s.job) {
        ImGui::OpenPopup("###timelapse.rendering");
        if (ImGui::BeginPopupModal(tr("Rendering timelapse###timelapse.rendering"), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::Text("%s", s.job->path.c_str());
            ImGui::ProgressBar(float(s.job->frame) / float(std::max(1, s.job->frames)), ImVec2(360 * uiScale_, 0));
            if (ImGui::Button(tr("Cancel"))) s.job->cancelled = true;
            ImGui::EndPopup();
        }
        activeUntil_ = std::max(activeUntil_, double(SDL_GetTicksNS()) * 1e-9 + 0.2);
        if (!timelapseStep(0.05)) t = Timeline::of(doc_.undo);
        if (!t) return;
    }
    { // Change... answered (the dialog's thread hands the chosen path over)
        std::string chosen;
        {
            std::lock_guard lock(s.dialogMutex);
            if (s.dialogAnswered) chosen = std::move(s.dialogAnswer);
            s.dialogAnswered = false;
        }
        if (!chosen.empty()) {
            std::filesystem::path p = fsPathOf(chosen);
            if (p.extension().empty()) p += ".mp4";
            std::snprintf(s.timelapsePath, sizeof s.timelapsePath, "%s", utf8Of(p).c_str());
            s.timelapseName = s.timelapsePath; // exactly that file (the save dialog asked about replacing it)
            s.timelapseDir = utf8Of(p.parent_path());
            savePrefs(s, configDir_, uiConfigDeterministic_);
        }
    }
    if (s.timelapseDialog) {
        std::error_code ec;
        if (s.timelapseName.empty() || s.timelapseFor != doc_.path) {
            std::filesystem::path p;
            if (!doc_.path.empty()) p = fsPathOf(doc_.path).replace_extension().string() + "-timelapse.mp4";
            else if (const char* v = SDL_GetUserFolder(SDL_FOLDER_VIDEOS)) p = fsPathOf(v) / "sculptforge-timelapse.mp4";
            else p = "sculptforge-timelapse.mp4";
            if (!s.timelapseDir.empty() && std::filesystem::is_directory(fsPathOf(s.timelapseDir), ec))
                p = fsPathOf(s.timelapseDir) / p.filename(); // the last folder chosen, the default name
            s.timelapseName = utf8Of(p);
            s.timelapseFor = doc_.path;
        }
        // Export never writes over an earlier video unasked: a name that is taken gets -2, -3, ...
        const std::filesystem::path name = fsPathOf(s.timelapseName);
        std::filesystem::path free = name;
        for (int n = 2; std::filesystem::exists(free, ec); ++n)
            free = name.parent_path() / fsPathOf(utf8Of(name.stem()) + "-" + std::to_string(n) + utf8Of(name.extension()));
        std::snprintf(s.timelapsePath, sizeof s.timelapsePath, "%s", utf8Of(free).c_str());
        ImGui::OpenPopup("###timelapse.export");
        s.timelapseDialog = false;
    }
    if (ImGui::BeginPopupModal(tr("Export timelapse###timelapse.export"), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextWrapped(tr("The history of the active Part (%zu steps up to the cursor) played as a turntable."), t->cursor());
        ImGui::RadioButton("1080p", &s.timelapseRes, 0);
        ImGui::SameLine();
        ImGui::RadioButton("4K", &s.timelapseRes, 1);
        ImGui::SetNextItemWidth(200 * uiScale_);
        ImGui::SliderFloat(tr("Length"), &s.timelapseSeconds, 5.0f, 90.0f, "%.0f s");
        // Where it goes: the folder and file name (shortened in the middle, the full path in the tooltip) and Change...
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(tr("Save to"));
        ImGui::SameLine();
        const float changeW = ImGui::CalcTextSize(tr("Change...")).x + 2.0f * ImGui::GetStyle().FramePadding.x;
        const float pathW = std::max(160.0f * uiScale_, 420.0f * uiScale_ - ImGui::CalcTextSize(tr("Save to")).x -
                                                              changeW - 2.0f * ImGui::GetStyle().ItemSpacing.x);
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(fitMiddle(s.timelapsePath, pathW).c_str());
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", s.timelapsePath);
        ImGui::SameLine();
        if (ImGui::Button(tr("Change..."))) {
            static const SDL_DialogFileFilter kVideo[] = {{"MP4 video", "mp4"}};
            sf::dialogs::saveFile(
                [](void* userdata, const char* const* files, int) {
                    wakeMainLoop();
                    auto* st = static_cast<TimelineUiState*>(userdata);
                    std::lock_guard lock(st->dialogMutex);
                    st->dialogAnswer = files && files[0] ? files[0] : "";
                    st->dialogAnswered = !st->dialogAnswer.empty();
                },
                &s, window_, kVideo, 1, s.timelapsePath);
        }
        if (ImGui::Button(tr("Export"))) {
            const bool k4 = s.timelapseRes == 1;
            s.pending = {s.timelapsePath, k4 ? 3840 : 1920, k4 ? 2160 : 1080, 30, s.timelapseSeconds};
            if (ai::findFfmpegExe().empty() && !ai::osVideoEncoderAvailable()) {
                // No ffmpeg and no system encoder (Linux, Windows N without the Media Feature Pack): the steps to get it (not an error to read); the export goes on from there with these settings.
                s.ffmpegNote.clear();
                s.ffmpegTurntable = false;
                s.ffmpegOpen = true;
                status_ = s.message = ai::VideoEncoder::notFoundMessage("timelapse");
                SDL_Log("%s", status_.c_str());
            } else {
                startTimelapse(s.pending.path, s.pending.width, s.pending.height, s.pending.seconds, s.pending.fps);
            }
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        // Esc closes it like the other dialogs (not while the File field is being edited: Esc leaves the field first)
        if (ImGui::Button(tr("Close")) || (ImGui::IsKeyPressed(ImGuiKey_Escape) && !ImGui::IsAnyItemActive()))
            ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }

    if (!s.ffmpegTurntable) drawFfmpegNeeded(); // (the turntable's is drawn by drawTurntableUi: one owner a frame)

    // The strip: along the bottom of the canvas, or its top (Preferences > Interface > Timeline position, #63:
    // away from the brush shelf). At the top it sits below the top shelf (the canvas starts there) and what else
    // the canvas shows at its top (the axis gizmo, the update banner) moves down below it (timelineTopInset_).
    CanvasRect c = clearOfOverlaidShelves(wholeCanvasRect());
    const float sc = uiScale_;
    const bool top = uiPrefs_.timelineTop;
    // The open Library takes the canvas's top (or bottom) edge: the strip moves off it, so it never covers the
    // Library's tabs and close button (#80, a 720p screen at 150%).
    if (libraryBrowser_.open()) {
        const float lib = std::min(LibraryBrowser::height(layout_, sc), c.h);
        if (!layout_.libraryBottom) c.y += lib;
        c.h -= lib;
    }
    if (c.w < 200 || c.h < 150 || hideUi_ || moreSpace2027()) return; // (more space: the History strip and its tab are away with the other panels)
    const float margin = 10 * sc;
    if (!s.visible) {
        const float off = shell::edgeClearance(sc, touchLayout()); // (clear of the edge's line, never resting on it)
        if (top) ImGui::SetNextWindowPos(ImVec2(c.x + c.w * 0.5f, c.y + off), ImGuiCond_Always, ImVec2(0.5f, 0.0f));
        else ImGui::SetNextWindowPos(ImVec2(c.x + c.w * 0.5f, c.y + c.h - off), ImGuiCond_Always, ImVec2(0.5f, 1.0f));
        ImGui::SetNextWindowBgAlpha(0.85f);
        if (ImGui::Begin("##timeline_tab", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                                                        ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
                                                        ImGuiWindowFlags_NoNav)) {
            ui::KeepUnderFloatingWindows(); // a floating window (the User Guide) is over the tab, never the tab over its header
            const std::string label = std::string(ICON_LC_HISTORY " ") + tr("History") + "  " + std::to_string(t->cursor()) + "/" +
                                      std::to_string(t->path().size() - 1);
            if (ImGui::SmallButton(label.c_str())) {
                s.visible = true;
                savePrefs(s, configDir_, uiConfigDeterministic_);
            }
            ui::HelpText("Sculpt Timeline", nullptr, "Open the history strip: every step you made, to go back to any of them.", "Edit");
            // From where it is put, not from where ImGui has it: a window placed by its centre is still at ImGui's default on its
            // first frame, which put the view cube under the top bar and the Tools tab over it.
            const float tabH = std::max(ImGui::GetWindowSize().y, ImGui::GetFontSize() + 2.0f * ImGui::GetStyle().WindowPadding.y);
            const float tabW = ImGui::GetWindowSize().x;
            timelineStripY_ = top ? c.y + off : c.y + c.h - off - tabH;
            timelineStripH_ = tabH;
            timelineBandX0_ = c.x + (c.w - tabW) * 0.5f, timelineBandX1_ = timelineBandX0_ + tabW;
            if (top) timelineTopInset_ = timelineStripY_ + tabH - wholeCanvasRect().y;
        }
        ImGui::End();
        return;
    }
    const auto branches = t->branches();
    const int lanes = std::min<int>(3, int(branches.size()));
    // Compact (the default, @factoberplay): one row, the step count, the track and icon buttons, with
    // thin branch lanes over the track; the full strip has a header row above the track (Preferences > Interface).
    const bool compact = s.compact;
    const float laneH = (compact ? 4 : 7) * sc, laneGap = (compact ? 2 : 3) * sc, trackH = (compact ? 20 : 26) * sc;
    const float padY = (compact ? 3 : 5) * sc;
    const float height = compact ? 2 * padY + trackH + float(lanes) * (laneH + laneGap)
                                 : 30 * sc + trackH + float(lanes) * (laneH + laneGap);
    const float stripMargin = std::max((compact ? 6 : 10) * sc, shell::edgeClearance(sc, touchLayout())); // (clear of the edge's line)
    const float stripY = top ? c.y + stripMargin : c.y + c.h - stripMargin - height;
    ImGui::SetNextWindowPos(ImVec2(c.x + margin, stripY), ImGuiCond_Always);
    const float back2027 = backChipWidth2027(); // the 2027 layout's quiet Back to my layout chip shares the row
    const float stripW = c.w - 2 * margin - (back2027 > 0.0f ? back2027 + 6 * sc : 0.0f);
    timelineStripY_ = stripY;
    timelineStripX_ = c.x + margin;
    timelineStripW_ = stripW;
    timelineStripH_ = height;
    timelineBandX0_ = c.x + margin, timelineBandX1_ = c.x + margin + stripW;
    if (top) timelineTopInset_ = stripY + height - wholeCanvasRect().y;
    ImGui::SetNextWindowSize(ImVec2(stripW, height), ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0.88f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2((compact ? 6 : 8) * sc, padY));
    const bool open = ImGui::Begin("##timeline", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings |
                                                              ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav |
                                                              ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar();
    if (!open) {
        ImGui::End();
        return;
    }
    ui::KeepUnderFloatingWindows(); // under the User Guide, the palettes and the other floating windows, however it was made or clicked
    const auto& path = t->path();
    const size_t n = path.size();
    timelineSpans_.clear(); // (UI tests check that nothing in the strip's row overlaps)
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float x0 = 0.0f, x1 = 0.0f, y = 0.0f;
    if (compact) {
        // The track row sits below the lanes; the count on its left, the buttons on its right, all centred on it.
        const ImVec2 wp = ImGui::GetWindowPos();
        const float padX = 6 * sc, rowY = wp.y + padY + float(lanes) * (laneH + laneGap), mid = rowY + trackH * 0.5f;
        const float right = wp.x + ImGui::GetWindowWidth() - padX;
        ImGui::SetCursorScreenPos(ImVec2(wp.x + padX, std::floor(mid - ImGui::GetTextLineHeight() * 0.5f)));
        // A word, not only a clock (first-session finding); a strip too narrow for the word and one button (a 360 dp phone between
        // its shelves) keeps the clock and the count.
        char countBuf[48];
        std::snprintf(countBuf, sizeof countBuf, "%s %s %zu/%zu", ICON_LC_HISTORY, tr("History"), t->cursor(), n - 1);
        if (ImGui::CalcTextSize(countBuf).x + 10 * sc + trackH + 24 * sc > right - (wp.x + padX))
            std::snprintf(countBuf, sizeof countBuf, "%s %zu/%zu", ICON_LC_HISTORY, t->cursor(), n - 1);
        ImGui::TextUnformatted(countBuf);
        timelineSpans_.push_back({ImGui::GetItemRectMin().x, ImGui::GetItemRectMax().x});
        if (ImGui::IsItemHovered()) {
            std::string tip = std::string(tr("Sculpt Timeline")) + "\n";
            char buf[96];
            std::snprintf(buf, sizeof buf, tr("Step %zu of %zu"), t->cursor(), n - 1);
            tip += buf;
            if (t->cursor() > 0) tip += ": " + t->node(t->cursorNode()).label;
            if (!branches.empty()) {
                std::snprintf(buf, sizeof buf, tr(branches.size() == 1 ? "%zu branch" : "%zu branches"), branches.size());
                tip += std::string("\n") + buf;
            }
            ImGui::SetTooltip("%s", tip.c_str());
        }
        float left = ImGui::GetItemRectMax().x + 10 * sc;
        if (!s.message.empty()) { // what went wrong (or a branch switch): kept short so the track keeps its room
            const float w = std::min(ImGui::CalcTextSize(s.message.c_str()).x, (right - left) * 0.3f);
            ImGui::SetCursorScreenPos(ImVec2(left, std::floor(mid - ImGui::GetTextLineHeight() * 0.5f)));
            ImGui::PushClipRect(ImVec2(left, rowY), ImVec2(left + w, rowY + trackH), true);
            ImGui::TextColored(theme::textDim, "%s", s.message.c_str());
            ImGui::PopClipRect();
            if (ImGui::IsMouseHoveringRect(ImVec2(left, rowY), ImVec2(left + w, rowY + trackH)))
                ImGui::SetTooltip("%s", s.message.c_str());
            timelineSpans_.push_back({left, left + w});
            left += w + 10 * sc;
        }
        // Icon buttons, right to left: hide, full strip, timelapse, save with project (lit when on). A strip too narrow for all
        // four beside the count (a 360 dp phone between its shelves: they were drawn over each other) keeps Hide, then the rest
        // from the right as they fit; the full strip has them all.
        const float b = trackH, gap = 2 * sc;
        int buttons = 4;
        while (buttons > 1 && right - float(buttons) * b - float(buttons - 1) * gap < left + 24 * sc) --buttons;
        const float buttonsW = float(buttons) * b + float(buttons - 1) * gap;
        float bx = right - buttonsW;
        auto iconButton = [&](const char* id, const char* glyph, bool on) {
            ImGui::SetCursorScreenPos(ImVec2(bx, rowY));
            const bool clicked = ImGui::InvisibleButton(id, ImVec2(b, b));
            const ImVec2 a = ImGui::GetItemRectMin(), e = ImGui::GetItemRectMax();
            if (on || ImGui::IsItemHovered())
                dl->AddRectFilled(a, e, theme::u32(on ? theme::selection : theme::frameHover), theme::rounding(3 * sc));
            ui::CentredGlyph(dl, nullptr, a, e, theme::u32(on ? theme::accent : theme::text), glyph);
            bx += b + gap;
            return clicked;
        };
        if (buttons >= 4) {
            if (iconButton("Save with project", ICON_LC_SAVE, s.saveHistory)) {
                s.saveHistory = !s.saveHistory;
                Timeline::saveWithProject = s.saveHistory;
                savePrefs(s, configDir_, uiConfigDeterministic_);
            }
            ui::HelpText(s.saveHistory ? "Save with project: on" : "Save with project: off", nullptr,
                         "Also save the history beside the project as <name>.sfhist (strokes, masks, vertex paint, visibility; "
                         "a topology change cuts it). Opening the project brings it back.",
                         "Edit > Sculpt Timeline");
        }
        if (buttons >= 3) {
            if (iconButton("##timelapse", ICON_LC_FILM, false)) s.timelapseDialog = true;
            ui::HelpText("Export timelapse", nullptr, "Render this history as a turntable timelapse video.", "Edit > Sculpt Timeline");
        }
        if (buttons >= 2) {
            if (iconButton("##timeline.full", ICON_LC_UNFOLD_VERTICAL, false)) {
                s.compact = false;
                savePrefs(s, configDir_, uiConfigDeterministic_);
            }
            ui::HelpText("Full timeline", nullptr,
                         "Show the timeline with its header row (Preferences > Interface > Compact timeline).",
                         "Edit > Sculpt Timeline");
        }
        if (iconButton("##timeline.hide", top ? ICON_LC_CHEVRON_UP : ICON_LC_CHEVRON_DOWN, false)) {
            s.visible = false;
            savePrefs(s, configDir_, uiConfigDeterministic_);
        }
        ui::HelpText("Hide", nullptr, "Fold the timeline into a tab.", "Edit > Sculpt Timeline");
        timelineSpans_.push_back({right - buttonsW, right});
        x0 = left + 6 * sc;
        x1 = right - buttonsW - 12 * sc;
        y = wp.y + padY;
    } else {
        // Header row: what it is, where the cursor is, the controls. The controls are measured and right-aligned;
        // the text left of them is elided before it reaches them (a 1024 px window at 200 %), the step count last.
        const ImGuiStyle& st = ImGui::GetStyle();
        const float smallW = ImGui::CalcTextSize(ICON_LC_FILM).x + st.FramePadding.x * 2.0f; // SmallButton: same x padding
        const float checkW = ImGui::GetFrameHeight() + st.ItemInnerSpacing.x + ImGui::CalcTextSize(tr("Save with project")).x;
        const float controlsW = checkW + 3.0f * (smallW + st.ItemSpacing.x);
        const float controlsX = std::max(ImGui::GetCursorPosX(), ImGui::GetWindowWidth() - st.WindowPadding.x - controlsW);
        auto room = [&] { return controlsX - st.ItemSpacing.x - 8 * sc - (ImGui::GetItemRectMax().x - ImGui::GetWindowPos().x); };
        auto tail = [&](const std::string& text, const ImVec4* col) { // one more piece of the header, elided to the room left
            if (text.empty()) return;
            const float avail = room() - st.ItemSpacing.x;
            if (avail < ImGui::CalcTextSize("M...").x) return;
            const std::string shown = fitText(text, avail);
            ImGui::SameLine();
            if (col) ImGui::TextColored(*col, "%s", shown.c_str());
            else ImGui::TextDisabled("%s", shown.c_str());
            timelineSpans_.push_back({ImGui::GetItemRectMin().x, ImGui::GetItemRectMax().x});
        };
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted((std::string(ICON_LC_HISTORY " ") + tr("History")).c_str());
        timelineSpans_.push_back({ImGui::GetItemRectMin().x, ImGui::GetItemRectMax().x});
        {
            char stepText[64];
            std::snprintf(stepText, sizeof stepText, tr("Step %zu of %zu"), t->cursor(), n - 1);
            const std::string shown = fitText(stepText, std::max(0.0f, room() - st.ItemSpacing.x));
            if (!shown.empty()) {
                ImGui::SameLine();
                ImGui::TextUnformatted(shown.c_str());
                timelineSpans_.push_back({ImGui::GetItemRectMin().x, ImGui::GetItemRectMax().x});
            }
        }
        if (!branches.empty()) {
            char branchText[64];
            std::snprintf(branchText, sizeof branchText, tr(branches.size() == 1 ? "%s %zu branch" : "%s %zu branches"),
                          ICON_LC_GIT_BRANCH, branches.size());
            tail(branchText, nullptr);
        }
        if (const Timeline::Node& cur = t->node(t->cursorNode()); t->cursor() > 0) tail("  " + cur.label, nullptr);
        if (!s.message.empty()) tail("  " + s.message, &theme::textDim);
        ImGui::SameLine(controlsX);
        const float controlsStart = ImGui::GetCursorScreenPos().x;
        if (ImGui::Checkbox(tr("Save with project"), &s.saveHistory)) {
            Timeline::saveWithProject = s.saveHistory;
            savePrefs(s, configDir_, uiConfigDeterministic_);
        }
        ui::HelpText("Save with project", nullptr,
                     "Also save the history beside the project as <name>.sfhist (strokes, masks, vertex paint, visibility; "
                     "a topology change cuts it). Opening the project brings it back.",
                     "Edit > Sculpt Timeline");
        ImGui::SameLine();
        if (ImGui::SmallButton(ICON_LC_FILM)) s.timelapseDialog = true;
        ui::HelpText("Export timelapse", nullptr, "Render this history as a turntable timelapse video.", "Edit > Sculpt Timeline");
        ImGui::SameLine();
        if (ImGui::SmallButton(ICON_LC_FOLD_VERTICAL "###timeline.compact")) {
            s.compact = true;
            savePrefs(s, configDir_, uiConfigDeterministic_);
        }
        ui::HelpText("Compact timeline", nullptr, "Fold the header row into the track's row: a thinner strip.",
                     "Edit > Sculpt Timeline");
        ImGui::SameLine();
        if (ImGui::SmallButton(top ? ICON_LC_CHEVRON_UP : ICON_LC_CHEVRON_DOWN)) {
            s.visible = false;
            savePrefs(s, configDir_, uiConfigDeterministic_);
        }
        ui::HelpText("Hide", nullptr, "Fold the timeline into a tab.", "Edit > Sculpt Timeline");
        timelineSpans_.push_back({controlsStart, ImGui::GetItemRectMax().x});
        // Branch lanes, then the track.
        const ImVec2 origin = ImGui::GetCursorScreenPos();
        x0 = origin.x + 6 * sc;
        x1 = origin.x + ImGui::GetContentRegionAvail().x - 6 * sc;
        y = origin.y;
    }
    const float laneTop = y;
    size_t span = n > 1 ? n - 1 : 1; // steps the track shows: the active branch, or a longer other branch
    for (const Timeline::Branch& b : branches) span = std::max(span, b.from + b.length);
    const float step = std::max(x1 - x0, 1.0f) / float(span); // (a track narrower than its margins: tick stride was 0, an endless loop)
    auto xOf = [&](double i) { return x0 + float(i) * step; };
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    uint32_t hovered = Timeline::kNone;
    for (int l = 0; l < lanes; ++l) {
        const Timeline::Branch& b = branches[branches.size() - 1 - size_t(l)]; // the newest on top
        const float ly = y + laneH * 0.5f;
        const float bx0 = xOf(double(b.from)), bx1 = std::min(x1, xOf(double(b.from + b.length)));
        dl->AddLine(ImVec2(bx0, y + laneH), ImVec2(bx0, ly), theme::u32(theme::textDim, 0.6f), 1.0f * sc);
        dl->AddLine(ImVec2(bx0, ly), ImVec2(bx1, ly), theme::u32(theme::textDim, 0.6f), 2.0f * sc);
        dl->AddCircleFilled(ImVec2(bx1, ly), 3.0f * sc, theme::u32(theme::textBright, 0.9f));
        ImGui::SetCursorScreenPos(ImVec2(bx0, y));
        ImGui::PushID(int(b.first));
        if (ImGui::InvisibleButton("##lane", ImVec2(std::max(8 * sc, bx1 - bx0 + 4 * sc), laneH + (compact ? laneGap : 0.0f)))) {
            std::string e;
            if (!t->select(doc_, b.tip, &e)) s.message = e;
            else s.message = "Switched to the other branch (the one you left is a lane now)";
        }
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip(tr(b.length == 1 ? "Branch from step %zu: %zu step, ending with \"%s\"\nClick to make it the active branch"
                                               : "Branch from step %zu: %zu steps, ending with \"%s\"\nClick to make it the active branch"),
                              b.from, b.length, t->node(b.tip).label.c_str());
        ImGui::PopID();
        y += laneH + laneGap;
    }
    if (branches.size() > size_t(lanes)) {
        dl->AddText(ImVec2(x1 - 30 * sc, laneTop), theme::u32(theme::textDim), ("+" + std::to_string(branches.size() - size_t(lanes))).c_str());
    }
    const float ty0 = y, ty1 = y + trackH;
    dl->AddRectFilled(ImVec2(x0 - 4 * sc, ty0), ImVec2(x1 + 4 * sc, ty1), theme::u32(theme::frame, 0.5f), 3 * sc);
    dl->AddRectFilled(ImVec2(x0 - 4 * sc, ty0), ImVec2(xOf(double(n - 1)) + 4 * sc, ty1), theme::u32(theme::frame), 3 * sc);
    // Ticks: one per step (several per pixel collapse into one line), dimmer after the cursor.
    const size_t cursor = s.dragging && s.pendingSeek != SIZE_MAX ? s.pendingSeek : t->cursor();
    const size_t every = step >= 1.0f || n < 2 ? 1 : size_t(std::ceil(1.0f / step));
    for (size_t i = 1; i < n; i += every) {
        const Timeline::Node& node = t->node(path[i]);
        const float x = xOf(double(i));
        const float h = node.kind == Timeline::Kind::Topology ? 1.0f : node.kind == Timeline::Kind::Stroke ? 0.62f : 0.45f;
        const float alpha = i <= cursor ? 1.0f : 0.35f;
        dl->AddLine(ImVec2(x, ty1 - 3 * sc), ImVec2(x, ty1 - 3 * sc - (trackH - 6 * sc) * h), kindColor(node.kind, alpha),
                    std::clamp(step * 0.6f, 1.0f, 3.0f * sc));
        if (node.strength != 1.0f) dl->AddCircleFilled(ImVec2(x, ty0 + 3 * sc), 2.0f * sc, theme::u32(theme::accent, alpha));
        if (path[i] == s.retuneNode) dl->AddRect(ImVec2(x - 3 * sc, ty0 + 1), ImVec2(x + 3 * sc, ty1 - 1), theme::u32(theme::textBright), 2 * sc);
        if (t->hasCheckpoint(path[i])) dl->AddLine(ImVec2(x, ty1 - 2 * sc), ImVec2(x, ty1), theme::u32(theme::textDim, 0.7f), 1.0f);
    }
    // The scrubber.
    const float cx = xOf(double(cursor));
    dl->AddLine(ImVec2(cx, ty0 - 2 * sc), ImVec2(cx, ty1 + 2 * sc), theme::u32(theme::accent), 2.0f * sc);
    dl->AddTriangleFilled(ImVec2(cx - 5 * sc, ty0 - 3 * sc), ImVec2(cx + 5 * sc, ty0 - 3 * sc), ImVec2(cx, ty0 + 3 * sc), theme::u32(theme::accent));
    ImGui::SetCursorScreenPos(ImVec2(x0 - 4 * sc, ty0));
    ImGui::InvisibleButton("##track", ImVec2(std::max(8 * sc, xOf(double(n - 1)) - x0 + 8 * sc), trackH),
                           ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
    const bool trackHovered = ImGui::IsItemHovered();
    auto indexAt = [&](float mx) { return n > 1 ? size_t(std::clamp(std::lround((mx - x0) / std::max(step, 1e-6f)), 0L, long(n - 1))) : size_t(0); };
    if (trackHovered || ImGui::IsItemActive()) hovered = path[indexAt(mouse.x)];
    if (ImGui::IsItemActive() && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        s.dragging = true;
        s.pendingSeek = indexAt(mouse.x);
    }
    if (s.dragging && !ImGui::IsMouseDown(ImGuiMouseButton_Left)) s.dragging = false;
    if (ImGui::IsItemClicked(ImGuiMouseButton_Right) && hovered != Timeline::kNone) {
        s.retuneNode = hovered;
        s.retuneValue = t->node(hovered).strength;
        ImGui::OpenPopup("##retune");
    }
    if (trackHovered && hovered != Timeline::kNone && !ImGui::IsPopupOpen("##retune")) {
        const Timeline::Node& node = t->node(hovered);
        const int d = t->depth(hovered);
        if (node.parent == Timeline::kNone) ImGui::SetTooltip("%s", tr("Start of the history"));
        else
            ImGui::SetTooltip(tr("Step %d: %s (%s)\n%u %s, %s%s\nClick or drag to show the model here; right-click to re-tune"), d,
                              node.label.c_str(), kindLabel(node.kind), node.touched,
                              tr(node.kind == Timeline::Kind::Visibility ? "triangles" : "vertices"), ago(node.time).c_str(),
                              node.strength != 1.0f ? ("\n" + std::string(tr("Strength")) + " " + std::to_string(int(std::lround(node.strength * 100))) + "%").c_str() : "");
    }
    // Apply the scrubber's target once a frame (coalesced while dragging).
    if (s.pendingSeek != SIZE_MAX && s.pendingSeek != t->cursor() && !stroking) {
        std::string e;
        if (!t->seek(doc_, s.pendingSeek, &e)) s.message = e;
        else s.message.clear();
        doc_.modified = true;
        updateTitle();
    }
    if (!s.dragging) s.pendingSeek = SIZE_MAX;
    // Re-tune pop-up.
    if (ImGui::BeginPopup("##retune")) {
        const uint32_t id = s.retuneNode;
        if (id < t->nodeCount() && t->node(id).alive) {
            const Timeline::Node& node = t->node(id);
            ImGui::Text(tr("Step %d: %s"), t->depth(id), node.label.c_str());
            std::string why;
            if (t->canRetune(id, &why)) {
                ImGui::SetNextItemWidth(220 * sc);
                if (ImGui::SliderFloat(tr("Strength"), &s.retuneValue, 0.0f, 2.0f, "%.2f")) {
                    std::string e;
                    if (!t->retune(doc_, id, s.retuneValue, &e)) s.message = e;
                    doc_.modified = true;
                }
                ui::HelpText("Strength", nullptr,
                             "How strongly this stroke shows: 1 = as sculpted, 0 = gone, 2 = twice as strong. Later strokes "
                             "are not redone: where they overlap this one they keep their own displacement on top.",
                             "Edit > Sculpt Timeline");
                if (ImGui::SmallButton(tr("Reset to 1"))) {
                    s.retuneValue = 1.0f;
                    t->retune(doc_, id, 1.0f);
                }
                ImGui::SameLine();
            } else {
                ImGui::TextDisabled("%s", why.c_str());
            }
            if (ImGui::SmallButton(tr("Show the model here"))) {
                std::string e;
                if (!t->select(doc_, id, &e)) s.message = e;
                ImGui::CloseCurrentPopup();
            }
            ImGui::TextDisabled("%s", tr("Sculpting from an earlier step starts a branch;\nthe later steps stay as a lane above."));
        }
        ImGui::EndPopup();
    } else if (s.retuneNode != Timeline::kNone && !ImGui::IsPopupOpen("##retune")) {
        s.retuneNode = Timeline::kNone;
    }
    ImGui::End();
}

} // namespace sf
