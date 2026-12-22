// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Eevee in the render bridge: a hero still or a turntable (four looks: studio, rim, outdoor, studio_clay) through the artist's own
// Blender, run headless as a child process (ai/RenderBridge.h's machinery; docs/design/render-bridge.md, addendum
// 2026-12-10). Opt-in: nothing runs until a Blender is chosen and confirmed (its SHA-256 is kept; a changed file asks
// again, and the check is repeated right before every start). The app writes a job folder (scene.usda, the normal USD
// export; job.json, plain data; render.py, OUR script from src/ai/blender/sf_render.py, never user-editable) and runs
//   blender -b --factory-startup --disable-autoexec -noaudio --python-exit-code 2 --python <job>/render.py -- <job>
// with a cleaned environment (no PYTHON* / BLENDER_*). We read back only still.png / frame_NNNN.png from the job
// folder, opened without following links. No .blend file is opened or written, no persistent process, socket or pipe.
#pragma once

#include "ai/Process.h"
#include "ai/EeveeLighting.h"
#include "ai/RenderBridge.h"

#include <atomic>
#include <future>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace sf::renderbridge::blender {

constexpr int kMinMajor = 3, kMinMinor = 6; // the oldest Blender we run (its USD importer and Eevee)
constexpr int kMaxFrames = 120, kMaxSide = 4096;

struct Version {
    int major = 0, minor = 0, patch = 0;
    bool valid() const { return major > 0; }
    bool supported() const { return major > kMinMajor || (major == kMinMajor && minor >= kMinMinor); }
    std::string str() const;
};
// "Blender 4.2.1 LTS ..." (the first line of `blender --version`).
Version parseVersion(const std::string& text);

// Where Blender is usually installed, newest version first. Suggestions only (nothing is run to find them).
struct Dirs {
    std::string home;            // ~ : ~/blender*/blender, ~/Applications
    std::string opt = "/opt";    // /opt/blender*/blender
    std::string applications = "/Applications"; // macOS: Blender*.app/Contents/MacOS/Blender
    std::string programFiles, programFilesX86, localAppData; // Windows: Blender Foundation\Blender X.Y\blender.exe, Steam
};
std::vector<std::string> candidatePaths(const Dirs& dirs);
// The first existing candidate or `blender` on PATH; "" when there is none.
std::string foundBlender();
// A macOS application bundle becomes the program inside it; anything else is returned as it is.
std::string resolveProgram(const std::string& chosen);

enum class Look { Studio, Rim, Outdoor, StudioClay };
enum class Mode { Still, Turntable };
const char* lookId(Look look);                       // "studio" | "rim" | "outdoor" | "studio_clay"
bool parseLook(const std::string& id, Look& look);
const char* lookLabel(Look look);                    // "Studio" | "Rim" | "Outdoor"

struct Request {
    Look look = Look::Studio;
    EeveeLighting lighting = presetLighting(Look::Studio); // what lights the render (the look is where it started)
    Mode mode = Mode::Still;
    int frames = 36;                  // turntable frames (clamped 2..120)
    int width = 1280, height = 720;   // clamped 16..4096
    View view;                        // the viewport's camera (scene units, Y up)
    glm::vec3 boxMin{-1.0f}, boxMax{1.0f}; // the visible Parts' bounding box (the importer's up-axis is found from it)
};

// --- Pieces (pure; tests/test_render_blender.cpp) ---

// job.json: data only (sf_render.py checks every field). An "hdri" world loads its environment's light (environmentRadiance).
std::string jobJson(const Request& r);
// Blender's arguments for a job folder: exactly the command line in the header.
std::vector<std::string> blenderArgs(const std::string& jobFolder);
// ENV for Blender: cleanEnvironment() (no SF_*, no secrets), without PYTHON* and BLENDER_*, and TMPDIR / TMP / TEMP set to
// <job>/tmp (anything Blender drops there goes with the job folder).
std::vector<std::string> blenderEnvironment(const std::vector<std::string>& env, const std::string& jobFolder);
// The sentence for a failed run: from the exit code (sf_render.py's table, or a crash) and the last lines of render.log.
std::string failureMessage(int exitCode, const std::string& logTail, const Version& version);
// "still.png" or "frame_NNNN.png" (4 digits, 1-9999): the only names read back.
bool validOutputName(const std::string& name);
// sf_render.py as it is written into each job folder.
std::string scriptText();

// --- Reading back ---

