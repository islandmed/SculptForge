// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A custom brush comes back as it was saved: every recipe value through the library (install, edit, save, restart),
// through a .sfbrush file and a brush code, and through a project that was saved before the brush was tuned (a member's
// "after a restart nothing improves": the project's older copy replaced the tuned brush in the library).
#include "TestHarness.h"

#include "core/BrushLibrary.h"
#include "core/Commands.h"
#include "core/Project.h"

#include <filesystem>

using namespace sf;
namespace fs = std::filesystem;

namespace {

struct Lib {
    fs::path root, user;
    BrushLibraryPaths saved = brushLibraryPaths();
    explicit Lib(const char* name) {
        root = fs::temp_directory_path() / (std::string("sculptforge_brushrt_") + name);
        fs::remove_all(root);
        user = root / "user";
        brushLibraryPaths() = paths();
    }
    ~Lib() {
        brushLibraryPaths() = saved;
        std::error_code ec;
        fs::remove_all(root, ec);
    }
    BrushLibraryPaths paths() const { return {user.string(), {}}; }
};

// Every value of a recipe set to something other than its default (and distinct from each other).
BrushRecipe tuned(const std::string& name) {
    BrushRecipe r;
    r.name = name;
    r.description = "Tuned by hand";
    r.direction = BrushRecipe::Direction::Inflate;
    r.depth = -0.37f;
    r.plane = BrushRecipe::Plane::Scrape;
    r.planeAmount = 0.61f;
    r.pinch = -0.42f;
    r.drag = 0.23f;
    r.smooth = 0.71f;
    r.hardness = 0.83f;
    r.tipSharpness = 0.47f;
    r.pattern = BrushRecipe::Pattern::Pores;
    r.patternScale = 0.77f;
    r.patternAmount = 0.34f;
    r.spacing = 0.06f;
    r.jitter = 0.19f;
    r.pressureCurve = 1.7f;
    r.frontFacesOnly = true;
    r.connectedOnly = true;
    r.viewFalloff = true;
    r.planeLock = true;
    r.crispEdge = true;
    r.stopAtMeshDepth = false;
    r.cavityMask = -0.28f;
    r.alphaFollow = true;
    r.alphaAngle = 33.0f;
    r.alphaJitter = 12.0f;
    r.pressureSize = PenPressure::On;
    r.pressureStrength = PenPressure::Off;
    return r;
}

const BrushRecipe* find(const Document& doc, const std::string& name) {
    for (const auto& b : doc.brushes)
        if (b.name == name) return &b;
    return nullptr;
}

// Same recipe, value for value (the JSON is what every save writes, so it is the comparison).
bool same(const BrushRecipe& a, const BrushRecipe& b) { return a.toJson().dump() == b.toJson().dump(); }

} // namespace

TEST(brush_roundtrip_every_value_survives_library_file_and_code) {
    Lib lib("values");
    Document doc;
    loadBrushLibrary(doc, lib.paths());
    std::string err;
    const BrushRecipe want = tuned("Round Trip");
    const int index = installBrush(doc, want, err, false, lib.paths());
    CHECK(err.empty());
    CHECK(same(doc.brushes[size_t(index)], want));

    // A new process: the library again from disk.
    Document next;
    loadBrushLibrary(next, lib.paths());
    CHECK(find(next, "Round Trip") && same(*find(next, "Round Trip"), want));

    // The .sfbrush file (Brush Lab's Save .sfbrush) and the brush code.
    const std::string file = (lib.root / "RoundTrip.sfbrush").string();
    CHECK(want.save(file, err));
    BrushRecipe fromFile;
    CHECK(BrushRecipe::load(file, fromFile, err) && same(fromFile, want));
    BrushRecipe fromCode;
    CHECK(decodeBrushCode(encodeBrushCode(want), fromCode, err) && same(fromCode, want));
}

TEST(brush_roundtrip_edit_then_save_then_restart) {
    Lib lib("edit");
    Document doc;
    loadBrushLibrary(doc, lib.paths());
    std::string err;
    BrushRecipe first;
    first.name = "Mine";
    const int index = installBrush(doc, first, err, false, lib.paths());

    // The recipe sliders edit the brush in place; the app saves it a moment later (saveBrushToLibrary).
    BrushRecipe& live = doc.brushes[size_t(index)];
    live.smooth = 0.65f;
    live.hardness = 0.9f;
    live.tipSharpness = 0.55f;
    live.spacing = 0.04f;
    live.jitter = 0.12f;
    CHECK(saveBrushToLibrary(doc, index, err, false, lib.paths()));

    Document next;
    loadBrushLibrary(next, lib.paths());
    const BrushRecipe* back = find(next, "Mine");
    CHECK(back != nullptr);
    CHECK(back && back->smooth == 0.65f && back->hardness == 0.9f && back->tipSharpness == 0.55f);
    CHECK(back && back->spacing == 0.04f && back->jitter == 0.12f);

    // Editing a built-in saves the artist's own version, which is what comes back (and no second brush).
    Document bi;
    loadBrushLibrary(bi, lib.paths());
    CHECK(find(bi, "Clay Slab") != nullptr);
    if (!find(bi, "Clay Slab")) return;
    const int clay = int(find(bi, "Clay Slab") - bi.brushes.data());
    bi.brushes[size_t(clay)].smooth = 0.5f;
    CHECK(saveBrushToLibrary(bi, clay, err, false, lib.paths()));
    Document after;
    loadBrushLibrary(after, lib.paths());
    int n = 0;
    for (const auto& b : after.brushes) n += b.name == "Clay Slab";
    CHECK(n == 1);
    CHECK(find(after, "Clay Slab")->smooth == 0.5f && find(after, "Clay Slab")->origin.source == BrushSource::User);
}

