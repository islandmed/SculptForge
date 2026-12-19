// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai/RenderBlender.h"

#include "core/Commands.h"
#include "core/ManagedPolicy.h"
#include "core/Parts.h"
#include "io/UsdIO.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <thread>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace sf::assets {
extern const unsigned char sfRenderPy[];
extern const unsigned long long sfRenderPy_size;
} // namespace sf::assets

namespace sf::renderbridge::blender {

namespace fs = std::filesystem;

namespace {

fs::path u8path(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
std::string pathString(const fs::path& p) {
    const auto s = p.u8string();
    return std::string(s.begin(), s.end());
}
std::string upper(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return char(std::toupper(c)); });
    return s;
}
std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    return s;
}
bool contains(const std::string& s, const char* part) { return s.find(part) != std::string::npos; }

std::string num(double v) {
    if (!std::isfinite(v)) v = 0.0;
    char buf[40];
    std::snprintf(buf, sizeof buf, "%.9g", v);
    return buf;
}

} // namespace

// --- Version, paths ---

std::string Version::str() const {
    return std::to_string(major) + "." + std::to_string(minor) + (patch > 0 ? "." + std::to_string(patch) : "");
}

Version parseVersion(const std::string& text) {
    Version v;
    const size_t at = text.find("Blender ");
    if (at == std::string::npos) return v;
    const char* p = text.c_str() + at + 8;
    char* end = nullptr;
    const long major = std::strtol(p, &end, 10);
    if (end == p || *end != '.' || major <= 0 || major > 999) return v;
    p = end + 1;
    const long minor = std::strtol(p, &end, 10);
    if (end == p || minor < 0 || minor > 999) return v;
    long patch = 0;
    if (*end == '.') {
        p = end + 1;
        patch = std::strtol(p, &end, 10);
        if (end == p || patch < 0 || patch > 999) patch = 0;
    }
    v.major = int(major);
    v.minor = int(minor);
    v.patch = int(patch);
    return v;
}

namespace {

// Folders named blender-4.2.1-linux-x64, Blender 4.4, Blender4.2 ...: the version in the name, for ordering.
Version versionInName(const std::string& name) {
    for (size_t i = 0; i + 2 < name.size(); ++i)
        if (std::isdigit(static_cast<unsigned char>(name[i])) && name.find('.', i) != std::string::npos) {
            Version v = parseVersion("Blender " + name.substr(i));
            if (v.valid()) return v;
        }
    return {};
}

bool newer(const Version& a, const Version& b) {
    if (a.major != b.major) return a.major > b.major;
    if (a.minor != b.minor) return a.minor > b.minor;
    return a.patch > b.patch;
}

// The entries of `dir` whose names start with `prefix` (case-insensitive), newest version first, each as dir/name/<tail>.
void collect(std::vector<std::string>& out, const std::string& dir, const std::string& prefix, const fs::path& tail) {
    if (dir.empty()) return;
    std::error_code ec;
    std::vector<std::pair<Version, fs::path>> found;
    for (fs::directory_iterator it(u8path(dir), ec), end; !ec && it != end; it.increment(ec)) {
        const std::string name = pathString(it->path().filename());
        if (lower(name).rfind(lower(prefix), 0) != 0) continue;
        found.emplace_back(versionInName(name), it->path() / tail);
    }
    std::stable_sort(found.begin(), found.end(), [](const auto& a, const auto& b) { return newer(a.first, b.first); });
    for (const auto& f : found) out.push_back(pathString(f.second));
}

} // namespace

