// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Parametric Head (core/GnmHead.h): the embedded model parses; the C++ evaluator matches GNM's own float maths
// (tests/data/gnm_head_ref.txt, written by tools/gnm/bake_gnm_head.py from the original model) at the template and
// at 3 random parameter sets, within the int8 rounding bound; the head is all quads with UVs, edge-manifold,
// mirror-symmetric at zero, centred and standing on the ground at life size; sliders reshape it in place only
// while it is unsculpted; the commands; a damaged file is refused.
#include "TestHarness.h"

#include "core/Commands.h"
#include "core/CloseHoles.h"
#include "core/GnmHead.h"
#include "core/Project.h"
#include "core/Timeline.h"
#include "io/Zip.h"
#include "core/Multires.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <map>
#include <sstream>
#include <vector>

using namespace sf;

namespace {

struct RefSet {
    float tolerance = 0.0f;
    std::vector<float> coefficients;
    std::vector<std::pair<uint32_t, glm::vec3>> vertices;
};

std::vector<RefSet> readReference() {
    std::ifstream f(SF_TEST_DATA_DIR "/gnm_head_ref.txt");
    std::vector<RefSet> sets;
    std::string line;
    while (std::getline(f, line)) {
        std::istringstream in(line);
        std::string tag;
        in >> tag;
        if (tag == "set") {
            RefSet s;
            int index = 0;
            in >> index >> s.tolerance;
            for (float c; in >> c;) s.coefficients.push_back(c);
            sets.push_back(std::move(s));
        } else if (tag == "v" && !sets.empty()) {
            uint32_t v = 0;
            glm::vec3 p;
            in >> v >> p.x >> p.y >> p.z;
            sets.back().vertices.push_back({v, p});
        }
    }
    return sets;
}

} // namespace

TEST(gnm_head_model_parses) {
    std::string error;
    const GnmHeadModel* m = gnmHeadModel(&error);
    CHECK(m != nullptr);
    if (!m) {
        std::printf("  %s\n", error.c_str());
        return;
    }
    CHECK(m->parts.size() == size_t(5));
    CHECK(m->parts[0].name == "Head" && m->parts[1].name == "Left Eye" && m->parts[2].name == "Right Eye");
    CHECK(m->parts[3].name == "Teeth" && m->parts[4].name == "Tongue"); // (an open mouth shows a mouth, not a hollow)
    CHECK(m->colors.size() == m->vertexCount());
    // The eyes have a dark pupil and a white, the skin is left white (unpainted).
    float darkest = 1.0f, lightest = 0.0f;
    for (uint32_t v = m->parts[1].firstVertex; v < m->parts[1].firstVertex + m->parts[1].vertexCount; ++v) {
        darkest = std::min(darkest, m->colors[v].x);
        lightest = std::max(lightest, m->colors[v].x);
    }
    CHECK(darkest < 0.05f && lightest > 0.7f);
    CHECK(m->colors[m->parts[0].firstVertex] == glm::vec3(1.0f));
    CHECK(m->identity.size() == size_t(40));
    CHECK(m->expression.size() == size_t(kGnmMouthCount + 2 * kGnmEyeCount));
    CHECK(m->identity[0].name == "shape_000" && m->expression[0].name == "mouth_000");
    CHECK(m->expression[kGnmLeftEyeFirst].name == "left_eye_region_000");
    CHECK(m->expression[kGnmRightEyeFirst].name == "right_eye_region_000");
    CHECK(m->vertexCount() > 10000 && m->vertexCount() < 20000);
}

TEST(gnm_head_evaluator_matches_the_reference) {
    const GnmHeadModel* m = gnmHeadModel();
    CHECK(m != nullptr);
    if (!m) return;
    const std::vector<RefSet> sets = readReference();
    CHECK(sets.size() == size_t(4));
    const size_t ni = m->identity.size();
    for (const RefSet& s : sets) {
        CHECK(s.coefficients.size() == ni + m->expression.size());
        CHECK(s.vertices.size() > 50);
        GnmHeadParams p;
        p.identity.assign(s.coefficients.begin(), s.coefficients.begin() + std::ptrdiff_t(ni));
        p.expression.assign(s.coefficients.begin() + std::ptrdiff_t(ni), s.coefficients.end());
        std::vector<glm::vec3> out;
        evaluateGnmHead(*m, p, out);
        float worst = 0.0f;
        for (const auto& [v, want] : s.vertices) {
            CHECK(v < out.size());
            if (v < out.size()) worst = std::max(worst, glm::length(out[v] - want));
        }
        CHECK(worst <= s.tolerance);
        if (worst > s.tolerance) std::printf("  off by %g cm (tolerance %g)\n", double(worst), double(s.tolerance));
    }
    // The parameter sets really move the head (the reference is not just the template).
    CHECK(sets[1].vertices[40].second != sets[0].vertices[40].second);
}

