// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Auto UV always ends. A noisy scan cut into so many islands that xatlas ran for over 40 minutes without a word: its
// long loops now report a stage, stop on cancel and stop at a time limit, and a stopped run changes nothing.
#include "TestHarness.h"

#include "core/AutoUv.h"
#include "core/Commands.h"
#include "core/Document.h"
#include "core/OpControl.h"
#include "core/Primitives.h"
#include "core/Texture.h"
#include "core/TextureTransfer.h"

#include <cmath>
#include <set>

using namespace sf;

namespace {

// A rough surface, so that every stage has work: an icosphere with a bumpy radius.
Mesh roughSphere() {
    Mesh m = makeIcosphere(5, 1.0f);
    for (glm::vec3& p : m.positions)
        p *= 1.0f + 0.08f * std::sin(23.0f * p.x) * std::sin(29.0f * p.y) * std::sin(31.0f * p.z);
    return m;
}

} // namespace

TEST(auto_uv_reports_stages_and_never_goes_back) {
    const Mesh m = roughSphere();
    std::set<AutoUvStage> seen;
    std::atomic<AutoUvStage> stage{AutoUvStage::Reading};
    float last = 0.0f;
    AutoUvResult r;
    std::string error;
    CHECK(computeAutoUv(m.positions, m.triangles, 1024, r, error, [&](float f) {
        CHECK(f >= last && f <= 1.0f);
        last = f;
        seen.insert(stage.load());
        return true;
    }, {}, autoUvTimeLimit, &stage));
    for (AutoUvStage s : {AutoUvStage::Reading, AutoUvStage::Cutting, AutoUvStage::Growing, AutoUvStage::Merging,
                          AutoUvStage::Flattening, AutoUvStage::Packing}) {
        CHECK(seen.count(s) == 1);
        CHECK(!std::string(autoUvStageName(s)).empty());
    }
}

// Loose pieces are unwrapped side by side, each at its own stage: what is shown still only moves forward.
TEST(auto_uv_stages_of_loose_pieces_never_go_back) {
    Mesh m = roughSphere();
    const Mesh small = makeIcosphere(3, 0.5f);
    const uint32_t base = uint32_t(m.positions.size());
    for (const glm::vec3& p : small.positions) m.positions.push_back(p + glm::vec3(3.0f, 0.0f, 0.0f));
    for (const glm::uvec3& t : small.triangles) m.triangles.push_back(t + glm::uvec3(base));
    std::atomic<AutoUvStage> stage{AutoUvStage::Reading};
    AutoUvStage last = AutoUvStage::Reading;
    AutoUvResult r;
    std::string error;
    CHECK(computeAutoUv(m.positions, m.triangles, 1024, r, error, [&](float) {
        CHECK(stage.load() >= last);
        last = stage.load();
        return true;
    }, {}, autoUvTimeLimit, &stage));
    CHECK(last == AutoUvStage::Packing);
}

TEST(auto_uv_cancels_in_every_stage) {
    const Mesh m = roughSphere();
    for (AutoUvStage at : {AutoUvStage::Reading, AutoUvStage::Cutting, AutoUvStage::Growing, AutoUvStage::Merging,
                           AutoUvStage::Flattening, AutoUvStage::Packing}) {
        std::atomic<AutoUvStage> stage{AutoUvStage::Reading};
        bool reached = false;
        int after = 0;
        AutoUvResult r;
        std::string error;
        CHECK(!computeAutoUv(m.positions, m.triangles, 1024, r, error, [&](float) {
            after += reached ? 1 : 0;
            reached = reached || stage.load() == at;
            return !reached;
        }, {}, autoUvTimeLimit, &stage));
        CHECK(reached);
        CHECK(after == 0); // (not asked again once it said no)
        CHECK(error == "Auto UV was cancelled");
        CHECK(!r.timedOut);
        CHECK(r.uvs.empty());
    }
}

