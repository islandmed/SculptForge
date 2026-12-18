// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Eevee in the render bridge (ai/RenderBlender.h): the exact command line, the cleaned environment, the engine and version
// rules, the job file, reading results back without following links, the fingerprint check before every start, the policy
// switch, the commands (they refuse without a confirmed Blender and name no program), and whole renders through
// tests/data/render_bridge/fake_blender (a Python stand-in that checks the command line, the environment and the job
// folder as Blender would get them). sf_render.py itself is checked by test_sf_render.py (plain Python, no Blender).
#include "TestHarness.h"

#include "ai/RenderBlender.h"
#include "core/Commands.h"
#include "core/EnvironmentMath.h"
#include "core/Json.h"
#include "core/LitSphere.h"
#include "core/ManagedPolicy.h"
#include "core/LightingPreset.h"
#include "core/Primitives.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <thread>

using namespace sf;
namespace rb = sf::renderbridge;
namespace bl = sf::renderbridge::blender;
namespace fs = std::filesystem;

namespace {

fs::path scratch(const char* name) {
    const fs::path d = fs::temp_directory_path() / name;
    std::error_code ec;
    fs::remove_all(d, ec);
    fs::create_directories(d);
    return d;
}

std::string readAll(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
}

bool hasEntry(const std::vector<std::string>& env, const std::string& name) {
    for (const std::string& e : env)
        if (e.rfind(name + "=", 0) == 0) return true;
    return false;
}

std::string entry(const std::vector<std::string>& env, const std::string& name) {
    for (const std::string& e : env)
        if (e.rfind(name + "=", 0) == 0) return e.substr(name.size() + 1);
    return {};
}

void setJobDir(const fs::path& jobs) {
#if defined(_WIN32)
    _putenv_s("SF_RENDER_BRIDGE_DIR", jobs.string().c_str());
#else
    setenv("SF_RENDER_BRIDGE_DIR", jobs.string().c_str(), 1);
#endif
}
void clearJobDir() {
#if defined(_WIN32)
    _putenv_s("SF_RENDER_BRIDGE_DIR", "");
#else
    unsetenv("SF_RENDER_BRIDGE_DIR");
#endif
}

#ifdef SF_TEST_DATA_DIR
std::string fakeBlender(const char* name = "fake_blender") { return (fs::path(SF_TEST_DATA_DIR) / "render_bridge" / name).string(); }
fs::path scriptFile() { return fs::path(SF_TEST_DATA_DIR) / ".." / ".." / "src" / "ai" / "blender" / "sf_render.py"; }
// The stand-in is a Python script; Windows refuses a script as Blender by design (only a .exe runs), so those runs are POSIX only
// (the pure pieces above them run everywhere).
bool canRunFake() {
#if defined(_WIN32)
    return false;
#else
    return !ai::findOnPath("python3").empty();
#endif
}
// sf_render.py's plain-Python checks run wherever a Python is.
bool canRunPython() {
#if defined(_WIN32)
    return !ai::findOnPath("python").empty();
#else
    return !ai::findOnPath("python3").empty();
#endif
}

// A copy of the fake Blender that a test may change (a different fingerprint), runnable where the original is.
std::string copyFake(const fs::path& dir) {
    fs::create_directories(dir);
    fs::copy_file(fakeBlender(), dir / "fake_blender", fs::copy_options::overwrite_existing);
    fs::permissions(dir / "fake_blender", fs::perms::owner_all, fs::perm_options::add);
    return (dir / "fake_blender").string();
}

struct Ready {
    std::string path, sha;
    bl::Info info;
    std::vector<std::string> env;
};
Ready confirmed(const std::string& path) {
    Ready r;
    r.path = path;
    r.sha = rb::fileFingerprint(path);
    r.env = ai::currentEnvironment();
    r.info = bl::probe(path, r.sha, r.env);
    return r;
}

bl::Request smallRequest(int width, bl::Mode mode = bl::Mode::Still, int frames = 4) {
    bl::Request r;
    r.width = width;
    r.height = 40;
    r.mode = mode;
    r.frames = frames;
    r.view = rb::framedView(glm::vec3(-1), glm::vec3(1), float(width) / 40.0f);
    return r;
}

rb::State finish(bl::Job& job) {
    while (job.poll() == rb::State::Running) std::this_thread::sleep_for(std::chrono::milliseconds(20));
    return job.state();
}
#endif

} // namespace

TEST(render_blender_version_and_floor) {
    CHECK(bl::parseVersion("Blender 4.2.1 LTS\n\tbuild date: 2026").str() == "4.2.1");
    CHECK(bl::parseVersion("Blender 3.6.0").supported() && bl::parseVersion("Blender 4.4").supported());
    CHECK(!bl::parseVersion("Blender 3.5.1").supported() && !bl::parseVersion("Blender 2.93.0").supported());
    CHECK(bl::parseVersion("Blender 5.0.1").supported());
    CHECK(!bl::parseVersion("usage: something").valid() && !bl::parseVersion("Blender x.y").valid() && !bl::parseVersion("").valid());
}