TEST(gnm_head_topology_symmetry_and_placement) {
    Document d;
    std::string error;
    CHECK(newGnmHead(d, {}, 0, error));
    CHECK(d.partCount() == 5);
    CHECK(isGnmHeadScene(d));
    glm::vec3 lo(1e9f), hi(-1e9f);
    for (int i = 0; i < d.partCount(); ++i) {
        const Mesh& m = d.partMesh(i);
        CHECK(m.hasUvs());
        CHECK(m.quadCount() * 2 == m.triangleCount()); // all quads
        std::map<std::pair<uint32_t, uint32_t>, int> edges;
        for (const glm::uvec3& t : m.triangles)
            for (int k = 0; k < 3; ++k) ++edges[{std::min(t[k], t[(k + 1) % 3]), std::max(t[k], t[(k + 1) % 3])}];
        int nonManifold = 0;
        for (const auto& [e, n] : edges) nonManifold += n > 2;
        CHECK(nonManifold == 0);
        for (const glm::vec3& p : m.positions) {
            lo = glm::min(lo, p);
            hi = glm::max(hi, p);
        }
        // Mirror-symmetric: every vertex has a twin at (-x, y, z) in the scene.
    }
    const GnmHeadModel& model = *gnmHeadModel();
    float asym = 0.0f;
    for (size_t v = 0; v < model.vertexCount(); ++v) {
        const glm::vec3 a = model.templatePositions[v], b = model.templatePositions[model.mirror[v]];
        asym = std::max(asym, glm::length(a - glm::vec3(-b.x, b.y, b.z)));
    }
    CHECK(asym < 1e-4f);
    CHECK(std::abs(lo.y) < 1e-4f);                    // standing on the ground
    CHECK(std::abs(lo.x + hi.x) < 1e-3f);              // centred in X
    CHECK(std::abs(lo.z + hi.z) < 1e-3f);              // and in Z
    CHECK(hi.y - lo.y > 25.0f && hi.y - lo.y < 45.0f);  // a life-size head and neck, in centimetres
    CHECK(hi.x - lo.x > 18.0f && hi.x - lo.x < 32.0f);
    // The face looks down +Z: the nose tip is the frontmost point, on the midline.
    const Mesh& head = d.partMesh(0);
    const auto nose = std::max_element(head.positions.begin(), head.positions.end(),
                                       [](const glm::vec3& a, const glm::vec3& b) { return a.z < b.z; });
    CHECK(std::abs(nose->x) < 0.5f);
    CHECK(head.normals[size_t(nose - head.positions.begin())].z > 0.5f); // outward-facing
}

TEST(gnm_head_reshape_in_place_until_sculpted) {
    Document d;
    std::string error;
    CHECK(newGnmHead(d, {}, 0, error));
    const std::vector<glm::vec3> before = d.partMesh(0).positions;
    GnmHeadParams p;
    p.identity = {2.0f, -1.5f, 1.0f};
    p.expression.assign(size_t(kGnmMouthCount + 2 * kGnmEyeCount), 0.0f);
    p.expression[0] = 2.0f;
    CHECK(setGnmHeadShape(d, p));
    float moved = 0.0f;
    for (size_t v = 0; v < before.size(); ++v) moved = std::max(moved, glm::length(d.partMesh(0).positions[v] - before[v]));
    CHECK(moved > 0.5f); // centimetres
    // Same as a new head made at those parameters.
    Document fresh;
    CHECK(newGnmHead(fresh, p, 0, error));
    for (int i = 0; i < 5; ++i) CHECK(fresh.partMesh(i).positions == d.partMesh(i).positions);
    // Back to zero gives the template again.
    CHECK(setGnmHeadShape(d, {}));
    CHECK(d.partMesh(0).positions == before);
    // Once divided it is a sculpt: the sliders leave it alone.
    CHECK(subdivDivide(d.partMesh(0), true, error));
    CHECK(!isGnmHeadScene(d));
    CHECK(!setGnmHeadShape(d, p));
}

