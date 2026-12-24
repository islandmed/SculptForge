// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// UI tests for "the model is drawn" (0.12.15: a 48M-triangle mesh was invisible in PBR, and no test noticed, because the tests
// checked that nothing crashed). docs/testing-flow.md, "Render matrix"; the cells are tests/render_matrix/*.sfui.
//
//   gl_limits texels=N       the buffer-texture limit the renderer reads (and the most one micro buffer holds) is at most N
//                            texels, as on a small GPU, so a mesh runs the path past the limits on any machine; 0: the driver's.
//                            Tests only: no setting or environment reaches it.
//   gl_limits copies=0|1|auto partial buffer updates as GPU copies (1) or BufferSubData (0) whatever the driver; auto: as the
//                            driver needs (gl::copyUploads: copies on OpenGL over D3D12). Tests only, as texels=.
//   gl_limits reject_textured=1 the first textured draw of a Part counts as a driver error (Renderer::drawSlot): the Part draws
//                            without its texture and the status says so. Tests only, as texels=; 0 turns it off.
//   render_cell NAME mode=lit|pbr|flat|wire|groups|part [min=F|max=F] [size=PX] [splats=1]   (groups: Lit Sphere with Show Face Groups; part: the active Part with a Lit Sphere of its own)
//                            the scene drawn offscreen (256 px square) with that shading: at least F (default 0.25) of the pixels
//                            inside the model's projected box differ from the background, and they are not all one colour. A
//                            failing cell is listed by NAME (the script's "mode x path") with its picture in --ui-out, and
//                            the script goes on, so every empty cell of a run is named. splats=1: the loaded splats alone (the
//                            box is theirs); when they carry view-dependent colour (SH degree >= 1) it must show: drawn again
//                            with their plain colour only, at least 10% of the box changes; drawn with that colour per
//                            quad corner (not the once-a-splat pre-pass), no channel differs by more than 1/255.
//                            After the frame the context must still draw (gl::contextHealthy): a cell fails when the
//                            GPU dropped the device.
//                            max=F instead: at most F of the box differs from the background (what is hidden is not drawn).
//                            occlusion=F: the view's ambient occlusion and shadows are on (4x multisample, the view's own depth
//                            path), and at least F of the box's pixels are darker than the same view with both off: a driver
//                            where the multisample depth reads as empty (1.0 everywhere, no GL error) darkens nothing.
//   matset_fixture [tile=F] [name=X] a material set made here (a 16 px red/blue checker colour, a roughness ramp, an OpenGL normal
//                            map tilted +x, a flat 16-bit height) imported into the run's library and worn by the active Part at
//                            tile scale F (default 1.5). Tests only: nothing is read from outside the run.
//   matset_check [mean=F] [p99=F] [size=PX] the active Part drawn unlit in the PBR view with its material set (the MATSET
//                            program's colour alone), against sf::sampleTriplanar at every pixel's surface point (a ray through
//                            the pixel, the mesh's smooth normal), away from silhouettes and creases: the mean error must stay
//                            under F (default 3/255) and the 99th percentile under F (default 12/255), else the step fails and
//                            names both. The seams the blend could leave show up as big errors along the planes' borders.
// Values: render_coverage (the last cell's share, 0-1), matset_error_mean / matset_error_p99 (the last check's, 0-255),
// material_sets_gpu (sets on the GPU now), material_sets (sets listed), material_set_worn (the active Part's set: its
// place in material_sets + 1, 0 = none), material_set_tile / material_set_rotation (its values),
// material_set_part_size (the active Part's mesh diagonal).
#include "app/App.h"
#include "app/Demo.h"
#include "app/RenderCoverage.h"
#include "core/BakeImage.h"
#include "core/Image.h"
#include "core/MaterialSet.h"
#include "core/TextureProjection.h"
#include "render/GL.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <set>