TEST(render_blender_finds_installs_newest_first) {
    const fs::path home = scratch("sf_render_blender_home");
    for (const char* d : {"blender-3.6.5-linux-x64", "blender-4.4.0-linux-x64", "blender-4.2.1-linux-x64"}) {
        fs::create_directories(home / d);
        std::ofstream(home / d / "blender") << "x";
    }
    fs::create_directories(home / "Applications" / "Blender.app" / "Contents" / "MacOS");
    std::ofstream(home / "Applications" / "Blender.app" / "Contents" / "MacOS" / "Blender") << "x";
    bl::Dirs d;
    d.home = home.string();
    d.opt = (home / "no-opt").string();
    d.applications = (home / "no-apps").string();
    const std::vector<std::string> c = bl::candidatePaths(d);
    auto at = [&](const std::string& tail) {
        for (size_t i = 0; i < c.size(); ++i) {
            std::string path = c[i];
            std::replace(path.begin(), path.end(), '\\', '/'); // (Windows' separators)
            if (path.find(tail) != std::string::npos) return int(i);
        }
        return -1;
    };
    CHECK(at("blender-4.4.0") >= 0 && at("blender-4.4.0") < at("blender-4.2.1") && at("blender-4.2.1") < at("blender-3.6.5"));
    CHECK(at("Blender.app/Contents/MacOS/Blender") >= 0);
    CHECK(std::find(c.begin(), c.end(), "/usr/bin/blender") != c.end() && std::find(c.begin(), c.end(), "/snap/bin/blender") != c.end());
    // Windows: the installer's folders, newest first.
    const fs::path pf = scratch("sf_render_blender_pf");
    for (const char* v : {"Blender 3.6", "Blender 4.4", "Blender 4.2"}) fs::create_directories(pf / "Blender Foundation" / v);
    bl::Dirs w;
    w.programFiles = pf.string();
    w.opt = "";
    w.applications = "";
    const std::vector<std::string> wc = bl::candidatePaths(w);
    auto wat = [&](const std::string& tail) {
        for (size_t i = 0; i < wc.size(); ++i)
            if (wc[i].find(tail) != std::string::npos) return int(i);
        return -1;
    };
    CHECK(wat("Blender 4.4") >= 0 && wat("Blender 4.4") < wat("Blender 4.2") && wat("Blender 4.2") < wat("Blender 3.6"));
    CHECK(wc[size_t(wat("Blender 4.4"))].find("blender.exe") != std::string::npos);
    // An application bundle resolves to the program inside; anything else is kept.
    CHECK(bl::resolveProgram((home / "Applications" / "Blender.app").string()).find("Contents/MacOS/Blender") != std::string::npos ||
          bl::resolveProgram((home / "Applications" / "Blender.app").string()).find("Contents\\MacOS\\Blender") != std::string::npos);
    CHECK(bl::resolveProgram("/usr/bin/blender") == "/usr/bin/blender");
}

TEST(render_blender_command_line_is_exact) {
    const std::vector<std::string> a = bl::blenderArgs("/cache/job-1");
    const std::vector<std::string> want = {"-b", "--factory-startup", "--disable-autoexec", "-noaudio", "--python-exit-code", "2",
                                           "--python", (fs::path("/cache/job-1") / "render.py").string(), "--", "/cache/job-1"};
    CHECK(a == want);
    for (const std::string& s : a) CHECK(s.find(".blend") == std::string::npos);
}

TEST(render_blender_environment_is_stripped) {
    const std::vector<std::string> env = {"PATH=/usr/bin", "HOME=/home/a", "PYTHONPATH=/evil", "PYTHONHOME=/evil", "PYTHONSTARTUP=/evil.py",
                                          "PYTHONUSERBASE=/x", "pythoninspect=1", "BLENDER_USER_SCRIPTS=/evil", "BLENDER_SYSTEM_SCRIPTS=/e",
                                          "BLENDER_USER_CONFIG=/e", "SF_RENDER_BRIDGE_DIR=/x", "SCULPTFORGE_TOKEN=t", "OPENAI_API_KEY=k",
                                          "TMPDIR=/tmp", "LD_LIBRARY_PATH=/gl", "DISPLAY=:0", "TEMP=/t"};
    const std::vector<std::string> out = bl::blenderEnvironment(env, "/cache/job-9");
    for (const char* gone : {"PYTHONPATH", "PYTHONHOME", "PYTHONSTARTUP", "PYTHONUSERBASE", "pythoninspect", "BLENDER_USER_SCRIPTS",
                             "BLENDER_SYSTEM_SCRIPTS", "BLENDER_USER_CONFIG", "SF_RENDER_BRIDGE_DIR", "SCULPTFORGE_TOKEN", "OPENAI_API_KEY"})
        CHECK(!hasEntry(out, gone));
    CHECK(entry(out, "PATH") == "/usr/bin" && entry(out, "HOME") == "/home/a" && entry(out, "LD_LIBRARY_PATH") == "/gl" &&
          entry(out, "DISPLAY") == ":0");
    const std::string tmp = (fs::path("/cache/job-9") / "tmp").string();
    CHECK(entry(out, "TMPDIR") == tmp && entry(out, "TMP") == tmp && entry(out, "TEMP") == tmp);
    int tmpdirs = 0;
    for (const std::string& e : out) tmpdirs += e.rfind("TMPDIR=", 0) == 0;
    CHECK(tmpdirs == 1); // (replaced, not doubled)
}

TEST(render_blender_job_file_has_the_view) {
    bl::Request r = smallRequest(1600, bl::Mode::Turntable, 500);
    r.height = 900;
    r.look = bl::Look::Rim;
    r.boxMin = glm::vec3(-1, -2, -3);
    r.boxMax = glm::vec3(1, 2, 3);
    const std::string j = bl::jobJson(r);
    CHECK(j.find("\"format\": \"sculptforge-render-job\"") != std::string::npos && j.find("\"mode\": \"turntable\"") != std::string::npos);
    CHECK(j.find("\"preset\": \"rim\"") != std::string::npos && j.find("\"frames\": 120") != std::string::npos); // (capped)
    CHECK(j.find("\"width\": 1600") != std::string::npos && j.find("\"bbox_min\": [-1, -2, -3]") != std::string::npos);
    bl::Request big = smallRequest(99999);
    big.height = 99999;
    const std::string jb = bl::jobJson(big);
    CHECK(jb.find("\"width\": 4096") != std::string::npos && jb.find("\"height\": 4096") != std::string::npos);
    CHECK(jb.find("\"frames\": 1,") != std::string::npos); // (a still is one frame)
    bl::Look l;
    CHECK(bl::parseLook("outdoor", l) && l == bl::Look::Outdoor && !bl::parseLook("../x", l) && std::string(bl::lookId(bl::Look::Studio)) == "studio");
}

// --- The Eevee lighting (ai/EeveeLighting.h) ---