std::vector<std::string> candidatePaths(const Dirs& d) {
    std::vector<std::string> out;
    // Linux: a distribution package, a snap, a download unpacked in /opt or the home folder.
    out.push_back("/usr/bin/blender");
    out.push_back("/usr/local/bin/blender");
    out.push_back("/snap/bin/blender");
    collect(out, d.opt, "blender", "blender");
    if (!d.home.empty()) {
        collect(out, d.home, "blender", "blender");
        collect(out, pathString(u8path(d.home) / "Applications"), "blender", "blender");
        collect(out, pathString(u8path(d.home) / "apps"), "blender", "blender");
    }
    // macOS: /Applications/Blender.app (also numbered copies) and ~/Applications.
    collect(out, d.applications, "blender", fs::path("Contents") / "MacOS" / "Blender");
    if (!d.home.empty()) collect(out, pathString(u8path(d.home) / "Applications"), "blender", fs::path("Contents") / "MacOS" / "Blender");
    // Windows: the installer's Blender Foundation folder (also the 32-bit one), the per-user folder, Steam.
    for (const std::string& pf : {d.programFiles, d.programFilesX86, d.localAppData}) {
        if (pf.empty()) continue;
        collect(out, pathString(u8path(pf) / "Blender Foundation"), "blender", "blender.exe");
        collect(out, pathString(u8path(pf) / "Programs" / "Blender Foundation"), "blender", "blender.exe");
    }
    for (const std::string& pf : {d.programFiles, d.programFilesX86})
        if (!pf.empty()) out.push_back(pathString(u8path(pf) / "Steam" / "steamapps" / "common" / "Blender" / "blender.exe"));
    return out;
}

std::string foundBlender() {
    auto env = [](const char* n) {
        const char* v = std::getenv(n);
        return std::string(v ? v : "");
    };
    Dirs d;
#if defined(_WIN32)
    d.home = env("USERPROFILE");
    d.programFiles = env("ProgramFiles");
    d.programFilesX86 = env("ProgramFiles(x86)");
    d.localAppData = env("LOCALAPPDATA");
#else
    d.home = env("HOME");
#endif
    std::vector<std::string> list;
    const std::string onPath =
#if defined(_WIN32)
        ai::findOnPath("blender.exe");
#else
        ai::findOnPath("blender");
#endif
    if (!onPath.empty()) {
        std::error_code ec;
        const fs::path abs = fs::absolute(u8path(onPath), ec);
        list.push_back(ec ? onPath : pathString(abs));
    }
    for (const std::string& c : candidatePaths(d)) list.push_back(c);
    std::error_code ec;
    for (const std::string& c : list)
        if (fs::is_regular_file(u8path(c), ec)) return c;
    return {};
}

std::string resolveProgram(const std::string& chosen) {
    std::error_code ec;
    const fs::path p = u8path(chosen);
    if (lower(pathString(p.extension())) == ".app" && fs::is_directory(p, ec)) {
        const fs::path inner = p / "Contents" / "MacOS" / "Blender";
        if (fs::is_regular_file(inner, ec)) return pathString(inner);
    }
    return chosen;
}

const char* lookId(Look l) {
    return l == Look::Rim ? "rim" : l == Look::Outdoor ? "outdoor" : l == Look::StudioClay ? "studio_clay" : "studio";
}
const char* lookLabel(Look l) {
    return l == Look::Rim ? "Rim" : l == Look::Outdoor ? "Outdoor" : l == Look::StudioClay ? "Studio clay" : "Studio";
}
bool parseLook(const std::string& id, Look& l) {
    if (id == "studio") l = Look::Studio;
    else if (id == "rim") l = Look::Rim;
    else if (id == "outdoor") l = Look::Outdoor;
    else if (id == "studio_clay") l = Look::StudioClay;
    else return false;
    return true;
}

// --- Pieces ---