// Every shape and mouth slider keeps the head mirror-symmetric (so X symmetry keeps working on what is sculpted).
TEST(gnm_head_sliders_keep_it_symmetric) {
    const GnmHeadModel& model = *gnmHeadModel();
    GnmHeadParams p;
    p.identity.assign(model.identity.size(), 0.0f);
    p.expression.assign(model.expression.size(), 0.0f);
    for (size_t i = 0; i < p.identity.size(); ++i) p.identity[i] = (i % 2 ? -1.0f : 1.0f) * float(1 + i % 3) * 0.6f;
    for (int i = 0; i < kGnmMouthCount; ++i) p.expression[size_t(i)] = (i % 2 ? 1.5f : -1.0f);
    std::vector<glm::vec3> out;
    evaluateGnmHead(model, p, out);
    float asym = 0.0f;
    for (size_t v = 0; v < out.size(); ++v) {
        const glm::vec3 b = out[model.mirror[v]];
        asym = std::max(asym, glm::length(out[v] - glm::vec3(-b.x, b.y, b.z)));
    }
    CHECK(asym < 0.05f); // centimetres (int8 rounding)
    if (asym >= 0.05f) std::printf("  asymmetry %g cm\n", double(asym));
    // The sliders stop at +-kGnmParamLimit, and Random Face stays mild.
    GnmHeadParams far;
    far.identity = {10.0f};
    std::vector<glm::vec3> a, b;
    evaluateGnmHead(model, far, a);
    far.identity = {kGnmParamLimit};
    evaluateGnmHead(model, far, b);
    CHECK(a == b);
    for (uint32_t seed = 1; seed < 20; ++seed)
        for (float x : randomGnmHeadParams(model, seed).identity) CHECK(std::abs(x) <= kGnmRandomLimit);
}

// No holes, before and after Sculpt It (the bust cut and the backs of the eyes, teeth and tongue are capped), and
// every Part wound one way (each edge runs both ways once: no flipped faces).
TEST(gnm_head_sculpt_has_no_holes) {
    Document d;
    std::string error;
    for (int levels : {0, 1}) {
        CHECK(newGnmHead(d, {}, levels, error));
        for (int i = 0; i < d.partCount(); ++i) {
            BoundaryInfo info;
            CHECK(boundaryLoops(d.partMesh(i), &info).empty());
            CHECK(info.openEdges == 0 && info.nonManifoldEdges == 0);
            std::map<std::pair<uint32_t, uint32_t>, int> directed;
            for (const glm::uvec3& t : d.partMesh(i).triangles)
                for (int k = 0; k < 3; ++k) ++directed[{t[k], t[(k + 1) % 3]}];
            int flipped = 0;
            for (const auto& [e, n] : directed) flipped += n != 1 || !directed.count({e.second, e.first});
            CHECK(flipped == 0);
        }
    }
    // Still standing on the ground: the cap of the bust is flat-ish at the bottom, not hanging below it.
    float lo = 1e9f;
    for (const glm::vec3& p : d.partMesh(0).positions) lo = std::min(lo, p.y);
    CHECK(lo > -1.0f);
}