TEST(eevee_lighting_presets_are_calibrated_and_clamped) {
    const bl::EeveeLighting studio = bl::presetLighting(bl::Look::Studio), rim = bl::presetLighting(bl::Look::Rim),
                            outdoor = bl::presetLighting(bl::Look::Outdoor);
    CHECK(studio.look == "studio" && rim.look == "rim" && outdoor.look == "outdoor" && bl::presetLighting("nonsense").look == "studio");
    CHECK(studio.lights.size() == 3 && rim.lights.size() == 3 && outdoor.lights.size() == 1 && outdoor.lights[0].kind == "sun");
    // 0.16.15 Studio was washed out: its lights and world are held to the calibrated level (a mid-grey Part reads mid-grey).
    float key = 0.0f;
    for (const bl::EeveeLight& l : studio.lights) key = std::max(key, l.power);
    CHECK(key <= 250.0f && studio.worldStrength * studio.worldColour.x <= 0.2f && studio.exposure == 0.0f && studio.viewTransform == "standard");
    // the key light comes from the upper left in front: azimuth left (negative), elevation up
    CHECK(studio.lights[0].azimuth < -20.0f && studio.lights[0].azimuth > -60.0f && studio.lights[0].elevation > 20.0f);
    bl::EeveeLighting wild = studio;
    wild.exposure = 99.0f;
    wild.viewTransform = "../x";
    wild.worldType = "hdr.exr";
    wild.lights.assign(20, bl::EeveeLight{});
    wild.lights[0].kind = "laser";
    wild.lights[0].power = -5.0f;
    wild.lights[0].elevation = 500.0f;
    bl::clampLighting(wild);
    CHECK(wild.exposure == 10.0f && wild.viewTransform == "standard" && wild.worldType == "colour");
    CHECK(wild.lights.size() == size_t(bl::kMaxEeveeLights) && wild.lights[0].kind == "area" && wild.lights[0].power == 0.0f &&
          wild.lights[0].elevation == 90.0f);
}

TEST(eevee_studio_clay_and_the_viewport_lighting_copy) {
    // Studio clay: the viewport's Studio clay (Photo Studio at 180 degrees, key 0.45, blue rim 2.16, pale fill 0.06, ACES, -0.3 EV),
    // its environment's light included (the warm soft box that keys the look; without it the render was flat).
    const bl::EeveeLighting clay = bl::presetLighting(bl::Look::StudioClay);
    CHECK(clay.look == "studio_clay" && bl::presetLighting("studio_clay") == clay && std::string(bl::lookLabel(bl::Look::StudioClay)) == "Studio clay");
    CHECK(clay.lights.size() == 3 && clay.worldType == "hdri" && clay.environment == "photo_studio" && clay.worldStrength == 1.0f &&
          clay.worldRotation == 180.0f && clay.viewTransform == "filmic" &&
          std::fabs(clay.exposure - (-0.3f + bl::kFilmicForAces)) < 1e-5f);
    CHECK(clay.lights[0].shadow && !clay.lights[1].shadow && !clay.lights[2].shadow); // only the key casts a shadow
    // (the view's own balance of its three lights carries over: render/Renderer.cpp viewLightsBalance gives 0.68 for these)
    {   // one Studio clay: the render's lights are the built-in preset's (core/LightingPreset.cpp), balanced as the view balances them
        const sf::LightingPreset* src = sf::findBuiltinLightingPreset("Studio clay");
        CHECK(src != nullptr);
        if (src) {
            const float balance = 0.68f; // what the view's balance of these three lights is (render/Renderer.cpp viewLightsBalance)
            for (size_t i = 0; i < clay.lights.size(); ++i) {   // key, fill, rim in that order
                const char* role = i == 0 ? "key" : i == 1 ? "fill" : "rim";
                for (const sf::LightingLight& x : src->lights)
                    if (x.role == role)
                        CHECK(std::fabs(clay.lights[i].power - x.intensity * bl::kWattsPerViewIntensity * balance) < 2.0f);
            }
        }
    }
    CHECK(std::fabs(clay.lights[2].power / clay.lights[0].power - 2.16f / 0.45f) < 0.01f &&
          std::fabs(clay.lights[2].power - 2.16f * bl::kWattsPerViewIntensity * 0.68f) < 2.0f);
    CHECK(clay.lights[2].colour.z > clay.lights[2].colour.x * 5.0f); // the rim is blue
    bl::Look parsed;
    CHECK(bl::parseLook("studio_clay", parsed) && parsed == bl::Look::StudioClay);
    CHECK(bl::lightingJobFields(clay).find("\"shadow\": false") != std::string::npos);

    // Use viewport lighting (Lit Sphere): lights, exposure, rotation and tone map copy; the world stays the current one.
    bl::ViewportLighting v;
    v.lights = {{200.0f, 40.0f, {1.0f, 0.5f, 0.25f}, 1.5f, true}, {-60.0f, -10.0f, {0.2f, 0.4f, 1.0f}, 0.5f, false}};
    v.exposure = -1.5f;
    v.toneMap = "aces";
    v.environmentRotation = 470.0f;
    bl::EeveeLighting cur = bl::presetLighting(bl::Look::Outdoor);
    const bl::EeveeLighting got = bl::lightingFromViewport(v, cur);
    CHECK(got.lights.size() == 2 && std::fabs(got.exposure - (-1.5f + bl::kFilmicForAces)) < 1e-5f && got.viewTransform == "filmic" && got.worldType == cur.worldType &&
          got.worldStrength == cur.worldStrength && got.look == "outdoor");
    CHECK(std::fabs(got.worldRotation - 110.0f) < 0.01f);                        // 470 turned into -180..180
    CHECK(std::fabs(got.lights[0].azimuth - (-160.0f)) < 0.01f && got.lights[0].elevation == 40.0f && got.lights[0].shadow &&
          !got.lights[1].shadow && got.lights[0].kind == "area");
    CHECK(std::fabs(got.lights[0].power - 1.5f * bl::kWattsPerViewIntensity) < 0.1f &&
          std::fabs(got.lights[1].power - 0.5f * bl::kWattsPerViewIntensity) < 0.1f);
    CHECK(got.lights[0].colour == glm::vec3(1.0f, 0.5f, 0.25f));
    v.toneMap = "agx";
    CHECK(bl::lightingFromViewport(v, cur).viewTransform == "agx");
    v.toneMap = "reinhard";
    CHECK(bl::lightingFromViewport(v, cur).viewTransform == "standard");
    v.balance = 0.5f;
    CHECK(std::fabs(bl::lightingFromViewport(v, cur).lights[0].power - 0.75f * bl::kWattsPerViewIntensity) < 0.1f); // the view's balance carries over
    // With no added light the viewport's own (Lit Sphere / studio) light is the key.
    bl::ViewportLighting plain;
    plain.mainYaw = -30.0f, plain.mainPitch = 20.0f, plain.mainIntensity = 1.0f;
    const bl::EeveeLighting one = bl::lightingFromViewport(plain, cur);
    CHECK(one.lights.size() == 1 && one.lights[0].azimuth == -30.0f && one.lights[0].shadow &&
          std::fabs(one.lights[0].power - bl::kWattsPerViewIntensity) < 0.1f);
    // PBR (the render was 50 against the view's 119 without it): the environment that lights the view comes along as an
    // hdri world at strength 1, and the view's studio light (not drawn under PBR) is not added.
    bl::ViewportLighting pbr = plain;
    pbr.environment = "studio";
    pbr.environmentRotation = 40.0f;
    const bl::EeveeLighting lit = bl::lightingFromViewport(pbr, cur);
    CHECK(lit.worldType == "hdri" && lit.environment == "studio" && lit.worldStrength == 1.0f && lit.worldColour == glm::vec3(1.0f) &&
          lit.worldRotation == 40.0f && lit.lights.empty());
    pbr.lights = v.lights;
    CHECK(bl::lightingFromViewport(pbr, cur).lights.size() == 2);
    // Lit Sphere (the default view): its image becomes a soft key with a shadow and a flat world, Standard at 0 EV (the view
    // shows the image as it is); the key turns with the view's light (Material > Light).
    bl::ViewportLighting sphere = plain;
    sphere.mainYaw = 0.0f, sphere.mainPitch = 0.0f;
    sphere.litSphere = defaultLitSphere();
    const bl::EeveeLighting fromLit = bl::lightingFromViewport(sphere, cur);
    CHECK(fromLit.lights.size() == 1 && fromLit.lights[0].shadow && fromLit.lights[0].kind == "area" && fromLit.worldType == "colour" &&
          fromLit.viewTransform == "standard" && fromLit.exposure == 0.0f);
    CHECK(fromLit.worldColour.x > 0.02f && fromLit.worldColour.x < 1.0f && fromLit.lights[0].power > 20.0f && fromLit.lights[0].power < 1000.0f);
    CHECK(fromLit.lights[0].elevation > 0.0f && std::fabs(fromLit.lights[0].azimuth) < 120.0f); // (Soft Clay: lit from above, in front)
    sphere.mainYaw = 60.0f;
    const float turned = bl::lightingFromViewport(sphere, cur).lights[0].azimuth - fromLit.lights[0].azimuth;
    CHECK(std::fabs(std::remainder(turned - 60.0f, 360.0f)) < 15.0f);
    sphere.lights = v.lights; // added lights come after its key
    CHECK(bl::lightingFromViewport(sphere, cur).lights.size() == 3);
    // A light's shadow switch survives the project and the job file.
    bl::EeveeLighting l = clay;
    CHECK(!bl::lightingFromJson(bl::lightingToJson(l), bl::presetLighting(bl::Look::Studio)).lights[1].shadow);
}

