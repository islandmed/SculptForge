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
#include "core/GnmHead.h"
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
    CHECK(m->parts.size() == size_t(3));
    CHECK(m->parts[0].name == "Head" && m->parts[1].name == "Left Eye" && m->parts[2].name == "Right Eye");
    CHECK(m->identity.size() == size_t(40));
    CHECK(m->expression.size() == size_t(kGnmMouthCount + 2 * kGnmEyeCount));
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
    CHECK(d.partCount() == 3);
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
    for (int i = 0; i < 3; ++i) CHECK(fresh.partMesh(i).positions == d.partMesh(i).positions);
    // Back to zero gives the template again.
    CHECK(setGnmHeadShape(d, {}));
    CHECK(d.partMesh(0).positions == before);
    // Once divided it is a sculpt: the sliders leave it alone.
    CHECK(subdivDivide(d.partMesh(0), true, error));
    CHECK(!isGnmHeadScene(d));
    CHECK(!setGnmHeadShape(d, p));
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
