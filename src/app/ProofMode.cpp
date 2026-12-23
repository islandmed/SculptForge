// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Proof mode (Help > Benchmark, sculptforge --benchmark; docs/benchmark.md).
//
// For each mesh size it builds a sphere with subdivision levels the way a sculptor gets one, then, in the
// app's own interactive loop, plays a scripted pen stroke into the same handlers mouse and pen events call
// (App::onMouseDown / onMouseMove / onMouseUp: the dab queue, the time budget, the renderer, all as when you
// sculpt), at 240 pointer samples a second, with a normal and a large brush, and turns the view. Every frame it
// records the frame time and how far the stroke on screen trails the pointer: in pixels along the path, and
// in milliseconds from the pointer sample the newest drawn dab belongs to until the frame showing it is handed
// to the display (SwapWindow; the display's own scan-out and the compositor come on top). A HUD shows the
// numbers live; the frames go, HUD included, to an MP4 (read back through pixel buffers, encoded by ffmpeg on
// its own thread: BenchVideo.h), and a JSON result with the hardware and version is written at the end.
#include "core/TraceSpans.h"
#include "app/ProofMode.h"
#include "core/BuildStamp.h"
#include "app/NativeDialog.h"

#include "core/Precision.h"

#include "core/BenchLag.h"
#include "core/FocusDetail.h"
#include "core/Micro.h"

#include "app/App.h"
#include "app/BenchVideo.h"
#include "app/Theme.h"

#include "core/Benchmark.h"
#include "core/BrushAlpha.h"
#include "core/HardwareProfile.h"
#include "core/HardwareTier.h"
#include "core/ThreadPool.h"
#include "core/TierConfig.h"
#include "core/MemoryGuard.h"
#include "core/Primitives.h"
#include "core/Project.h"
#include "core/Timeline.h"

#include "render/GL.h"
#include "render/MicroFocus.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <thread>

#if defined(_WIN32)
#include <windows.h>
#elif defined(__APPLE__)
#include <sys/sysctl.h>
#include <sys/utsname.h>
#include <mach/mach.h>
#else
#include <sched.h>
#include <sys/utsname.h>
#include <unistd.h>
#endif

namespace sf {

// ---------------------------------------------------------------------------------------------------------------
// Sizes and hardware

std::vector<ProofMeshSize>& proofExtraSizes() {
    static std::vector<ProofMeshSize> extra;
    return extra;
}

std::vector<ProofMeshSize> proofDefaultSizes(size_t available) {
    std::vector<ProofMeshSize> sizes{{5, "5M", nullptr, 150}, {20, "20M", nullptr, 150}, {33, "33M", nullptr, 150}};
    auto fits = [&](const ProofMeshSize& s) {
        return available > 0 && s.millions * 1e6 * s.bytesPerTriangle * 1.25 < double(available);
    };
    if (ProofMeshSize bigSize{100, "100M", nullptr, 150}; fits(bigSize)) sizes.push_back(bigSize);
    for (const ProofMeshSize& s : proofExtraSizes())
        if (fits(s)) sizes.push_back(s);
    return sizes;
}

std::vector<ProofMeshSize> proofStandardScene(const std::string& name) {
    // ~150 bytes a triangle like the spheres; the head is built the same way (a cube's quads, divided).
    const ProofMeshSize s15{15, "15M", [](size_t t) { return makeBenchHead(t); }, 150};
    const ProofMeshSize s33{33, "33M", [](size_t t) { return makeBenchHead(t); }, 150};
    const ProofMeshSize s100{100, "100M", [](size_t t) { return makeBenchHead(t); }, 150}; // (104M: the same head, one level up)
    if (name == "standard-15m") return {s15};
    if (name == "standard-33m") return {s33};
    if (name == "standard-100m") return {s100};
    if (name == "standard") return {s15, s33};
    if (name == "standard-1b") { // Focus Detail (prototype): ~1.02 billion micro triangles from a detail file
        const ProofMeshSize s1b{1019, "1B Focus Detail", [](size_t) {
                                    Mesh m;
                                    std::string err;
                                    const std::string path = focusStandard1bPath(err);
                                    if (path.empty() || !FocusDetail::open(path, m, err)) { // (main checked the asset first)
                                        std::fprintf(stderr, "standard-1b: %s\n", err.c_str());
                                        return makeBenchHead(size_t(1) << 20);
                                    }
                                    return m;
                                }, 2}; // (heights 1 GB + per-tile GPU levels, render/MicroFocus.h: ~2 bytes a micro triangle)
        return {s1b};
    }
    if (name.rfind("file:", 0) == 0) { // --benchmark-file: a project from disk (a scan, a real sculpt), the scoreboard's strokes
        const std::string path = name.substr(5);
        std::error_code ec;
        const double bytes = double(std::filesystem::file_size(std::filesystem::path(std::u8string(path.begin(), path.end())), ec));
        const ProofMeshSize s{ec ? 1.0 : bytes / 20e6, std::filesystem::path(path).stem().string(), [path](size_t) {
                                  std::string err;
                                  Document d;
                                  if (!loadProject(path, d, err)) {
                                      std::fprintf(stderr, "benchmark file %s: %s\n", path.c_str(), err.c_str());
                                      return makeBenchHead(size_t(1) << 20);
                                  }
                                  return std::move(d.mesh);
                              }, 150}; // (the file's size in 20-byte triangles, at the spheres' 150 bytes each: the memory check)
        return {s};
    }
    if (const int millions = coreSceneMillions(name)) { // research (docs/design/core-200m.md): micro triangles in memory, opened from a project
        const ProofMeshSize s{double(millions), std::to_string(millions) + "M micro", [millions](size_t) {
                                  std::string err;
                                  const std::string path = core200mScenePath(err, {}, millions); // (main wrote it first)
                                  Document d;
                                  if (path.empty() || !loadProject(path, d, err)) {
                                      std::fprintf(stderr, "core-%dm: %s\n", millions, err.c_str());
                                      return makeBenchHead(size_t(1) << 20);
                                  }
                                  return std::move(d.mesh);
                              }, kCoreBytesPerMicroTriangle};
        return {s};
    }
    return {};
}

std::vector<ProofMeshSize> proofPackScenes(std::shared_ptr<const BenchPack> pack) {
    std::vector<ProofMeshSize> out;
    for (const BenchPackScene& scene : pack->scenes) {
        ProofMeshSize s;
        s.millions = scene.triangles / 1e6;
        s.label = scene.id;
        s.tier = scene.tier;
        s.bytesPerTriangle = 150; // like the heads: mesh, BVH, levels, GPU buffers, history
        s.tryBuild = [pack, scene](Mesh& m, std::string& error) { return buildBenchPackScene(*pack, scene, m, error); };
        out.push_back(std::move(s));
    }
    return out;
}

namespace {

std::string trim(std::string s) {
    while (!s.empty() && (s.back() == '\n' || s.back() == ' ' || s.back() == '\0' || s.back() == '\r')) s.pop_back();
    size_t i = 0;
    while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) ++i;
    return s.substr(i);
}

std::string cpuModel() {
#if defined(_WIN32)
    char buf[256] = {};
    DWORD size = sizeof buf;
    if (RegGetValueA(HKEY_LOCAL_MACHINE, "HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", "ProcessorNameString",
                     RRF_RT_REG_SZ, nullptr, buf, &size) == ERROR_SUCCESS)
        return trim(buf);
    return "unknown";
#elif defined(__APPLE__)
    char buf[256] = {};
    size_t len = sizeof buf;
    if (sysctlbyname("machdep.cpu.brand_string", buf, &len, nullptr, 0) == 0) return trim(buf);
    return "unknown";
#else
    std::ifstream f("/proc/cpuinfo");
    for (std::string line; std::getline(f, line);) {
        if (line.rfind("model name", 0) == 0 || line.rfind("Hardware", 0) == 0) {
            const size_t colon = line.find(':');
            if (colon != std::string::npos) return trim(line.substr(colon + 1));
        }
    }
    // ARM boards (Apple silicon under Asahi, Raspberry Pi...): the device tree names the machine.
    std::ifstream dt("/proc/device-tree/model");
    std::string model((std::istreambuf_iterator<char>(dt)), std::istreambuf_iterator<char>());
    return model.empty() ? "unknown" : trim(model);
#endif
}

std::string osName() {
#if defined(_WIN32)
    return "Windows";
#else
    utsname u{};
    if (uname(&u) != 0) return "unknown";
    std::string s = std::string(u.sysname) + " " + u.release + " " + u.machine;
#if !defined(__APPLE__)
    std::ifstream f("/etc/os-release");
    for (std::string line; std::getline(f, line);)
        if (line.rfind("PRETTY_NAME=", 0) == 0) {
            std::string v = line.substr(12);
            v.erase(std::remove(v.begin(), v.end(), '"'), v.end());
            s = v + " (" + s + ")";
        }
#endif
    return s;
#endif
}

} // namespace

Json describeHardware() {
    Json h = Json::object();
    h.set("cpu", cpuModel());
    h.set("logical_cores", int(std::thread::hardware_concurrency()));
    h.set("ram_gb", std::round(double(totalMemoryBytes()) / double(1u << 30) * 10.0) / 10.0);
    h.set("os", osName());
    return h;
}

// ---------------------------------------------------------------------------------------------------------------
// The run