TEST(eevee_lighting_round_trips_through_the_project) {
    Document doc;
    bl::EeveeLighting l = bl::documentLighting(doc, "rim"); // nothing saved: the look's
    CHECK(l == bl::presetLighting(bl::Look::Rim));
    l.exposure = 1.5f;
    l.worldType = "sunset";
    l.worldRotation = 120.0f;
    l.lights[1].on = false;
    l.lights[2].kind = "point";
    l.lightStrength = 0.5f;
    doc.modified = false;
    bl::storeDocumentLighting(doc, l);
    CHECK(doc.modified);
    doc.modified = false;
    bl::storeDocumentLighting(doc, l);
    CHECK(!doc.modified); // (the same values: nothing to save)
    const bl::EeveeLighting back = bl::documentLighting(doc, "studio");
    CHECK(back == l && back.look == "rim" && !back.lights[1].on && back.lights[2].kind == "point");
    // a damaged entry keeps the base and stays in range
    Json bad = Json::object();
    bad.set("exposure", 1e9);
    bad.set("lights", Json(std::string("nope")));
    CHECK(bl::lightingFromJson(bad, bl::presetLighting(bl::Look::Studio)).exposure == 10.0f);
}

TEST(eevee_lighting_keys_apply_and_refuse_bad_values) {
    bl::EeveeLighting l = bl::presetLighting(bl::Look::Studio);
    CHECK(bl::applyEeveeArgs(l, {{"exposure", 1.0}, {"hdri_rotation", 45.0}, {"world", std::string("sunset")}, {"world_strength", 2.0},
                                 {"world_colour", std::string("#ff8000")}, {"light_strength", 2.0}, {"light_angle", 90.0},
                                 {"view_transform", std::string("agx")}}).empty());
    CHECK(l.exposure == 1.0f && l.worldRotation == 45.0f && l.worldType == "sunset" && l.worldStrength == 2.0f && l.viewTransform == "agx" &&
          l.lightStrength == 2.0f && l.lightAngle == 90.0f && l.worldColour.x == 1.0f && l.worldColour.z == 0.0f && l.worldColour.y > 0.2f &&
          l.worldColour.y < 0.3f); // (#80 is 0.216 in linear light)
    CHECK(bl::applyEeveeArgs(l, {{"look", std::string("outdoor")}}).empty() && l == bl::presetLighting(bl::Look::Outdoor)); // a look restarts
    CHECK(bl::applyEeveeArgs(l, {{"lights", std::string("[{\"kind\":\"point\",\"azimuth\":30,\"power\":50,\"colour\":[1,0.5,0.25]}]")}}).empty() &&
          l.lights.size() == 1 && l.lights[0].kind == "point" && l.lights[0].azimuth == 30.0f && l.lights[0].colour.y == 0.5f);
    for (const Args& bad : {Args{{"look", std::string("../x")}}, Args{{"world", std::string("hdri.exr")}}, Args{{"view_transform", std::string("x")}},
                            Args{{"hdri", std::string("/tmp/x.exr")}}, Args{{"hdri", std::string("no such one")}},
                            Args{{"world_colour", std::string("red")}}, Args{{"lights", std::string("{}")}}, Args{{"lights", std::string("[1]")}},
                            Args{{"lights", std::string("[{\"kind\":\"laser\"}]")}}}) {
        bl::EeveeLighting keep = l;
        CHECK(!bl::applyEeveeArgs(keep, bad).empty());
    }
    // no image file name is ever taken: the world is one of the built-in names, an hdri one of the viewport's environments
    int count = 0;
    CHECK(bl::eeveeWorldTypes(count) != nullptr && count == 6);
    CHECK(bl::applyEeveeArgs(l, {{"hdri", std::string("Photo Studio")}}).empty() && l.worldType == "hdri" && l.environment == "photo_studio");
    bl::EeveeLighting ok = bl::presetLighting(bl::Look::Studio);
    CHECK(bl::applyEeveeArgs(ok, {{"world", std::string("softboxes")}, {"view_transform", std::string("filmic")}}).empty() && ok.worldType == "softboxes");
}

