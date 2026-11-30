// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// sculptforge --bench: the benchmark of core/Benchmark.h with the GPU side added (uploading what each dab
// changed, and the frame time while orbiting), in a window the size of the app's default one.
#include "app/Bench.h"

#include "core/MaterialSet.h"
#include "app/RenderCoverage.h"

#include "render/Camera.h"
#include "render/GL.h"
#include "render/Renderer.h"

#include "core/Image.h"
#include "core/TierConfig.h"

#include <SDL3/SDL.h>

#include <chrono>
#include <fstream>
#include <iterator>
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace sf {

namespace {
using Clock = std::chrono::steady_clock;
double msSince(Clock::time_point t) { return std::chrono::duration<double, std::milli>(Clock::now() - t).count(); }
} // namespace

int runAppBenchmark(BenchCommandLine cl) {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 0); // as in the app: the view antialiases in its own target
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 0);
    SDL_Window* window = SDL_CreateWindow("SculptForge benchmark", 1600, 960, SDL_WINDOW_OPENGL | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (!window) {
        std::fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    SDL_GLContext context = SDL_GL_CreateContext(window);
    if (!context) {
        std::fprintf(stderr, "OpenGL 3.3 context creation failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    SDL_GL_MakeCurrent(window, context);
    SDL_GL_SetSwapInterval(0); // measure the frame, not the display's refresh
    int code = 1;
    Renderer renderer;
    std::string error;
    if (const char* missing = gl::load([](const char* n) { return reinterpret_cast<gl::GenericProc>(SDL_GL_GetProcAddress(n)); })) {
        std::fprintf(stderr, "Missing OpenGL function: %s\n", missing);
    } else if (!renderer.init(error)) {
        std::fprintf(stderr, "%s\n", error.c_str());
    } else {
        // SF_BENCH_STROKE_SHADE_MS=N: a micro stroke's shading per frame held to N ms (TierConfig::strokeShadeMs; 0 = the
        // points budget only, as before 11-04).
        if (const char* e = std::getenv("SF_BENCH_STROKE_SHADE_MS")) {
            TierConfig t = currentTierConfig();
            t.strokeShadeMs = std::atof(e);
            setCurrentTierConfig(t);
        }
        BenchGpu gpu;
        gpu.description = std::string(reinterpret_cast<const char*>(gl::GetString(GL_RENDERER))) + ", OpenGL " +
                          reinterpret_cast<const char*>(gl::GetString(GL_VERSION));
        // SF_BENCH_FLAT=1: the mesh drawn with flat shading (the Material palette's Flat).
        const bool flat = std::getenv("SF_BENCH_FLAT") && std::string(std::getenv("SF_BENCH_FLAT")) == "1";
        // SF_BENCH_RENDER_CHECK=1: each scene also drawn in Lit Sphere, PBR, flat and wire on this GPU, and the run fails (exit 4)
        // when the model is not in the picture (render_matrix's check on the real hardware: nightly).
        const bool renderCheck = std::getenv("SF_BENCH_RENDER_CHECK") && std::string(std::getenv("SF_BENCH_RENDER_CHECK")) == "1";
        bool checkPbr = false, checkWire = false, checkFlat = false, renderCheckFailed = false;
        // SF_BENCH_GLASS=1: the mesh is a glass Part (core/PartGlass.h): its orbit rows say what glass costs a frame.
        const bool glass = std::getenv("SF_BENCH_GLASS") && std::string(std::getenv("SF_BENCH_GLASS")) == "1";
        // SF_BENCH_MATSET=<set id or a set's folder>: the mesh wears that material set (core/MaterialSet.h: the library's, a
        // built-in, or a folder holding set.sfmaterial and its PNGs, which needs no library) and the orbit frames draw in the
        // PBR view, so the cost of the triplanar material shows against a run without it.
        const char* matSetEnv = std::getenv("SF_BENCH_MATSET");
        const std::string matSetId = matSetEnv ? matSetEnv : "";
        std::shared_ptr<const MaterialSetPlanes> matSetPlanes;
        if (!matSetId.empty()) {
            std::string err;
            if (matSetId.find('/') != std::string::npos || matSetId.find('\\') != std::string::npos) {
                std::ifstream f(matSetId + "/" + kMaterialSetFile, std::ios::binary);
                const std::string text((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
                MaterialSet set;
                auto planes = std::make_shared<MaterialSetPlanes>();
                if (f && parseMaterialSet(text, matSetId, set, err) && packMaterialSetPlanes(set, *planes, err)) matSetPlanes = planes;
                else if (err.empty()) err = "cannot read " + matSetId + "/" + kMaterialSetFile;
            } else {
                matSetPlanes = materialSetPlanes(matSetId, err);
            }
            if (!matSetPlanes) std::fprintf(stderr, "SF_BENCH_MATSET: %s\n", err.c_str());
        }
        auto scene = [&flat, &glass, &checkPbr, &checkWire, &checkFlat, &matSetPlanes](Mesh& m) {
            SceneMesh sm{1, &m, true, true, nullptr, checkWire, flat || checkFlat};
            sm.pbr = checkPbr || matSetPlanes != nullptr;
            if (glass) sm.glass = glassFromPreset(GlassPreset::Glass);
            if (matSetPlanes) {
                sm.materialPlanes = matSetPlanes;
                sm.materialParams.tileScale = 0.25f * glm::length(m.bounds().max - m.bounds().min);
            }
            return std::vector<SceneMesh>{sm};
        };
        gpu.upload = [&](Mesh& m) {
            SDL_PumpEvents();
            const auto t = Clock::now();
            renderer.syncScene(scene(m));
            gl::Finish();
            return msSince(t);
        };
        size_t orbitDrawn = 0; // triangles the last orbit frame drew
        gpu.orbitFrameMs = [&](Mesh& m, int samples, bool moving) {
            int w = 0, h = 0;
            SDL_GetWindowSizeInPixels(window, &w, &h);
            Camera camera;
            camera.aspect = float(w) / float(std::max(h, 1));
            camera.frame(m.bounds());
            RenderSettings settings;
            settings.motionProxy = moving;
            // SF_BENCH_CULL=1: Tool > Viewport Look > Backface culling on (#68).
            settings.backfaceCulling = std::getenv("SF_BENCH_CULL") && std::string(std::getenv("SF_BENCH_CULL")) == "1";
            // SF_BENCH_FLOOR_GRID=1: View > Display > Floor grid on (#115).
            const char* grid = std::getenv("SF_BENCH_FLOOR_GRID");
            settings.floorGrid = grid && std::string(grid) == "1";
            // SF_BENCH_OCCLUSION=1: view shadows and AO on (render/Occlusion.h), with the bench's Lit Sphere shading.
            const char* occ = std::getenv("SF_BENCH_OCCLUSION");
            settings.ambientOcclusion = settings.shadows = settings.occlusionInLitSphere = occ && std::string(occ) == "1";
            if (matSetPlanes) settings.shading = RenderSettings::Shading::Pbr; // (SF_BENCH_MATSET)
            renderer.syncScene(scene(m));
            const int warmup = 5, frames = 120;
            Clock::time_point t;
            for (int i = 0; i < warmup + frames; ++i) {
                if (i == warmup) {
                    gl::Finish();
                    t = Clock::now();
                }
                SDL_PumpEvents();
                if (moving) renderer.syncScene(scene(m)); // as the app does every frame (builds the proxy once)
                camera.yaw = float(i) * 6.2831853f / float(frames);
                renderer.drawView(camera, w, h, settings, {}, samples);
                SDL_GL_SwapWindow(window);
            }
            gl::Finish();
            const double ms = msSince(t) / frames;
            orbitDrawn = renderer.lastDrawnTriangles();
            settings.motionProxy = false; // the view settles (else the next upload would build a proxy too)
            // SF_BENCH_SHOT=prefix: one frame as the window shows it, read back, to check the view draws right.
            if (const char* shot = std::getenv("SF_BENCH_SHOT")) {
                settings.motionProxy = moving;
                renderer.drawView(camera, w, h, settings, {}, samples);
                Image img;
                img.width = w;
                img.height = h;
                img.rgba.resize(size_t(w) * size_t(h) * 4);
                gl::PixelStorei(GL_PACK_ALIGNMENT, 1);
                gl::ReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, img.rgba.data());
                std::vector<uint8_t> flipped(img.rgba.size());
                for (int y = 0; y < h; ++y)
                    std::copy_n(img.rgba.data() + size_t(h - 1 - y) * size_t(w) * 4, size_t(w) * 4, flipped.data() + size_t(y) * size_t(w) * 4);
                img.rgba = std::move(flipped);
                for (size_t i = 3; i < img.rgba.size(); i += 4) img.rgba[i] = 255;
                std::string err;
                img.savePng(std::string(shot) + "-" + std::to_string(m.triangleCount()) + "-" + std::to_string(samples) + (moving ? "x-moving" : "x") + ".png", err);
                settings.motionProxy = false;
            }
            if (renderCheck) {
                struct Mode { const char* name; bool pbr, flat, wire; };
                for (const Mode mode : {Mode{"Lit Sphere", false, false, false}, Mode{"PBR", true, false, false},
                                        Mode{"flat", false, true, false}, Mode{"wire", false, false, true}}) {
                    checkPbr = mode.pbr, checkWire = mode.wire, checkFlat = mode.flat;
                    RenderSettings view;
                    view.shading = mode.pbr ? RenderSettings::Shading::Pbr : RenderSettings::Shading::LitSphere;
                    view.flatShading = mode.flat;
                    view.wireframe = mode.wire;
                    view.gradientBackground = false;
                    view.backgroundColor = glm::vec3(0.06f, 0.30f, 0.12f);
                    renderer.syncScene(scene(m));
                    for (int k = 0; k < 400; ++k) { // (the PBR view's environment is built in the background)
                        renderer.drawView(camera, w, h, view, {}, samples);
                        if (!renderer.environmentPending() && k >= 2) break;
                        SDL_Delay(20);
                    }
                    gl::Finish();
                    Image img;
                    img.width = w;
                    img.height = h;
                    img.rgba.resize(size_t(w) * size_t(h) * 4);
                    gl::PixelStorei(GL_PACK_ALIGNMENT, 1);
                    gl::ReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, img.rgba.data());
                    std::vector<uint8_t> flipped(img.rgba.size());
                    for (int y = 0; y < h; ++y)
                        std::copy_n(img.rgba.data() + size_t(h - 1 - y) * size_t(w) * 4, size_t(w) * 4, flipped.data() + size_t(y) * size_t(w) * 4);
                    img.rgba = std::move(flipped);
                    for (size_t i = 3; i < img.rgba.size(); i += 4) img.rgba[i] = 255;
                    const RenderCoverage r = measureRenderCoverage(img, camera, m.bounds());
                    const bool ok = r.coverage >= kRenderCoverageFloor && r.colors >= 6;
                    std::printf("render-check %-10s %zu triangles: coverage %.1f%%, %d colours%s\n", mode.name, m.triangleCount(),
                                r.coverage * 100.0, r.colors, ok ? "" : "  FAIL: the model is not drawn");
                    if (!ok) {
                        renderCheckFailed = true;
                        if (const char* shot = std::getenv("SF_BENCH_SHOT")) {
                            std::string err;
                            img.savePng(std::string(shot) + "-FAIL-" + mode.name + ".png", err);
                        }
                    }
                }
                checkPbr = checkWire = checkFlat = false;
                renderer.syncScene(scene(m));
            }
            renderer.drawView(camera, w, h, settings, {}, samples);
            gl::Finish();
            return ms;
        };
        gpu.motionSetupMs = [&](Mesh& m) {
            int w = 0, h = 0;
            SDL_GetWindowSizeInPixels(window, &w, &h);
            Camera camera;
            camera.aspect = float(w) / float(std::max(h, 1));
            camera.frame(m.bounds());
            RenderSettings settings;
            settings.motionProxy = true;
            m.topologyDirty = true; // everything new, as after opening or dividing
            renderer.syncScene(scene(m));
            renderer.drawView(camera, w, h, settings, {}, 1); // the first moving frame asks for the proxy
            gl::Finish();
            const auto t = Clock::now();
            renderer.syncScene(scene(m));
            while (renderer.proxiesPending()) renderer.syncScene(scene(m)); // (built a few ms a frame: all of them)
            gl::Finish();
            return msSince(t);
        };
        gpu.gpuBytes = [&] { return renderer.gpuBytes(); };
        gpu.drawnTriangles = [&] { return orbitDrawn; };
        code = runBenchCommandLine(cl, "## With the GPU (sculptforge --bench)\n\n", &gpu);
        if (renderCheckFailed && code == 0) code = 4;
        renderer.shutdown();
    }
    SDL_GL_DestroyContext(context);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return code;
}

} // namespace sf
