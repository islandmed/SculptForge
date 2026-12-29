// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The library of exact parts (core/PartRecipes.h): every recipe at its defaults, its smallest, its largest and as an
// outline; placing with Symmetry, changing measures, size and turn, undo, a moved part, a sculpted one; Join and Cut
// out; saving, reopening without running anything, and damaged project data.
#include "TestHarness.h"

#include "core/Commands.h"
#include "core/Json.h"
#include "core/MeshBoolean.h"
#include "core/PartRecipes.h"
#include "core/Primitives.h"
#include "core/Project.h"
#include "core/UndoBatch.h"

#include <atomic>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <thread>

using namespace sf;

namespace {

bool run(Document& d, const std::string& name, const Args& a, std::string* message = nullptr) {
    static CommandRegistry reg;
    const CommandResult r = reg.execute(d, name, a);
    if (message) *message = r.message;
    if (!r.ok) std::printf("    %s: %s\n", name.c_str(), r.message.c_str());
    return r.ok;
}

bool closed(const Mesh& m) {
    std::set<std::pair<uint32_t, uint32_t>> edges;
    for (const glm::uvec3& t : m.triangles)
        for (int k = 0; k < 3; ++k)
            if (!edges.insert({t[k], t[(k + 1) % 3]}).second) return false;
    for (const auto& [a, b] : edges)
        if (!edges.count({b, a})) return false;
    return !edges.empty();
}

const Args kOnTop{{"id", std::string("bolt")}, {"x", 0.3}, {"y", std::sqrt(1.0 - 0.09)}, {"z", 0.0}, {"nx", 0.3}, {"ny", std::sqrt(1.0 - 0.09)},
                  {"nz", 0.0}, {"size", 0.3}, {"symmetry", std::string("x")}};

} // namespace

TEST(part_recipes_all_build_at_every_end_of_their_sliders) {
    if (!exactPartsAvailable()) return;
    std::set<std::string> ids;
    CHECK(partRecipes().size() >= 25);
    for (const PartRecipe& r : partRecipes()) {
        CHECK(ids.insert(r.id).second);
        int shown = 0;
        for (const PartMeasure& m : r.measures) {
            CHECK(m.min < m.max && m.def >= m.min && m.def <= m.max && m.step > 0.0f);
            shown += !m.more;
        }
        CHECK(shown >= 1 && shown <= 4); // four sliders before More
        for (int kind = 0; kind < 4; ++kind) {
            PartRecipeUse use;
            use.id = r.id;
            use.outline = kind == 3;
            for (const PartMeasure& m : r.measures)
                if (kind == 1 || kind == 2) use.values[m.id] = kind == 1 ? m.min : m.max;
            std::string error;
            const RecipeMesh mesh = buildPartRecipe(use, error);
            if (!mesh) std::printf("    %s (%d): %s\n", r.id, kind, error.c_str());
            CHECK(mesh != nullptr);
            if (!mesh) continue;
            Mesh m;
            m.positions = mesh->positions;
            m.triangles = mesh->triangles;
            CHECK(closed(m) && meshVolume(m) > 0.0);
            CHECK(m.bounds().max.y > 0.0f && m.bounds().min.y <= 0.0f);
            CHECK(partRecipeReady(use));
        }
    }
}