TEST(eevee_lighting_goes_into_the_job_file) {
    bl::Request r = smallRequest(640);
    r.lighting = bl::presetLighting(bl::Look::Studio);
    r.lighting.exposure = -0.5f;
    r.lighting.lightStrength = 2.0f;
    r.lighting.lightAngle = 30.0f;
    r.lighting.lights[2].on = false;
    const std::string j = bl::jobJson(r);
    CHECK(j.find("\"exposure\": -0.5") != std::string::npos && j.find("\"view_transform\": \"standard\"") != std::string::npos);
    CHECK(j.find("\"world\": {\"type\": \"colour\"") != std::string::npos && j.find("\"kind\": \"area\"") != std::string::npos);
    CHECK(j.find("\"on\": false") != std::string::npos);
    CHECK(j.find("\"power\": 310") != std::string::npos); // (the key light's 155, doubled by "All lights")
    Json parsed;
    std::string err;
    CHECK(Json::parseStrict(j, parsed, err) && parsed["lights"].items().size() == 3); // (valid JSON)
    CHECK(std::abs(parsed["lights"][0]["azimuth"].asNumber() - (r.lighting.lights[0].azimuth + 30.0)) < 0.01); // (turned by the trim)

    // An hdri world goes as the environment's light, nine RGB numbers: the generated Studio's is brighter from above than below.
    r.lighting = bl::presetLighting(bl::Look::StudioClay);
    r.lighting.environment = "studio";
    const std::string h = bl::jobJson(r);
    CHECK(Json::parseStrict(h, parsed, err) && parsed["world"]["type"].asString() == "hdri" && parsed["world"]["sh"].items().size() == 9);
    std::string used;
    const std::array<glm::vec3, 9> sh = bl::environmentRadiance("studio", &used);
    CHECK(used == "studio" && sh[0].x > 0.0f && std::fabs(parsed["world"]["sh"][0][0].asNumber() - double(sh[0].x)) < 1e-4);
    const std::array<float, 9> up = shBasis({0.0f, 1.0f, 0.0f}), down = shBasis({0.0f, -1.0f, 0.0f});
    float above = 0.0f, below = 0.0f;
    for (size_t i = 0; i < 9; ++i) above += sh[i].y * up[i], below += sh[i].y * down[i];
    CHECK(above > below);
    // Its diffuse light is the viewport's: the radiance SH with the cosine lobe is irradianceSH9 of the same image.
    EnvImage env = studioEnvironment();
    while (env.width > 128) env = downsample(env);
    const SH9 irr = irradianceSH9(env);
    CHECK(std::fabs(sh[0].x - irr.c[0].x) < 1e-4f && std::fabs(sh[1].y / 1.5f - irr.c[1].y) < 1e-4f && std::fabs(sh[6].z / 4.0f - irr.c[6].z) < 1e-4f);
    // an unknown environment falls back to the generated Studio (the render still runs)
    bl::environmentRadiance("gone_file", &used);
    CHECK(used == "studio");
    // without its numbers an hdri world goes flat (never an hdri with no light)
    CHECK(bl::lightingJobFields(r.lighting).find("\"type\": \"colour\"") != std::string::npos);
}

TEST(render_blender_failures_read_clearly) {
    const bl::Version v = bl::parseVersion("Blender 4.2.1");
    CHECK(bl::failureMessage(3, "", v).find("no Eevee engine") != std::string::npos);
    CHECK(bl::failureMessage(4, "x", v).find("needs a GPU") != std::string::npos);
    CHECK(bl::failureMessage(-11, "Failed to create GPU context", v).find("needs a GPU") != std::string::npos);
    CHECK(bl::failureMessage(6, "Traceback", v).find("couldn't read the scene") != std::string::npos);
    const std::string other = bl::failureMessage(2, "NameError: x", v);
    CHECK(other.find("exit code 2") != std::string::npos && other.find("NameError") != std::string::npos && other.find("GPU") == std::string::npos);
    CHECK(bl::validOutputName("still.png") && bl::validOutputName("frame_0001.png") && bl::validOutputName("frame_0120.png"));
    for (const char* bad : {"frame_0000.png", "frame_1.png", "frame_00001.png", "frame_000a.png", "evil.blend", "../still.png", "still.PNG", "frame_0001.pngx"})
        CHECK(!bl::validOutputName(bad));
}