// The sampler's outputs: named expressions (matching the help's names), a masculine-feminine direction that moves
// the face, and varied random faces.
TEST(gnm_head_named_sliders) {
    const GnmHeadModel& model = *gnmHeadModel();
    CHECK(model.presets.size() == kGnmPresetNames.size());
    for (size_t i = 0; i < model.presets.size() && i < kGnmPresetNames.size(); ++i) {
        CHECK(model.presets[i].name == kGnmPresetNames[i]);
        CHECK(model.presets[i].expression.size() == model.expression.size());
    }
    const GnmHeadModel::Preset* smile = findGnmPreset(model, "Smile");
    const GnmHeadModel::Preset* frown = findGnmPreset(model, "Frown");
    CHECK(smile && frown && !findGnmPreset(model, "Nope"));
    CHECK(model.feminine.size() == model.identity.size());
    std::vector<glm::vec3> base, fem, masc;
    evaluateGnmHead(model, {}, base);
    GnmHeadParams p;
    p.feminine = 1.0f;
    evaluateGnmHead(model, p, fem);
    p.feminine = -1.0f;
    evaluateGnmHead(model, p, masc);
    float moved = 0.0f;
    for (size_t v = 0; v < base.size(); ++v) moved = std::max(moved, glm::length(fem[v] - masc[v]));
    CHECK(moved > 0.5f && moved < 5.0f); // centimetres
    // Ancestry: the four groups by name; an even mix (or none given) is the average head; each group alone moves
    // the face, and the mix is normalised (only the proportions count).
    CHECK(model.ancestry.size() == kGnmAncestryNames.size());
    for (size_t g = 0; g < model.ancestry.size() && g < kGnmAncestryNames.size(); ++g)
        CHECK(model.ancestry[g].name == kGnmAncestryNames[g]);
    GnmHeadParams even;
    even.ancestry = {kGnmAncestryDefault, kGnmAncestryDefault, kGnmAncestryDefault, kGnmAncestryDefault};
    std::vector<glm::vec3> evenOut;
    evaluateGnmHead(model, even, evenOut);
    float evenOff = 0.0f;
    for (size_t v = 0; v < base.size(); ++v) evenOff = std::max(evenOff, glm::length(evenOut[v] - base[v]));
    CHECK(evenOff < 1e-3f);
    for (size_t g = 0; g < model.ancestry.size(); ++g) {
        GnmHeadParams one, twice;
        one.ancestry.assign(4, 0.0f);
        one.ancestry[g] = 1.0f;
        twice.ancestry.assign(4, 0.0f);
        twice.ancestry[g] = 0.3f; // same proportions
        std::vector<glm::vec3> a, b;
        evaluateGnmHead(model, one, a);
        evaluateGnmHead(model, twice, b);
        float d = 0.0f, same = 0.0f;
        for (size_t v = 0; v < base.size(); ++v) {
            d = std::max(d, glm::length(a[v] - base[v]));
            same = std::max(same, glm::length(a[v] - b[v]));
        }
        CHECK(d > 0.05f);
        CHECK(same < 1e-4f);
    }
    // Strength scales the whole identity offset: 0 is the average head, 2 doubles the change.
    {
        GnmHeadParams q;
        q.identity = {1.0f, -0.5f, 0.5f};
        q.feminine = 1.0f;
        q.ancestry = {1.0f, 0.0f, 0.0f, 0.0f};
        std::vector<glm::vec3> one, two, none;
        evaluateGnmHead(model, q, one);
        q.strength = 2.0f;
        evaluateGnmHead(model, q, two);
        q.strength = 0.0f;
        evaluateGnmHead(model, q, none);
        float off = 0.0f, zero = 0.0f;
        for (size_t v = 0; v < base.size(); ++v) {
            off = std::max(off, glm::length((two[v] - base[v]) - 2.0f * (one[v] - base[v])));
            zero = std::max(zero, glm::length(none[v] - base[v]));
        }
        CHECK(off < 0.01f && zero < 1e-4f);
        CHECK(randomGnmHeadParams(model, 3).strength == kGnmRandomStrength);
    }
    CHECK(model.faces.size() >= 100);
    for (const auto& f : model.faces) {
        float sum = 0.0f;
        for (float w : f.ancestry) sum += w;
        CHECK(f.ancestry.size() == 4 && std::abs(sum - 1.0f) < 1e-3f);
    }
    // Random faces differ from each other and lean both ways.
    int feminine = 0, masculine = 0;
    std::vector<float> first = randomGnmHeadParams(model, 1).identity;
    int same = 0;
    for (uint32_t seed = 1; seed <= 40; ++seed) {
        const GnmHeadParams r = randomGnmHeadParams(model, seed);
        feminine += r.feminine > 0.3f;
        masculine += r.feminine < -0.3f;
        same += seed > 1 && r.identity == first;
    }
    CHECK(feminine > 5 && masculine > 5 && same < 3);
}