std::string jobJson(const Request& r) {
    const View& v = r.view;
    const bool turntable = r.mode == Mode::Turntable;
    std::string s = "{\n";
    s += "  \"format\": \"sculptforge-render-job\",\n  \"version\": 1,\n";
    s += std::string("  \"mode\": \"") + (turntable ? "turntable" : "still") + "\",\n";
    s += std::string("  \"preset\": \"") + lookId(r.look) + "\",\n";
    if (r.lighting.worldType == "hdri") { // (the environment's light as numbers: Blender never reads the image)
        const std::array<glm::vec3, 9> sh = environmentRadiance(r.lighting.environment);
        s += lightingJobFields(r.lighting, &sh);
    } else {
        s += lightingJobFields(r.lighting);
    }
    s += "  \"frames\": " + std::to_string(turntable ? std::clamp(r.frames, 2, kMaxFrames) : 1) + ",\n";
    s += "  \"width\": " + std::to_string(std::clamp(r.width, 16, kMaxSide)) + ",\n";
    s += "  \"height\": " + std::to_string(std::clamp(r.height, 16, kMaxSide)) + ",\n";
    s += "  \"camera\": [";
    for (int c = 0; c < 4; ++c)
        for (int row = 0; row < 4; ++row) s += (c || row ? ", " : "") + num(v.cameraToWorld[c][row]); // column-major, as glm
    s += "],\n";
    s += std::string("  \"ortho\": ") + (v.ortho ? "true" : "false") + ",\n";
    s += "  \"fov\": " + num(std::clamp(double(v.fovY), 0.01, 3.0)) + ",\n";
    s += "  \"ortho_half_height\": " + num(std::max(double(v.orthoHalfHeight), 1e-4)) + ",\n";
    s += "  \"shift\": [" + num(std::clamp(double(v.shift.x), -4.0, 4.0)) + ", " + num(std::clamp(double(v.shift.y), -4.0, 4.0)) + "],\n";
    const double nearClip = std::max(double(v.nearClip), 1e-5), farClip = std::max(double(v.farClip), nearClip * 2.0);
    s += "  \"near\": " + num(nearClip) + ",\n  \"far\": " + num(farClip) + ",\n";
    s += "  \"bbox_min\": [" + num(r.boxMin.x) + ", " + num(r.boxMin.y) + ", " + num(r.boxMin.z) + "],\n";
    s += "  \"bbox_max\": [" + num(r.boxMax.x) + ", " + num(r.boxMax.y) + ", " + num(r.boxMax.z) + "]\n}\n";
    return s;
}

std::vector<std::string> blenderArgs(const std::string& jobFolder) {
    const std::string script = pathString(u8path(jobFolder) / "render.py");
    return {"-b", "--factory-startup", "--disable-autoexec", "-noaudio", "--python-exit-code", "2", "--python", script, "--",
            jobFolder};
}

std::vector<std::string> blenderEnvironment(const std::vector<std::string>& envIn, const std::string& jobFolder) {
    std::vector<std::string> out;
    for (const std::string& e : cleanEnvironment(envIn)) {
        const size_t eq = e.find('=');
        const std::string name = upper(e.substr(0, eq));
        if (name.rfind("PYTHON", 0) == 0 || name.rfind("BLENDER", 0) == 0) continue;
        if (name == "TMPDIR" || name == "TMP" || name == "TEMP") continue;
        out.push_back(e);
    }
    const std::string tmp = pathString(u8path(jobFolder) / "tmp");
    for (const char* name : {"TMPDIR", "TMP", "TEMP"}) out.push_back(std::string(name) + "=" + tmp);
    return out;
}

std::string failureMessage(int code, const std::string& tail, const Version& version) {
    const std::string log = tail.empty() ? std::string() : ":\n" + tail;
    const std::string v = version.valid() ? " " + version.str() : std::string();
    switch (code) {
    case 3: return "This Blender" + v + " has no Eevee engine" + log;
    case 5: return "Blender refused the render job file (a SculptForge bug; please report it)" + log;
    case 6: return "Blender couldn't read the scene" + log;
    default: break;
    }
    const std::string low = lower(tail);
    const bool gpu = contains(low, "gpu") || contains(low, "opengl") || contains(low, "egl") || contains(low, "display") ||
                     contains(low, "glx") || contains(low, "vulkan");
    if (code == 4 || (code != 2 && gpu))
        return "Eevee needs a GPU, and Blender can't use one here (a headless Linux machine has no display or EGL). Use a "
               "Hydra renderer here, or render on a machine with a GPU" +
               log;
    return "Blender" + v + " stopped with exit code " + std::to_string(code) + log;
}

bool validOutputName(const std::string& name) {
    if (name == "still.png") return true;
    if (name.size() != 14 || name.compare(0, 6, "frame_") != 0 || name.compare(10, 4, ".png") != 0) return false;
    for (int i = 6; i < 10; ++i)
        if (!std::isdigit(static_cast<unsigned char>(name[size_t(i)]))) return false;
    return name != "frame_0000.png";
}

std::string scriptText() {
    return std::string(reinterpret_cast<const char*>(assets::sfRenderPy), size_t(assets::sfRenderPy_size));
}

// --- Reading back ---