TEST(render_blender_script_is_ours) {
    const std::string text = bl::scriptText();
    CHECK(text.find("sculptforge-render-job") != std::string::npos && text.find("def validate_job") != std::string::npos);
    // (never a save or an open of a .blend; the checks over the whole script are in test_sf_render.py)
    CHECK(text.find("save_as_mainfile") == std::string::npos && text.find("open_mainfile") == std::string::npos);
#ifdef SF_TEST_DATA_DIR
    CHECK(text == readAll(scriptFile())); // the embedded script is the file in the repo
#endif
}

#ifdef SF_TEST_DATA_DIR
TEST(render_blender_script_checks_in_plain_python) {
    if (!canRunPython()) {
        std::printf("  render_blender_script_checks_in_plain_python: skipped (no Python 3)\n");
        return;
    }
    const fs::path dir = scratch("sf_render_blender_py");
    ai::ChildProcess child;
    std::string err;
    const std::string py =
#if defined(_WIN32)
        ai::findOnPath("python");
#else
        ai::findOnPath("python3");
#endif
    CHECK(child.start(py, {"-I", (fs::path(SF_TEST_DATA_DIR) / "render_bridge" / "test_sf_render.py").string(), scriptFile().string()},
                      (dir / "py.log").string(), {}, err));
    const int code = child.wait();
    if (code != 0) std::printf("%s\n", readAll(dir / "py.log").c_str());
    CHECK(code == 0);
}
#endif

TEST(render_blender_reads_back_plain_files_only) {
    const fs::path dir = scratch("sf_render_blender_read");
    std::ofstream(dir / "still.png", std::ios::binary) << "hello";
    std::string bytes, err;
    CHECK(bl::readJobFile((dir / "still.png").string(), bytes, err) && bytes == "hello");
    CHECK(!bl::readJobFile((dir / "missing.png").string(), bytes, err));
    CHECK(!bl::readJobFile((dir / "still.png").string(), bytes, err, 3) && err.find("too large") != std::string::npos);
    CHECK(!bl::readJobFile(dir.string(), bytes, err)); // (a folder)
#if !defined(_WIN32)
    // A link Blender (or anything that can write there) leaves: never followed, even to a real file.
    std::error_code ec;
    fs::create_symlink(dir / "still.png", dir / "link.png", ec);
    CHECK(!ec);
    CHECK(!bl::readJobFile((dir / "link.png").string(), bytes, err) && bytes.empty());
    fs::create_symlink("/etc/hostname", dir / "etc.png", ec);
    CHECK(!bl::readJobFile((dir / "etc.png").string(), bytes, err));
#endif
    Image img;
    CHECK(!bl::decodeJobImage("not a png", img, err));
}

TEST(render_blender_policy_turns_it_off) {
    policy::Policy never;
    std::string err;
    CHECK(policy::parsePolicy(R"({"format":"sculptforge-policy","version":1,"render":{"bridge":"never"}})", "t", never, err));
    policy::setPolicyForTests(never);
    const bl::Info info = bl::probe("/usr/bin/blender", "abc", {});
    CHECK(!info.ok && info.error.find("policy") != std::string::npos);
    bl::Job job;
    const Mesh sphere = makeIcosphere(1);
    bl::Info ok;
    ok.ok = true;
    CHECK(!job.start("/usr/bin/blender", "abc", ok, bl::Request{}, {{"S", &sphere}}, "S", {}, err) && err.find("policy") != std::string::npos);
    CommandRegistry reg;
    rb::registerCommands(reg, [] { return rb::Settings{}; });
    Document doc = makeDoc(makeIcosphere(1));
    const CommandResult r = reg.execute(doc, "render_bridge", {{"path", std::string("x.png")}, {"backend", std::string("eevee")}});
    CHECK(!r.ok && r.message.find("policy") != std::string::npos);
    policy::resetPolicyForTests();
}

TEST(render_blender_commands_refuse_without_a_confirmed_blender) {
    Document doc = makeDoc(makeIcosphere(1));
    const fs::path dir = scratch("sf_render_blender_cmd");
    // No Blender at all.
    CommandRegistry none;
    rb::registerCommands(none, [] { return rb::Settings{}; });
    CommandResult r = none.execute(doc, "render_bridge", {{"path", (dir / "a.png").string()}, {"backend", std::string("eevee")}});
    CHECK(!r.ok && r.message.find("No Blender") != std::string::npos && !fs::exists(dir / "a.png"));
    // A Blender that was never confirmed (no fingerprint) and one whose fingerprint is not the file's: nothing runs.
    for (const char* sha : {"", "0000000000000000000000000000000000000000000000000000000000000000"}) {
        CommandRegistry reg;
        rb::registerCommands(reg, [&] {
            rb::Settings s;
            s.blender = (dir / "blender").string();
            s.blenderSha256 = sha;
            return s;
        });
        std::ofstream(dir / "blender") << "#!/bin/sh\ntouch " << (dir / "ran").string() << "\n";
        fs::permissions(dir / "blender", fs::perms::owner_all, fs::perm_options::add);
        r = reg.execute(doc, "render_bridge", {{"path", (dir / "b.png").string()}, {"backend", std::string("eevee")}});
        CHECK(!r.ok && r.message.find("changed") != std::string::npos);
        CHECK(!fs::exists(dir / "ran") && !fs::exists(dir / "b.png"));
    }
    // The commands name no program: an MCP client can't pick what runs.
    CommandRegistry reg;
    rb::registerCommands(reg, [] { return rb::Settings{}; });
    for (const char* name : {"render_bridge", "render_bridge_renderers"})
        for (const ParamSpec& p : reg.find(name)->params)
            CHECK(p.name != "blender" && p.name != "helper" && p.name != "program" && p.name != "executable");
    CHECK(!reg.execute(doc, "render_bridge", {{"path", std::string("x.png")}, {"backend", std::string("cycles")}}).ok);
}