TEST(gnm_head_commands) {
    CommandRegistry reg;
    Document d;
    CommandResult r = reg.execute(d, "new_parametric_head", {{"seed", 7.0}});
    CHECK(r.ok);
    CHECK(d.path.empty());
    CHECK(isGnmHeadScene(d));
    const std::vector<glm::vec3> seeded = d.partMesh(0).positions;
    r = reg.execute(d, "new_parametric_head", {{"seed", 7.0}});
    CHECK(d.partMesh(0).positions == seeded); // deterministic
    r = reg.execute(d, "parametric_head_shape", {{"shape", std::string("1, -1 0.5")}, {"expression", std::string("0 0 1")}});
    CHECK(r.ok);
    CHECK(d.partMesh(0).positions != seeded);
    CHECK(!reg.execute(d, "parametric_head_shape", {{"shape", std::string("1, big")}}).ok);
    CHECK(reg.execute(d, "parametric_head_shape", {{"preset", std::string("Smile")}, {"feminine", 0.5}}).ok);
    CHECK(!reg.execute(d, "parametric_head_shape", {{"preset", std::string("Grin")}}).ok);
    CHECK(reg.execute(d, "parametric_head_shape", {{"ancestry", std::string("1, 0, 0.5, 0")}}).ok);
    CHECK(!reg.execute(d, "parametric_head_shape", {{"ancestry", std::string("1,0,0,0,1")}}).ok);
    r = reg.execute(d, "new_parametric_head", {{"levels", 1.0}});
    CHECK(r.ok);
    CHECK(subdivLevelCount(d.partMesh(0)) == 2); // the cage and one level
    CHECK(!reg.execute(d, "parametric_head_shape", {{"shape", std::string("1")}}).ok);

    std::vector<float> list;
    CHECK(parseGnmParamList(" 1,2 , -3.5 ", list));
    CHECK(list == std::vector<float>({1.0f, 2.0f, -3.5f}));
    CHECK(parseGnmParamList("", list) && list.empty());
    CHECK(!parseGnmParamList("1,x", list));
}

TEST(gnm_head_refuses_damaged_data) {
    GnmHeadModel m;
    std::string error;
    const uint8_t junk[] = {0x78, 0x9c, 1, 2, 3, 4, 5, 6};
    CHECK(!parseGnmHead(junk, sizeof junk, m, error));
    CHECK(!error.empty());
    CHECK(!parseGnmHead(nullptr, 0, m, error));
}

// Sliders are saved with the project and live again on reopening; a file without them (0.16.17 to 0.16.21), or one whose
// head was sculpted since (an older app keeps the key), opens as an ordinary mesh that no slider can overwrite.
TEST(gnm_head_sliders_survive_a_reopen) {
    Document d;
    std::string error;
    CHECK(newGnmHead(d, {}, 0, error));
    GnmHeadParams p;
    p.identity = {1.5f, -0.75f};
    p.strength = 1.4f;
    CHECK(setGnmHeadShape(d, p));
    const std::string path = "gnm_head_reopen.sfproj";

    CHECK(saveProject(path, d, error)); // new file
    Document back;
    CHECK(loadProject(path, back, error));
    CHECK(gnmHeadSlidersLive(back));
    CHECK(back.parametricHead->params.identity.size() >= 2 && back.parametricHead->params.identity[0] == 1.5f);
    CHECK(back.parametricHead->params.strength == 1.4f);
    CHECK(!back.projectSettings.has("parametric_head"));

    Document old = std::move(back); // as 0.16.21 saved it: the same head, no slider values
    old.parametricHead.reset();
    CHECK(saveProject(path, old, error));
    Document plain;
    CHECK(loadProject(path, plain, error));
    CHECK(!gnmHeadSlidersLive(plain));
    const glm::vec3 before = plain.partMesh(0).positions[100];
    CHECK(!setGnmHeadShape(plain, {}));
    CHECK(plain.partMesh(0).positions[100] == before);

    // An older app opens a new file, sculpts and saves: it hands the key back untouched.
    Json stale = Json::object();
    writeGnmHeadSliders(d, stale);
    d.partMesh(0).positions[100].x += 1.0f;
    CHECK(!gnmHeadSlidersLive(d));
    CHECK(!setGnmHeadShape(d, p));
    d.parametricHead.reset();
    readGnmHeadSliders(d, stale);
    CHECK(!d.parametricHead);
    std::remove(path.c_str());
}

// Sculpt, undo, move a slider: the redo steps hold positions of the old shape, so they are gone (redoing them would
// spike the new one).
TEST(gnm_head_slider_after_undo_drops_redo) {
    CommandRegistry reg;
    Document d;
    std::string error;
    CHECK(newGnmHead(d, {}, 0, error));
    CHECK(reg.execute(d, "deform_balloon", {{"amount", 50.0}, {"masked", false}}).ok);
    CHECK(!gnmHeadSlidersLive(d));
    CHECK(d.undo.undo(d.mesh, d.bvh));
    CHECK(gnmHeadSlidersLive(d)); // (undo brings the sliders back)
    CHECK(d.undo.canRedo());
    GnmHeadParams p;
    p.identity = {1.5f};
    CHECK(setGnmHeadShape(d, p));
    CHECK(!d.undo.canRedo());
    CHECK(gnmHeadSlidersLive(d));
}