TEST(part_recipes_place_change_undo) {
    if (!exactPartsAvailable()) return;
    Document d = sf::test::makeDoc(makeIcosphere(5));
    const std::vector<glm::vec3> sphere = d.mesh.positions;
    CHECK(run(d, "parts_place", kOnTop));
    CHECK(d.partCount() == 2 && d.activePart == 1 && d.activePartInfo().recipe.size() == 1);
    CHECK(closed(d.mesh));
    PartRecipeFit fit;
    CHECK(fitPartRecipe(d.activePartInfo(), d.mesh.positions, d.mesh.triangles, fit));
    CHECK(fit.places.size() == 2 && fit.use.id == "bolt"); // and its mirror image
    CHECK(glm::determinant(glm::dmat3(fit.places[1])) < 0.0);
    const std::vector<glm::vec3> first = d.mesh.positions;
    // The rim closes: the foot's edge is not above the round surface.
    for (const glm::dmat4& m : fit.places)
        for (int i = 0; i < 6; ++i) {
            const double a = i * 3.14159265 / 3.0, r = 0.0105;
            CHECK(glm::length(glm::dvec3(m * glm::dvec4(r * std::cos(a), 0.0, r * std::sin(a), 1.0))) < 1.005);
        }
    // A measure, size, turn: the same place, one undo step each, and the sliders follow undo.
    CHECK(run(d, "parts_set", {{"values", std::string("w=30, h=10")}}));
    CHECK(fitPartRecipe(d.activePartInfo(), d.mesh.positions, d.mesh.triangles, fit) && fit.use.values.at("w") == 30.0f);
    CHECK(run(d, "parts_set", {{"scale", 1.5}, {"turn", 30.0}, {"depth", -0.01}}));
    CHECK(fitPartRecipe(d.activePartInfo(), d.mesh.positions, d.mesh.triangles, fit) && fit.places.size() == 2);
    CHECK(undoOnce(d) && undoOnce(d));
    CHECK(d.mesh.positions == first);
    CHECK(fitPartRecipe(d.activePartInfo(), d.mesh.positions, d.mesh.triangles, fit) && fit.use.values.empty());
    CHECK(redoOnce(d));
    CHECK(fitPartRecipe(d.activePartInfo(), d.mesh.positions, d.mesh.triangles, fit) && fit.use.values.at("w") == 30.0f);
    CHECK(undoOnce(d));
    std::string message;
    CHECK(!run(d, "parts_set", {{"values", std::string("nosuch=3")}}, &message) && message.find("nosuch") != std::string::npos);
    CHECK(!run(d, "parts_set", {{"values", std::string("w=abc")}}));
    // Moved and turned as a whole: still the bolt. Sculpted on: not any more, and it says so.
    for (glm::vec3& p : d.mesh.positions) p = glm::vec3(p.z, p.y, -p.x) * 2.0f + glm::vec3(5, 6, 7);
    CHECK(fitPartRecipe(d.activePartInfo(), d.mesh.positions, d.mesh.triangles, fit));
    d.mesh.positions[100] += glm::vec3(0.05f);
    CHECK(!fitPartRecipe(d.activePartInfo(), d.mesh.positions, d.mesh.triangles, fit));
    CHECK(!run(d, "parts_set", {{"values", std::string("w=30")}}, &message) && message.find("sculpted") != std::string::npos);
    // Placing undone: the sculpt alone, untouched.
    CHECK(undoOnce(d));
    CHECK(d.partCount() == 1 && d.mesh.positions == sphere);
}

// Smooth shading of a cut pocket: its wall's direction must not run out over the flat floor (it did, in a ragged line, at some widths).
TEST(part_recipes_cut_floor_shades_flat) {
    if (!exactPartsAvailable()) return;
    for (const float width : {21.0f, 44.0f, 50.5f, 80.0f}) {
        PartRecipeUse use;
        use.id = "bolt";
        use.outline = true;
        use.values["w"] = width;
        std::string error;
        const RecipeMesh mesh = buildPartRecipe(use, error);
        CHECK(mesh != nullptr);
        if (!mesh) continue;
        std::vector<glm::dvec3> normals(mesh->positions.size(), glm::dvec3(0.0));
        const auto face = [&](const glm::uvec3& t) {
            const glm::dvec3 a(mesh->positions[t.x]);
            return glm::cross(glm::dvec3(mesh->positions[t.y]) - a, glm::dvec3(mesh->positions[t.z]) - a);
        };
        for (const glm::uvec3& t : mesh->triangles)
            for (int k = 0; k < 3; ++k) normals[t[k]] += face(t);
        double floor = 0.0, off = 0.0;
        for (const glm::uvec3& t : mesh->triangles) {
            const glm::dvec3 n = face(t);
            const double area = glm::length(n);
            if (!(area > 0.0) || n.y > -0.999 * area) continue;
            floor += area;
            for (int k = 0; k < 3; ++k)
                if (normals[t[k]].y > -0.98 * glm::length(normals[t[k]])) { // over 11 degrees
                    off += area;
                    break;
                }
        }
        CHECK(floor > 0.0 && off < 0.02 * floor); // (without the cutter's bevel: 0.11)
    }
}