TEST(render_blender_settings_round_trip) {
    const fs::path dir = scratch("sf_render_blender_settings");
    std::ofstream(dir / "blender") << "x";
    rb::Settings s;
    s.blender = (dir / "blender").string();
    s.blenderSha256 = rb::fileFingerprint(s.blender);
    s.backend = "eevee";
    s.look = "outdoor";
    s.frames = 48;
    CHECK(s.save((dir / "s.json").string()));
    const rb::Settings back = rb::Settings::load((dir / "s.json").string());
    CHECK(back.backend == "eevee" && back.look == "outdoor" && back.frames == 48 && back.blenderTrusted());
    std::ofstream(s.blender, std::ios::app) << "changed";
    CHECK(!back.blenderTrusted()); // a changed file asks again
    std::ofstream(dir / "odd.json") << R"({"backend": "cycles", "look": "../x", "frames": 99999})";
    const rb::Settings odd = rb::Settings::load((dir / "odd.json").string());
    CHECK(odd.backend == "hydra" && odd.look == "studio" && odd.frames == 120);
    CHECK(!rb::Settings{}.blenderTrusted());
}

#ifdef SF_TEST_DATA_DIR
TEST(render_blender_probe_checks_version_and_fingerprint) {
    if (!canRunFake()) {
        std::printf("  render_blender_probe_checks_version_and_fingerprint: skipped (no Python 3 to run the stand-in)\n");
        return;
    }
    setJobDir(scratch("sf_render_blender_jobs0"));
    const Ready ok = confirmed(fakeBlender());
    CHECK(ok.info.ok && ok.info.version.str() == "4.2.1");
    // Too old: refused with the version in the message.
    const Ready old = confirmed(fakeBlender("fake_blender_old"));
    CHECK(!old.info.ok && old.info.error.find("3.4.1") != std::string::npos && old.info.error.find("3.6") != std::string::npos);
    // Not Blender at all.
    const fs::path dir = scratch("sf_render_blender_notblender");
    std::ofstream(dir / "tool") << "#!/bin/sh\necho hello\n";
    fs::permissions(dir / "tool", fs::perms::owner_all, fs::perm_options::add);
    const bl::Info nb = bl::probe((dir / "tool").string(), rb::fileFingerprint((dir / "tool").string()), ai::currentEnvironment());
    CHECK(!nb.ok && nb.error.find("isn't Blender") != std::string::npos);
    // (c) The fingerprint is checked before the probe runs it: a changed file is never run.
    const std::string copy = copyFake(scratch("sf_render_blender_copy"));
    const std::string sha = rb::fileFingerprint(copy);
    std::ofstream(copy, std::ios::app) << "\n# an update\n";
    const bl::Info changed = bl::probe(copy, sha, ai::currentEnvironment());
    CHECK(!changed.ok && changed.error.find("changed since you confirmed") != std::string::npos);
    CHECK(!bl::probe(copy, "", ai::currentEnvironment()).ok); // (never confirmed)
    CHECK(!bl::probe((dir / "missing").string(), "x", {}).ok);
    clearJobDir();
}

