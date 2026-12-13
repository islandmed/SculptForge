// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Material > Still Render: a still built up from many frames (render/StillImage.h, core/StillRender.h). Each frame is the
// scene as the view draws it, moved by a sub-pixel jitter (clean edges) and, with depth of field, to another point of the
// lens; its soft shadows come from a few directions sampled from the environment's light. The frames are averaged while the
// window shows the running image; Stop keeps what is there, Save writes a PNG or an EXR. A turntable renders a ring of
// stills at a lower sample count into a folder of PNGs and/or one MP4 (constant frame rate); the same sample pattern on every
// frame (no grain crawl) and the samples spread over a short turn of the camera (motion blur) make its playback smooth.
//
// On demand only: nothing here runs until Render Still is pressed (or the still_render command), so the viewport's
// frame rate doesn't change. Frames are drawn on the main thread a few at a time between interface frames.
#include "app/App.h"
#include "app/NativeDialog.h"
#include "app/Palettes.h"
#include "app/Ui.h"

#include "ai/VideoEncoder.h"
#include "core/Image.h"
#include "render/StillImage.h"

#include <IconsLucide.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <ctime>
#include <filesystem>
#include <limits>
#include <memory>
#include <mutex>

namespace sf {

namespace {

namespace fs = std::filesystem;
constexpr const char* kPath = "Material > Still Render";
constexpr double kSliceSeconds = 0.030; // frames per interface frame: as many as fit in this (at least one)

fs::path fsPath(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
std::string utf8(const fs::path& p) {
    const std::u8string s = p.u8string();
    return std::string(s.begin(), s.end());
}
double nowSeconds() { return double(SDL_GetTicksNS()) * 1e-9; }

// The turntable's folder (or video file) answers on another thread.
std::mutex g_folderMutex;
std::string g_folder;
void SDLCALL onFolder(void*, const char* const* files, int) {
    wakeMainLoop();
    if (!files || !files[0]) return;
    std::lock_guard lock(g_folderMutex);
    g_folder = files[0];
}

#if defined(__ANDROID__) || defined(SF_IOS)
constexpr bool kMobile = true;
#else
constexpr bool kMobile = false;
#endif

} // namespace

struct StillRenderUi {
    enum class State { Idle = 0, Running = 1, Done = 2, Failed = 3, Stopped = 4 };
    StillSettings settings;      // what the person chose (its size is set from Save Render's choices at the start)
    int turntableFrames = kTurntableDefaultFrames;
    int turntableSamples = kTurntableDefaultSamples; // a turntable's frames are drawn at this, never above the still's own samples
    bool turntableBlur = true;   // the samples of a frame are spread over a short turn (a still's are not)
    int turntableFps = 30;       // the video's constant frame rate: 30 or 60
    bool turntableVideo = !kMobile; // the Turntable button asks for a video file (else a folder of PNGs)
    State state = State::Idle;
    bool open = false;           // the progress window
    // The running job.
    StillImage image;
    bool imageBegun = false;
    bool turntable = false;
    int frame = 0, frames = 1;
    std::string folder;          // a turntable's PNG frames go here ("" = none)
    std::string video;           // a turntable's MP4 goes here ("" = none)
    std::unique_ptr<ai::VideoEncoder> encoder; // (a new one for each video: an encoder isn't started twice)
    Camera baseCamera;
    RenderSettings baseRender;
    AABB bounds;
    bool keepShift = false;
    StillSettings run;           // the settings this job started with (size included)
    uint64_t sceneKey = 0;
    int restarts = 0;
    double startedAt = 0.0, endedAt = 0.0, previewAt = 0.0, previewCost = 0.0;
    std::vector<uint8_t> pixels; // the running image, 8-bit, top-down
    GLuint texture = 0;
    int texW = 0, texH = 0;
    std::string message, kept;
    bool askFolder = false;      // the Turntable button waits for its folder or video file
    bool askedVideo = false;     // ... which of the two it asked for
    double lastFrameSeconds = 0.0; // the last finished turntable's time for one frame (0: none yet) ...
    int lastFrameSamples = 0;      // ... drawn at this many samples: the estimate before the next one
    double elapsed() const { return (state == State::Running ? nowSeconds() : endedAt) - startedAt; }
};

namespace {

// What the picture depends on, as Document's floor-grid key does: every Part's history, visibility and size.
uint64_t sceneKeyOf(const Document& doc) {
    uint64_t key = 1469598103934665603ull;
    auto mix = [&key](uint64_t v) { key = (key ^ v) * 1099511628211ull; };
    mix(uint64_t(doc.activePart));
    mix(doc.undo.revision());
    for (int i = 0; i < doc.partCount(); ++i) {
        const Part& p = doc.parts[size_t(i)];
        mix(p.id);
        mix(p.visible);
        mix(doc.partUndo(i).revision());
        mix(doc.partMesh(i).vertexCount());
    }
    return key;
}

void uploadPreview(StillRenderUi& ui) {
    if (ui.pixels.empty()) return;
    if (!ui.texture) gl::GenTextures(1, &ui.texture);
    gl::BindTexture(GL_TEXTURE_2D, ui.texture);
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    gl::TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    gl::PixelStorei(GL_UNPACK_ALIGNMENT, 1);
    gl::TexImage2D(GL_TEXTURE_2D, 0, GLint(GL_RGBA8), ui.run.width, ui.run.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, ui.pixels.data());
    gl::BindTexture(GL_TEXTURE_2D, 0);
    ui.texW = ui.run.width;
    ui.texH = ui.run.height;
}

} // namespace

void App::registerStillRenderUi() {
    stillRender_ = std::make_shared<StillRenderUi>();
    using T = ParamSpec::Type;
    commands_.add(
        {"still_render",
         "Still Render: a still built up from many frames of the view, each moved by a sub-pixel jitter (clean edges) and, with "
         "depth of field, to another point of the lens, with soft shadows from the environment's light (PBR shading) or the "
         "key light (Lit Sphere). Runs in the background, the Still Render window shows the running image; Save PNG / EXR "
         "writes it (still_render_save). Size and shape: width and height, else Material's Save Render choices.",
         {{"samples", T::Number, "Frames added up, 1 to 1024 (default 64; a phone or tablet stops at 64).", false},
          {"lights", T::Number, "Shadow-casting directions per frame, 1 to 8 (default 4; a phone or tablet 2).", false},
          {"shadow_strength", T::Number, "How dark the cast shadows get, 0 (none) to 1 (default).", false},
          {"match_brightness", T::Bool, "Lift the picture so its average brightness is the view's: the shadows take light away (default on).", false},
          {"dof", T::Bool, "Depth of field: the model's centre stays sharp, the rest blurs with the aperture.", false},
          {"aperture", T::Number, "Lens size for depth of field, 0 to 1 (default 0.35).", false},
          {"focus", T::Number, "Where the sharp plane sits, -1 (the near side of the model) to 1 (the far side); default 0.", false},
          {"width", T::Number, "Width in pixels (default: Save Render's size and shape).", false},
          {"height", T::Number, "Height in pixels.", false},
          {"turntable", T::Bool, "Render a ring of stills instead (needs `folder` and/or `mp4`), at turntable_samples each.", false},
          {"frames", T::Number, "Turntable frames round the model, 4 to 360 (default 120: 3 degrees, 4 s at 30 fps).", false},
          {"turntable_samples", T::Number, "Frames added up per turntable still (default 16).", false},
          {"folder", T::String, "Where a turntable's PNGs go (turntable_000.png ...).", false},
          {"mp4", T::String, "Where a turntable's MP4 goes (needs ffmpeg): one file, constant frame rate, its length frames / fps.", false},
          {"fps", T::Number, "The turntable video's frame rate, 30 (default) or 60.", false},
          {"motion_blur", T::Bool, "Turntable: spread each frame's samples over a short turn so the spin blurs like a camera's (default on).", false}},
         [this](Document&, const Args& a) -> CommandResult {
             StillRenderUi& ui = *stillRender_;
             StillSettings& s = ui.settings;
             if (a.count("samples")) s.samples = int(std::lround(argNumber(a, "samples", s.samples)));
             if (a.count("lights")) s.lights = int(std::lround(argNumber(a, "lights", s.lights)));
             if (a.count("shadow_strength")) s.shadowStrength = float(argNumber(a, "shadow_strength", s.shadowStrength));
             if (a.count("match_brightness")) s.matchBrightness = argBool(a, "match_brightness", true);
             if (a.count("dof")) s.depthOfField = argBool(a, "dof", false);
             if (a.count("aperture")) s.aperture = float(argNumber(a, "aperture", s.aperture));
             if (a.count("focus")) s.focus = float(argNumber(a, "focus", s.focus));
             if (a.count("frames")) ui.turntableFrames = std::clamp(int(std::lround(argNumber(a, "frames", kTurntableDefaultFrames))), kTurntableMinFrames, kTurntableMaxFrames);
             if (a.count("turntable_samples")) ui.turntableSamples = std::clamp(int(std::lround(argNumber(a, "turntable_samples", 16))), 1, 256);
             if (a.count("fps")) ui.turntableFps = argNumber(a, "fps", 30) >= 45.0 ? 60 : 30;
             if (a.count("motion_blur")) ui.turntableBlur = argBool(a, "motion_blur", true);
             const bool turntable = argBool(a, "turntable", false);
             const std::string folder = argString(a, "folder");
             ui.video = turntable ? argString(a, "mp4") : std::string();
             if (turntable && folder.empty() && ui.video.empty()) return {false, "still_render: a turntable needs a folder or an mp4 file"};
             return startStillRender(int(std::lround(argNumber(a, "width", 0))), int(std::lround(argNumber(a, "height", 0))), turntable, folder);
         }});
    commands_.add({"still_render_stop", "Stop the Still Render that is running; the image so far stays and can be saved.", {},
                   [this](Document&, const Args&) -> CommandResult {
                       StillRenderUi& ui = *stillRender_;
                       if (ui.state != StillRenderUi::State::Running) return {true, "No still is rendering"};
                       ui.state = StillRenderUi::State::Stopped;
                       ui.endedAt = nowSeconds();
                       ui.message = ui.turntable ? turntableStopMessage(ui.frame, ui.frames, !ui.video.empty(), ui.folder)
                                                 : "Stopped at " + std::to_string(ui.image.done()) + " of " + std::to_string(ui.run.samples) + " samples";
                       renderer_.stillRelease();
                       if (ui.encoder && ui.encoder->running()) ui.encoder->cancel(); // (a half-done video isn't kept)
                       return {true, ui.message};
                   }});
    commands_.add({"still_render_save",
                   "Write the Still Render's image (the running one, or the last finished) as a PNG or an EXR (linear light, half "
                   "floats) to `path`, or into <library>/Images.",
                   {{"format", T::String, "png (default) or exr.", false},
                    {"path", T::String, "Where to write it (default: a new file in <library>/Images).", false}},
                   [this](Document&, const Args& a) -> CommandResult {
                       const std::string format = argString(a, "format", "png");
                       if (format != "png" && format != "exr") return {false, "still_render_save: format is png or exr"};
                       std::string message;
                       const bool ok = stillRenderSave(format, argString(a, "path"), message);
                       return {ok, message};
                   }});

    auto add = [this](const char* id, const char* label, const char* icon, std::function<void()> run, std::function<bool()> enabled,
                      const char* description, const char* command) {
        Action a;
        a.id = id;
        a.label = label;
        a.icon = icon;
        a.palette = kPath;
        a.run = std::move(run);
        a.enabled = std::move(enabled);
        a.description = description;
        a.command = command;
        actions_.add(std::move(a));
    };
    auto idle = [this] { return stillRender_->state != StillRenderUi::State::Running; };
    add("render.still", "Render Still", ICON_LC_APERTURE, [this] { runCommand("still_render"); }, idle,
        "Build a still from many frames of the view: clean edges, soft shadows from the environment's light and, if you turn it "
        "on, depth of field. The window shows the image growing; Stop keeps what is there. Size and shape come from Save Render's "
        "choices above. Nothing runs until you press this.",
        "still_render");
    add("render.still_turntable", "Turntable...", ICON_LC_ORBIT,
        [this] {
            StillRenderUi& ui = *stillRender_;
            ui.askFolder = true;
            ui.askedVideo = ui.turntableVideo;
            if (ui.turntableVideo) {
                static const SDL_DialogFileFilter kVideoFilters[] = {{"MP4 video", "mp4"}};
                sf::dialogs::saveFile(onFolder, nullptr, window_, kVideoFilters, 1, "sculptforge-turntable.mp4");
            } else if (kMobile) { // (no folder picker there: a folder named for the file the save path gives, in the app's folder)
                static const SDL_DialogFileFilter kFolderFilters[] = {{"Folder", "*"}};
                sf::dialogs::saveFile(onFolder, nullptr, window_, kFolderFilters, 1, "sculptforge-turntable");
            } else {
                sf::dialogs::openFolder(onFolder, nullptr, window_, nullptr, false);
            }
        },
        idle,
        "Render a ring of stills turning once round the model, at a lower sample count each, into one MP4 video (constant frame "
        "rate) or a folder of PNG files (turntable_000.png and on), as you choose below. Every frame has the same noise and the "
        "turn is blurred a little, so playback is smooth.",
        "still_render");
    // The Turntable's choices: actions, so each one can sit on a shelf or My Panel (and click or drag works the same).
    auto choice = [this](const char* id, const char* label, std::function<void()> run, std::function<bool()> checked, const char* description) {
        Action a;
        a.id = id;
        a.label = label;
        a.palette = kPath;
        a.run = std::move(run);
        a.checked = std::move(checked);
        a.enabled = [this] { return stillRender_->state != StillRenderUi::State::Running; };
        a.description = description;
        actions_.add(std::move(a));
    };
    const char* const kSaveAs = "Save the turn as one video file at a steady frame rate (needs ffmpeg), or as a folder of PNG pictures, "
                                "turntable_000.png and on.";
    choice("render.turntable_video", "MP4 video", [this] { stillRender_->turntableVideo = true; }, [this] { return stillRender_->turntableVideo; }, kSaveAs);
    choice("render.turntable_png", "PNG frames", [this] { stillRender_->turntableVideo = false; }, [this] { return !stillRender_->turntableVideo; }, kSaveAs);
    const char* const kFpsHelp = "The video's frames per second. The same number of frames plays twice as fast at 60 fps, so pick 240 frames "
                                 "for a 4 s turn.";
    choice("render.turntable_fps30", "30 fps", [this] { stillRender_->turntableFps = 30; }, [this] { return stillRender_->turntableFps == 30; }, kFpsHelp);
    choice("render.turntable_fps60", "60 fps", [this] { stillRender_->turntableFps = 60; }, [this] { return stillRender_->turntableFps == 60; }, kFpsHelp);
    add("render.still_stop", "Stop", ICON_LC_X, [this] { runCommand("still_render_stop"); },
        [this] { return stillRender_->state == StillRenderUi::State::Running; }, "Stop the still; the image so far stays.", "still_render_stop");
    add("render.still_save_png", "Save PNG", ICON_LC_IMAGE, [this] { runCommand("still_render_save", {{"format", std::string("png")}}); },
        [this] { return stillRender_->image.done() > 0; }, "Save the still as a PNG in your library (Library > Image lists it).",
        "still_render_save");
    add("render.still_save_exr", "Save EXR", ICON_LC_DOWNLOAD, [this] { runCommand("still_render_save", {{"format", std::string("exr")}}); },
        [this] { return stillRender_->image.done() > 0; },
        "Save the still as an EXR (linear light, half floats) in your library, for compositing.", "still_render_save");
}

bool App::stillRenderBusy() const { return stillRender_ && stillRender_->state == StillRenderUi::State::Running; }

void App::shutdownStillRender() {
    if (!stillRender_) return;
    renderer_.stillRelease();
    if (stillRender_->encoder) stillRender_->encoder->cancel();
    if (stillRender_->texture) gl::DeleteTextures(1, &stillRender_->texture);
    stillRender_->texture = 0;
}

CommandResult App::startStillRender(int width, int height, bool turntable, const std::string& folder) {
    StillRenderUi& ui = *stillRender_;
    if (ui.state == StillRenderUi::State::Running) return {false, "A still is already rendering - Stop it first"};
    const AABB bounds = sceneBounds();
    if (!bounds.valid()) return {false, "There is nothing to render"};
    if (turntable && !folder.empty()) {
        std::error_code ec;
        fs::create_directories(fsPath(folder), ec);
        if (!fs::is_directory(fsPath(folder), ec)) return {false, "still_render: can't use the folder " + folder};
    }
    // The size and shape as Save Render makes them: the view's shape (or the chosen one) at twice the view's size, at most 4096.
    const CanvasRect c = canvasRect();
    const float viewAspect = c.h > 1.0f ? c.w / c.h : 1.0f;
    int size = 0;
    float ratio = 0.0f;
    saveRenderChoice(size, ratio);
    const float aspect = ratio > 0.0f ? ratio : viewAspect;
    if (width > 0 && height <= 0) height = std::max(1, int(std::lround(float(width) / aspect)));
    if (height > 0 && width <= 0) width = std::max(1, int(std::lround(float(height) * aspect)));
    if (width <= 0) {
        int longSide = size > 0 ? size : std::clamp(int(std::max(c.w, c.h) * 2.0f), 512, 4096);
        if (turntable && !ui.video.empty()) longSide = std::min(longSide, 1920); // (a video at a few thousand pixels: hours of frames, players that stutter)
        if (aspect >= 1.0f) {
            width = longSide;
            height = std::max(1, int(std::lround(float(longSide) / aspect)));
        } else {
            height = longSide;
            width = std::max(1, int(std::lround(float(longSide) * aspect)));
        }
    }
    ui.run = stillClamp(ui.settings, kMobile, 0);
    ui.run.width = std::clamp(width, 16, 8192);
    ui.run.height = std::clamp(height, 16, 8192);
    if (turntable && !ui.video.empty()) { // (the video's frames are even-sided)
        ui.run.width = std::max(16, ui.run.width & ~1);
        ui.run.height = std::max(16, ui.run.height & ~1);
    }
    if (turntable) { // (a ring of stills at a few samples each: no lens blur, which needs many frames to be smooth)
        ui.run.samples = std::min(ui.run.samples, ui.turntableSamples);
        ui.run.depthOfField = false;
    }
    const float shown = float(ui.run.width) / float(ui.run.height);
    ui.baseCamera = camera_;
    if (shown < viewAspect) ui.baseCamera.fovY = 2.0f * std::atan(std::tan(camera_.fovY * 0.5f) * viewAspect / shown); // (shows at least the view)
    ui.keepShift = std::abs(shown - viewAspect) < 0.01f * viewAspect;
    applyViewEffects();
    ui.baseRender = renderSettings_;
    ui.baseRender.resolutionScale = 1.0f;
    ui.bounds = bounds;
    ui.encoder.reset(); // (cancels a video that was left running)
    if (turntable && !ui.video.empty()) {
        if (!fsPath(ui.video).has_extension()) ui.video += ".mp4";
        ui.encoder = std::make_unique<ai::VideoEncoder>();
        ai::VideoEncoderSpec spec;
        spec.output = ui.video;
        spec.width = ui.run.width;
        spec.height = ui.run.height;
        spec.fps = ui.turntableFps;
        spec.what = "turntable video";
        spec.outputArgs = {"-c:v", "libx264", "-preset", "medium", "-crf", "16", "-pix_fmt", "yuv420p", "-r", std::to_string(ui.turntableFps),
                           "-movflags", "+faststart"};
        spec.log = [](const std::string& m) { SDL_Log("%s", m.c_str()); };
        std::string error;
        if (!ui.encoder->start(spec, error)) {
            ui.encoder.reset();
            return {false, error};
        } // (ffmpeg missing, or the file can't be written: said before any frame is drawn)
        ui.video = spec.output;
    }
    ui.turntable = turntable;
    ui.frames = turntable ? ui.turntableFrames : 1;
    ui.frame = 0;
    ui.folder = folder;
    ui.imageBegun = false;
    ui.restarts = 0;
    ui.state = StillRenderUi::State::Running;
    ui.startedAt = nowSeconds();
    ui.previewAt = 0.0; // (the first frame shows at once)
    ui.message.clear();
    ui.kept.clear();
    ui.pixels.clear();
    ui.open = true;
    syncScene();
    ui.sceneKey = sceneKeyOf(doc_);
    wakeMainLoop();
    return {true, std::string("Still Render started: ") + std::to_string(ui.run.width) + " x " + std::to_string(ui.run.height) + ", " +
                      std::to_string(ui.run.samples) + " samples" + (turntable ? " a frame, " + std::to_string(ui.frames) + " frames" +
                                                                                   (ui.video.empty() ? std::string() : ", video at " + std::to_string(ui.turntableFps) + " fps")
                                                                               : "")};
}

void App::pollStillRender() {
    if (!stillRender_) return;
    StillRenderUi& ui = *stillRender_;
    if (ui.askFolder) { // the Turntable button's folder arrived (or was never chosen: the dialog closes without a call)
        std::string folder;
        {
            std::lock_guard lock(g_folderMutex);
            folder.swap(g_folder);
        }
        if (!folder.empty()) {
            ui.askFolder = false;
            if (ui.askedVideo) {
                runCommand("still_render", {{"turntable", true}, {"mp4", folder}});
            } else {
                if (kMobile) folder = utf8(fsPath(folder).replace_extension()); // (the save path's name, as a folder)
                runCommand("still_render", {{"turntable", true}, {"folder", folder}});
            }
        }
    }
    if (ui.state != StillRenderUi::State::Running) return;
    // The scene changed under the picture (a stroke, an undo, a Part shown): start the image again.
    const uint64_t key = sceneKeyOf(doc_);
    if (key != ui.sceneKey) {
        ui.sceneKey = key;
        ui.imageBegun = false;
        ++ui.restarts;
        syncScene();
    }
    constexpr GLenum kFramebufferBinding = 0x8CA6, kViewport = 0x0BA2;
    GLint fbo = 0, viewport[4] = {};
    gl::GetIntegerv(kFramebufferBinding, &fbo);
    gl::GetIntegerv(kViewport, viewport);
    const double sliceStart = nowSeconds();
    std::string err;
    bool failed = false, finishedImage = false;
    do {
        if (!ui.imageBegun) {
            Camera cam = ui.baseCamera;
            if (ui.turntable) cam.yaw += turntableYaw(ui.frame, ui.frames);
            StillSettings s = ui.run;
            if (ui.turntable) s.samples = std::min(s.samples, ui.turntableSamples);
            if (!ui.image.begin(cam, ui.baseRender, s, ui.bounds, ui.keepShift, kMobile, err)) {
                failed = true;
                break;
            }
            if (ui.turntable && ui.turntableBlur) ui.image.setTurntableBlur(ui.frames);
            ui.imageBegun = true;
        }
        if (!ui.image.pass(renderer_, err)) {
            failed = true;
            break;
        }
        if (ui.image.finished()) {
            finishedImage = true;
            break;
        }
    } while (nowSeconds() - sliceStart < kSliceSeconds);
    gl::BindFramebuffer(GL_FRAMEBUFFER, GLuint(fbo));
    gl::Viewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    if (failed) {
        ui.state = StillRenderUi::State::Failed;
        ui.endedAt = nowSeconds();
        ui.message = "Still Render failed: " + err;
        if (ui.encoder) ui.encoder->cancel();
        renderer_.stillRelease();
        status_ = ui.message;
        return;
    }
    // The running image, a few times a second (resolving and uploading a big picture costs as much as a frame).
    const double now = nowSeconds();
    if (finishedImage || now - ui.previewAt > std::max(0.25, 6.0 * ui.previewCost)) {
        ui.image.image(ui.pixels);
        uploadPreview(ui);
        ui.previewAt = nowSeconds();
        ui.previewCost = ui.previewAt - now;
    }
    if (!finishedImage) {
        wakeMainLoop();
        return;
    }
    if (ui.turntable) {
        auto stop = [&](const std::string& why) {
            if (ui.encoder) ui.encoder->cancel();
            ui.state = StillRenderUi::State::Failed;
            ui.endedAt = nowSeconds();
            ui.message = why;
            renderer_.stillRelease();
            status_ = ui.message;
        };
        if (!ui.folder.empty()) {
            Image img;
            img.width = ui.run.width;
            img.height = ui.run.height;
            img.rgba = ui.pixels;
            char name[48];
            std::snprintf(name, sizeof name, "turntable_%03d.png", ui.frame);
            const std::string path = utf8(fsPath(ui.folder) / name);
            if (!img.savePng(path, err)) {
                stop("Turntable stopped: " + err);
                return;
            }
            ui.kept = path;
        }
        if (!ui.video.empty() && !ui.encoder->write(ui.pixels.data(), ui.pixels.size())) {
            ui.encoder->finish(err); // (ffmpeg stopped: the one message that names why)
            stop("Turntable stopped: " + err);
            return;
        }
        if (++ui.frame < ui.frames) {
            ui.imageBegun = false;
            wakeMainLoop();
            return;
        }
        std::string where = ui.folder;
        if (!ui.video.empty()) {
            if (!ui.encoder->finish(err)) {
                stop("Turntable video failed: " + err);
                return;
            }
            ui.kept = ui.video;
            where = ui.video;
            ui.encoder.reset();
        }
        ui.message = "Turntable: " + std::to_string(ui.frames) + " frames in " + where;
        ui.lastFrameSeconds = (nowSeconds() - ui.startedAt) / double(std::max(ui.frames, 1));
        ui.lastFrameSamples = std::max(ui.run.samples, 1);
    } else {
        ui.message = "Done: " + std::to_string(ui.image.done()) + " samples in " + std::to_string(int(nowSeconds() - ui.startedAt)) + " s";
    }
    ui.state = StillRenderUi::State::Done;
    ui.endedAt = nowSeconds();
    renderer_.stillRelease(); // (the shadow maps are the big part: K x size x size x 4 bytes)
    status_ = ui.message;
}

bool App::stillRenderSave(const std::string& format, const std::string& pathIn, std::string& message) {
    StillRenderUi& ui = *stillRender_;
    if (ui.image.done() <= 0 || ui.turntable) {
        message = ui.turntable ? "A turntable saves its frames as it goes" : "There is no still yet: Render Still first";
        return false;
    }
    const bool exr = format == "exr";
    std::string path = pathIn;
    std::error_code ec;
    if (path.empty()) {
        if (library_.user.empty()) {
            message = "Save needs a library folder (Preferences > Library)";
            return false;
        }
        const std::string folder = library_.user + "/Images";
        fs::create_directories(fsPath(folder), ec);
        const std::time_t t = std::time(nullptr);
        std::tm tm{};
#if defined(_WIN32)
        localtime_s(&tm, &t);
#else
        localtime_r(&t, &tm);
#endif
        char buf[64];
        std::strftime(buf, sizeof buf, "Still %Y-%m-%d %H-%M-%S", &tm);
        path = folder + "/" + buf + (exr ? ".exr" : ".png");
        for (int serial = 1; fs::exists(fsPath(path), ec); ++serial)
            path = folder + "/" + buf + " (" + std::to_string(serial) + ")" + (exr ? ".exr" : ".png");
    }
    std::string err;
    const Accumulator& acc = ui.image.accumulator();
    bool ok;
    if (exr) {
        std::vector<float> linear;
        acc.resolveFloat(linear);
        ok = saveStillExr(path, acc.width(), acc.height(), linear, err);
    } else {
        Image img;
        img.width = acc.width();
        img.height = acc.height();
        acc.resolve8(img.rgba);
        ok = img.savePng(path, err);
    }
    if (!ok) {
        message = "Save failed: " + err;
        return false;
    }
    ui.kept = path;
    libraryScanner_.invalidate();
    message = "Saved " + utf8(fsPath(path).filename()) + " (" + std::to_string(acc.width()) + " x " + std::to_string(acc.height()) + ", " +
              std::to_string(acc.count()) + " samples)";
    return true;
}

double App::stillRenderTestValue(const std::string& name) {
    const double none = std::numeric_limits<double>::quiet_NaN();
    if (!stillRender_ || name.rfind("still_", 0) != 0) return none;
    StillRenderUi& ui = *stillRender_;
    if (name == "still_state") return double(int(ui.state));
    if (name == "still_done") return double(ui.image.done());
    if (name == "still_total") return double(ui.run.samples);
    if (name == "still_window") return ui.open ? 1.0 : 0.0;
    if (name == "still_width") return double(ui.run.width);
    if (name == "still_height") return double(ui.run.height);
    if (name == "still_frame") return double(ui.frame);
    if (name == "still_frames") return double(ui.frames);
    if (name == "still_restarts") return double(ui.restarts);
    if (name == "still_environment") return ui.image.environmentLit() ? 1.0 : 0.0;
    return none;
}

// The Turntable button's choices: how long, how it is saved, how smooth it plays.
void App::drawTurntableOptions(bool running) {
    StillRenderUi& ui = *stillRender_;
    tray::GroupLabel(*this, "Turntable");
    ImGui::BeginDisabled(running);
    char shown[112];
    std::snprintf(shown, sizeof shown, tr("%d frames: %.0f s at 30 fps, %.0f s at 60 fps"), ui.turntableFrames, ui.turntableFrames / 30.0,
                  ui.turntableFrames / 60.0);
    ImGui::TextUnformatted(tr("Length"));
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::BeginCombo("##turntable_length", shown)) {
        for (const int frames : {60, 120, 240}) {
            char item[112];
            std::snprintf(item, sizeof item, tr("%d frames: %.0f s at 30 fps, %.0f s at 60 fps"), frames, frames / 30.0, frames / 60.0);
            if (ImGui::Selectable(item, ui.turntableFrames == frames)) ui.turntableFrames = frames;
        }
        ImGui::EndCombo();
    }
    ui::HelpText("Length", nullptr,
                 "How many frames the turn is cut into. More frames turn in smaller steps and play smoother, and take longer to "
                 "render: 120 (3 degrees a frame) is a good spin, 240 the smoothest. The loop closes exactly: the last frame is "
                 "one step before the first.",
                 kPath);
    ui::Segmented(*this, {"render.turntable_video", "render.turntable_png"}, -1.0f);
    if (ui.turntableVideo) ui::Segmented(*this, {"render.turntable_fps30", "render.turntable_fps60"}, -1.0f);
    ImGui::Checkbox(tr("Motion blur##turntable"), &ui.turntableBlur);
    ui::HelpText("Motion blur", nullptr,
                 "Each frame is drawn from a few angles within a short turn and added up, so the spin blurs the way a camera's "
                 "does and plays smoother. Off: each frame is sharp.",
                 kPath);
    int samples = ui.turntableSamples;
    if (tray::SliderInt("##turntable_samples", &samples, 4, kMobile ? kStillMaxSamplesMobile : 128, tr("Turntable samples %d")))
        ui.turntableSamples = std::clamp(samples, 1, kStillMaxSamples);
    ui::HelpText("Turntable samples", nullptr,
                 "Frames added up per picture of the turn (never above Samples). More is cleaner and takes longer; every picture "
                 "gets the same noise pattern, so it doesn't crawl from one frame to the next.",
                 kPath);
    ImGui::EndDisabled();
    if (ui.lastFrameSeconds > 0.0) { // (120 or 240 frames is minutes: said before it starts, from how long the last turntable took)
        const int samplesNow = std::max(1, std::min(ui.settings.samples, ui.turntableSamples));
        const int secs = int(std::lround(ui.lastFrameSeconds * double(ui.turntableFrames) * double(samplesNow) / double(ui.lastFrameSamples)));
        ImGui::TextDisabled(tr("Estimated: about %d:%02d, from the last turntable (a larger size takes longer)"), secs / 60, secs % 60);
    }
}

// The Still Render section of the Material palette, under Save Render.
void App::drawStillRenderSection() {
    if (!stillRender_) return;
    StillRenderUi& ui = *stillRender_;
    StillSettings& s = ui.settings;
    const bool running = ui.state == StillRenderUi::State::Running;
    const float avail = ImGui::GetContentRegionAvail().x, gap = ImGui::GetStyle().ItemSpacing.x;
    tray::GroupLabel(*this, "Still Render");
    ImGui::BeginDisabled(running);
    int samples = s.samples;
    if (tray::SliderInt("##still_samples", &samples, 4, kMobile ? kStillMaxSamplesMobile : 512, tr("Samples %d")))
        s.samples = std::clamp(samples, 1, kStillMaxSamples);
    ui::HelpText("Samples", nullptr,
                 "How many frames are added up. More is cleaner (smoother shadows, cleaner edges) and takes longer: 16 is a quick "
                 "look, 64 a good still, 256 for the final. Stop keeps what is there.",
                 kPath);
    int lights = s.lights;
    if (tray::SliderInt("##still_lights", &lights, 1, kMobile ? kStillMaxLightsMobile : 8, tr("Lights per frame %d")))
        s.lights = std::clamp(lights, 1, kStillMaxLights);
    ui::HelpText("Lights per frame", nullptr,
                 "How many directions of the environment's light cast shadows in each frame. More directions give smoother soft "
                 "shadows sooner, at a cost per frame.",
                 kPath);
    ui::SliderInside("##still_shadows", &s.shadowStrength, 0.0f, 1.0f, tr("Shadows %.2f"));
    ui::HelpText("Shadows", nullptr, "How dark the cast shadows get: 0 none, 1 as the light says.", kPath);
    ImGui::Checkbox(tr("Match view brightness##still"), &s.matchBrightness);
    ui::HelpText("Match view brightness", nullptr,
                 "Shadows take light away, so a still is darker than the view. On: it is lifted so the picture averages what the "
                 "view shows. Off: exactly as the shadows leave it.",
                 kPath);
    ImGui::Checkbox(tr("Depth of field##still"), &s.depthOfField);
    ui::HelpText("Depth of field", nullptr,
                 "Blur what is nearer or farther than the focus, like a camera lens. The model's centre is sharp.", kPath);
    if (s.depthOfField) {
        ui::SliderInside("##still_aperture", &s.aperture, 0.0f, 1.0f, tr("Aperture %.2f"));
        ui::HelpText("Aperture", nullptr, "The lens size: larger blurs more.", kPath);
        ui::SliderInside("##still_focus", &s.focus, -1.0f, 1.0f, tr("Focus %.2f"));
        ui::HelpText("Focus", nullptr, "Where the sharp plane sits, from the near side of the model (-1) to the far side (1).", kPath);
    }
    ImGui::EndDisabled();
    ImGui::TextDisabled("%s", tr("Size and shape: Save Render's"));
    drawTurntableOptions(running);
    if (running) {
        ui::ActionButton(*this, "render.still_stop", ImVec2(-1, 0), ui::Look::IconLabel);
    } else {
        ui::ActionButton(*this, "render.still", ImVec2((avail - gap) * 0.5f, 0), ui::Look::IconLabel);
        ImGui::SameLine();
        ui::ActionButton(*this, "render.still_turntable", ImVec2(-1, 0), ui::Look::IconLabel);
    }
    if (!ui.message.empty() && !ui.open) ImGui::TextDisabled("%s", ui.message.c_str());
    if (ui.state != StillRenderUi::State::Idle && !ui.open && ImGui::Button(tr("Show Still##still"), ImVec2(-1, 0))) ui.open = true;
}

// The window: the running image, the progress, Stop / Save.
void App::drawStillRenderOverlay() {
    if (!stillRender_ || !stillRender_->open) return;
    StillRenderUi& ui = *stillRender_;
    const float s = uiScale_;
    const CanvasRect c = canvasRect();
    ImGui::SetNextWindowSize(ImVec2(520.0f * s, 0.0f), ImGuiCond_Appearing);
    ImGui::SetNextWindowPos(ImVec2(c.x + c.w * 0.5f, c.y + 60.0f * s), ImGuiCond_Appearing, ImVec2(0.5f, 0.0f));
    if (!ImGui::Begin(tr("Still Render##still_window"), &ui.open, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::End();
        return;
    }
    const bool running = ui.state == StillRenderUi::State::Running;
    const float avail = ImGui::GetContentRegionAvail().x, gap = ImGui::GetStyle().ItemSpacing.x;
    if (ui.texture && ui.texW > 0 && ui.texH > 0) {
        const float maxH = 420.0f * s;
        float w = avail, h = w * float(ui.texH) / float(ui.texW);
        if (h > maxH) {
            h = maxH;
            w = h * float(ui.texW) / float(ui.texH);
        }
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (avail - w) * 0.5f);
        ImGui::Image(ImTextureID(uintptr_t(ui.texture)), ImVec2(w, h));
    } else {
        ImGui::TextDisabled("%s", tr("The first frame is on its way..."));
    }
    const int done = ui.image.done(), total = std::max(ui.run.samples, 1);
    char label[96];
    if (ui.turntable) std::snprintf(label, sizeof label, tr("Frame %d of %d, sample %d of %d"), std::min(ui.frame + 1, ui.frames), ui.frames, done, total);
    else std::snprintf(label, sizeof label, tr("%d of %d samples"), done, total);
    const float overall = ui.turntable ? (float(ui.frame) + float(done) / float(total)) / float(ui.frames) : float(done) / float(total);
    ImGui::ProgressBar(std::clamp(ui.state == StillRenderUi::State::Done ? 1.0f : overall, 0.0f, 1.0f), ImVec2(-1, 0), label);
    const int secs = int(ui.elapsed());
    ImGui::TextDisabled("%d:%02d", secs / 60, secs % 60);
    if (running && ui.turntable && overall > 0.02f) { // (a turntable's time left, from how far it has got)
        const int left = int(std::lround(ui.elapsed() * (1.0 / double(overall) - 1.0)));
        ImGui::SameLine();
        ImGui::TextDisabled(tr("about %d:%02d left"), left / 60, left % 60);
    }
    if (ui.restarts > 0) {
        ImGui::SameLine();
        ImGui::TextDisabled("%s", tr("(restarted: the scene changed)"));
    }
    if (!ui.message.empty()) {
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + avail);
        if (ui.state == StillRenderUi::State::Failed) ImGui::TextColored(ImVec4(1.0f, 0.55f, 0.4f, 1.0f), "%s", ui.message.c_str());
        else ImGui::TextDisabled("%s", ui.message.c_str());
        ImGui::PopTextWrapPos();
    }
    if (running) {
        ui::ActionButton(*this, "render.still_stop", ImVec2(-1, 0), ui::Look::IconLabel);
    } else if (!ui.turntable) {
        ui::ActionButton(*this, "render.still_save_png", ImVec2((avail - gap) * 0.5f, 0), ui::Look::IconLabel);
        ImGui::SameLine();
        ui::ActionButton(*this, "render.still_save_exr", ImVec2(-1, 0), ui::Look::IconLabel);
    }
    ImGui::End();
}

} // namespace sf