namespace sf {

bool Demo::parseRenderStep(int line, const std::vector<std::string>& w, std::string& error) {
    const std::string& verb = w[0];
    if (verb == "matset_fixture") return parseMatsetFixture(line, w, error);
    if (verb == "matset_check") return parseMatsetCheck(line, w, error);
    if (verb == "gl_limits") {
        if (w.size() < 2) {
            error = "'gl_limits' needs texels=N (0: the driver's limits) or copies=0|1|auto";
            return false;
        }
        for (size_t i = 1; i < w.size(); ++i) {
            if (w[i].rfind("texels=", 0) == 0) {
                const unsigned long texels = std::strtoul(w[i].c_str() + 7, nullptr, 10);
                run([texels] { gl::setTestTexelLimit(uint32_t(texels)); });
            } else if (w[i] == "reject_textured=0" || w[i] == "reject_textured=1") {
                const bool reject = w[i] == "reject_textured=1";
                run([reject] { gl::setTestRejectTextured(reject); });
            } else if (w[i] == "copies=0" || w[i] == "copies=1" || w[i] == "copies=auto") {
                const int copies = w[i] == "copies=auto" ? -1 : w[i] == "copies=1" ? 1 : 0;
                run([copies] { gl::setTestCopyUploads(copies); });
            } else {
                error = "'gl_limits': unknown argument '" + w[i] + "' (texels=N, copies=0|1|auto, reject_textured=0|1)";
                return false;
            }
        }
        return true;
    }
    // render_cell NAME mode=... [min=F] [size=PX] [splats=1] [target=X,Y,Z distance=D: a close-up, the camera D from that point]
    if (w.size() < 3) {
        error = "'render_cell' needs NAME mode=lit|pbr|flat|wire|groups";
        return false;
    }
    std::string mode;
    double floor = kRenderCoverageFloor;
    double occlusionMin = -1.0; // occlusion=F: the share of the box the view's AO and shadows must darken (-1: not asked)
    double most = -1.0; // max=F: at most F of the box drawn (-1: no limit, and the floor and colour checks apply)
    int size = 256;
    float distance = 0.0f; // 0 = frame the scene
    glm::vec3 target(0.0f);
    bool splats = false;
    bool lights = false;
    for (size_t i = 2; i < w.size(); ++i) {
        if (w[i].rfind("mode=", 0) == 0) mode = w[i].substr(5);
        else if (w[i].rfind("min=", 0) == 0) floor = std::strtod(w[i].c_str() + 4, nullptr);
        else if (w[i].rfind("occlusion=", 0) == 0) occlusionMin = std::strtod(w[i].c_str() + 10, nullptr);
        else if (w[i].rfind("max=", 0) == 0) most = std::strtod(w[i].c_str() + 4, nullptr);
        else if (w[i].rfind("size=", 0) == 0) size = std::clamp(std::atoi(w[i].c_str() + 5), 64, 1024);
        else if (w[i].rfind("distance=", 0) == 0) distance = std::max(float(std::strtod(w[i].c_str() + 9, nullptr)), 0.0f);
        else if (w[i].rfind("target=", 0) == 0) {
            if (std::sscanf(w[i].c_str() + 7, "%f,%f,%f", &target.x, &target.y, &target.z) != 3) {
                error = "'render_cell': target wants X,Y,Z";
                return false;
            }
        }
        else if (w[i] == "splats=1") splats = true;
        else if (w[i] == "lights=1") lights = true; // four added lights (Key, Fill, Rim, Fill: Material > Light > Lights)
        else {
            error = "'render_cell': unknown argument '" + w[i] + "'";
            return false;
        }
    }
    if (mode != "lit" && mode != "pbr" && mode != "flat" && mode != "wire" && mode != "groups" && mode != "part") {
        error = "'render_cell' needs mode=lit|pbr|flat|wire|groups|part";
        return false;
    }
    const std::string name = w[1];
    steps_.push_back([this, line, name, mode, floor, most, occlusionMin, size, splats, lights, distance, target](float t) {
        if (t == 0.0f) return false; // a settled frame
        App& app = app_;
        const RenderSettings saved = app.renderSettings_;
        RenderSettings& s = app.renderSettings_;
        // part: the active Part shaded with a Lit Sphere of its own (Sculpt, index 0) while the scene keeps its material
        // (part_material): the per-Part texture and cavity path, drawn like any other cell.
        const int savedPartMaterial = app.doc_.activePartInfo().litsphere;
        if (mode == "part") app.doc_.activePartInfo().litsphere = 0;
        s.shading = mode == "pbr" ? RenderSettings::Shading::Pbr : RenderSettings::Shading::LitSphere;
        s.flatShading = mode == "flat";
        s.wireframe = mode == "wire";
        s.showFaceGroups = mode == "groups";
        if (lights)
            s.lights = {viewLightPreset(ViewLight::Role::Key), viewLightPreset(ViewLight::Role::Fill), viewLightPreset(ViewLight::Role::Rim),
                        viewLightPreset(ViewLight::Role::Fill)};
        s.gradientBackground = false;
        s.backgroundColor = glm::vec3(0.06f, 0.30f, 0.12f); // (unlike any shaded surface's colour)
        s.dimInactive = false;
        s.fullDetail = true;
        s.showMesh = !splats;
        s.showSplats = true;
        s.splatViewColor = true;
        if (occlusionMin >= 0.0) s.ambientOcclusion = s.shadows = true;
        const bool forced = app.splatViewColorForced_;
        app.splatViewColorForced_ = splats; // (the floor tier draws plain colour; CI's software GL is one)
        app.syncScene();
        Camera cam;
        cam.aspect = 1.0f;
        cam.yaw = glm::radians(30.0f);
        cam.pitch = glm::radians(20.0f);
        const AABB bounds = splats ? app.doc_.splats.bounds(0.9f) : app.sceneBounds();
        if (bounds.valid()) cam.frame(bounds);
        if (distance > 0.0f) { // a close-up: looking down -z at `target` from `distance` away (the micro levels' draw-above path)
            cam.yaw = cam.pitch = 0.0f;
            cam.target = target;
            cam.distance = distance;
        }
        Image img;
        img.width = img.height = size;
        std::string err;
        bool ok = true;
        // Focus Detail and the environment stream in over frames: draw until they have (as the view does while it is open).
        for (int k = 0; k < 24 && ok; ++k) {
            if (app.doc_.mesh.micro && app.doc_.mesh.micro->focus) {
                app.updateFocusDetail(float(size));
                app.syncScene();
            }
            ok = app.renderer_.renderToImage(cam, size, size, s, img.rgba, err);
            if (k >= 1 && !app.renderer_.environmentPending() && !(app.doc_.mesh.micro && app.doc_.mesh.micro->focus)) break;
        }
        // The same view with the splats' plain colour only: the share of the box that changes.
        double viewColorShare = -1.0;
        int prepassDiff = -1; // the largest channel difference, pre-pass vs per corner (0-255)
        if (ok && splats && app.doc_.splats.shDegree > 0) {
            Image plain;
            plain.width = plain.height = size;
            s.splatViewColor = false;
            ok = app.renderer_.renderToImage(cam, size, size, s, plain.rgba, err);
            const RenderCoverage box = measureRenderCoverage(img, cam, bounds);
            size_t changed = 0;
            for (size_t p = 0; ok && p + 3 < img.rgba.size(); p += 4)
                for (int ch = 0; ch < 3; ++ch)
                    if (std::abs(int(img.rgba[p + size_t(ch)]) - int(plain.rgba[p + size_t(ch)])) > 6) {
                        ++changed;
                        break;
                    }
            viewColorShare = box.boxW * box.boxH > 0 ? double(changed) / double(box.boxW * box.boxH) : 0.0;
            // The same view with that colour per quad corner (the old path): the pre-pass's once a splat must match it.
            Image corner;
            corner.width = corner.height = size;
            s.splatViewColor = true;
            s.splatShPerVertex = true;
            ok = ok && app.renderer_.renderToImage(cam, size, size, s, corner.rgba, err);
            // Colour only: the pre-pass carries the colour, never the opacity. On Mesa's OpenGL over D3D12 the same draw twice gives
            // one pixel whose ALPHA differs by up to 4 (a splat pile-up at the discard threshold; 0.14.3 T1, 1 run in ~8), colour by 1.
            for (size_t p = 0; ok && p < img.rgba.size(); ++p)
                if (p % 4 != 3) prepassDiff = std::max(prepassDiff, std::abs(int(img.rgba[p]) - int(corner.rgba[p])));
            if (!app.renderer_.splatColorPrepass()) prepassDiff = 256; // (both drawn per corner: nothing compared)
        }
        // The same view with AO and shadows off: the share of the box they darkened (by more than 12/765 of red + green + blue).
        double darkened = -1.0;
        if (ok && occlusionMin >= 0.0) {
            Image plain;
            plain.width = plain.height = size;
            s.ambientOcclusion = s.shadows = false;
            ok = app.renderer_.renderToImage(cam, size, size, s, plain.rgba, err);
            const RenderCoverage box = measureRenderCoverage(img, cam, bounds);
            size_t darker = 0;
            for (size_t p = 0; ok && p + 3 < img.rgba.size(); p += 4) {
                int drop = 0;
                for (int ch = 0; ch < 3; ++ch) drop += int(plain.rgba[p + size_t(ch)]) - int(img.rgba[p + size_t(ch)]);
                if (drop > 12) ++darker;
            }
            darkened = box.boxW * box.boxH > 0 ? double(darker) / double(box.boxW * box.boxH) : 0.0;
        }
        app.renderSettings_ = saved;
        app.doc_.activePartInfo().litsphere = savedPartMaterial;
        app.splatViewColorForced_ = forced;
        app.syncScene();
        // ... and the GPU still has its device after the frame (Mesa's OpenGL over D3D12 removed it after micro strokes:
        // render/BufferUpload.h); a lost device draws nothing again, so it fails here by its name, not as an empty cell.
        gl::Finish();
        const bool healthy = gl::contextHealthy();
        std::string why;
        RenderCoverage r;
        if (!healthy) why = "the GPU dropped the device (GL context lost) by this frame", ok = false;
        else if (!ok) why = "the render failed: " + err;
        else if (!bounds.valid()) why = splats ? "no splats are loaded" : "the scene has no model";
        else {
            r = measureRenderCoverage(img, cam, bounds);
            lastRenderCoverage_ = r.coverage;
            char buf[200];
            if (most >= 0.0) {
                if (r.coverage > most) {
                    std::snprintf(buf, sizeof buf, "too much is drawn: %.0f%% of its %dx%d px box differs from the background, wanted at most %.0f%%",
                                  r.coverage * 100.0, r.boxW, r.boxH, most * 100.0);
                    why = buf;
                }
            } else if (r.coverage < floor) {
                std::snprintf(buf, sizeof buf, "the model is not drawn: %.0f%% of its %dx%d px box differs from the background, wanted %.0f%%",
                              r.coverage * 100.0, r.boxW, r.boxH, floor * 100.0);
                why = buf;
            } else if (r.colors < 6) {
                std::snprintf(buf, sizeof buf, "the model is one flat colour (%d distinct colours in %.0f%% of its box)", r.colors, r.coverage * 100.0);
                why = buf;
            } else if (darkened >= 0.0 && darkened < occlusionMin) {
                std::snprintf(buf, sizeof buf, "ambient occlusion and shadows darken %.1f%% of the box, wanted %.1f%% (the multisample depth they read is empty?)",
                              darkened * 100.0, occlusionMin * 100.0);
                why = buf;
            } else if (viewColorShare >= 0.0 && viewColorShare < 0.1) {
                std::snprintf(buf, sizeof buf, "the view-dependent colour is not drawn: %.1f%% of the box changes without it, wanted 10%%",
                              viewColorShare * 100.0);
                why = buf;
            } else if (prepassDiff > 255) {
                why = "the view colour pre-pass did not run (drawn per corner)";
            } else if (prepassDiff > 1) {
                std::snprintf(buf, sizeof buf, "the view colour pre-pass differs from the per-corner colour by %d/255, wanted <= 1",
                              prepassDiff);
                why = buf;
            }
        }
        if (ok) lastRenderCoverage_ = r.coverage;
        std::printf("render_cell %-40s coverage %5.1f%%, %d colours", name.c_str(), r.coverage * 100.0, r.colors);
        if (darkened >= 0.0) std::printf(", darkened by AO + shadows %.1f%%", darkened * 100.0);
        if (viewColorShare >= 0.0) std::printf(", view colour %.1f%%, pre-pass diff %d", viewColorShare * 100.0, prepassDiff);
        std::printf("%s\n", why.empty() ? "" : "  FAIL");
        if (!why.empty()) {
            std::string path;
            if (!shotDir_.empty() && ok) {
                std::string file = name;
                for (char& c : file)
                    if (!std::isalnum(static_cast<unsigned char>(c))) c = '_';
                path = shotDir_ + "/FAIL-cell-" + file + ".png";
                std::string perr;
                if (!img.savePng(path, perr)) path.clear();
            }
            failures_.push_back(scriptName_ + ":" + std::to_string(line) + ": render cell " + name + ": " + why +
                                (path.empty() ? "" : " (picture: " + path + ")"));
            std::printf("FAIL %s\n", failures_.back().c_str());
        }
        return true;
    });
    return true;
}

double Demo::queryRender(const std::string& name, bool& known) const {
    if (name == "render_coverage") return lastRenderCoverage_;
    if (name == "matset_error_mean") return matsetErrorMean_;
    if (name == "matset_error_p99") return matsetErrorP99_;
    if (name == "material_sets_gpu") return app_.renderer_.materialSetsOnGpu();
    if (name == "material_sets") // (the grid's tiles: a retired built-in has none)
        return double(std::count_if(materialSets().begin(), materialSets().end(), [](const MaterialSet& m) { return !m.retired; }));
    if (name == "material_set_worn") { // the active Part's set: its place in the list + 1 (0 = none)
        const std::string& id = app_.doc_.activePartInfo().materialSet().id;
        const auto& sets = materialSets();
        for (size_t i = 0; i < sets.size(); ++i)
            if (sets[i].id == id) return double(i + 1);
        return 0.0;
    }
    if (name == "material_set_tile") return double(app_.doc_.activePartInfo().materialSet().tileScale);
    if (name == "material_set_rotation") return double(app_.doc_.activePartInfo().materialSet().rotation);
    if (name == "material_set_part_size") { // the active Part's mesh bounds diagonal: what the default pattern size scales by
        const AABB b = app_.doc_.partMesh(app_.doc_.activePart).bounds();
        return b.valid() ? double(glm::length(b.max - b.min)) : 0.0;
    }
    known = false;
    return 0.0;
}

// ---------------------------------------------------------------------------
// Material sets (core/MaterialSet.h): a fixture set and the shader-against-reference check
// ---------------------------------------------------------------------------

bool Demo::parseMatsetFixture(int line, const std::vector<std::string>& w, std::string& error) {
    float tile = 1.5f;
    std::string name = "Fixture Set";
    for (size_t i = 1; i < w.size(); ++i) {
        if (w[i].rfind("tile=", 0) == 0) tile = float(std::atof(w[i].c_str() + 5));
        else if (w[i].rfind("name=", 0) == 0) name = w[i].substr(5);
        else {
            error = "'matset_fixture': unknown argument '" + w[i] + "' (tile=F, name=X)";
            return false;
        }
    }
    steps_.push_back([this, line, tile, name](float t) {
        if (t == 0.0f) return false;
        namespace fs = std::filesystem;
        std::error_code ec;
        const fs::path dir = fs::path(materialLibraryDir()) / "fixture-source";
        fs::create_directories(dir, ec);
        const int n = 16;
        Image img;
        img.width = img.height = n;
        img.rgba.resize(size_t(n) * size_t(n) * 4);
        const auto fill = [&](auto&& fn) {
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x) {
                    const std::array<uint8_t, 4> px = fn(x, y);
                    for (int c = 0; c < 4; ++c) img.rgba[(size_t(y) * size_t(n) + size_t(x)) * 4 + size_t(c)] = px[size_t(c)];
                }
        };
        std::string err;
        bool ok = true;
        // A smooth colour ramp (red along u, green along v) rather than a hard checker: what the reference compares, where a
        // texel step would differ by the sampling position alone.
        fill([&](int x, int y) { return std::array<uint8_t, 4>{uint8_t(40 + x * 13), uint8_t(40 + y * 13), 90, 255}; });
        ok = ok && img.savePng((dir / "basecolor.png").string(), err);
        fill([&](int x, int) { return std::array<uint8_t, 4>{uint8_t(x * 255 / (n - 1)), 0, 0, 255}; });
        ok = ok && img.savePng((dir / "roughness.png").string(), err);
        fill([&](int, int) { return std::array<uint8_t, 4>{204, 128, 229, 255}; }); // (0.6, 0, 0.8), green up
        ok = ok && img.savePng((dir / "normal_gl.png").string(), err);
        std::vector<uint16_t> h(size_t(n) * size_t(n), 32768);
        ok = ok && savePng16((dir / "height.png").string(), n, n, 1, h, err);
        if (!ok) {
            fail(line, "matset_fixture: " + err);
            return true;
        }
        MaterialImportResult r;
        if (!importMaterialSet({dir.string()}, name, -1, r, err)) {
            fail(line, "matset_fixture: import: " + err);
            return true;
        }
        fs::remove_all(dir, ec);
        std::string msg;
        TriplanarParams params{tile, 0.0f, 4.0f};
        if (!applyMaterialSet(app_.doc_, -1, r.id, &params, msg)) fail(line, "matset_fixture: " + msg);
        return true;
    });
    return true;
}