TEST(render_blender_renders_through_blender) {
    if (!canRunFake()) {
        std::printf("  render_blender_renders_through_blender: skipped (no Python 3 to run the stand-in)\n");
        return;
    }
    const fs::path jobs = scratch("sf_render_blender_jobs");
    setJobDir(jobs);
    std::vector<std::string> env = ai::currentEnvironment();
    env.push_back("SF_SECRET_TEST=1");   // (must not reach Blender: the stand-in fails if any of these do)
    env.push_back("PYTHONPATH=/evil");
    env.push_back("BLENDER_USER_SCRIPTS=/evil");
    Ready b = confirmed(fakeBlender());
    CHECK(b.info.ok);
    b.env = env;
    const Mesh sphere = makeIcosphere(2);
    const std::vector<MeshObjectRef> meshes = {{"Head", &sphere}};
    std::string err;

    // A hero still, in each look.
    for (bl::Look look : {bl::Look::Studio, bl::Look::Rim, bl::Look::Outdoor, bl::Look::StudioClay}) {
        bl::Request r = smallRequest(80);
        r.look = look;
        bl::Job job;
        CHECK(job.start(b.path, b.sha, b.info, r, meshes, "Head", b.env, err));
        CHECK(finish(job) == rb::State::Done);
        if (job.state() != rb::State::Done) std::printf("  %s\n", job.error().c_str());
        std::string bytes;
        Image image;
        CHECK(bl::readJobFile(job.still(), bytes, err) && bl::decodeJobImage(bytes, image, err) && image.width == 80 && image.height == 40);
        CHECK(fs::exists(fs::path(job.folder()) / "scene.usda") && fs::exists(fs::path(job.folder()) / "job.json") &&
              readAll(fs::path(job.folder()) / "render.py") == bl::scriptText());
        CHECK(readAll(fs::path(job.folder()) / "job.json").find(std::string("\"preset\": \"") + bl::lookId(look)) != std::string::npos);
        CHECK(readAll(fs::path(job.folder()) / "scene.usda").find("def Mesh") != std::string::npos);
    }

    // A turntable: all the frames, counted while it runs, kept one at a time with small previews.
    {
        bl::Job job;
        CHECK(job.start(b.path, b.sha, b.info, smallRequest(64, bl::Mode::Turntable, 6), meshes, "Head", b.env, err));
        CHECK(finish(job) == rb::State::Done && job.frames().size() == 6 && job.framesDone() == 6);
        bl::FrameStrip strip;
        const fs::path kept = jobs / "kept";
        strip.start(job.frames(), kept.string(), "My Head");
        while (strip.running()) std::this_thread::sleep_for(std::chrono::milliseconds(10));
        CHECK(strip.error().empty() && strip.ready() == 6 && strip.total() == 6);
        CHECK(fs::path(strip.folder()).filename() == "My_Head_0001" && fs::exists(fs::path(strip.folder()) / "frame_0006.png"));
        const auto f = strip.frame(2);
        CHECK(f && f->width == 64 && f->height == 40); // (already under the preview size)
        // (b) the previews of a long, big turntable stay small: 120 frames of 4096 px would be ~8 GB at full size.
        CHECK(!strip.frame(9));
    }

    // Blender can't import the scene (exit 6), has no GPU (exit 4): the reason, no image, nothing shown.
    {
        bl::Job job;
        CHECK(job.start(b.path, b.sha, b.info, smallRequest(17), meshes, "Head", b.env, err));
        CHECK(finish(job) == rb::State::Failed && job.error().find("couldn't read the scene") != std::string::npos);
        CHECK(job.start(b.path, b.sha, b.info, smallRequest(19), meshes, "Head", b.env, err));
        CHECK(finish(job) == rb::State::Failed && job.error().find("needs a GPU") != std::string::npos &&
              job.error().find("no display") != std::string::npos);
    }
    // (a) A link left where the still should be is not followed: no image. Half the frames: a failure, not a short loop.
    {
        bl::Job job;
        CHECK(job.start(b.path, b.sha, b.info, smallRequest(21), meshes, "Head", b.env, err));
        CHECK(finish(job) == rb::State::Failed && job.error().find("no image") != std::string::npos && job.still().empty());
        CHECK(job.start(b.path, b.sha, b.info, smallRequest(22, bl::Mode::Turntable, 6), meshes, "Head", b.env, err));
        CHECK(finish(job) == rb::State::Failed && job.error().find("only 3 of 6") != std::string::npos);
        // Stray files next to the PNGs (a .blend, a script) are ignored: the still is read, the rest never touched.
        CHECK(job.start(b.path, b.sha, b.info, smallRequest(23), meshes, "Head", b.env, err));
        CHECK(finish(job) == rb::State::Done && fs::path(job.still()).filename() == "still.png");
    }
    // Cancel ends a slow render at once, and the time limit stops a hung Blender.
    {
        bl::Job job;
        CHECK(job.start(b.path, b.sha, b.info, smallRequest(18), meshes, "Head", b.env, err));
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        const auto t0 = std::chrono::steady_clock::now();
        job.cancel();
        CHECK(job.state() == rb::State::Cancelled && std::chrono::steady_clock::now() - t0 < std::chrono::seconds(5));
        CHECK(job.start(b.path, b.sha, b.info, smallRequest(18), meshes, "Head", b.env, err));
        job.timeLimitSeconds = 0.4;
        CHECK(finish(job) == rb::State::Failed && job.error().find("longer than") != std::string::npos);
        CHECK(job.start(b.path, b.sha, b.info, smallRequest(18, bl::Mode::Turntable, 4), meshes, "Head", b.env, err));
        job.stallSeconds = 0.4;
        CHECK(finish(job) == rb::State::Failed && job.error().find("no new frame") != std::string::npos);
    }
    // (c) A Blender changed after it was confirmed is never started, even though it was fine a moment ago.
    {
        const std::string copy = copyFake(scratch("sf_render_blender_copy2"));
        const Ready c = confirmed(copy);
        CHECK(c.info.ok);
        std::ofstream(copy, std::ios::app) << "\n# replaced\n";
        bl::Job job;
        CHECK(!job.start(c.path, c.sha, c.info, smallRequest(80), meshes, "Head", c.env, err) && err.find("changed since you confirmed") != std::string::npos);
        CHECK(job.state() == rb::State::Idle);
    }
    // Refused before anything is written: no meshes, a size Blender can't take, a Blender that isn't ready.
    {
        bl::Job job;
        CHECK(!job.start(b.path, b.sha, b.info, smallRequest(80), {}, "Head", b.env, err) && err.find("Nothing visible") != std::string::npos);
        bl::Request r = smallRequest(80);
        r.width = 5000;
        CHECK(!job.start(b.path, b.sha, b.info, r, meshes, "Head", b.env, err) && err.find("4096") != std::string::npos);
        const bl::Info notReady;
        CHECK(!job.start(b.path, b.sha, notReady, smallRequest(80), meshes, "Head", b.env, err));
    }
    // Only the newest few job folders stay.
    int folders = 0;
    for (const auto& e : fs::directory_iterator(jobs)) folders += e.is_directory() && e.path().filename().string().rfind("job-", 0) == 0;
    CHECK(folders <= 6);
    clearJobDir();
}

TEST(render_blender_cli_command_renders) {
    if (!canRunFake()) {
        std::printf("  render_blender_cli_command_renders: skipped (no Python 3 to run the stand-in)\n");
        return;
    }
    const fs::path jobs = scratch("sf_render_blender_cli");
    setJobDir(jobs);
    CommandRegistry reg;
    rb::registerCommands(reg, [] { return rb::Settings{}; }, {}, fakeBlender()); // (sculptforge-cli --blender PATH)
    Document doc = makeDoc(makeIcosphere(2));
    const std::string out = (jobs / "hero.png").string();
    CommandResult r = reg.execute(doc, "render_bridge", {{"path", out}, {"backend", std::string("eevee")}, {"width", 90.0}, {"height", 50.0}, {"look", std::string("rim")}});
    CHECK(r.ok && fs::exists(out));
    if (!r.ok) std::printf("  %s\n", r.message.c_str());
    r = reg.execute(doc, "render_bridge", {{"path", (jobs / "turn").string()}, {"backend", std::string("eevee")}, {"mode", std::string("turntable")},
                                            {"frames", 5.0}, {"width", 64.0}, {"height", 40.0}});
    CHECK(r.ok && fs::exists(jobs / "turn" / "frame_0005.png") && !fs::exists(jobs / "turn" / "frame_0006.png"));
    CHECK(!reg.execute(doc, "render_bridge", {{"path", out}, {"backend", std::string("eevee")}, {"look", std::string("neon")}}).ok);
    CHECK(!reg.execute(doc, "render_bridge", {{"path", out}, {"backend", std::string("eevee")}, {"mode", std::string("movie")}}).ok);
    CHECK(!reg.execute(doc, "render_bridge", {{"path", (jobs / "x.jpg").string()}, {"backend", std::string("eevee")}}).ok);
    // The old Blender the person typed: refused with its version.
    CommandRegistry reg2;
    rb::registerCommands(reg2, [] { return rb::Settings{}; }, {}, fakeBlender("fake_blender_old"));
    r = reg2.execute(doc, "render_bridge", {{"path", out}, {"backend", std::string("eevee")}});
    CHECK(!r.ok && r.message.find("too old") != std::string::npos);
    clearJobDir();
}
#endif