namespace {

using Clock = std::chrono::steady_clock;
double nowSeconds() { return std::chrono::duration<double>(Clock::now().time_since_epoch()).count(); }

constexpr double kPointerHz = 240.0;

struct Percentiles {
    double p50 = 0, p95 = 0, p99 = 0, max = 0, mean = 0;
};
Percentiles percentiles(std::vector<double> v) {
    Percentiles p;
    if (v.empty()) return p;
    std::sort(v.begin(), v.end());
    auto at = [&](double q) { return v[std::min(v.size() - 1, size_t(q * double(v.size())))]; };
    p.p50 = at(0.5), p.p95 = at(0.95), p.p99 = at(0.99), p.max = v.back();
    for (double x : v) p.mean += x;
    p.mean /= double(v.size());
    return p;
}
// The longest the app went without showing a frame in a phase: its slowest frame, or lifting the pen.
double worstStallMs(const std::vector<double>& frameMs, double releaseMs) {
    double w = releaseMs;
    for (double f : frameMs) w = std::max(w, f);
    return w;
}
Json percentilesJson(const Percentiles& p) {
    Json j = Json::object();
    auto r = [](double x) { return std::round(x * 100.0) / 100.0; };
    j.set("p50", r(p.p50));
    j.set("p95", r(p.p95));
    j.set("p99", r(p.p99));
    j.set("max", r(p.max));
    j.set("mean", r(p.mean));
    return j;
}

struct PhaseSpec {
    const char* name;
    float radiusPx; // 0 = an orbit, no stroke
    double seconds;
    BrushType brush = BrushType::Standard;
    float strength = 0.35f;
    float pathScale = 1.0f; // the figure eight's size (Move drags the surface along: a smaller one)
    // > 0: a CLOSE-UP (radiusPx 0, no stroke): the camera this fraction of the model's size from the surface point under
    // the view's centre, turning +-10 degrees over the phase. Where micro levels draw past their stored resolution
    // (TierBudgets::microDrawAbove) and where Adaptive Detail will store its finest tiles: the 10x scoreboard's row.
    float closeUp = 0.0f;
    int gizmo = 0;           // 1 / 2: a Gizmo Move / Rotate drag of the whole Part (the centre handle), no stroke
    bool wholeView = false;  // the brush as big as the framed model (half the view's height)
    bool sweep = false;      // a serpentine over the whole front of the model instead of the figure eight: fresh surface all the way
    const char* command = nullptr; // "undo", "redo" or "save_project", run once at the start of a phase at rest (radiusPx -1, no stroke)
};

// SF_BENCH_DENSE=1 with --benchmark-file (bench.sh dense): a dense plain mesh's interactive actions, each on the mesh
// the phases before it left: Move at three sizes, Standard at 240 px, a Gizmo drag and turn, the orbit.
std::vector<PhaseSpec> densePhases(double seconds) {
    PhaseSpec whole{"move whole", 1.0f, seconds, BrushType::Move, 0.25f, 0.4f};
    whole.wholeView = true;
    PhaseSpec gm{"gizmo move", 0.0f, seconds}, gr{"gizmo rotate", 0.0f, seconds};
    gm.gizmo = 1;
    gr.gizmo = 2;
    return {{"orbit", 0.0f, 10.0},
            {"move 60 px", 60.0f, seconds, BrushType::Move, 0.25f, 0.4f},
            {"move 240 px", 240.0f, seconds, BrushType::Move, 0.25f, 0.4f},
            whole,
            {"standard 240 px", 240.0f, seconds, BrushType::Standard, 0.35f},
            gm,
            gr,
            {"still", -1.0f, 0.6}};
}

// SF_BENCH_HEAVY=1 with a file or core-<N>m scene: the heavy-sculpting scoreboard. Standard, Smooth and Move at 25, 120,
// 240 and 400 px, each brush's biggest stroke taken back (and Standard's put back), a Clay stroke as in the other
// stroke sets (to tie the rows to the stored ones), the orbit, and a save: each command timed to the frame that shows it.
// SF_BENCH_NORMALS=1 with a file or core-<N>m scene: the carried against exact normals A/B (SF_ANALYTIC_NORMALS=1 / 0):
// Standard and Clay at 160, 240 and 400 px.
std::vector<PhaseSpec> normalsPhases(double seconds) {
    static constexpr float kSizes[] = {160.0f, 240.0f, 400.0f};
    static constexpr const char* kNames[2][3] = {{"standard 160 px", "standard 240 px", "standard 400 px"},
                                                 {"clay 160 px", "clay 240 px", "clay 400 px"}};
    std::vector<PhaseSpec> out;
    for (int k = 0; k < 3; ++k) out.push_back({kNames[0][k], kSizes[k], seconds, BrushType::Standard, 0.35f});
    for (int k = 0; k < 3; ++k) out.push_back({kNames[1][k], kSizes[k], seconds, BrushType::Clay, 0.35f});
    return out;
}

std::vector<PhaseSpec> heavyPhases(double seconds) {
    static constexpr float kSizes[] = {25.0f, 120.0f, 240.0f, 400.0f};
    static constexpr const char* kNames[3][4] = {{"standard 25 px", "standard 120 px", "standard 240 px", "standard 400 px"},
                                                 {"smooth 25 px", "smooth 120 px", "smooth 240 px", "smooth 400 px"},
                                                 {"move 25 px", "move 120 px", "move 240 px", "move 400 px"}};
    auto at = [](const char* name, const char* command) {
        PhaseSpec s{name, -1.0f, 1.0};
        s.command = command;
        return s;
    };
    std::vector<PhaseSpec> out;
    for (int k = 0; k < 4; ++k) out.push_back({kNames[0][k], kSizes[k], seconds, BrushType::Standard, 0.35f});
    out.push_back(at("undo standard 400 px", "undo"));
    out.push_back(at("redo standard 400 px", "redo"));
    for (int k = 0; k < 4; ++k) out.push_back({kNames[1][k], kSizes[k], seconds, BrushType::Smooth, 0.5f});
    out.push_back(at("undo smooth 400 px", "undo"));
    for (int k = 0; k < 4; ++k) out.push_back({kNames[2][k], kSizes[k], seconds, BrushType::Move, 0.25f, 0.4f});
    out.push_back(at("undo move 400 px", "undo"));
    out.push_back({"clay 240 px", 240.0f, seconds, BrushType::Clay, 0.35f});
    out.push_back({"orbit", 0.0f, 10.0});
    out.push_back({"still", -1.0f, 0.6});
    out.push_back(at("save", "save_project"));
    return out;
}

// The standard scenes' stroke set (kProofStrokeSet): the same figure eight with each brush in turn, on one mesh.
std::vector<PhaseSpec> standardPhases(double seconds) {
    return {{"clay small", 25.0f, seconds, BrushType::Clay, 0.35f},
            {"clay medium", 60.0f, seconds, BrushType::Clay, 0.35f},
            {"clay large", 120.0f, seconds, BrushType::Clay, 0.35f},
            {"move", 80.0f, seconds, BrushType::Move, 0.25f, 0.4f},
            {"smooth", 60.0f, seconds, BrushType::Smooth, 0.5f},
            {"240 px brush", 240.0f, seconds, BrushType::Clay, 0.35f},
            {"orbit", 0.0f, 3.0},
            {"still", -1.0f, 0.6},
            {"close-up", 0.0f, 4.0, BrushType::Standard, 0.35f, 1.0f, 1.0f / 400.0f}};
}

const char* proofBrushName(BrushType b) {
    switch (b) {
    case BrushType::Clay: return "Clay";
    case BrushType::Move: return "Move";
    case BrushType::Smooth: return "Smooth";
    default: return "Standard";
    }
}

// The graphics memory free now in KB, from the driver (GL_NVX_gpu_memory_info, else GL_ATI_meminfo); -1 = the
// driver doesn't say. Unified-memory GPUs (Apple, integrated) report system memory, shared with everything else.
long long driverFreeVramKb() {
    GLint v[4] = {-1, -1, -1, -1};
    while (gl::GetError() != GL_NO_ERROR) {}
    gl::GetIntegerv(0x9049, v); // GPU_MEMORY_INFO_CURRENT_AVAILABLE_VIDMEM_NVX
    if (gl::GetError() == GL_NO_ERROR && v[0] >= 0) return v[0];
    v[0] = -1;
    gl::GetIntegerv(0x87FB, v); // VBO_FREE_MEMORY_ATI
    if (gl::GetError() == GL_NO_ERROR && v[0] >= 0) return v[0];
    return -1;
}

// Linux: the GPU memory this process holds as the kernel's DRM driver counts it (/proc/self/fdinfo, drm-total-* or
// drm-resident-* summed over its GPU files; on unified memory too), in KB; -1 when the driver doesn't say.
long long drmUsedKb() {
#if defined(__linux__)
    long long total = 0, resident = 0;
    bool any = false;
    std::error_code ec;
    for (const auto& e : std::filesystem::directory_iterator("/proc/self/fdinfo", ec)) {
        std::ifstream f(e.path());
        std::string line;
        while (std::getline(f, line)) {
            const bool isTotal = line.rfind("drm-total-", 0) == 0, isResident = line.rfind("drm-resident-", 0) == 0;
            if (!isTotal && !isResident) continue;
            const size_t colon = line.find(':');
            if (colon == std::string::npos) continue;
            std::istringstream in(line.substr(colon + 1));
            long long v = 0;
            std::string unit;
            if (!(in >> v)) continue;
            in >> unit;
            const long long kb = unit == "MiB" ? v << 10 : unit == "GiB" ? v << 20 : unit == "KiB" ? v : v >> 10;
            (isTotal ? total : resident) += kb;
            any = true;
        }
    }
    if (any) return std::max(total, resident);
    // Drivers that don't count it there (Asahi): the GPU buffers mapped from the render node (unified memory maps
    // them all; v0.11.9 on standard-1b: 3,006 MB, the renderer's own count 3,130 MB).
    std::ifstream smaps("/proc/self/smaps");
    std::string line;
    bool dri = false;
    long long kb = 0;
    while (std::getline(smaps, line)) {
        if (!line.empty() && std::isxdigit(static_cast<unsigned char>(line[0])) && line.find('-') != std::string::npos &&
            line.find(':') > line.find(' ')) {
            dri = line.find("/dev/dri/") != std::string::npos;
            any = any || dri;
        } else if (dri && line.rfind("Size:", 0) == 0) {
            kb += std::atoll(line.c_str() + 5);
        }
    }
    return any ? kb : -1;
#else
    return -1;
#endif
}

struct PhaseResult {
    std::string name;
    std::string brush;
    float radiusPx = 0;
    int gizmo = 0; // a Gizmo drag (PhaseSpec::gizmo)
    std::string command;                          // PhaseSpec::command
    double commandMs = -1.0, commandShownMs = -1.0; // the call (the window is frozen meanwhile), and until the frame after it is shown
    bool commandOk = false;
    double seconds = 0, pathPx = 0, releaseMs = 0; // releaseMs: lifting the pen (the dabs still queued, the undo step)
    uint64_t faceUploads = 0, faceUploadsFrom = 0; // the per-triangle data's uploads during the phase (a stroke should send none)
    double releaseDoneMs = 0; // until the stroke has ended (predictive strokes: the solver thread's last dabs on screen)
    std::vector<double> releaseFrames[7]; // the frames from pen-up to then: frame ms, then by part as split
    // releaseDoneMs in two: its end work (the flush of the draft normals, the upload's packing, finishStrokeNow: work
    // done, timed where it runs, not the dabs) and the rest, the stroke catching up with the pen (the dabs still to place:
    // how long depends on where the stroke ends, a big brush's dabs costing 40-370 ms each on Lucy 28M, which made the
    // 240 px release 0.55 or 0.95 s). The end work is the part to compare between builds.
    double releaseCatchUpMs = -1, releaseEndMs = -1;
    int finalizeCount = -1; // the stroke's finalize batches after the release (1 expected)
    float pathRadiusPx = 0; // the stroke path's size (strokePoint's R, fitted to the model)
    double pathLaps = 1.0;  // ... how often round it relative to the full-size path (ProofState::laps)
    bool pathUpright = false;
    size_t dabs = 0, dabsOffModel = 0, samples = 0; // dabsOffModel: dabs that found no surface (a path's stretch off the model)
    // Screen distance from each placed dab to the one before it: a thinned backlog (App::strokeTo) leaves gaps of 2x, 4x
    // the brush's spacing; a gap wider than the radius shows as separate dabs on a fast stroke.
    std::vector<double> dabGapPx;
    std::vector<double> frameMs, lagMs, lagPx;
    // lagMs of the frames whose newest dab reached the surface: a dab off the model costs nothing, so the frames after
    // it are quick and their lag small; where they fall decided whether a heavy stroke's lag_ms p50 read 24 or 370 ms (#184)
    std::vector<double> lagOnModelMs, lagOnModelPx;
    std::vector<double> previewLagMs; // the same in time: pen sample to the frame that shows it
    std::vector<double> previewLagPx; // the predictive preview's head behind the pointer (the surface's without it)
    // Each dab once: from the pen passing its place to the frame that shows it (the preview's points or the solved surface, whichever is on
    // screen), those shown after the pen has lifted too. The stroke's first dab, with the press's own work, is on its own.
    std::vector<double> dabToScreenMs;
    double firstDabToScreenMs = -1.0;
    std::vector<double> drawn;    // triangles each frame drew (Renderer::lastDrawnTriangles)
    std::vector<double> gpuMs;    // GPU time of the phase's frames (GL_TIME_ELAPSED; empty without timer queries)
    std::vector<double> coarse;   // clusters each frame drew at a coarse level (0: full detail)
    size_t screenStrokeFrames = 0; // frames the view showed pending dabs on the screen (render/ScreenStroke.h)
    std::vector<double> split[6]; // each frame by part (App::frameSplitMs_, the frame before: the swap comes after)
    std::vector<double> focusSplit[7]; // a streamed level's main-thread work each frame: promote, then MicroFocus::Part
    std::vector<double> pendingPromote, pendingShade; // (SF_BENCH_TRACE) tiles still waiting to be promoted / coarse-shaded each frame
    SculptTimings stroke;         // the stroke's own work (solver thread: kernel, normals, BVH), when it ended
    double strokeSyncMs = 0;      // its uploads to the GPU (main thread, over strokeFrames frames)
    int strokeFrames = 0;
    double catchUpSeconds = 0;    // a rest phase: the shading the strokes before it left waiting, until it was done (MicroFocus)
};

struct SizeResult {
    std::string label;
    std::string tier; // a scene pack scene's tier label
    size_t triangles = 0, vertices = 0;
    double buildSeconds = 0;
    double firstFrameSeconds = 0; // build start to the first frame showing the mesh
    double shadedSeconds = 0;     // ... to the frame its micro level's shading was complete (0: no micro level)
    size_t loadedRamBytes = 0;    // resident memory at that frame
    size_t ramBytes = 0, peakRamBytes = 0;
    size_t gpuBufferBytes = 0;   // the most the renderer's vertex and index buffers held (documentMemory().gpu)
    long long vramUsedKb = -1;   // the most the driver's free graphics memory dropped from before the build (-1: unknown)
    long long vramFreeBeforeKb = -1;
    long long drmKb = -1, drmBeforeKb = -1; // the most drmUsedKb() showed, and before the build
    std::vector<PhaseResult> phases;
    MemoryCheck memory;  // free memory before the build
    std::string skipped; // not built: too little free memory (benchmarkSkippedMessage), or a pack scene that wouldn't build (failed)
    bool failed = false; // a pack scene that wouldn't build
};

} // namespace