bool readJobFile(const std::string& path, std::string& bytes, std::string& error, size_t maxBytes) {
    bytes.clear();
#if defined(_WIN32)
    const std::wstring wide = u8path(path).wstring();
    HANDLE h = CreateFileW(wide.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr); // (a link is opened as the link)
    if (h == INVALID_HANDLE_VALUE) return (error = "Can't read " + path, false);
    BY_HANDLE_FILE_INFORMATION info{};
    const bool plain = GetFileInformationByHandle(h, &info) &&
                       !(info.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_DEVICE));
    const unsigned long long size = (static_cast<unsigned long long>(info.nFileSizeHigh) << 32) | info.nFileSizeLow;
    if (!plain || size > maxBytes) {
        CloseHandle(h);
        return (error = plain ? "The render file is too large: " + path : "Not a plain file (refused): " + path, false);
    }
    bytes.resize(size_t(size));
    size_t got = 0;
    while (got < bytes.size()) {
        DWORD n = 0;
        if (!ReadFile(h, bytes.data() + got, DWORD(std::min<size_t>(bytes.size() - got, 1u << 24)), &n, nullptr) || n == 0) break;
        got += n;
    }
    CloseHandle(h);
    bytes.resize(got);
    return true;
#else
    const int fd = ::open(path.c_str(), O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK); // (a link or a pipe never blocks us)
    if (fd < 0) return (error = "Can't read " + path, false);
    struct stat st{};
    if (::fstat(fd, &st) != 0 || !S_ISREG(st.st_mode)) {
        ::close(fd);
        return (error = "Not a plain file (refused): " + path, false);
    }
    if (st.st_size < 0 || size_t(st.st_size) > maxBytes) {
        ::close(fd);
        return (error = "The render file is too large: " + path, false);
    }
    bytes.resize(size_t(st.st_size));
    size_t got = 0;
    while (got < bytes.size()) {
        const ssize_t n = ::read(fd, bytes.data() + got, bytes.size() - got);
        if (n <= 0) break;
        got += size_t(n);
    }
    ::close(fd);
    bytes.resize(got);
    return true;
#endif
}

bool decodeJobImage(const std::string& bytes, Image& out, std::string& error, int maxSide) {
    constexpr int kMaxSidePx = 16384;
    const auto* data = reinterpret_cast<const unsigned char*>(bytes.data());
    int w = 0, h = 0;
    if (!Image::dimensions(data, bytes.size(), w, h)) return (error = "The render is not a PNG image", false);
    if (w > kMaxSidePx || h > kMaxSidePx) return (error = "The render is larger than 16384 pixels a side", false);
    Image full;
    if (!Image::decode(data, bytes.size(), full, error)) return false;
    out = maxSide > 0 ? full.downscaled(maxSide) : std::move(full);
    return true;
}

// --- Blender ---

namespace {

// The run of one short Blender command (the version); the tmp folder is the job's.
bool fingerprintMatches(const std::string& path, const std::string& expected) {
    return !expected.empty() && fileFingerprint(path) == expected;
}

const char* kChanged = "Blender changed since you confirmed it: confirm it again (Preferences > Render bridge) before it runs";

bool startBlender(ai::ChildProcess& child, const std::string& blender, const std::vector<std::string>& args, const std::string& log,
                  const std::vector<std::string>& env, const std::string& folder, std::string& error) {
    std::string program;
    std::vector<std::string> prefix;
    if (!launchFor(blender, program, prefix, error)) return false;
    if (!prefix.empty()) return (error = "Blender must be a program, not a script", false); // (a Python script is not Blender)
    std::error_code ec;
    fs::create_directories(u8path(folder) / "tmp", ec);
    child.setEnvironment(blenderEnvironment(env, folder));
    return child.start(program, args, log, {}, error);
}

} // namespace