TEST(part_recipes_join_and_cut_out) {
    if (!exactPartsAvailable()) return;
    for (const char* mode : {"join", "cut"}) {
        Document d = sf::test::makeDoc(makeIcosphere(5));
        const double before = meshVolume(d.mesh);
        CHECK(run(d, "parts_place", kOnTop));
        std::string message;
        CHECK(run(d, "parts_finish", {{"mode", std::string(mode)}}, &message));
        CHECK(message.find("exact") != std::string::npos);
        CHECK(d.partCount() == 3 && closed(d.mesh));
        CHECK(!d.parts[0].visible && !d.parts[1].visible && d.activePartInfo().visible);
        const double after = meshVolume(d.mesh);
        CHECK(std::string(mode) == "join" ? after > before * 1.001 : after < before * 0.999);
        CHECK(undoOnce(d));
        CHECK(d.partCount() == 2 && d.parts[0].visible && d.parts[1].visible);
    }
    // Changed, then to and fro between Join and Cut out as the panel does it (the last one is undone first): one step each in
    // the end, and undo goes back through them in order to the untouched sculpt.
    Document d = sf::test::makeDoc(makeIcosphere(5));
    const std::vector<glm::vec3> before = d.mesh.positions;
    CHECK(run(d, "parts_place", kOnTop) && run(d, "parts_set", {{"values", std::string("w=30")}}));
    for (const char* mode : {"join", "cut", "join", "cut"}) {
        CHECK(run(d, "parts_finish", {{"mode", std::string(mode)}}));
        CHECK(d.partCount() == 3 && d.undo.undoCount() == 1);
        CHECK(undoOnce(d));
        CHECK(d.partCount() == 2 && d.activePart == 1); // back on the part, not on the sculpt
    }
    CHECK(run(d, "parts_finish", {{"mode", std::string("cut")}}));
    CHECK(undoOnce(d) && d.partCount() == 2 && d.activePart == 1); // the cut
    CHECK(undoOnce(d) && d.partCount() == 2 && d.activePart == 1); // the slider
    CHECK(undoOnce(d) && d.partCount() == 1 && d.mesh.positions == before); // the part
}

TEST(part_recipes_save_and_reopen) {
    if (!exactPartsAvailable()) return;
    Document d = sf::test::makeDoc(makeIcosphere(4));
    CHECK(run(d, "parts_place", kOnTop) && run(d, "parts_set", {{"values", std::string("w=30")}}));
    const std::string path = (std::filesystem::temp_directory_path() / "sf_part_recipes.sfproj").string();
    std::string error;
    CHECK(saveProject(path, d, error));
    Document back;
    CHECK(loadProject(path, back, error));
    std::filesystem::remove(path);
    CHECK(back.partCount() == 2 && back.parts[1].recipe == d.parts[1].recipe && back.parts[0].recipe.empty());
    back.selectPart(1);
    PartRecipeFit fit;
    CHECK(fitPartRecipe(back.activePartInfo(), back.mesh.positions, back.mesh.triangles, fit) && fit.use.values.at("w") == 30.0f);
    CHECK(run(back, "parts_set", {{"values", std::string("h=12")}}));
    // Damaged data: what isn't known is left out, what is out of range comes back into it, and nothing is run.
    Json j;
    CHECK(Json::parse(R"([{"id":"nosuch"},7,{"id":"bolt","values":{"w":1e30,"zz":3,"h":"x"},"outline":3},{"id":["bolt"]}])", j, error));
    const std::vector<PartRecipeUse> uses = partRecipeUsesFromJson(j);
    CHECK(uses.size() == 1 && uses[0].id == "bolt" && uses[0].values.size() == 1 && uses[0].values.at("w") == 80.0f && !uses[0].outline);
    CHECK(partRecipeUsesFromJson(Json()).empty());
}

// The credit the panel and About show (tests/ui/recipe_parts.sfui) stands in the guide too, with the link and the licence text.
TEST(part_recipes_credit_is_in_the_guide_and_the_notices) {
    const auto read = [](const char* file) {
        std::ifstream in(std::string(SF_TEST_DATA_DIR) + "/../../" + file);
        std::string text((std::istreambuf_iterator<char>(in)), {}), flat;
        for (char c : text) // (lines may break anywhere)
            if (c = c == '\n' ? ' ' : c; c != ' ' || flat.empty() || flat.back() != ' ') flat += c;
        return flat;
    };
    const std::string guide = read("docs/guide/parts.md"), notices = read("THIRD_PARTY_NOTICES.md");
    CHECK(guide.find(kExactPartsName) != std::string::npos);
    CHECK(guide.find(std::string("[Sculta](") + kExactPartsCreditUrl + "), an open-source project by wrong-nebula (MIT)") != std::string::npos);
    CHECK(guide.find(kExactPartsCreditNote) != std::string::npos);
    CHECK(notices.find(kExactPartsCreditUrl) != std::string::npos);
    CHECK(notices.find("Permission is hereby granted") != std::string::npos);
}