bool Demo::parseMatsetCheck(int line, const std::vector<std::string>& w, std::string& error) {
    double meanLimit = 3.0, p99Limit = 12.0;
    int size = 256;
    for (size_t i = 1; i < w.size(); ++i) {
        if (w[i].rfind("mean=", 0) == 0) meanLimit = std::atof(w[i].c_str() + 5);
        else if (w[i].rfind("p99=", 0) == 0) p99Limit = std::atof(w[i].c_str() + 4);
        else if (w[i].rfind("size=", 0) == 0) size = std::clamp(std::atoi(w[i].c_str() + 5), 64, 1024);
        else {
            error = "'matset_check': unknown argument '" + w[i] + "' (mean=F, p99=F, size=PX)";
            return false;
        }
    }
    steps_.push_back([this, line, meanLimit, p99Limit, size](float t) {
        if (t == 0.0f) return false;
        App& app = app_;
        const Part& part = app.doc_.activePartInfo();
        if (part.materialSet().empty()) {
            fail(line, "matset_check: the active Part wears no material set");
            return true;
        }
        std::string err;
        const std::shared_ptr<const MaterialSetPlanes> planes = materialSetPlanes(part.materialSet().id, err);
        if (!planes) {
            fail(line, "matset_check: " + err);
            return true;
        }
        const RenderSettings saved = app.renderSettings_;
        RenderSettings& s = app.renderSettings_;
        s.shading = RenderSettings::Shading::Pbr;
        s.unlit = true; // the set's colour alone, through the MATSET program
        s.flatShading = s.wireframe = s.showFaceGroups = s.showMask = s.showVertexPaint = false;
        s.showTexture = true;
        s.ambientOcclusion = s.shadows = false;
        s.gradientBackground = false;
        s.backgroundColor = glm::vec3(0.06f, 0.30f, 0.12f);
        s.dimInactive = false;
        s.fullDetail = true;
        s.showMesh = true;
        s.showSplats = false;
        app.syncScene();
        Camera cam;
        cam.aspect = 1.0f;
        cam.yaw = glm::radians(30.0f);
        cam.pitch = glm::radians(20.0f);
        const AABB bounds = app.sceneBounds();
        if (bounds.valid()) cam.frame(bounds);
        Image img;
        img.width = img.height = size;
        bool ok = true;
        for (int k = 0; k < 24 && ok; ++k) { // (the environment streams in over frames; the unlit draw needs the PBR program only)
            ok = app.renderer_.renderToImage(cam, size, size, s, img.rgba, err);
            if (k >= 1 && !app.renderer_.environmentPending()) break;
        }
        app.renderSettings_ = saved;
        app.syncScene();
        if (!ok) {
            fail(line, "matset_check: the render failed: " + err);
            return true;
        }
        // The reference at every pixel's surface point: the pixel's ray against the mesh, the smooth normal from the hit
        // triangle's corners (what the vertex shader interpolates), sf::sampleTriplanar's colour through the shader's finish().
        Mesh& mesh = app.doc_.mesh;
        app.doc_.syncBvh();
        const TriplanarParams params{part.materialSet().tileScale, part.materialSet().rotation, part.materialSet().blendSharpness};
        std::vector<glm::vec3> hitN(size_t(size) * size_t(size), glm::vec3(0.0f));
        std::vector<glm::vec3> ref(size_t(size) * size_t(size), glm::vec3(-1.0f));
        const bool smooth = mesh.normals.size() == mesh.vertexCount();
        for (int y = 0; y < size; ++y)
            for (int x = 0; x < size; ++x) {
                glm::vec3 o, d;
                cam.screenRay(float(x) + 0.5f, float(y) + 0.5f, float(size), float(size), o, d);
                RayHit hit;
                if (!app.doc_.bvh.raycast(mesh, o, d, hit) || hit.triangle >= mesh.triangleCount()) continue;
                const glm::uvec3 tri = mesh.triangles[hit.triangle];
                glm::vec3 n = hit.normal;
                if (smooth) { // barycentric weights of the hit inside its triangle
                    const glm::vec3 a = mesh.positions[tri[0]], b = mesh.positions[tri[1]], c = mesh.positions[tri[2]];
                    const glm::vec3 v0 = b - a, v1 = c - a, v2 = hit.position - a;
                    const float d00 = glm::dot(v0, v0), d01 = glm::dot(v0, v1), d11 = glm::dot(v1, v1), d20 = glm::dot(v2, v0), d21 = glm::dot(v2, v1);
                    const float den = d00 * d11 - d01 * d01;
                    if (std::abs(den) > 1e-20f) {
                        const float v = (d11 * d20 - d01 * d21) / den, ww = (d00 * d21 - d01 * d20) / den;
                        n = mesh.normals[tri[0]] * (1.0f - v - ww) + mesh.normals[tri[1]] * v + mesh.normals[tri[2]] * ww;
                    }
                }
                const float nl = glm::length(n);
                if (nl < 1e-6f) continue;
                n /= nl;
                const size_t i = size_t(y) * size_t(size) + size_t(x);
                hitN[i] = n;
                const glm::vec3 c = sampleTriplanar(*planes, params, hit.position, n, &mesh.frame).color;
                ref[i] = glm::pow(glm::clamp(c, 0.0f, 1.0f), glm::vec3(1.0f / 2.2f)) * 255.0f;
            }
        std::vector<double> errors;
        double sum = 0.0;
        int seamPixels = 0;
        for (int y = 1; y + 1 < size; ++y)
            for (int x = 1; x + 1 < size; ++x) {
                const size_t i = size_t(y) * size_t(size) + size_t(x);
                if (ref[i].x < 0.0f) continue;
                bool interior = true; // every neighbour hit, with a normal close to this one (not a silhouette or a crease)
                for (const int k : {int(i) - 1, int(i) + 1, int(i) - size, int(i) + size})
                    interior = interior && ref[size_t(k)].x >= 0.0f && glm::dot(hitN[size_t(k)], hitN[i]) > 0.95f;
                if (!interior) continue;
                double e = 0.0;
                for (int c = 0; c < 3; ++c) e = std::max(e, std::abs(double(img.rgba[i * 4 + size_t(c)]) - double(ref[i][c])));
                errors.push_back(e);
                sum += e;
                if (e > p99Limit) ++seamPixels;
            }
        if (errors.size() < 500) {
            fail(line, "matset_check: only " + std::to_string(errors.size()) + " interior pixels to compare (is the model drawn?)");
            return true;
        }
        std::sort(errors.begin(), errors.end());
        matsetErrorMean_ = sum / double(errors.size());
        matsetErrorP99_ = errors[size_t(double(errors.size() - 1) * 0.99)];
        char buf[240];
        std::snprintf(buf, sizeof buf, "matset_check: %zu pixels, error mean %.2f, p99 %.2f, max %.1f (of 255), %d past p99 limit",
                      errors.size(), matsetErrorMean_, matsetErrorP99_, errors.back(), seamPixels);
        std::printf("  %s\n", buf);
        if (matsetErrorMean_ > meanLimit || matsetErrorP99_ > p99Limit) {
            std::string e2;
            if (!shotDir_.empty()) img.savePng(shotDir_ + "/matset-check-gpu.png", e2);
            Image refImg;
            refImg.width = refImg.height = size;
            refImg.rgba.assign(size_t(size) * size_t(size) * 4, 255);
            for (size_t i = 0; i < ref.size(); ++i)
                for (int c = 0; c < 3; ++c) refImg.rgba[i * 4 + size_t(c)] = ref[i].x < 0.0f ? uint8_t(0) : uint8_t(std::lround(ref[i][c]));
            if (!shotDir_.empty()) refImg.savePng(shotDir_ + "/matset-check-reference.png", e2);
            fail(line, std::string(buf) + "; wanted mean <= " + std::to_string(meanLimit) + ", p99 <= " + std::to_string(p99Limit) +
                           " (matset-check-gpu.png and matset-check-reference.png in --ui-out)");
        }
        return true;
    });
    return true;
}

} // namespace sf