// 0.16.21 keeps the manifest keys it doesn't know and writes them back. So a head saved with sliders, sculpted there
// and saved comes back with `parametric_head` beside a changed mesh: the sliders must stay away. And the key is only
// extra: without reading it the file is the same head.
TEST(gnm_head_sculpted_in_an_older_app_keeps_its_sculpt) {
    Document d;
    std::string error;
    CHECK(newGnmHead(d, {}, 0, error));
    GnmHeadParams p;
    p.identity = {1.5f};
    CHECK(setGnmHeadShape(d, p));
    const std::string saved = "gnm_head_new.sfproj", again = "gnm_head_old_app.sfproj";
    CHECK(saveProject(saved, d, error));
    std::vector<ZipEntry> entries;
    CHECK(readStoredZip(saved, entries, error));
    std::string key;
    for (const ZipEntry& e : entries)
        if (e.name == "manifest.json") {
            Json m;
            CHECK(Json::parse(std::string(e.data.begin(), e.data.end()), m, error));
            CHECK(m.has("parametric_head"));
            key = m["parametric_head"].dump();
        }

    // The older app's save: its own (sculpted) mesh, plus the key it carried along.
    const auto olderAppSaves = [&](float moved) {
        Document old;
        CHECK(loadProject(saved, old, error));
        old.partMesh(0).positions[100].x += moved;
        old.parametricHead.reset();
        CHECK(saveProject(again, old, error));
        std::vector<ZipEntry> out;
        CHECK(readStoredZip(again, out, error));
        for (ZipEntry& e : out)
            if (e.name == "manifest.json") {
                Json m, head;
                CHECK(Json::parse(std::string(e.data.begin(), e.data.end()), m, error));
                CHECK(!m.has("parametric_head"));
                CHECK(Json::parse(key, head, error));
                m.set("parametric_head", head);
                const std::string text = m.dump();
                e.data.assign(text.begin(), text.end());
            }
        CHECK(writeStoredZip(again, out, 64, error));
        Document back;
        CHECK(loadProject(again, back, error));
        CHECK(back.partMesh(0).positions[100] == old.partMesh(0).positions[100]);
        return gnmHeadSlidersLive(back);
    };
    CHECK(olderAppSaves(0.0f));    // untouched there: still the sliders' head
    CHECK(!olderAppSaves(0.5f));   // sculpted there
    CHECK(!olderAppSaves(0.002f)); // however slightly

    // A reader that ignores the key: take it out and the head is the same mesh.
    Document with, without;
    CHECK(loadProject(saved, with, error));
    for (ZipEntry& e : entries)
        if (e.name == "manifest.json") {
            std::string text(e.data.begin(), e.data.end());
            const size_t at = text.find("\"parametric_head\"");
            CHECK(at != std::string::npos);
            text.replace(at, 17, "\"ignored_by_0_16_21\""); // (an unknown key, as that one is to 0.16.21)
            e.data.assign(text.begin(), text.end());
        }
    CHECK(writeStoredZip(again, entries, 64, error));
    CHECK(loadProject(again, without, error));
    for (int i = 0; i < with.partCount(); ++i) CHECK(with.partMesh(i).positions == without.partMesh(i).positions);
    std::remove(saved.c_str());
    std::remove(again.c_str());
}

// With the Sculpt Timeline recording, nothing off the way back may survive a slider: a kept branch would redo old
// positions onto the new shape.
TEST(gnm_head_slider_frees_the_timeline_branches) {
    CommandRegistry reg;
    Document d;
    std::string error;
    CHECK(newGnmHead(d, {}, 0, error));
    const auto timeline = Timeline::attach(d);
    const auto sculptAndUndo = [&](double amount) {
        CHECK(reg.execute(d, "deform_balloon", {{"amount", amount}, {"masked", false}}).ok);
        CHECK(d.undo.undo(d.mesh, d.bvh));
    };
    sculptAndUndo(50.0);
    sculptAndUndo(-30.0); // the first is now a side branch, the second a redo step
    CHECK(timeline->branches().size() == 1);
    GnmHeadParams p;
    p.identity = {1.5f};
    CHECK(setGnmHeadShape(d, p));
    CHECK(timeline->branches().empty());
    CHECK(timeline->path().size() == timeline->cursor() + 1);
    CHECK(timeline->aliveCount() == timeline->path().size());
    CHECK(!d.undo.canRedo());
}