// A measure says what you get: the height above the sculpt is the Height slider's, at both ends too.
TEST(part_recipes_are_as_high_as_their_slider_says) {
    if (!exactPartsAvailable()) return;
    std::string error;
    for (const char* id : {"bolt", "capscrew", "slotscrew", "nut", "flange", "plate", "frame", "vent", "grille", "fins", "handle", "gear", "lens"})
        for (int end = 0; end < 3; ++end) {
            PartRecipeUse use;
            use.id = id;
            float high = 0.0f;
            for (const PartMeasure& m : findPartRecipe(id)->measures) {
                use.values[m.id] = end == 0 ? m.def : end == 1 ? m.min : m.max;
                if (std::string(m.id) == "h") high = use.values[m.id];
            }
            const RecipeMesh mesh = buildPartRecipe(use, error);
            CHECK(mesh && high > 0.0f);
            if (!mesh) continue;
            float top = 0.0f;
            for (const glm::vec3& p : mesh->positions) top = std::max(top, p.y * 1000.0f);
            CHECK(std::fabs(top - high) < 0.01f * high + 0.01f);
            CHECK(mesh->triangles.size() <= 60000);
        }
}

// The panel's way in a new session: it is told what is missing, a worker builds it, and only then does it fit. Its own thread builds nothing.
TEST(part_recipes_reopen_without_building_on_the_apps_thread) {
    if (!exactPartsAvailable()) return;
    Document d;
    d.setMesh(makeIcosphere(4));
    CHECK(run(d, "parts_place", kOnTop));
    PartRecipeFit fit;
    PartRecipeUse missing;
    CHECK(fitReadyPartRecipe(d.activePartInfo(), d.mesh.positions, d.mesh.triangles, fit, missing) == PartFit::Fits);
    const PartRecipeUse use = fit.use;
    forgetPartRecipesForTest();
    const int built = partRecipeBuildsHere();
    fit = {};
    const auto start = std::chrono::steady_clock::now();
    CHECK(fitReadyPartRecipe(d.activePartInfo(), d.mesh.positions, d.mesh.triangles, fit, missing) == PartFit::NotReady);
    CHECK(std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count() < timeLimit(0.05));
    CHECK(missing == use && !fit.mesh && !partRecipeReady(use));
    std::string error;
    std::thread([&] { // a cancelled build isn't remembered as a failed one
        const std::atomic<bool> cancel{true};
        CHECK(!buildPartRecipe(use, error, &cancel) && !partRecipeReady(use));
        CHECK(buildPartRecipe(use, error) != nullptr);
    }).join();
    CHECK(fitReadyPartRecipe(d.activePartInfo(), d.mesh.positions, d.mesh.triangles, fit, missing) == PartFit::Fits);
    CHECK(fit.use == use && fit.places.size() == 2);
    CHECK(partRecipeBuildsHere() == built);
    // The same for commands from outside: each shape one still needs is named, one after the other, until it can run at once.
    const auto rounds = [&](const std::string& name, const Args& args) {
        int n = 0;
        for (PartRecipeUse need; n < 9 && partCommandMissing(d, name, args, need); ++n) std::thread([&] { buildPartRecipe(need, error); }).join();
        return n;
    };
    forgetPartRecipesForTest();
    CHECK(rounds("parts_set", {{"values", std::string("w=33")}}) == 2); // what it is, what it becomes
    CHECK(rounds("parts_set", {{"values", std::string("nosuch=3")}}) == 0 && rounds("part_select", {}) == 0);
    CHECK(rounds("parts_finish", {{"mode", std::string("join")}}) == 0 && rounds("parts_finish", {{"mode", std::string("cut")}}) == 1);
    CHECK(rounds("parts_place", {{"id", std::string("nosuch")}}) == 0 && rounds("parts_place", {{"id", std::string("nut")}}) == 1);
    CHECK(partRecipeBuildsHere() == built);
    d.mesh.positions[5] += glm::vec3(0.05f); // sculpted on
    CHECK(fitReadyPartRecipe(d.activePartInfo(), d.mesh.positions, d.mesh.triangles, fit, missing) == PartFit::No);
}