Info probe(const std::string& blender, const std::string& expectedSha, const std::vector<std::string>& env) {
    Info info;
    std::string why;
    if (!policy::renderBridgeAllowed(&why)) return (info.error = why, info);
    if (blender.empty()) return (info.error = "Blender is not set up (Preferences > Render bridge)", info);
    std::error_code ec;
    if (!fs::is_regular_file(u8path(blender), ec)) return (info.error = "Blender is missing: " + blender, info);
    if (!fingerprintMatches(blender, expectedSha)) return (info.error = kChanged, info); // (before anything runs)
    std::string err;
    const std::string folder = makeJobFolder(err);
    if (folder.empty()) return (info.error = err, info);
    const std::string log = pathString(u8path(folder) / "version.log");
    ai::ChildProcess child;
    if (!startBlender(child, blender, {"--version"}, log, env, folder, err)) return (info.error = err, info);
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(20);
    while (child.running() && std::chrono::steady_clock::now() < until) std::this_thread::sleep_for(std::chrono::milliseconds(20));
    if (child.running()) {
        child.kill();
        return (info.error = "Blender didn't answer --version within 20 seconds", info);
    }
    std::string text;
    {
        std::string readErr;
        readJobFile(log, text, readErr, size_t(1) << 20);
    }
    info.version = parseVersion(text);
    if (!info.version.valid()) {
        const std::string tail = logTail(log, 4);
        info.error = "That program isn't Blender (it didn't say which version it is)" + (tail.empty() ? std::string() : ":\n" + tail);
        return info;
    }
    if (!info.version.supported()) {
        info.error = "Blender " + info.version.str() + " is too old: Eevee rendering needs Blender " + std::to_string(kMinMajor) +
                     "." + std::to_string(kMinMinor) + " or newer";
        return info;
    }
    info.ok = true;
    return info;
}

// --- A render ---

Job::~Job() {
    if (prepare_.valid()) prepare_.wait();
    if (child_) child_->kill();
}

bool Job::start(const std::string& blender, const std::string& trustedSha, const Info& info, const Request& r,
                const std::vector<MeshObjectRef>& meshes, const std::string& name, const std::vector<std::string>& envEntries,
                std::string& error) {
    if (state_ == State::Running) return (error = "A render is already running", false);
    std::string why;
    if (!policy::renderBridgeAllowed(&why)) return (error = why, false);
    error_.clear();
    still_.clear();
    paths_.clear();
    framesDone_ = 0;
    if (meshes.empty()) return (error = "Nothing visible to render", false);
    if (!info.ok) return (error = info.error.empty() ? "Blender is not ready" : info.error, false);
    if (r.width < 16 || r.height < 16 || r.width > kMaxSide || r.height > kMaxSide)
        return (error = "Eevee renders are 16 to " + std::to_string(kMaxSide) + " pixels a side", false);
    std::error_code ec;
    if (blender.empty() || !fs::is_regular_file(u8path(blender), ec)) return (error = "Blender is missing: " + blender, false);
    if (!fingerprintMatches(blender, trustedSha)) return (error = kChanged, false); // (and again on the worker, right before the spawn)
    std::string program;
    std::vector<std::string> prefix;
    if (!launchFor(blender, program, prefix, error)) return false;
    folder_ = makeJobFolder(error);
    if (folder_.empty()) return false;
    const fs::path dir = u8path(folder_);
    mode_ = r.mode;
    frames_ = r.mode == Mode::Turntable ? std::clamp(r.frames, 2, kMaxFrames) : 1;
    timeLimitSeconds = r.mode == Mode::Turntable ? 45.0 * 60.0 : 15.0 * 60.0;
    log_ = pathString(dir / "render.log");
    version_ = info.version;
    std::vector<MeshObjectRef> copies = meshes;
    for (MeshObjectRef& m : copies)
        if (m.mesh && m.instanceOf < 0) {
            m.owned = std::make_shared<const Mesh>(*m.mesh);
            m.mesh = m.owned.get();
        }
    for (MeshObjectRef& m : copies)
        if (m.instanceOf >= 0 && size_t(m.instanceOf) < copies.size()) m.mesh = copies[size_t(m.instanceOf)].mesh;
    child_ = std::make_unique<ai::ChildProcess>();
    ai::ChildProcess* child = child_.get();
    const std::string json = jobJson(r), script = scriptText(), folder = folder_, log = log_;
    const std::vector<std::string> args = blenderArgs(folder_);
    prepare_ = std::async(std::launch::async, [=, copies = std::move(copies)]() -> std::string {
        std::string err;
        if (!saveUsd(pathString(dir / "scene.usda"), copies, nullptr, name, err)) return err;
        if (!writeFileBytes(pathString(dir / "job.json"), json) || !writeFileBytes(pathString(dir / "render.py"), script))
            return "Can't write the render job in " + folder;
        if (!fingerprintMatches(blender, trustedSha)) return kChanged; // right before the spawn
        if (!startBlender(*child, blender, args, log, envEntries, folder, err)) return err;
        return {};
    });
    started_ = progressAt_ = countedAt_ = std::chrono::steady_clock::now();
    state_ = State::Running;
    return true;
}