// The file's bytes, opened without following a link (O_NOFOLLOW; Windows: reparse points refused) and checked on the open
// handle to be a regular file of at most `maxBytes`: nothing between a check and the open for Blender to swap.
bool readJobFile(const std::string& path, std::string& bytes, std::string& error, size_t maxBytes = size_t(512) << 20);
// A PNG from a job folder: readJobFile, then the 16384 px cap and decode. `maxSide` > 0 shrinks the result to it.
bool decodeJobImage(const std::string& bytes, Image& out, std::string& error, int maxSide = 0);

// --- Blender itself ---

struct Info {
    bool ok = false;
    std::string error;
    Version version;
};
// `blender --version` (20 s limit) on a worker's behalf. Refuses when the file's fingerprint is not `expectedSha` (so a
// changed file is never run), when it is missing, or when it is older than 3.6.
Info probe(const std::string& blender, const std::string& expectedSha, const std::vector<std::string>& env);

// --- A render ---

class Job {
public:
    ~Job();
    // Writes the job folder from copies of `meshes` on a worker (scene.usda, job.json, render.py), checks the fingerprint
    // again, and starts Blender there; returns at once. False + `error` when it can't (nothing is left running): policy
    // off, no meshes, bad size, Blender not the confirmed file. `trustedSha` is the fingerprint the user confirmed.
    bool start(const std::string& blender, const std::string& trustedSha, const Info& info, const Request& r,
               const std::vector<MeshObjectRef>& meshes, const std::string& name, const std::vector<std::string>& env,
               std::string& error);
    // Once a frame while running: counts the frames written so far, enforces the time limit and the stall limit,
    // collects the result at the end.
    State poll();
    void cancel();
    State state() const { return state_; }
    double elapsedSeconds() const;
    Mode mode() const { return mode_; }
    int framesExpected() const { return frames_; }
    int framesDone() const { return framesDone_; }
    const std::string& still() const { return still_; }                // the still, once Done (a Still job)
    const std::vector<std::string>& frames() const { return paths_; }   // the turntable frames in order, once Done
    const std::string& error() const { return error_; }
    const std::string& folder() const { return folder_; }
    double timeLimitSeconds = 15.0 * 60.0; // set by start(): 15 min for a still, 45 min for a turntable
    double stallSeconds = 5.0 * 60.0;      // a turntable that writes no new frame for this long is stopped

private:
    int countFrames() const;
    std::unique_ptr<ai::ChildProcess> child_;
    std::future<std::string> prepare_;
    State state_ = State::Idle;
    Mode mode_ = Mode::Still;
    int frames_ = 1, framesDone_ = 0;
    std::chrono::steady_clock::time_point started_{}, ended_{}, progressAt_{}, countedAt_{};
    std::string folder_, still_, log_, error_;
    std::vector<std::string> paths_;
    Version version_;
};

// A finished turntable, kept and previewed one frame at a time on a worker: each frame is read (safely), written to the
// Renders folder as <dir>/<name>_NNNN/frame_NNNN.png, and a small copy is kept for playback in the window. The full frames
// are never all in memory (120 frames at 4096 px would be about 8 GB): the previews are at most 1024 px on the long side
// and together at most ~64 MB (fewer pixels each when there are many frames).
class FrameStrip {
public:
    ~FrameStrip();
    void start(std::vector<std::string> frames, std::string dir, std::string name);
    bool running() const { return running_.load(); }
    int ready() const;                          // previews made so far
    int total() const;                          // frames being kept
    std::shared_ptr<const Image> frame(int i) const; // null until made
    const std::string& folder() const { return folder_; } // where the frames were kept (valid once started)
    std::string error() const;                  // "" unless a frame could not be read or written
    void cancel() { cancel_.store(true); }

private:
    mutable std::mutex mutex_;
    std::vector<std::shared_ptr<const Image>> previews_;
    std::string error_, folder_;
    std::atomic<bool> running_{false}, cancel_{false};
    std::future<void> worker_;
};

// render_bridge's Eevee path for sculptforge-cli (ai/RenderBridge.h registers the command and calls this when backend=eevee):
// renders in the foreground, from framedView of the visible Parts. `overrideBlender` is --blender PATH (typed by a person
// or a pipeline script for that run); "" = the Blender confirmed in the app. Never takes a path from a command argument.
struct CliRun {
    Settings settings;
    std::string overrideBlender;
};
CommandResult renderForCli(Document& doc, const Args& a, const CliRun& run);

} // namespace sf::renderbridge::blender