// A project embeds every brush as it was when the project was saved. Opening it later must not put that older copy over the
// brush the artist has tuned since (it used to: the brush showed as "project" with the old values, and the next slider
// touch wrote them over the library file).
TEST(brush_roundtrip_old_project_does_not_revert_a_tuned_brush) {
    Lib lib("project");
    Document doc;
    loadBrushLibrary(doc, lib.paths());
    std::string err;
    BrushRecipe v1;
    v1.name = "Mine";
    v1.smooth = 0.1f;
    v1.hardness = 0.2f;
    int index = installBrush(doc, v1, err, false, lib.paths());
    doc.activeBrush = index;
    const std::string path = (lib.root / "old.sfproj").string();
    fs::create_directories(lib.root);
    CHECK(saveProject(path, doc, err)); // the project, with Mine as v1

    doc.brushes[size_t(index)].smooth = 0.8f; // tuned afterwards, autosaved to the library
    doc.brushes[size_t(index)].hardness = 0.9f;
    CHECK(saveBrushToLibrary(doc, index, err, false, lib.paths()));

    Document next; // a restart, then the old project is opened
    loadBrushLibrary(next, lib.paths());
    CHECK(loadProject(path, next, err));
    const BrushRecipe* mine = find(next, "Mine");
    CHECK(mine != nullptr);
    CHECK(mine && mine->origin.source == BrushSource::User);
    CHECK(mine && mine->smooth == 0.8f && mine->hardness == 0.9f);
    CHECK(next.activeBrush >= 0 && next.brushes[size_t(next.activeBrush)].name == "Mine");
    // The project's own copy is not lost: it is next to it under its own name.
    const BrushRecipe* copy = find(next, "Mine (project)");
    CHECK(copy && copy->origin.source == BrushSource::Project && copy->smooth == 0.1f && copy->hardness == 0.2f);
    CHECK(next.notice.find("Mine") != std::string::npos);

    // Touching a slider and saving writes the tuned brush, not the project's copy.
    next.brushes[size_t(next.activeBrush)].jitter = 0.3f;
    CHECK(saveBrushToLibrary(next, next.activeBrush, err, false, lib.paths()));
    Document last;
    loadBrushLibrary(last, lib.paths());
    CHECK(find(last, "Mine") && find(last, "Mine")->smooth == 0.8f && find(last, "Mine")->jitter == 0.3f);
    CHECK(!find(last, "Mine (project)")); // (the project's copy never lands in the library by itself)
    fs::remove(path);
}

// An identical copy adds nothing and says nothing; a machine without the brush gets the project's as before; two older
// projects share one "(project)" copy; which brush is active after the open.
TEST(brush_roundtrip_project_copies_stay_quiet_and_resolve) {
    Lib lib("quiet");
    Document doc;
    loadBrushLibrary(doc, lib.paths());
    std::string err;
    fs::create_directories(lib.root);
    BrushRecipe v1;
    v1.name = "Mine";
    v1.smooth = 0.1f;
    int index = installBrush(doc, v1, err, false, lib.paths());
    doc.activeBrush = index;
    const std::string same = (lib.root / "same.sfproj").string(), older = (lib.root / "older.sfproj").string(),
                      other = (lib.root / "other.sfproj").string();
    CHECK(saveProject(same, doc, err)); // Mine as it is in the library now
    CHECK(saveProject(older, doc, err)); // (these two turn older than the library once Mine is tuned below)
    CHECK(saveProject(other, doc, err));
    const size_t before = doc.brushes.size();

    // (1) identical: nothing added, no notice, still the library's brush.
    {
        Document next;
        loadBrushLibrary(next, lib.paths());
        CHECK(loadProject(same, next, err));
        CHECK(next.brushes.size() == before);
        CHECK(next.notice.find("(project)") == std::string::npos);
        CHECK(find(next, "Mine")->origin.source == BrushSource::User);
    }

    doc.brushes[size_t(index)].smooth = 0.9f;
    CHECK(saveBrushToLibrary(doc, index, err, false, lib.paths()));

    // (3) two older projects in one session: one "(project)" copy, never "(project) (project)".
    {
        Document next;
        loadBrushLibrary(next, lib.paths());
        CHECK(loadProject(older, next, err));
        CHECK(loadProject(other, next, err));
        int copies = 0;
        for (const auto& b : next.brushes) copies += b.name.find("(project)") != std::string::npos;
        CHECK(copies == 1 && find(next, "Mine (project)") && !find(next, "Mine (project) (project)"));
        // (4) the project's active brush was Mine: Mine is active after the open, your tuned one.
        CHECK(next.activeBrush >= 0 && next.brushes[size_t(next.activeBrush)].name == "Mine");
        CHECK(next.brushes[size_t(next.activeBrush)].smooth == 0.9f);
    }

    // (2) another machine, no such brush in its library: the project's brush arrives as before (origin project, no file).
    {
        const fs::path elsewhere = lib.root / "other-machine";
        BrushLibraryPaths paths{(elsewhere / "brushes").string(), {}};
        Document next;
        loadBrushLibrary(next, paths);
        CHECK(loadProject(older, next, err));
        const BrushRecipe* mine = find(next, "Mine");
        CHECK(mine && mine->origin.source == BrushSource::Project && mine->smooth == 0.1f);
        CHECK(!find(next, "Mine (project)"));
        CHECK(next.notice.find("(project)") == std::string::npos);
        CHECK(!fs::exists(elsewhere / "brushes" / "Mine.sfbrush"));
    }
    fs::remove(same);
    fs::remove(older);
    fs::remove(other);
}