struct ProofState {
    enum class Stage { Intro, Announce, Build, Settle, Phase, Finish, Results };
    Stage stage = Stage::Intro;
    bool cli = false, video = true, vsync = false;
    std::string scene; // "standard-15m", "standard-33m", "standard", "pack:<dir>" (a scene pack), or empty (the sphere sizes)
    std::shared_ptr<const BenchPack> pack; // the scene pack of a pack: scene
    int sceneChoice = 0; // the Intro's choice: 0 standard-15m, 1 standard-33m, 2 standard, 3 spheres
    double strokeSeconds = 6.0;
    std::string jsonPath, videoPath;
    std::vector<ProofMeshSize> sizes;
    size_t sizeIndex = 0, phaseIndex = 0;
    double buildStart = 0; // when the current size's build began
    std::vector<PhaseSpec> phases;
    std::vector<SizeResult> results;
    double stageStart = 0, lastFrame = 0, lastSample = 0;
    float closeYaw = 0.0f; // a close-up phase: the yaw it turns about
    // The stroke
    float cx = 0, cy = 0, R = 0;
    struct Sample {
        double t;
        glm::vec2 p;
        double s; // path length so far
    };
    std::vector<Sample> samples;
    std::vector<glm::vec2> dabs;
    std::vector<uint8_t> dabHits; // (App::strokeHitProbe_) 1: that dab reached the surface
    size_t sent = 1; // samples handed to onMouseMove (the first went to onMouseDown)
    // SF_BENCH_DENSE: Move and the Gizmo follow the pointer on the main thread (no dabs to match): their lag is the
    // age of the oldest sample handed over last frame when this frame shows it (its index; -1: none handed).
    bool dense = false;
    double shownFrom = -1;
    glm::vec2 grabAt{0.0f}; // a Gizmo phase: the handle grabbed (p.cx, p.cy: the pivot on screen)
    // The samples the newest dab / preview head were last matched to: the stroke only moves forward, so the
    // next match is searched from there on (the figure eight crosses itself; an older pass is never the match).
    size_t dabFrom = 0, previewFrom = 0;
    size_t toScreenFrom = 0, dabsCounted = 0; // dabToScreenMs: the last dab's sample, how many of `dabs` are in it
    bool sweep = false; // PhaseSpec::sweep
    bool upright = false; // the path turned a quarter (a tall model: Lucy)
    double laps = 1.0;    // times round the path in the phase: a path fitted smaller goes round more, at the same pointer speed
    bool pressed = false;
    bool releasing = false; // let go: the phase ends with the stroke (predictive strokes finish after the release)
    double releaseAt = 0;
    // Live HUD values
    std::string hudTitle, hudLine2, hudLine3;
    std::string error;
    // Video
    BenchVideo writer;
    Json hardware;
    std::string gpu;
    bool written = false;
    // The scene before, restored by the results window's Close.
    float radiusBefore = 60, strengthBefore = 0.5f;
    BrushType brushBefore = BrushType::Standard;
};

namespace {

glm::vec2 strokePoint(const ProofState& p, double u) {
    u *= p.laps;
    glm::vec2 d;
    if (p.sweep) { // zigzags across the framed model while the height swings once up and down: fresh surface all the way
        const double phi = 2.0 * 3.14159265358979 * u;
        d = {1.2f * p.R * float(std::sin(11.0 * phi)), 0.9f * p.R * float(std::sin(phi))};
    } else { // A figure eight across the front of the model, three times round.
        const double phi = 2.0 * 3.14159265358979 * 3.0 * u;
        d = {p.R * 1.25f * float(std::sin(phi)), p.R * 0.75f * float(std::sin(2.0 * phi))};
    }
    return p.upright ? glm::vec2(p.cx + d.y, p.cy + d.x) : glm::vec2(p.cx + d.x, p.cy + d.y);
}

std::string isoDate() {
    const std::time_t t = std::time(nullptr);
    char buf[32];
    std::strftime(buf, sizeof buf, "%Y-%m-%dT%H:%M:%SZ", std::gmtime(&t));
    return buf;
}

std::string fileStamp() {
    const std::time_t t = std::time(nullptr);
    char buf[32];
    std::strftime(buf, sizeof buf, "%Y%m%d-%H%M%S", std::localtime(&t));
    return buf;
}

std::vector<ProofMeshSize> parseSizes(const std::string& list) {
    std::vector<ProofMeshSize> out;
    std::stringstream ss(list);
    for (std::string item; std::getline(ss, item, ',');) {
        const double m = std::atof(item.c_str());
        if (m <= 0) continue;
        char label[32];
        std::snprintf(label, sizeof label, "%gM", m);
        out.push_back({m, label, nullptr, 150});
    }
    return out;
}

} // namespace

bool App::proofSkippedScenes() const {
    if (!proof_) return false;
    // A scene pack leaves out what the computer has no memory for (the result says so, and it still counts); only a
    // scene that wouldn't build is a failure (exit 1, below).
    if (proof_->pack) return false;
    return std::any_of(proof_->results.begin(), proof_->results.end(), [](const SizeResult& r) { return !r.skipped.empty(); });
}

bool App::proofFailed() const {
    return proof_ && std::any_of(proof_->results.begin(), proof_->results.end(), [](const SizeResult& r) { return r.failed; });
}

void App::startProofMode() {
    if (proof_ && proof_->stage != ProofState::Stage::Results && proof_->stage != ProofState::Stage::Intro) return;
    auto p = std::make_shared<ProofState>();
    p->cli = options_.benchmark;
    p->video = !options_.benchmarkNoVideo;
    if (options_.benchmarkScene.rfind("pack:", 0) == 0 && options_.benchmarkVideo.empty()) p->video = false; // (a pack run writes one JSON; --benchmark-video asks for the clip)
    p->vsync = options_.benchmarkVsync;
    p->strokeSeconds = std::max(1.0f, options_.benchmarkStrokeSeconds);
    // The CLI's scene, or for Help > Benchmark the standard 15M scene (the Intro offers the others).
    p->scene = options_.benchmarkScene;
    if (p->scene.empty() && !p->cli && options_.benchmarkSizes.empty()) p->scene = "standard-15m";
    p->sceneChoice = p->scene == "standard-33m" ? 1 : p->scene == "standard" ? 2 : p->scene.empty() ? 3 : 0;
    if (p->scene.rfind("pack:", 0) == 0) { // --benchmark-pack DIR (main checked the pack before the window opened)
        auto pack = std::make_shared<BenchPack>();
        std::string error;
        if (loadBenchPack(p->scene.substr(5), *pack, error)) {
            p->pack = pack;
            p->sizes = proofPackScenes(pack);
        } else {
            std::fprintf(stderr, "benchmark pack: %s\n", error.c_str());
            p->error = error;
            p->scene.clear();
        }
    } else {
        p->sizes = !p->scene.empty() ? proofStandardScene(p->scene)
                   : options_.benchmarkSizes.empty() ? proofDefaultSizes(availableMemoryBytes()) : parseSizes(options_.benchmarkSizes);
    }
    if (p->sizes.empty()) p->sizes = proofDefaultSizes(availableMemoryBytes());
    const std::string stamp = fileStamp();
    std::filesystem::path dir = std::filesystem::current_path();
    if (!p->cli && !configDir_.empty()) dir = std::filesystem::path(std::u8string(configDir_.begin(), configDir_.end())) / "benchmarks";
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    auto u8 = [](const std::filesystem::path& x) {
        const auto s = x.u8string();
        return std::string(s.begin(), s.end());
    };
    p->jsonPath = !options_.benchmarkOut.empty() ? options_.benchmarkOut : u8(dir / ("sculptforge-benchmark-" + stamp + ".json"));
    p->videoPath = !options_.benchmarkVideo.empty() ? options_.benchmarkVideo : u8(dir / ("sculptforge-benchmark-" + stamp + ".mp4"));
    if (const char* dense = std::getenv("SF_BENCH_DENSE"); dense && *dense == '1' && p->scene.rfind("file:", 0) == 0)
        p->phases = densePhases(p->strokeSeconds), p->dense = true;
    else if (const char* ab = std::getenv("SF_BENCH_NORMALS"); ab && *ab == '1' && (p->scene.rfind("core-", 0) == 0 || p->scene.rfind("file:", 0) == 0))
        p->phases = normalsPhases(p->strokeSeconds);
    else if (const char* heavy = std::getenv("SF_BENCH_HEAVY"); heavy && *heavy == '1' && (p->scene.rfind("core-", 0) == 0 || p->scene.rfind("file:", 0) == 0))
        p->phases = heavyPhases(p->strokeSeconds), p->dense = true; // (dense: Move's lag is measured too)
    else if (p->scene.rfind("core-", 0) == 0 || p->scene.rfind("file:", 0) == 0) // the perf scoreboard (docs/design/perf-scoreboard.md): its three brush sizes, then orbit
        p->phases = {{"clay small", 25.0f, p->strokeSeconds, BrushType::Clay, 0.35f},
                     {"clay large", 120.0f, p->strokeSeconds, BrushType::Clay, 0.35f},
                     {"240 px brush", 240.0f, p->strokeSeconds, BrushType::Clay, 0.35f},
                     {"orbit", 0.0f, 10.0},
                     {"still", -1.0f, 0.6}, // (the view at rest: coarse levels give way to full detail, Renderer::coarsePreviewOnly)
                     {"close-up", 0.0f, 4.0, BrushType::Standard, 0.35f, 1.0f, 1.0f / 400.0f}};
    else if (!p->scene.empty()) p->phases = standardPhases(p->strokeSeconds); // (a pack too: kProofPackStrokeSet)
    else p->phases = {{"stroke", 60.0f, p->strokeSeconds}, {"large brush stroke", 240.0f, p->strokeSeconds}, {"orbit", 0.0f, 3.0},
                      {"still", -1.0f, 0.6}};
    // SF_BENCH_STILL_SECONDS=8: a longer view at rest (#184: what a micro level settles to once its detail is in).
    if (const char* still = std::getenv("SF_BENCH_STILL_SECONDS"); still && std::atof(still) > 0)
        for (PhaseSpec& ph : p->phases)
            if (std::string(ph.name) == "still") ph.seconds = std::atof(still);
    // SF_BENCH_LONG=120:25: one continuous Clay stroke of that radius (px) and length (s), named "clay long", before the
    // other phases (#184: a hang that only shows once a stroke has been going for seconds).
    if (const char* lg = std::getenv("SF_BENCH_LONG"); lg && *lg) {
        const float r = float(std::atof(lg));
        const char* colon = std::strchr(lg, ':');
        p->phases.insert(p->phases.begin(), PhaseSpec{"clay long", r > 0 ? r : 60.0f, colon ? std::max(1.0, std::atof(colon + 1)) : 25.0, BrushType::Clay, 0.35f});
        p->phases.front().sweep = std::getenv("SF_BENCH_LONG_EIGHT") == nullptr; // (SF_BENCH_LONG_EIGHT=1: the figure eight)
        // ... then a second stroke at once (60 px, 6 s, the figure eight): started while the first one's shading catches up.
        p->phases.insert(p->phases.begin() + 1, PhaseSpec{"clay second", 60.0f, 6.0, BrushType::Clay, 0.35f});
    }
    // SF_BENCH_SETTLED=1: a "still settled" phase after "still" (the rest view once the shading the strokes left is done).
    if (const char* st = std::getenv("SF_BENCH_SETTLED"); st && *st == '1')
        for (auto it = p->phases.begin(); it != p->phases.end(); ++it)
            if (std::string(it->name) == "still") {
                PhaseSpec settled = *it;
                settled.name = "still settled";
                p->phases.insert(it + 1, settled);
                break;
            }
    // SF_BENCH_PHASES=smooth,240: only the phases whose names contain one of these (each on the fresh mesh's
    // shape, not on what the phases before it left).
    if (const char* only = std::getenv("SF_BENCH_PHASES"); only && *only) {
        std::vector<std::string> keep;
        for (std::string rest = only; !rest.empty();) {
            const size_t comma = rest.find(',');
            keep.push_back(rest.substr(0, comma));
            rest = comma == std::string::npos ? std::string() : rest.substr(comma + 1);
        }
        std::erase_if(p->phases, [&](const PhaseSpec& ph) {
            return std::none_of(keep.begin(), keep.end(), [&](const std::string& k) { return !k.empty() && std::string(ph.name).find(k) != std::string::npos; });
        });
    }
    // SF_BENCH_FLOOR_GRID=1: with View > Display > Floor grid on (#115), whatever the preferences say.
    if (const char* grid = std::getenv("SF_BENCH_FLOOR_GRID"); grid && std::string(grid) == "1")
        renderSettings_.floorGrid = true;
    p->stage = p->cli ? ProofState::Stage::Announce : ProofState::Stage::Intro;
    p->radiusBefore = radiusPx_;
    p->strengthBefore = strength_;
    p->brushBefore = brush_;
    proof_ = p;
}