int Job::countFrames() const {
    int n = 0;
    std::error_code ec;
    for (fs::directory_iterator it(u8path(folder_), ec), end; !ec && it != end; it.increment(ec)) {
        const std::string name = pathString(it->path().filename());
        if (name != "still.png" && validOutputName(name)) ++n;
    }
    return n;
}

State Job::poll() {
    if (state_ != State::Running || !child_) return state_;
    const auto now = std::chrono::steady_clock::now();
    if (prepare_.valid()) {
        if (prepare_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return state_;
        const std::string err = prepare_.get();
        if (!err.empty()) {
            ended_ = now;
            state_ = State::Failed;
            error_ = err;
            child_.reset();
            return state_;
        }
        progressAt_ = now;
    }
    if (child_->running()) {
        if (mode_ == Mode::Turntable && now - countedAt_ > std::chrono::milliseconds(250)) { // (a directory listing, not per frame)
            countedAt_ = now;
            const int n = countFrames();
            if (n > framesDone_) progressAt_ = now;
            framesDone_ = n;
        }
        if (elapsedSeconds() > timeLimitSeconds) {
            child_->kill();
            state_ = State::Failed;
            ended_ = now;
            error_ = "The render took longer than " + std::to_string(int(timeLimitSeconds / 60)) + " minutes and was stopped";
        } else if (mode_ == Mode::Turntable && std::chrono::duration<double>(now - progressAt_).count() > stallSeconds) {
            child_->kill();
            state_ = State::Failed;
            ended_ = now;
            error_ = "Blender wrote no new frame for " + std::to_string(int(stallSeconds / 60)) + " minutes and was stopped";
        }
        return state_;
    }
    ended_ = now;
    const int code = child_->exitCode();
    // The result: only the files we name, plain ones (a link or anything else Blender left is not ours to follow).
    std::vector<std::string> found;
    bool complete = false;
    auto plain = [](const fs::path& p) {
        std::error_code ec;
        const auto st = fs::symlink_status(p, ec);
        return !ec && fs::is_regular_file(st) && fs::file_size(p, ec) > 0;
    };
    if (mode_ == Mode::Still) {
        const fs::path p = u8path(folder_) / "still.png";
        if (plain(p)) found.push_back(pathString(p));
        complete = found.size() == 1;
    } else {
        for (int i = 1; i <= frames_; ++i) {
            char nm[24];
            std::snprintf(nm, sizeof nm, "frame_%04d.png", i);
            const fs::path p = u8path(folder_) / nm;
            if (plain(p)) found.push_back(pathString(p));
        }
        framesDone_ = int(found.size());
        complete = int(found.size()) == frames_;
    }
    if (code == 0 && complete) {
        state_ = State::Done;
        if (mode_ == Mode::Still) still_ = found.front();
        else paths_ = std::move(found);
    } else {
        state_ = State::Failed;
        const std::string tail = logTail(log_);
        if (code != 0) error_ = failureMessage(code, tail, version_);
        else error_ = std::string(mode_ == Mode::Still ? "Blender wrote no image" : "Blender wrote only " + std::to_string(found.size()) +
                                                                                       " of " + std::to_string(frames_) + " frames") +
                      (tail.empty() ? "" : ":\n" + tail);
    }
    child_.reset();
    return state_;
}

void Job::cancel() {
    if (state_ != State::Running) return;
    if (prepare_.valid()) prepare_.wait();
    if (child_) child_->kill();
    child_.reset();
    ended_ = std::chrono::steady_clock::now();
    state_ = State::Cancelled;
}

double Job::elapsedSeconds() const {
    if (state_ == State::Idle) return 0.0;
    const auto end = state_ == State::Running ? std::chrono::steady_clock::now() : ended_;
    return std::chrono::duration<double>(end - started_).count();
}

// --- FrameStrip ---

FrameStrip::~FrameStrip() {
    cancel_.store(true);
    if (worker_.valid()) worker_.wait();
}

void FrameStrip::start(std::vector<std::string> frames, std::string dir, std::string name) {
    cancel_.store(true);
    if (worker_.valid()) worker_.wait();
    cancel_.store(false);
    {
        std::lock_guard lock(mutex_);
        previews_.assign(frames.size(), nullptr);
        error_.clear();
        folder_.clear();
    }
    running_.store(true);
    // The folder name is decided here (the first free "<name>_NNNN"), so the window can name it at once.
    const std::string base = usdIdentifier(name.empty() ? "render" : name);
    std::string chosen;
    {
        std::error_code ec;
        fs::create_directories(u8path(dir), ec);
        for (int k = 1; k < 100000 && chosen.empty(); ++k) {
            char suffix[16];
            std::snprintf(suffix, sizeof suffix, "_%04d", k);
            const fs::path candidate = u8path(dir) / u8path(base + suffix);
            if (!fs::exists(candidate, ec) && fs::create_directory(candidate, ec)) chosen = pathString(candidate);
        }
    }
    if (chosen.empty()) {
        std::lock_guard lock(mutex_);
        error_ = "Can't create a folder for the frames in " + dir;
        running_.store(false);
        return;
    }
    {
        std::lock_guard lock(mutex_);
        folder_ = chosen;
    }
    worker_ = std::async(std::launch::async, [this, frames = std::move(frames), chosen] {
        int side = 1024;
        for (size_t i = 0; i < frames.size() && !cancel_.load(); ++i) {
            std::string bytes, err;
            if (!readJobFile(frames[i], bytes, err)) {
                std::lock_guard lock(mutex_);
                error_ = err;
                break;
            }
            const std::string target = pathString(u8path(chosen) / u8path(pathString(u8path(frames[i]).filename())));
            if (!writeFileBytes(target, bytes)) {
                std::lock_guard lock(mutex_);
                error_ = "Can't save the frames in " + chosen;
                break;
            }
            Image full;
            if (!decodeJobImage(bytes, full, err)) {
                std::lock_guard lock(mutex_);
                error_ = err;
                break;
            }
            bytes.clear();
            bytes.shrink_to_fit();
            if (i == 0) { // all previews together stay under ~64 MB: fewer pixels each when there are many frames
                const double budget = 64.0 * 1024.0 * 1024.0 / (4.0 * double(frames.size()));
                const double longSide = double(std::max(full.width, full.height));
                side = int(std::min(1024.0, longSide));
                const double k = double(side) / longSide, pixels = double(full.width) * double(full.height) * k * k;
                if (pixels > budget) side = std::max(96, int(double(side) * std::sqrt(budget / pixels)));
            }
            auto preview = std::make_shared<const Image>(full.downscaled(side));
            std::lock_guard lock(mutex_);
            previews_[i] = std::move(preview);
        }
        running_.store(false);
    });
}

int FrameStrip::ready() const {
    std::lock_guard lock(mutex_);
    int n = 0;
    for (const auto& p : previews_) n += p != nullptr;
    return n;
}

int FrameStrip::total() const {
    std::lock_guard lock(mutex_);
    return int(previews_.size());
}

std::shared_ptr<const Image> FrameStrip::frame(int i) const {
    std::lock_guard lock(mutex_);
    return i >= 0 && size_t(i) < previews_.size() ? previews_[size_t(i)] : nullptr;
}

std::string FrameStrip::error() const {
    std::lock_guard lock(mutex_);
    return error_;
}

// --- sculptforge-cli ---

CommandResult renderForCli(Document& doc, const Args& a, const CliRun& run) {
    std::string why;
    if (!policy::renderBridgeAllowed(&why)) return {false, why};
    const Settings& s = run.settings;
    const bool typed = !run.overrideBlender.empty();
    const std::string blender = typed ? run.overrideBlender : s.blender;
    if (blender.empty())
        return {false, "No Blender is set up (Preferences > Render bridge in the app, or sculptforge-cli --blender PATH)"};
    // The Blender confirmed in the app, or the one a person typed for this run (its fingerprint is taken now: the choice is the yes).
    const std::string sha = typed ? fileFingerprint(blender) : s.blenderSha256;
    if (!typed && !s.blenderTrusted()) return {false, kChanged};
    const std::vector<std::string> envEntries = ai::currentEnvironment();
    const Info info = probe(blender, sha, envEntries);
    if (!info.ok) return {false, info.error};
    Request r;
    const std::string look = argString(a, "look", s.look);
    if (!parseLook(look, r.look)) return {false, "look must be studio, rim, outdoor or studio_clay"};
    // The lighting: the project's saved values (or the look's), then this call's keys on top.
    r.lighting = a.count("look") ? presetLighting(r.look) : documentLighting(doc, look);
    if (const std::string bad = applyEeveeArgs(r.lighting, a); !bad.empty()) return {false, bad};
    parseLook(r.lighting.look, r.look);
    const std::string mode = argString(a, "mode", "still");
    if (mode != "still" && mode != "turntable") return {false, "mode must be still or turntable"};
    r.mode = mode == "turntable" ? Mode::Turntable : Mode::Still;
    r.frames = std::clamp(int(argNumber(a, "frames", s.frames)), 2, kMaxFrames);
    r.width = std::clamp(int(argNumber(a, "width", std::min(s.width, 1280))), 16, kMaxSide);
    r.height = std::clamp(int(argNumber(a, "height", std::min(s.height, 720))), 16, kMaxSide);
    const std::string out = argString(a, "path");
    if (out.empty()) return {false, "path is required"};
    if (r.mode == Mode::Still && lower(pathString(u8path(out).extension())) != ".png")
        return {false, "path must end in .png for an Eevee still"};
    const auto objects = visiblePartObjects(doc, true);
    if (objects.empty()) return {false, "Nothing visible to render"};
    AABB box;
    for (const MeshObjectRef& o : objects) {
        const AABB b = o.mesh->bounds();
        for (int k = 0; k < 8; ++k)
            box.expand(glm::vec3(o.transform * glm::vec4(k & 1 ? b.max.x : b.min.x, k & 2 ? b.max.y : b.min.y,
                                                         k & 4 ? b.max.z : b.min.z, 1.0f)));
    }
    r.boxMin = box.min;
    r.boxMax = box.max;
    r.view = framedView(box.min, box.max, float(r.width) / float(r.height));
    Job job;
    std::string err;
    if (!job.start(blender, sha, info, r, objects, doc.assetName(), envEntries, err)) return {false, err};
    while (job.poll() == State::Running) std::this_thread::sleep_for(std::chrono::milliseconds(50));
    if (job.state() != State::Done) return {false, job.error()};
    char secs[32];
    std::snprintf(secs, sizeof secs, "%.1f s", job.elapsedSeconds());
    std::string bytes;
    if (r.mode == Mode::Still) {
        if (!readJobFile(job.still(), bytes, err)) return {false, err};
        if (!writeFileBytes(out, bytes)) return {false, "Can't write " + out};
        return {true, "Rendered " + out + " (" + std::to_string(r.width) + " x " + std::to_string(r.height) + ", Eevee " +
                          lookLabel(r.look) + ", " + secs + ")"};
    }
    // A turntable: `path` is a folder; the frames are copied into it one at a time (never all in memory).
    std::error_code ec;
    fs::create_directories(u8path(out), ec);
    if (!fs::is_directory(u8path(out), ec)) return {false, "Can't create the folder " + out};
    for (const std::string& f : job.frames()) {
        if (!readJobFile(f, bytes, err)) return {false, err};
        if (!writeFileBytes(pathString(u8path(out) / u8path(pathString(u8path(f).filename()))), bytes))
            return {false, "Can't write the frames in " + out};
    }
    return {true, "Rendered " + std::to_string(job.frames().size()) + " frames in " + out + " (" + std::to_string(r.width) + " x " +
                      std::to_string(r.height) + ", Eevee " + lookLabel(r.look) + ", " + secs + ")"};
}

} // namespace sf::renderbridge::blender