TEST(auto_uv_time_limit_changes_nothing) {
    Document doc = makeDoc(roughSphere());
    CommandRegistry reg;
    const size_t steps = doc.undo.undoCount();
    const CommandResult late = reg.execute(doc, "uv_auto", {{"time_limit", 1e-9}});
    CHECK(!late.ok);
    CHECK(late.message == kAutoUvTooDetailed);
    CHECK(!doc.mesh.hasUvs());
    CHECK(doc.undo.undoCount() == steps);

    // Without a limit it unwraps, in one undo step; a later run that is stopped keeps those UVs.
    CHECK(reg.execute(doc, "uv_auto", {{"time_limit", 0.0}}).ok);
    CHECK(doc.mesh.hasUvs());
    CHECK(doc.undo.undoCount() == steps + 1);
    const std::vector<glm::vec2> uvs = doc.mesh.uvs;
    CHECK(!reg.execute(doc, "uv_auto", {{"time_limit", 1e-9}}).ok);
    CHECK(doc.mesh.uvs == uvs);
    CHECK(doc.undo.undo(doc.mesh, doc.bvh));
    CHECK(!doc.mesh.hasUvs());
}

TEST(auto_uv_obeys_an_mcp_cancel) {
    Document doc = makeDoc(roughSphere());
    CommandRegistry reg;
    OpControl control;
    int told = 0;
    control.onProgress = [&](float, const std::string& message) {
        CHECK(message.rfind("Auto UV: ", 0) == 0);
        if (++told == 2) control.cancel = true;
    };
    const OpControlScope scope(&control);
    const CommandResult r = reg.execute(doc, "uv_auto", {});
    CHECK(!r.ok);
    CHECK(r.message == "Auto UV was cancelled");
    CHECK(told >= 2);
    CHECK(control.honoured);
    CHECK(!doc.mesh.hasUvs());
}

namespace {

// A Part with a painted texture.
Document texturedDoc(CommandRegistry& reg) {
    Document doc = makeDoc(makeIcosphere(4, 1.0f));
    CHECK(reg.execute(doc, "uv_auto", {}).ok);
    CHECK(reg.execute(doc, "texture_create", {{"size", 1024.0}}).ok);
    CHECK(hasTexture(doc.mesh));
    return doc;
}

struct TinyAutoUvLimit {
    const double was = autoUvTimeLimit;
    TinyAutoUvLimit() { autoUvTimeLimit = 1e-9; }
    ~TinyAutoUvLimit() { autoUvTimeLimit = was; }
};

} // namespace

// Carrying a texture onto new UVs unwraps too, but is not Auto UV: stopping it would drop the texture, for good after a
// Part merge. Neither Auto UV's time limit nor an MCP cancel reaches it.
TEST(auto_uv_limit_does_not_cost_a_texture) {
    CommandRegistry reg;
    Document doc = texturedDoc(reg);
    const TinyAutoUvLimit tiny;
    CHECK(!reg.execute(doc, "uv_auto", {}).ok); // (the limit is in force)

    Mesh rebuilt = makeIcosphere(3, 1.0f);
    std::string error;
    CHECK(carryTexture(doc.mesh, rebuilt, error));
    CHECK(hasTexture(rebuilt));

    CHECK(reg.execute(doc, "part_duplicate", {}).ok);
    CHECK(reg.execute(doc, "part_select", {{"index", 0.0}}).ok);
    CHECK(reg.execute(doc, "part_merge_down", {}).ok);
    CHECK(doc.partCount() == 1);
    CHECK(hasTexture(doc.mesh));
}

TEST(auto_uv_mcp_cancel_does_not_cost_a_texture) {
    CommandRegistry reg;
    {
        Document doc = texturedDoc(reg);
        CHECK(reg.execute(doc, "part_duplicate", {}).ok);
        CHECK(reg.execute(doc, "part_select", {{"index", 0.0}}).ok);
        OpControl control;
        control.cancel = true;
        const OpControlScope scope(&control);
        CHECK(reg.execute(doc, "part_merge_down", {}).ok);
        CHECK(hasTexture(doc.mesh));
    }
    {
        Document doc = texturedDoc(reg);
        OpControl control;
        // (a cancel that arrives while the texture is being carried)
        control.onProgress = [&](float, const std::string& message) {
            if (message == "Carrying the texture" || message.rfind("Auto UV: ", 0) == 0) control.cancel = true;
        };
        const size_t triangles = doc.mesh.triangleCount();
        const OpControlScope scope(&control);
        const CommandResult r = reg.execute(doc, "remesh", {{"resolution", 48.0}, {"keep_texture", true}});
        CHECK(hasTexture(doc.mesh));
        CHECK(r.ok || doc.mesh.triangleCount() == triangles);
    }
}