void App::drawProofUi() {
    ProofState& p = *proof_;
    const float sc = uiScale_;
    if (p.stage == ProofState::Stage::Intro) {
        ImGui::OpenPopup("###proof.benchmark");
        if (ImGui::BeginPopupModal(tr("Benchmark (proof mode)###proof.benchmark"), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::PushTextWrapPos(520 * sc);
            ImGui::TextWrapped("%s", tr("Proof mode measures how responsive sculpting is on this computer. For each mesh size it "
                               "builds a sphere with subdivision levels, then plays a scripted pen stroke through the "
                               "same code your pen goes through (240 samples a second), with a normal and a large brush, "
                               "and turns the view."));
            ImGui::Spacing();
            static const char* const kScenes[] = {"Standard 15M: a 15 million triangle head",
                                                  "Standard 33M: a 33 million triangle head",
                                                  "Standard 15M and 33M", "Spheres: 5M, 20M, 33M (100M with the memory)"};
            ImGui::TextUnformatted(tr("Scene"));
            for (int i = 0; i < 4; ++i)
                if (ImGui::RadioButton(kScenes[i], p.sceneChoice == i)) {
                    p.sceneChoice = i;
                    p.scene = i == 0 ? "standard-15m" : i == 1 ? "standard-33m" : i == 2 ? "standard" : "";
                    p.sizes = p.scene.empty() ? proofDefaultSizes(availableMemoryBytes()) : proofStandardScene(p.scene);
                    if (!p.scene.empty()) p.phases = standardPhases(p.strokeSeconds);
                    else p.phases = {{"stroke", 60.0f, p.strokeSeconds}, {"large brush stroke", 240.0f, p.strokeSeconds}, {"orbit", 0.0f, 3.0},
                                     {"still", -1.0f, 0.6}};
                }
            if (!p.scene.empty())
                ImGui::TextDisabled(tr("Clay at 25, 60 and 120 px, Move, Smooth, a 240 px brush, then an orbit: the scene the "
                                    "website's table uses (same as sculptforge --benchmark %s)"), p.scene.c_str());
            { // What each scene needs free (a scene without it is skipped), against what is free now.
                const size_t free = availableMemoryBytes();
                std::string need, shortOf;
                for (const ProofMeshSize& s : p.sizes) {
                    const MemoryCheck c = checkMemory(size_t(s.millions * 1e6 * s.bytesPerTriangle), free);
                    const std::string gb = formatGigabytes(c.needBytes + memoryMargin(c.needBytes));
                    need += (need.empty() ? "" : ", ") + s.label + " about " + gb;
                    if (!c.enough) shortOf += (shortOf.empty() ? "" : ", ") + s.label;
                }
                ImGui::TextDisabled(tr("%s of memory free now (%s)"), free ? formatGigabytes(free).c_str() : "Unknown amount",
                                    need.c_str());
                if (!shortOf.empty())
                    ImGui::TextColored(theme::danger, tr("Not enough free memory for %s: it will be skipped. Close other apps first."),
                                       shortOf.c_str());
            }
            ImGui::Spacing();
            ImGui::TextWrapped("%s", tr("A live display shows the frame rate, frame times (median, 95th, 99th percentile), how far "
                               "the stroke trails the pointer, and memory. The result is saved as JSON beside a video "
                               "of the run:"));
            ImGui::TextDisabled("%s", p.jsonPath.c_str());
            ImGui::Checkbox(tr("Record a video of the run (needs ffmpeg)"), &p.video);
            ImGui::Checkbox(tr("Keep vertical sync on (frame rate capped at the display's)"), &p.vsync);
            ImGui::Spacing();
            ImGui::TextColored(theme::accent, "%s", tr("The current scene is replaced. Save your work first."));
            ImGui::TextDisabled("%s", tr("Press Esc to stop the run."));
            ImGui::PopTextWrapPos();
            if (ImGui::Button(tr("Start"))) {
                p.stage = ProofState::Stage::Announce;
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button(tr("Cancel"))) {
                ImGui::CloseCurrentPopup();
                proof_.reset();
            }
            ImGui::EndPopup();
        }
        return;
    }
    if (p.stage == ProofState::Stage::Results) {
        ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
        bool open = true;
        if (ImGui::Begin(tr("Benchmark results"), &open, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse)) {
            if (!p.error.empty()) ImGui::TextColored(theme::danger, "%s", p.error.c_str());
            if (ImGui::BeginTable("##proof", 8, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg)) {
                for (const char* h : {"Mesh", "Phase", "fps", "frame p50", "frame p95", "frame p99", "worst stall", "trails pointer p50 / p95"})
                    ImGui::TableSetupColumn(h);
                ImGui::TableHeadersRow();
                for (const SizeResult& r : p.results)
                    for (const PhaseResult& ph : r.phases) {
                        const Percentiles f = percentiles(ph.frameMs), l = percentiles(ph.lagMs), lp = percentiles(ph.lagPx);
                        ImGui::TableNextRow();
                        ImGui::TableNextColumn();
                        ImGui::Text("%s", r.label.c_str());
                        ImGui::TableNextColumn();
                        ImGui::Text("%s", ph.name.c_str());
                        ImGui::TableNextColumn();
                        ImGui::Text("%.0f", ph.seconds > 0 ? double(ph.frameMs.size()) / ph.seconds : 0.0);
                        ImGui::TableNextColumn();
                        ImGui::Text(tr("%.1f ms"), f.p50);
                        ImGui::TableNextColumn();
                        ImGui::Text(tr("%.1f ms"), f.p95);
                        ImGui::TableNextColumn();
                        ImGui::Text(tr("%.1f ms"), f.p99);
                        ImGui::TableNextColumn();
                        ImGui::Text(tr("%.0f ms"), worstStallMs(ph.frameMs, ph.releaseMs));
                        ImGui::TableNextColumn();
                        if (ph.lagMs.empty()) ImGui::TextDisabled("-");
                        else ImGui::Text(tr("%.0f / %.0f ms, %.0f / %.0f px"), l.p50, l.p95, lp.p50, lp.p95);
                    }
                ImGui::EndTable();
            }
            ImGui::TextDisabled(tr("Result: %s"), p.jsonPath.c_str());
            if (p.video) ImGui::TextDisabled(tr("Video: %s"), p.videoPath.c_str());
            if (ImGui::Button(tr("Open folder"))) {
                const std::string dir = std::filesystem::path(p.jsonPath).parent_path().string();
                sf::dialogs::openUrl(("file://" + dir).c_str());
            }
            ImGui::SameLine();
            if (ImGui::Button(tr("How to share results"))) sf::dialogs::openUrl("https://sculptforge.app/benchmarks/");
            ImGui::SameLine();
            if (ImGui::Button(tr("Close"))) open = false;
        }
        ImGui::End();
        if (!open) {
            radiusPx_ = p.radiusBefore;
            strength_ = p.strengthBefore;
            brush_ = p.brushBefore;
            proof_.reset();
        }
        return;
    }
    // The HUD, top left of the canvas (burned into the video: it is part of the frame).
    const CanvasRect c = canvasRect();
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    ImFont* font = ImGui::GetFont();
    const float bigSize = ImGui::GetFontSize() * 1.35f, smallSize = ImGui::GetFontSize() * 1.05f;
    const ImVec2 at(c.x + 14 * sc, c.y + 14 * sc);
    const std::string brand = std::string("SculptForge ") + SCULPTFORGE_VERSION + " (" + commitOrUnknown() + ")  -  proof mode";
    const char* lines[] = {brand.c_str(), p.hudTitle.c_str(), p.hudLine2.c_str(), p.hudLine3.c_str()};
    float w = 0, h = 0;
    for (int i = 0; i < 4; ++i) {
        const ImVec2 s = font->CalcTextSizeA(i == 1 ? bigSize : smallSize, 1e9f, 0.0f, lines[i]);
        w = std::max(w, s.x);
        h += s.y + 3 * sc;
    }
    dl->AddRectFilled(ImVec2(at.x - 10 * sc, at.y - 8 * sc), ImVec2(at.x + w + 10 * sc, at.y + h + 6 * sc), IM_COL32(12, 12, 14, 215), 6 * sc);
    float y = at.y;
    for (int i = 0; i < 4; ++i) {
        const float size = i == 1 ? bigSize : smallSize;
        dl->AddText(font, size, ImVec2(at.x, y), i == 0 ? theme::u32(theme::textDim) : i == 1 ? theme::u32(theme::textBright) : theme::u32(theme::text), lines[i]);
        y += font->CalcTextSizeA(size, 1e9f, 0.0f, lines[i]).y + 3 * sc;
    }
    if (p.pressed && !p.samples.empty()) { // where the pointer is: a smallSize cross the stroke follows
        const glm::vec2 q = p.samples.back().p;
        dl->AddLine(ImVec2(q.x - 7 * sc, q.y), ImVec2(q.x + 7 * sc, q.y), theme::u32(theme::accent), 2 * sc);
        dl->AddLine(ImVec2(q.x, q.y - 7 * sc), ImVec2(q.x, q.y + 7 * sc), theme::u32(theme::accent), 2 * sc);
    }
}

bool App::proofRunning() const {
    return proof_ && proof_->stage != ProofState::Stage::Intro && proof_->stage != ProofState::Stage::Results;
}

void App::proofBeforeSwap(int fbW, int fbH) {
    ProofState& p = *proof_;
    using Stage = ProofState::Stage;
    if (p.stage == Stage::Intro || p.stage == Stage::Results) return;
    const double now = nowSeconds();
    // Esc stops the run (the real pointer is kept out of the scripted stroke, the keyboard is not).
    if (const bool* keys = SDL_GetKeyboardState(nullptr); keys && keys[SDL_SCANCODE_ESCAPE] && p.stage != Stage::Finish) {
        p.error = "Stopped with Esc: the results are partial";
        if (p.pressed) onMouseUp();
        p.pressed = false;
        strokeProbe_ = nullptr;
        strokeHitProbe_ = nullptr;
        p.stage = Stage::Finish;
    }

    // The frame about to be shown: into the video (asynchronously, through a ring of pixel buffers).
    if (p.video && p.stage != Stage::Announce && p.stage != Stage::Build) {
        const int w = fbW & ~1, h = fbH & ~1;
        if (!p.writer.running() && p.error.find("video") == std::string::npos && !p.writer.start(p.videoPath, w, h)) {
            p.error = p.writer.error();
            p.video = false;
        }
        p.writer.grab(now, w, h);
    }

    const double frameMs = (now - p.lastFrame) * 1000.0;
    p.lastFrame = now;
    const CanvasRect c = canvasRect();
    auto beginPhase = [&] {
        const PhaseSpec& spec = p.phases[p.phaseIndex];
        SizeResult& r = p.results.back();
        r.phases.push_back({});
        r.phases.back().name = spec.name;
        r.phases.back().faceUploadsFrom = renderer_.faceUploads(doc_.parts[size_t(doc_.activePart)].id);
        r.phases.back().radiusPx = spec.wholeView ? 0.5f * std::min(c.w, c.h) : spec.radiusPx;
        r.phases.back().gizmo = spec.gizmo;
        if (spec.command) r.phases.back().command = spec.command;
        if (spec.radiusPx > 0) r.phases.back().brush = proofBrushName(spec.brush);
        if (!spec.gizmo && gizmo_.mode != GizmoMode::Off) setGizmoMode(GizmoMode::Off);
        p.shownFrom = -1;
        p.stageStart = p.lastFrame = nowSeconds(); // (not counting what the last phase's release cost)
        proofGpuMs_.clear(); // (frames from before the phase)
        p.samples.clear();
        p.dabs.clear();
        p.dabHits.clear();
        p.sent = 1;
        p.dabFrom = p.previewFrom = 0;
        p.toScreenFrom = p.dabsCounted = 0;
        proofDabsShown_.clear();
        // SF_BENCH_REFERENCES=a.png;b.png: reference images in the view for every phase (View > Reference images): the
        // first behind the model filling the view, the others planes in the scene (front, side, top). bench.sh quick
        // SHA SHA with SHA_ENV=SF_BENCH_REFERENCES=... measures what they cost an orbit.
        if (const char* refs = std::getenv("SF_BENCH_REFERENCES"); refs && *refs && doc_.references.empty()) {
            static constexpr const char* kPlanes[] = {"front", "side", "top"};
            std::string list = refs;
            for (size_t at = 0, k = 0; at <= list.size() && k < 4; ++k) {
                const size_t end = std::min(list.find(';', at), list.size());
                const std::string path = list.substr(at, end - at);
                at = end + 1;
                if (path.empty()) continue;
                if (k == 0) runCommand("reference_add", {{"path", path}, {"height", 1.0}, {"opacity", 0.5}});
                else runCommand("reference_add", {{"path", path}, {"mode", std::string("scene")}, {"plane", std::string(kPlanes[(k - 1) % 3])}});
            }
            std::fprintf(stderr, "bench references: %zu, %.1f MB of textures\n", doc_.references.size(),
                         double(referenceGpuBytes(doc_.references)) / double(1 << 20));
        }
        if (spec.closeUp > 0.0f) { // the surface point under the view's centre, the camera closeUp x the model's size from it
            RayHit hit;
            const AABB bounds = sceneBounds();
            const float size = bounds.valid() ? glm::length(bounds.extent()) : 1.0f;
            if (pick(c.x + c.w * 0.5f, c.y + c.h * 0.5f, hit)) camera_.target = hit.position;
            camera_.distance = std::max(size * spec.closeUp, 1e-5f);
            p.closeYaw = camera_.yaw;
        }
        if (spec.radiusPx > 0) {
            brush_ = spec.brush;
            doc_.activeBrush = -1;
            bool benchPaint = false, benchFaceGroup = false;
            // SF_BENCH_BRUSH=Flatten (a built-in brush) or =CrispFlatten (a custom or pack brush, spaces and case
            // ignored): the Clay phases sculpt with it instead, to measure one brush against another (BASE_ENV and
            // SHA_ENV in bench.sh).
            if (const char* bb = std::getenv("SF_BENCH_BRUSH"); bb && *bb && spec.brush == BrushType::Clay) {
                auto key = [](std::string t) {
                    std::erase_if(t, [](char ch) { return ch == ' '; });
                    for (char& ch : t) ch = char(std::tolower(static_cast<unsigned char>(ch)));
                    return t;
                };
                BrushType t;
                if (key(bb) == "paint") benchPaint = true; // (=Paint: the Paint brush; =FaceGroup: the Face group brush)
                else if (key(bb) == "facegroup") benchFaceGroup = true;
                else if (brushFromName(bb, t)) brush_ = t;
                else
                    for (size_t i = 0; i < doc_.brushes.size(); ++i)
                        if (key(doc_.brushes[i].name) == key(bb)) doc_.activeBrush = int(i);
                if (p.phaseIndex == 0)
                    std::fprintf(stderr, "bench brush: %s\n", doc_.activeBrush >= 0 ? doc_.brushes[doc_.activeBrush].name.c_str()
                                                                                   : brushName(brush_));
                r.phases.back().brush = benchPaint ? "Paint" : benchFaceGroup ? "FaceGroup" : doc_.activeBrush >= 0 ? doc_.brushes[size_t(doc_.activeBrush)].name : brushName(brush_);
            }
            paintMode_ = benchPaint;
            if (benchFaceGroup) {
                setFaceGroupMode(true);
                // The colours stay on, as the brush leaves them for a user; SF_BENCH_GROUPS_OFF=1 hides them (their shading is
                // a cost of its own: that run measures the brush alone).
                if (const char* off = std::getenv("SF_BENCH_GROUPS_OFF"); off && off[0] == '1') renderSettings_.showFaceGroups = false;
            } else {
                leaveFaceGroup();
            }
            radiusPx_ = r.phases.back().radiusPx;
            strength_ = spec.strength;
            p.cx = c.x + c.w * 0.5f;
            p.cy = c.y + c.h * 0.5f;
            p.R = 0.26f * std::min(c.w, c.h) * spec.pathScale;
            p.sweep = spec.sweep;
            // The path stays on the model: a dab off it costs nothing, and the quick frames after it made the lag
            // read 24 ms or 370 ms by where they fell (#184; the 1B scene had 88% of its small dabs off the model).
            // Smaller until at most 2% of the path misses, lying or upright (a tall model), whichever stays larger, and
            // round it more often: the pointer keeps its speed (lag depends on it). A miss is the dab's own (dabAt: no
            // surface within the brush circle), so a phase whose dabs all land keeps the full path and stays comparable
            // with earlier results (in practice only the small brushes are fitted).
            {
                RayHit h;
                const float full = p.R;
                p.laps = 1.0;
                auto fit = [&](bool upright) {
                    p.upright = upright;
                    p.R = full;
                    auto misses = [&] {
                        int miss = 0;
                        for (int k = 0; k < 120; ++k) {
                            const glm::vec2 q = strokePoint(p, double(k) / 120.0);
                            if (!pickNearCursor(q.x, q.y, radiusPx_, [&](float x, float y, RayHit& c) { return pick(x, y, c); }, h)) ++miss;
                        }
                        return miss;
                    };
                    for (int k = 0; k < 12 && misses() > 2; ++k) p.R *= 0.85f;
                    return p.R;
                };
                const float lying = fit(false);
                if (lying < full && fit(true) < lying) {
                    p.upright = false;
                    p.R = lying;
                }
                p.laps = double(full / p.R);
                r.phases.back().pathRadiusPx = p.R;
                r.phases.back().pathLaps = p.laps;
                r.phases.back().pathUpright = p.upright;
            }
            const double start = nowSeconds(); // (the fit's picks are not the phase's)
            p.stageStart = p.lastFrame = start;
            const glm::vec2 q = strokePoint(p, 0.0);
            p.samples.push_back({start, q, 0.0});
            p.lastSample = start;
            // SF_BENCH_STENCIL=Cobblestone (a built-in alpha's name) or =photo.png: the strokes go through that Stencil
            // (#155), tiled so every dab reads it; SF_BENCH_STENCIL_SIZE=0.1 its height as a fraction of the view's (default
            // 0.8; small: vertices many image pixels apart, every read a disc). bench.sh stencil.
            if (const char* sb = std::getenv("SF_BENCH_STENCIL"); sb && *sb && !doc_.stencil.active()) {
                if (std::string(sb).find('.') == std::string::npos) {
                    const BrushAlpha keep = doc_.brushAlpha; // (the brush itself stays Round)
                    BrushAlpha::builtin(sb, doc_.brushAlpha);
                    runCommand("stencil_load", {{"alpha", true}, {"reset", true}});
                    doc_.brushAlpha = keep;
                } else {
                    runCommand("stencil_load", {{"path", std::string(sb)}, {"reset", true}});
                }
                const char* size = std::getenv("SF_BENCH_STENCIL_SIZE");
                runCommand("stencil_set", {{"tile", true}, {"size", size ? std::atof(size) : 0.8}});
                std::fprintf(stderr, "bench stencil: %s %dx%d size %.2f\n", doc_.stencil.name.c_str(),
                             doc_.stencil.image ? doc_.stencil.image->width : 0,
                             doc_.stencil.image ? doc_.stencil.image->height : 0, doc_.stencil.size);
            }
            // SF_BENCH_ALPHA=Cracks (a built-in alpha's name): the brush itself stamps that alpha, so every dab takes the
            // alpha path (the region reaches the stamp's corners). bench.sh alpha.
            if (const char* ab = std::getenv("SF_BENCH_ALPHA"); ab && *ab) {
                if (BrushAlpha::builtin(ab, doc_.brushAlpha))
                    std::fprintf(stderr, "bench alpha: %s\n", ab);
                benchStampFootprint_ = std::getenv("SF_BENCH_STAMP") != nullptr; // every dab as a stamp's (dabAt)
            }
            // SF_BENCH_AUTOMASK=backface,cavity,topological: those auto-mask kinds on (Strength 100) for the stroke phases
            // (core/AutoMask.h; bench.sh quick with SHA_ENV).
            if (const char* am = std::getenv("SF_BENCH_AUTOMASK"); am && *am) {
                const std::string kinds = am;
                for (int k = 0; k < AutoMask::Count; ++k)
                    if (kinds.find(autoMaskId(AutoMask::Kind(k))) != std::string::npos) autoMask_.channel[k] = {true, 1.0f, 1.0f};
            }
            strokeProbe_ = &p.dabs;
            strokeHitProbe_ = &p.dabHits;
            onMouseDown(q.x, q.y, SDL_BUTTON_LEFT);
            p.pressed = drag_ == Drag::Stroke;
            if (!p.pressed) {
                strokeProbe_ = nullptr;
                strokeHitProbe_ = nullptr;
                p.error = "No stroke began on the " + r.label + " mesh (nothing under the pointer)";
            }
        } else if (spec.gizmo) { // the centre handle: Move drags in the view plane, Rotate turns about the view axis
            setGizmoMode(spec.gizmo == 1 ? GizmoMode::Move : GizmoMode::Rotate);
            ImVec2 at, pc;
            p.pressed = false;
            if (gizmoHandleScreen(spec.gizmo == 1 ? GizmoHandle::MoveView : GizmoHandle::RotateView, at) &&
                gizmoProject(gizmo_.pivot, pc)) {
                p.cx = pc.x;
                p.cy = pc.y;
                p.R = 0.12f * std::min(c.w, c.h);
                p.grabAt = {at.x, at.y};
                p.samples.push_back({now, p.grabAt, 0.0});
                p.lastSample = now;
                onMouseDown(at.x, at.y, SDL_BUTTON_LEFT);
                p.pressed = drag_ == Drag::Gizmo;
            }
            if (!p.pressed) p.error = "No Gizmo drag began on the " + r.label + " mesh";
        }
        p.stage = Stage::Phase;
    };
    auto nextPhase = [&] {
        SizeResult& r = p.results.back();
        if (r.phases.back().seconds == 0) r.phases.back().seconds = now - p.stageStart; // (a stroke set it at its release)
        r.gpuBufferBytes = std::max({r.gpuBufferBytes, documentMemory(doc_).gpu, renderer_.gpuBytes()}); // (the estimate leaves micro levels out)
        if (r.vramFreeBeforeKb >= 0)
            if (const long long freeKb = driverFreeVramKb(); freeKb >= 0)
                r.vramUsedKb = std::max(r.vramUsedKb, std::max(0LL, r.vramFreeBeforeKb - freeKb));
        r.drmKb = std::max(r.drmKb, drmUsedKb());
        ++p.phaseIndex;
        if (p.phaseIndex < p.phases.size()) {
            beginPhase();
            return;
        }
        r.ramBytes = residentBytes();
        r.peakRamBytes = peakResidentBytes();
        // SF_BENCH_MESH_OUT=prefix: the mesh's positions after every stroke (prefix-15M.bin: float x, y, z per
        // vertex), to compare runs. (SF_STROKE_BACKLOG=0 places every dab, but the scene still differs a little from
        // run to run on either stroke path; --measure-stroke with SF_MEASURE_VERIFY=1 compares the same dabs exactly.)
        if (const char* out = std::getenv("SF_BENCH_MESH_OUT")) {
            std::ofstream f(std::string(out) + "-" + r.label + ".bin", std::ios::binary);
            f.write(reinterpret_cast<const char*>(doc_.mesh.positions.data()), std::streamsize(doc_.mesh.positions.size() * sizeof(glm::vec3)));
        }
        ++p.sizeIndex;
        p.stage = p.sizeIndex < p.sizes.size() ? Stage::Announce : Stage::Finish;
    };

    switch (p.stage) {
    case Stage::Announce: { // show "Building ..." for one frame, then build
        if (hardwareCalibrating()) { // (first launch: measure this computer first, not while the benchmark runs)
            p.hudTitle = "Waiting for the hardware check to finish...";
            break;
        }
        if (p.sizeIndex == 0 && p.results.empty()) {
            if (libraryBrowser_.open()) libraryBrowser_.toggle(); // the canvas clear (it opens at start-up)
            if (!p.vsync) SDL_GL_SetSwapInterval(0), benchSwapOff_ = true;
            p.gpu = std::string(reinterpret_cast<const char*>(gl::GetString(GL_RENDERER))) + ", OpenGL " +
                    reinterpret_cast<const char*>(gl::GetString(GL_VERSION));
            p.hardware = describeHardware();
            p.hardware.set("gpu", p.gpu);
            // The same, split for the results page: the renderer, and the driver as the OpenGL version string reports it
            // (Mesa and NVIDIA put their release in it), and the hardware tier SculptForge put this computer in.
            p.hardware.set("gpu_name", std::string(reinterpret_cast<const char*>(gl::GetString(GL_RENDERER))));
            p.hardware.set("driver", std::string(reinterpret_cast<const char*>(gl::GetString(GL_VERSION))));
            p.hardware.set("hw_tier", std::string(hwTierName(currentTierConfig().hwTier)));
            p.hardware.set("brush_threads", double(ThreadPool::shared().threads())); // (like-for-like comparisons: the tier sets it)
            int ww = 0, wh = 0;
            SDL_GetWindowSize(window_, &ww, &wh);
            Json win = Json::array();
            win.push(fbW);
            win.push(fbH);
            p.hardware.set("framebuffer", win);
            p.hardware.set("ui_scale", double(uiScale_));
        }
        const ProofMeshSize& s = p.sizes[p.sizeIndex];
        p.hudTitle = "Building a " + s.label + " triangle mesh...";
        p.hudLine2 = "mesh " + std::to_string(p.sizeIndex + 1) + " of " + std::to_string(p.sizes.size());
        p.hudLine3 = p.gpu.empty() ? std::string() : p.gpu;
        p.stage = Stage::Build;
        break;
    }
    case Stage::Build: {
        const ProofMeshSize& s = p.sizes[p.sizeIndex];
        doc_.setMesh(makeIcosphere(1)); // free the last mesh (and its history) first
        gl::Finish();
        // Free memory now, not the computer's total: with other programs holding the rest a 33M scene ran a system
        // out of memory. Too little: this scene is skipped (and said so), the next one tried.
        const MemoryCheck memory = checkMemory(size_t(s.millions * 1e6 * s.bytesPerTriangle));
        if (!memory.enough) {
            SizeResult r;
            r.label = s.label;
            r.tier = s.tier;
            r.memory = memory;
            r.skipped = benchmarkSkippedMessage(s.label, memory);
            SDL_Log("Benchmark: %s", r.skipped.c_str());
            p.error += (p.error.empty() ? "" : "; ") + r.skipped;
            p.results.push_back(r);
            p.hudTitle = r.skipped;
            ++p.sizeIndex;
            p.stage = p.sizeIndex < p.sizes.size() ? Stage::Announce : Stage::Finish;
            break;
        }
        const long long vramBefore = driverFreeVramKb(), drmBefore = drmUsedKb();
        resetPeakResidentBytes();
        const double t0 = nowSeconds();
        const size_t tris = size_t(s.millions * 1e6);
        Mesh m;
        std::string buildError;
        const bool built = s.tryBuild ? s.tryBuild(m, buildError) : (m = s.build ? s.build(tris) : makeBenchSphere(tris), true);
        if (!built) { // a pack scene that won't build: said in the result, which then isn't a complete one
            SizeResult r;
            r.label = s.label;
            r.tier = s.tier;
            r.skipped = buildError;
            r.failed = true;
            SDL_Log("Benchmark: %s", r.skipped.c_str());
            std::fprintf(stderr, "benchmark: %s\n", r.skipped.c_str());
            p.error += (p.error.empty() ? "" : "; ") + r.skipped;
            p.results.push_back(r);
            p.hudTitle = r.skipped;
            ++p.sizeIndex;
            p.stage = p.sizeIndex < p.sizes.size() ? Stage::Announce : Stage::Finish;
            break;
        }
        SizeResult r;
        r.label = s.label;
        r.tier = s.tier;
        r.triangles = m.micro ? microTriangleCount(m) : m.triangleCount(); // (a micro level: its micro triangles)
        r.vertices = m.vertexCount();
        doc_.setMesh(std::move(m), "Benchmark");
        // SF_BENCH_GLASS=1 (bench.sh with SHA_ENV): the scene is one glass Part (core/PartGlass.h), to read what glass costs a frame.
        if (const char* g = std::getenv("SF_BENCH_GLASS"); g && std::string(g) == "1") doc_.activePartInfo().glass = glassFromPreset(GlassPreset::Glass);
        r.buildSeconds = nowSeconds() - t0;
        p.buildStart = t0;
        r.vramFreeBeforeKb = vramBefore;
        r.drmBeforeKb = drmBefore;
        p.results.push_back(r);
        camera_.frame(sceneBounds());
        camera_.yaw = 0.0f;
        camera_.pitch = 0.0f;
        p.stageStart = nowSeconds();
        p.phaseIndex = 0;
        p.stage = Stage::Settle;
        char buf[160];
        std::snprintf(buf, sizeof buf, "%s triangles (%.1fM vertices), built in %.1f s", r.label.c_str(), double(r.vertices) / 1e6, r.buildSeconds);
        p.hudTitle = buf;
        p.hudLine2 = "settling (the first upload to the GPU)";
        break;
    }
    case Stage::Settle: {
        // (called before the swap: this frame has drawn the new mesh)
        SizeResult& r = p.results.back();
        if (r.firstFrameSeconds == 0) r.firstFrameSeconds = now - p.buildStart;
        const bool shading = renderer_.microPendingShading() > 0;
        if (doc_.mesh.micro && !shading && r.shadedSeconds == 0) {
            r.shadedSeconds = now - p.buildStart;
            r.loadedRamBytes = residentBytes();
        }
        // SF_BENCH_BRUSH=FaceGroup: the groups' array and first upload are the brush pick's (prepareFaceGroups), not a stroke frame's.
        if (const char* bb = std::getenv("SF_BENCH_BRUSH"); bb && *bb) {
            std::string k = bb;
            std::erase_if(k, [](char ch) { return ch == ' '; });
            for (char& ch : k) ch = char(std::tolower(static_cast<unsigned char>(ch)));
            if (k == "facegroup") prepareFaceGroups();
        }
        if (now - p.stageStart > 1.0 && !backgroundBusy() && !shading) beginPhase();
        break;
    }
    case Stage::Phase: {
        const PhaseSpec& spec = p.phases[p.phaseIndex];
        PhaseResult& ph = p.results.back().phases.back();
        if ((p.pressed || p.releasing) && spec.radiusPx > 0 && !spec.gizmo && !p.samples.empty()) { // the dabs new in this frame's picture
            const auto shown = [&](const glm::vec2& d) {
                p.toScreenFrom = dabSampleIndex(p.samples.size(), p.toScreenFrom, d.x, d.y, [&](size_t i) { return p.samples[i].p; });
                const double ms = (now - p.samples[p.toScreenFrom].t) * 1000.0;
                if (ph.firstDabToScreenMs < 0.0) ph.firstDabToScreenMs = ms;
                else ph.dabToScreenMs.push_back(ms);
            };
            if (coarsePreview_.kept) {
                for (const glm::vec2& d : proofDabsShown_) shown(d);
                p.dabsCounted = p.dabs.size();
            } else
                for (; p.dabsCounted < p.dabs.size(); ++p.dabsCounted) shown(p.dabs[p.dabsCounted]);
        }
        proofDabsShown_.clear();
        if (p.releasing) { // (frames while the last dabs land aren't the stroke's)
            if (ph.releaseFrames[0].size() < 10000) { // (but where they went is the release's: release_frames)
                ph.releaseFrames[0].push_back(frameMs);
                for (int k = 0; k < 6; ++k) ph.releaseFrames[k + 1].push_back(frameSplitMs_[k]);
            }
            if (doc_.sculptor.strokeActive()) break;
            p.releasing = false;
            ph.releaseDoneMs = (nowSeconds() - p.releaseAt) * 1000.0;
            ph.faceUploads = renderer_.faceUploads(doc_.parts[size_t(doc_.activePart)].id) - ph.faceUploadsFrom;
            ph.finalizeCount = strokeFinalizeCount_;
            if (strokeEndWorkMs_ > 0.0) {
                ph.releaseEndMs = std::min(strokeEndWorkMs_, ph.releaseDoneMs);
                ph.releaseCatchUpMs = ph.releaseDoneMs - ph.releaseEndMs;
            }
            ph.stroke = perf_.lastStroke;
            ph.strokeSyncMs = perf_.lastStrokeSyncMs;
            ph.strokeFrames = perf_.lastStrokeFrames;
            strokeProbe_ = nullptr;
            strokeHitProbe_ = nullptr;
            ph.dabs = p.dabs.size();
            for (size_t i = 1; i < p.dabs.size(); ++i) ph.dabGapPx.push_back(double(glm::length(p.dabs[i] - p.dabs[i - 1])));
            ph.dabsOffModel = size_t(std::count(p.dabHits.begin(), p.dabHits.end(), uint8_t(0)));
            // SF_BENCH_DUMP=<prefix>: the positions after each stroke (<prefix>-<phase>.bin, raw floats), to compare
            // what two settings' strokes made (a result check beside the timings).
            // SF_BENCH_DUMP_PHASES="clay large,smooth": only those.
            const char* only = std::getenv("SF_BENCH_DUMP_PHASES");
            if (const char* dump = std::getenv("SF_BENCH_DUMP");
                dump && *dump && (!only || std::string(",").append(only).append(",").find(std::string(",") + spec.name + ",") != std::string::npos)) {
                std::string file = std::string(dump) + "-" + spec.name + ".bin";
                std::replace(file.begin(), file.end(), ' ', '_');
                if (std::ofstream out(file, std::ios::binary); out)
                    out.write(reinterpret_cast<const char*>(doc_.mesh.positions.data()),
                              std::streamsize(doc_.mesh.positions.size() * sizeof(glm::vec3)));
            }
            nextPhase();
            break;
        }
        // "still settled" (SF_BENCH_SETTLED=1, after "still", which is measured as always, catch-up inside it): first the coarse shading
        // the strokes left waiting (a micro level's catch-up, 30 s at most), timed on its own ("catch_up_s"), then the view at rest.
        if (std::string(spec.name) == "still settled" && ph.frameMs.empty() && ph.catchUpSeconds < 30.0 && doc_.mesh.micro &&
            doc_.mesh.micro->focus && renderer_.microPendingCoarse() > 0) {
            ph.catchUpSeconds += frameMs / 1000.0;
            p.stageStart = now;
            break;
        }
        if (spec.command && ph.commandMs < 0.0) { // once, with the last phase's work done; the next frame shows it
            const bool save = std::string(spec.command) == "save_project";
            const std::string file = p.jsonPath + ".save.sfproj";
            const double t0 = nowSeconds();
            if (save) runCommand(spec.command, {{"path", file}});
            else runCommand(spec.command, {});
            ph.commandMs = (nowSeconds() - t0) * 1000.0;
            ph.commandOk = lastCommandOk_;
            if (!ph.commandOk) p.error = std::string(spec.name) + " failed";
            if (save) {
                std::error_code ec;
                std::filesystem::remove(std::filesystem::path(std::u8string(file.begin(), file.end())), ec);
            }
            p.stageStart = p.lastFrame = t0;
            break;
        }
        if (spec.command && ph.commandShownMs < 0.0) ph.commandShownMs = (now - p.stageStart) * 1000.0;
        if (ph.frameMs.size() < 1000000 && now - p.stageStart > 0.0) {
            ph.frameMs.push_back(frameMs);
            for (int k = 0; k < 6; ++k) ph.split[k].push_back(frameSplitMs_[k]);
            if (doc_.mesh.micro && doc_.mesh.micro->focus) {
                double f[MicroFocus::kParts] = {};
                renderer_.takeFocusSplit(f);
                ph.focusSplit[0].push_back(doc_.mesh.micro->focus->lastUpdateMs());
                ph.pendingPromote.push_back(double(doc_.mesh.micro->focus->lastPending()));
                ph.pendingShade.push_back(double(renderer_.microPendingCoarse()));
                for (int k = 0; k < MicroFocus::kParts; ++k) ph.focusSplit[k + 1].push_back(f[k]);
            }
            ph.drawn.push_back(double(renderer_.lastDrawnTriangles()));
            ph.coarse.push_back(double(renderer_.coarseDrawnClusters()));
            ph.screenStrokeFrames += renderer_.screenStrokeDrawn() ? 1 : 0;
            ph.gpuMs.insert(ph.gpuMs.end(), proofGpuMs_.begin(), proofGpuMs_.end());
            proofGpuMs_.clear();
        }
        const double u = std::min(1.0, (now - p.stageStart) / spec.seconds);
        if (spec.closeUp > 0.0f) { // close-up: a slow turn of +-10 degrees about the surface point
            camera_.yaw = p.closeYaw + 0.1745f * float(std::sin(6.2831853 * u));
            perf_.framesStill = 0;
        } else if (spec.radiusPx < 0) { // still: the view at rest (nothing moves)
        } else if (spec.radiusPx <= 0 && !spec.gizmo) { // orbit: the view turns, as a drag would
            camera_.yaw = float(6.2831853 * u);
            perf_.framesStill = 0;
        } else if (p.pressed) {
            // The pointer samples since the last frame (240 a second), in the order a tablet sends them.
            while (p.lastSample + 1.0 / kPointerHz <= now) {
                p.lastSample += 1.0 / kPointerHz;
                const double su = std::min(1.0, (p.lastSample - p.stageStart) / spec.seconds);
                glm::vec2 q = strokePoint(p, su);
                if (spec.gizmo == 1) { // a figure eight from the grabbed centre
                    const double phi = 2.0 * 3.14159265358979 * 2.0 * su;
                    q = p.grabAt + p.R * glm::vec2(float(std::sin(phi)), 0.5f * float(std::sin(2.0 * phi)));
                } else if (spec.gizmo == 2) { // the grabbed point turned 135 degrees each way about the pivot, twice
                    const float a = 0.75f * 3.14159265f * float(std::sin(2.0 * 3.14159265358979 * 2.0 * su));
                    const glm::vec2 r0 = p.grabAt - glm::vec2(p.cx, p.cy);
                    q = glm::vec2(p.cx, p.cy) + glm::vec2(r0.x * std::cos(a) - r0.y * std::sin(a), r0.x * std::sin(a) + r0.y * std::cos(a));
                }
                p.samples.push_back({p.lastSample, q, p.samples.back().s + double(glm::length(q - p.samples.back().p))});
                ++ph.samples;
            }
            // How far the stroke on screen (the newest dab in this frame) trails the pointer (the newest sample).
            if (!p.dabs.empty()) {
                const glm::vec2 d = p.dabs.back();
                // Its sample: on the dab's own lap of the path (core/BenchLag.h), not a later one over the same spot.
                const size_t best = dabSampleIndex(p.samples.size(), p.dabFrom, d.x, d.y, [&](size_t i) { return p.samples[i].p; });
                p.dabFrom = best;
                ph.lagMs.push_back((now - p.samples[best].t) * 1000.0);
                spans::point("M.shown", now, p.samples[best].t);
                spans::point("M.dabs", now, double(p.dabs.size()));
                ph.lagPx.push_back(p.samples.back().s - p.samples[best].s);
                if (p.dabHits.size() == p.dabs.size() && p.dabHits.back())
                    ph.lagOnModelMs.push_back(ph.lagMs.back()), ph.lagOnModelPx.push_back(ph.lagPx.back());
            }
            if (!p.dabs.empty() || ghostHeadValid_) { // (a preview shows before the first batch is solved)
                // The same for what is on screen ahead of the solved surface: the predictive preview's head.
                const glm::vec2 h = ghostHeadValid_ ? ghostHead_ : p.dabs.back();
                size_t nearest = p.samples.size() - 1;
                float nearDist = 1e30f;
                for (size_t i = p.samples.size(); i-- > p.previewFrom && p.samples.size() - i < 2000;) {
                    const float dist = glm::length(p.samples[i].p - h);
                    if (dist < nearDist) nearDist = dist, nearest = i;
                }
                p.previewFrom = nearest;
                ph.previewLagPx.push_back(p.samples.back().s - p.samples[nearest].s);
                ph.previewLagMs.push_back((now - p.samples[nearest].t) * 1000.0);
            }
            if (p.dense && p.dabs.empty() && (spec.gizmo || spec.brush == BrushType::Move)) {
                if (p.shownFrom >= 0) {
                    ph.lagMs.push_back((now - p.samples[size_t(p.shownFrom)].t) * 1000.0);
                    ph.lagPx.push_back(p.samples.back().s - p.samples[size_t(p.shownFrom)].s);
                }
                p.shownFrom = p.sent < p.samples.size() ? double(p.sent) : -1;
            }
            // ... then the new samples go to the input handler, as the next frame's events would.
            // (each with its own time, as SDL stamps a tablet's events: the batch is handled at once, they weren't made at once)
            for (; p.sent < p.samples.size(); ++p.sent) {
                const double ago = std::max(0.0, now - p.samples[p.sent].t);
                pointerEventNs_ = SDL_GetTicksNS() - std::min<Uint64>(SDL_GetTicksNS(), Uint64(ago * 1e9));
                onMouseMove(p.samples[p.sent].p.x, p.samples[p.sent].p.y, 0.0f, 0.0f, false);
            }
            pointerEventNs_ = 0;
            if (u >= 1.0) {
                const double up = nowSeconds();
#if defined(__linux__) && !defined(__ANDROID__)
                if (std::getenv("SF_STROKE_LOG")) SDL_Log("bench: pen up at %.3f s (%s), main thread on cpu %d", double(SDL_GetTicksNS()) * 1e-9, spec.name, sched_getcpu());
#endif
                spans::point("M.penUp", spans::now(), double(p.dabs.size()));
                onMouseUp(); // places the dabs still waiting, ends the stroke (undo step, timeline)
                ph.releaseMs = (nowSeconds() - up) * 1000.0;
                p.pressed = false;
                ph.pathPx = p.samples.back().s;
                ph.seconds = now - p.stageStart;
                p.releasing = true; // (the phase ends when the stroke has: see the top of this stage)
                p.releaseAt = up;
                // SF_ORBIT_AT_PENUP=1 (claims check, bench branch only): the orbit starts at pen-up, while the stroke's last dabs land.
                if (const char* e = std::getenv("SF_ORBIT_AT_PENUP"); e && *e != '0' && p.phaseIndex + 1 < p.phases.size() &&
                                                                      p.phases[p.phaseIndex + 1].radiusPx <= 0) {
                    p.releasing = false;
                    ph.dabs = p.dabs.size();
                    nextPhase();
                }
                break;
            }
        } else {
            nextPhase(); // a stroke that couldn't begin
            break;
        }
        if (u >= 1.0 && spec.radiusPx <= 0) {
            nextPhase();
            break;
        }
        // Live numbers over the last second.
        std::vector<double> recentF, recentL, recentP;
        double span = 0;
        for (size_t i = ph.frameMs.size(); i-- > 0 && span < 1000.0;) {
            span += ph.frameMs[i];
            recentF.push_back(ph.frameMs[i]);
        }
        for (size_t i = ph.lagMs.size(); i-- > 0 && recentL.size() < recentF.size();) {
            recentL.push_back(ph.lagMs[i]);
            recentP.push_back(ph.lagPx[i]);
        }
        const Percentiles f = percentiles(recentF), l = percentiles(recentL), lp = percentiles(recentP);
        const SizeResult& r = p.results.back();
        char buf[256];
        std::snprintf(buf, sizeof buf, "%s triangles  -  %s%s", r.label.c_str(), spec.name,
                      spec.radiusPx > 0 ? (" (" + std::to_string(int(spec.radiusPx)) + " px brush)").c_str() : "");
        p.hudTitle = buf;
        std::snprintf(buf, sizeof buf, "%.0f fps   frame %.1f / %.1f / %.1f ms (p50 / p95 / p99)", span > 0 ? 1000.0 * double(recentF.size()) / span : 0.0,
                      f.p50, f.p95, f.p99);
        p.hudLine2 = buf;
        if (spec.radiusPx > 0)
            std::snprintf(buf, sizeof buf, "stroke trails pointer %.0f ms / %.0f px (p95 %.0f ms)   RAM %.1f GB   %s", l.p50, lp.p50, l.p95,
                          double(residentBytes()) / double(1u << 30), p.vsync ? "vsync on" : "vsync off");
        else
            std::snprintf(buf, sizeof buf, "orbiting   RAM %.1f GB   %s", double(residentBytes()) / double(1u << 30), p.vsync ? "vsync on" : "vsync off");
        p.hudLine3 = buf;
        break;
    }
    case Stage::Finish: {
        if (!p.vsync) SDL_GL_SetSwapInterval(App::presentInterval()), benchSwapOff_ = false;
        if (p.writer.running()) {
            if (!p.writer.finish()) p.error += (p.error.empty() ? "" : "; ") + std::string("the video couldn't be written: ") + p.writer.error();
        }
        Json root = Json::object();
        root.set("schema", "sculptforge-benchmark/1");
        Json app = Json::object();
        app.set("version", SCULPTFORGE_VERSION);
        app.set("commit", commitOrUnknown());
        root.set("sculptforge", app);
        root.set("date", isoDate());
        root.set("hardware", p.hardware);
        Json settings = Json::object();
        settings.set("vsync", p.vsync);
        settings.set("video", p.video);
        settings.set("pointer_hz", kPointerHz);
        settings.set("stroke_seconds", p.strokeSeconds);
        if (p.pack) { // a scene pack: which one (the hash is of pack.json and every scene file), and the strokes it played
            settings.set("scene", "pack-" + std::to_string(p.pack->version));
            settings.set("stroke_set", kProofPackStrokeSet);
            Json pk = Json::object();
            pk.set("name", p.pack->name);
            pk.set("version", p.pack->version);
            pk.set("sha256", p.pack->sha256);
            settings.set("pack", pk);
        } else if (!p.scene.empty()) {
            settings.set("scene", p.scene);
            settings.set("stroke_set", kProofStrokeSet);
        }
        if (const char* sim = std::getenv("SF_HW_SIMULATE"); sim && *sim) settings.set("hw_simulate", std::string(sim)); // a simulated tier says so (not in the hardware fields)
        settings.set("input", "scripted pointer samples into App::onMouseMove (the mouse / pen handler)");
        settings.set("lag", "pointer sample time to SwapWindow of the frame showing its dab (display scan-out not included)");
        settings.set("lag_on_model", "lag over the frames whose newest dab reached the surface (dabs_off_model: those that found none)");
        root.set("settings", settings);
        Json runs = Json::array(), skipped = Json::array();
        for (const SizeResult& r : p.results) {
            if (!r.skipped.empty()) {
                Json k = Json::object();
                k.set("label", r.label);
                k.set("need_mb", double(r.memory.needBytes >> 20));
                k.set("available_mb", double(r.memory.availableBytes >> 20));
                k.set("message", r.skipped);
                skipped.push(k);
                continue;
            }
            Json run = Json::object();
            run.set("label", r.label);
            if (!r.tier.empty()) run.set("tier", r.tier);
            run.set("triangles", double(r.triangles));
            run.set("vertices", double(r.vertices));
            run.set("build_seconds", std::round(r.buildSeconds * 100) / 100);
            run.set("first_frame_seconds", std::round(r.firstFrameSeconds * 100) / 100);
            if (r.shadedSeconds > 0) {
                run.set("shaded_seconds", std::round(r.shadedSeconds * 100) / 100);
                run.set("loaded_ram_mb", double(r.loadedRamBytes >> 20));
            }
            run.set("ram_mb", double(r.ramBytes >> 20));
            run.set("peak_ram_mb", double(r.peakRamBytes >> 20));
            run.set("gpu_buffers_mb", double(r.gpuBufferBytes >> 20));
            if (r.drmKb > 0) run.set("gpu_driver_mb", double((r.drmKb - std::max(0LL, r.drmBeforeKb)) >> 10)); // (fdinfo, less what the app held before)
            if (r.vramUsedKb > 0) run.set("vram_used_mb", double(r.vramUsedKb >> 10)); // (0: the driver's number never moved, as on unified memory)
            double stall = 0;
            for (const PhaseResult& ph : r.phases) stall = std::max(stall, worstStallMs(ph.frameMs, ph.releaseMs));
            run.set("worst_stall_ms", std::round(stall * 10) / 10);
            Json phases = Json::array();
            for (const PhaseResult& ph : r.phases) {
                Json j = Json::object();
                j.set("name", ph.name);
                if (!ph.brush.empty()) j.set("brush", ph.brush);
                if (!ph.command.empty()) {
                    j.set("command", ph.command);
                    j.set("command_ok", ph.commandOk);
                    j.set("command_ms", std::round(ph.commandMs * 10) / 10);
                    j.set("command_shown_ms", std::round(ph.commandShownMs * 10) / 10);
                }
                if (ph.radiusPx > 0) j.set("brush_radius_px", double(ph.radiusPx));
                j.set("worst_stall_ms", std::round(worstStallMs(ph.frameMs, ph.releaseMs) * 10) / 10);
                if (ph.radiusPx > 0) j.set("face_uploads", double(ph.faceUploads));
                j.set("seconds", std::round(ph.seconds * 100) / 100);
                j.set("frames", double(ph.frameMs.size()));
                if (ph.catchUpSeconds > 0) j.set("catch_up_s", std::round(ph.catchUpSeconds * 100) / 100);
                if (const char* tr = std::getenv("SF_BENCH_TRACE"); tr && *tr == '1') { // every frame: total, main-thread parts, Focus Detail's promote
                    Json t = Json::object();
                    auto col = [&](const char* n, const std::vector<double>& v) {
                        Json a = Json::array();
                        for (double x : v) a.push(std::round(x * 10) / 10);
                        t.set(n, a);
                    };
                    col("frame", ph.frameMs);
                    const char* names[6] = {"events", "sculpt", "ui", "upload", "draw", "swap_wait"};
                    for (int k = 0; k < 6; ++k) col(names[k], ph.split[k]);
                    if (!ph.focusSplit[0].empty()) {
                        const char* fnames[7] = {"promote", "coarse", "records", "shade_coarse", "pages", "shade_pages", "sync_all"};
                        for (int k = 0; k < 7; ++k) col(fnames[k], ph.focusSplit[k]);
                    }
                    col("drawn", ph.drawn);
                    col("pending_promote", ph.pendingPromote);
                    col("pending_shade", ph.pendingShade);
                    j.set("trace", t);
                }
                j.set("fps", ph.seconds > 0 ? std::round(double(ph.frameMs.size()) / ph.seconds * 10) / 10 : 0.0);
                j.set("frame_ms", percentilesJson(percentiles(ph.frameMs)));
                { // where the frames went (main thread; the solver thread's dabs run beside them, waits are in "sculpt")
                    Json split = Json::object();
                    const char* names[6] = {"events", "sculpt", "ui", "upload", "draw", "swap_wait"};
                    for (int k = 0; k < 6; ++k) split.set(names[k], percentilesJson(percentiles(ph.split[k])));
                    j.set("frame_split_ms", split);
                    if (!ph.releaseFrames[0].empty()) { // pen-up to release done: each frame's ms, and the parts' sums
                        Json rf = Json::object(), each = Json::array();
                        for (double ms : ph.releaseFrames[0]) each.push(std::round(ms * 10) / 10);
                        rf.set("frames", double(ph.releaseFrames[0].size()));
                        rf.set("frame_ms", each);
                        for (int k = 0; k < 6; ++k) {
                            double sum = 0;
                            for (double ms : ph.releaseFrames[k + 1]) sum += ms;
                            rf.set(std::string(names[k]) + "_sum_ms", std::round(sum * 10) / 10);
                        }
                        j.set("release_frames", rf);
                    }
                    if (!ph.focusSplit[0].empty()) { // (Focus Detail: where "upload" went)
                        Json fs = Json::object();
                        const char* fnames[7] = {"promote", "coarse", "records", "shade_coarse", "pages", "shade_pages", "sync_all"};
                        for (int k = 0; k < 7; ++k) fs.set(fnames[k], percentilesJson(percentiles(ph.focusSplit[k])));
                        j.set("focus_split_ms", fs);
                    }
                    j.set("triangles_drawn", percentilesJson(percentiles(ph.drawn)));
                    if (ph.radiusPx < 0 && !ph.drawn.empty()) { // still: what its last frame drew (after the 150 ms wait)
                        j.set("detail", ph.coarse.empty() || ph.coarse.back() == 0 ? "full" : "coarse");
                        j.set("still_triangles", ph.drawn.back());
                        if (!ph.gpuMs.empty()) j.set("still_gpu_ms", std::round(ph.gpuMs.back() * 100) / 100);
                    }
                    if (!ph.gpuMs.empty()) { // (the GPU's own work, no compositor; fewer than "frames": results that came too late)
                        j.set("gpu_ms", percentilesJson(percentiles(ph.gpuMs)));
                        j.set("gpu_frames", double(ph.gpuMs.size()));
                    }
                    j.set("render_triangle_budget", double(renderTriangleBudget()));
                    if (ph.screenStrokeFrames) j.set("screen_stroke_frames", double(ph.screenStrokeFrames));
                }
                if (ph.radiusPx > 0) {
                    if (!ph.lagMs.empty()) { // (Move drags the surface without dabs: no stroke to trail the pointer)
                        j.set("lag_ms", percentilesJson(percentiles(ph.lagMs)));
                        j.set("lag_px", percentilesJson(percentiles(ph.lagPx)));
                        // The spacing floor: a dab is placed every dabSpacingPx of path, so the newest one's pointer
                        // sample is on average half that interval old before anything is solved or drawn (at the
                        // phase's pointer speed). lag_adjusted_ms = lag_ms less it: what solving and drawing add.
                        const double speed = ph.seconds > 0 ? ph.pathPx / ph.seconds : 0.0;
                        const double floorMs = speed > 0 ? 0.5 * double(dabSpacingPx(float(ph.radiusPx), 0.15f)) / speed * 1000.0 : 0.0;
                        std::vector<double> adjusted(ph.lagMs);
                        for (double& a : adjusted) a = std::max(0.0, a - floorMs);
                        j.set("spacing_floor_ms", std::round(floorMs * 10) / 10);
                        j.set("lag_adjusted_ms", percentilesJson(percentiles(adjusted)));
                    }
                    if (!ph.lagOnModelMs.empty()) j.set("lag_on_model_ms", percentilesJson(percentiles(ph.lagOnModelMs)));
                    if (!ph.lagOnModelPx.empty()) j.set("lag_on_model_px", percentilesJson(percentiles(ph.lagOnModelPx)));
                    j.set("dabs", double(ph.dabs));
                    j.set("dabs_off_model", double(ph.dabsOffModel));
                    if (!ph.dabGapPx.empty()) {
                        const double target = double(dabSpacingPx(float(ph.radiusPx), 0.15f));
                        j.set("dab_spacing_px", std::round(target * 100) / 100);
                        j.set("dab_gap_px", percentilesJson(percentiles(ph.dabGapPx)));
                        j.set("dab_gaps_over_1_5x", double(std::count_if(ph.dabGapPx.begin(), ph.dabGapPx.end(),
                                                                         [&](double g) { return g > 1.5 * target; })));
                        j.set("dab_gaps_over_radius", double(std::count_if(ph.dabGapPx.begin(), ph.dabGapPx.end(),
                                                                           [&](double g) { return g > double(ph.radiusPx); })));
                    }
                    j.set("path_radius_px", std::round(double(ph.pathRadiusPx)));
                    j.set("path_laps", std::round(ph.pathLaps * 100) / 100);
                    if (ph.pathUpright) j.set("path_upright", true);
                    j.set("pointer_samples", double(ph.samples));
                    j.set("path_px", std::round(ph.pathPx));
                    j.set("release_ms", std::round(ph.releaseMs * 10) / 10);
                    j.set("release_done_ms", std::round(ph.releaseDoneMs * 10) / 10);
                    if (ph.releaseEndMs >= 0) {
                        j.set("release_catchup_ms", std::round(ph.releaseCatchUpMs * 10) / 10);
                        j.set("release_end_ms", std::round(ph.releaseEndMs * 10) / 10);
                        j.set("finalize_count", double(ph.finalizeCount));
                    }
                    if (ph.stroke.dabs > 0) { // where the stroke's time went, beside frame_split_ms (which is the main thread's)
                        Json t = Json::object();
                        t.set("kernel", std::round(ph.stroke.kernelMs * 10) / 10);
                        t.set("normals", std::round(ph.stroke.normalsMs * 10) / 10);
                        t.set("bvh", std::round(ph.stroke.bvhMs * 10) / 10);
                        t.set("dynamic_topology", std::round(ph.stroke.remeshMs * 10) / 10);
                        t.set("uploads", std::round(ph.strokeSyncMs * 10) / 10);
                        t.set("upload_frames", double(ph.strokeFrames));
                        t.set("vertices_moved", double(ph.stroke.vertices));
                        j.set("stroke_work_ms", t);
                    }
                    if (!p.pack) { // (a pack's result goes into an issue form: 65,536 characters for three scenes)
                        if (!ph.dabToScreenMs.empty()) j.set("dab_to_screen_ms", percentilesJson(percentiles(ph.dabToScreenMs)));
                        j.set("dabs_to_screen", double(ph.dabToScreenMs.size()) + (ph.firstDabToScreenMs >= 0.0 ? 1.0 : 0.0));
                        if (ph.firstDabToScreenMs >= 0.0) j.set("first_dab_to_screen_ms", std::round(ph.firstDabToScreenMs * 100) / 100);
                        j.set("preview_lag_ms", percentilesJson(percentiles(ph.previewLagMs)));
                    }
                    j.set("preview_lag_px", percentilesJson(percentiles(ph.previewLagPx)));
                    j.set("pointer_speed_px_s", ph.seconds > 0 ? std::round(ph.pathPx / ph.seconds) : 0.0);
                } else if (ph.gizmo) { // a Gizmo drag (SF_BENCH_DENSE): how far behind the pointer, and letting go
                    if (!ph.lagMs.empty()) j.set("lag_ms", percentilesJson(percentiles(ph.lagMs)));
                    j.set("pointer_samples", double(ph.samples));
                    j.set("release_ms", std::round(ph.releaseMs * 10) / 10);
                    j.set("release_done_ms", std::round(ph.releaseDoneMs * 10) / 10);
                    if (ph.releaseEndMs >= 0) {
                        j.set("release_catchup_ms", std::round(ph.releaseCatchUpMs * 10) / 10);
                        j.set("release_end_ms", std::round(ph.releaseEndMs * 10) / 10);
                        j.set("finalize_count", double(ph.finalizeCount));
                    }
                }
                phases.push(j);
            }
            run.set("phases", phases);
            runs.push(run);
        }
        root.set("runs", runs);
        if (skipped.size() > 0) root.set("skipped", skipped); // (a result with skipped scenes isn't published)
        if (p.video) root.set("video", std::filesystem::path(p.videoPath).filename().string());
        if (!p.error.empty()) root.set("notes", p.error);
        {
            std::ofstream f(std::filesystem::path(std::u8string(p.jsonPath.begin(), p.jsonPath.end())));
            // (A pack result is pasted into an issue form, whose text box holds 65,536 characters: no indentation.)
            f << root.dump(!p.pack) << "\n";
            if (!f) p.error += (p.error.empty() ? "" : "; ") + ("couldn't write " + p.jsonPath);
        }
        // A summary on the terminal too.
        std::printf("SculptForge %s (%s) proof mode%s%s on %s | %s\n", SCULPTFORGE_VERSION, commitOrUnknown(),
                    p.scene.empty() ? "" : ", scene ", p.scene.c_str(), root["hardware"]["cpu"].asString().c_str(), p.gpu.c_str());
        for (const SizeResult& r : p.results) {
            if (!r.skipped.empty()) {
                std::printf("  %s\n", r.skipped.c_str());
                continue;
            }
            std::printf("  %-5s %.1fM triangles: built / opened %.2f s, first frame %.2f s", r.label.c_str(), double(r.triangles) / 1e6,
                        r.buildSeconds, r.firstFrameSeconds);
            if (r.shadedSeconds > 0) std::printf(", fully shaded %.2f s (RAM then %zu MB)", r.shadedSeconds, r.loadedRamBytes >> 20);
            std::printf("\n");
            std::printf("  %-5s peak RAM %zu MB, GPU buffers %zu MB%s, worst stall %.0f ms\n", r.label.c_str(), r.peakRamBytes >> 20,
                        r.gpuBufferBytes >> 20,
                        (std::string(r.vramUsedKb > 0 ? ", driver VRAM used " + std::to_string(r.vramUsedKb >> 10) + " MB" : "") +
                         (r.drmKb > 0 ? ", driver GPU memory " + std::to_string((r.drmKb - std::max(0LL, r.drmBeforeKb)) >> 10) + " MB" : ""))
                            .c_str(),
                        [&] { double w = 0; for (const PhaseResult& ph : r.phases) w = std::max(w, worstStallMs(ph.frameMs, ph.releaseMs)); return w; }());
            for (const PhaseResult& ph : r.phases) {
                const Percentiles f = percentiles(ph.frameMs), l = percentiles(ph.lagMs), lp = percentiles(ph.lagPx);
                std::printf("  %-5s %-19s %6.1f fps  frame p50 %5.1f p95 %5.1f p99 %5.1f ms", r.label.c_str(), ph.name.c_str(),
                            ph.seconds > 0 ? double(ph.frameMs.size()) / ph.seconds : 0.0, f.p50, f.p95, f.p99);
                std::printf("  stall %5.0f ms", worstStallMs(ph.frameMs, ph.releaseMs));
                if (ph.radiusPx > 0)
                    std::printf("  trails %4.0f ms / %4.0f px (p95 %4.0f ms / %4.0f px), preview %4.0f px, release %.0f ms (done %.0f ms)",
                                l.p50, lp.p50, l.p95, lp.p95, percentiles(ph.previewLagPx).p50, ph.releaseMs, ph.releaseDoneMs);
                std::printf("\n");
            }
        }
        std::printf("Result: %s%s%s\n", p.jsonPath.c_str(), p.video ? "\nVideo: " : "", p.video ? p.videoPath.c_str() : "");
        if (!p.error.empty()) std::printf("Note: %s\n", p.error.c_str());
        std::fflush(stdout);
        p.stage = Stage::Results;
        if (p.cli) running_ = false;
        status_ = "Benchmark finished: " + p.jsonPath;
        break;
    }
    default:
        break;
    }
}

} // namespace sf
