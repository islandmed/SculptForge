// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Monthly Member Pack (tools/member-pack/make_pack.py): the generator's file is accepted by the pack reader exactly as an
// install would, holds what the notes promise (8 brushes, 12 alphas, 4 Lit Spheres, 4 Material Recipes, a members' pack, under
// 20 MB, every name ours), its brushes meet the pack-brush bar (a clean mark on the preview ball; the cutting one never raises
// a vertex), its recipes parse, and it installs and shows up in the lists. The generator itself checks that two builds are
// byte-identical (--check). Needs Python (SF_PYTHON_EXE), like the Maya link test.
#include "TestHarness.h"

#include "app/BrushPreview.h"
#include "core/BrushLibrary.h"
#include "core/BrushRecipe.h"
#include "core/MaterialRecipe.h"
#include "core/Pack.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <set>

#ifdef SF_PYTHON_EXE

using namespace sf;
namespace fs = std::filesystem;

namespace {

// Builds the pack into a fresh temp folder (and checks the reproducibility of the generator); "" when it cannot.
std::string buildMemberPack(const fs::path& out) {
    std::error_code ec;
    fs::remove_all(out, ec);
    fs::remove_all(fs::path(out.string() + ".again"), ec);
    const fs::path script = fs::path(SF_TEST_DATA_DIR) / ".." / ".." / "tools" / "member-pack" / "make_pack.py";
    std::string cmd = std::string("\"") + SF_PYTHON_EXE + "\" -I \"" + script.string() + "\" \"" + out.string() + "\" --check";
#ifdef _WIN32
    cmd = "\"" + cmd + "\"";
#endif
    if (std::system(cmd.c_str()) != 0) return "";
    return (out / "member-pack-1.sfpack").string();
}

// Packs go to a temp folder for the test and the default comes back after (the test may fail half way).
struct TempPacksRoot {
    explicit TempPacksRoot(const fs::path& dir) { setPacksRoot(dir.string()); }
    ~TempPacksRoot() { setPacksRoot(""); }
};

} // namespace

TEST(member_pack_reads_like_an_install_holds_what_it_promises_and_installs) {
    const fs::path out = fs::temp_directory_path() / "sf_member_pack_build";
    const std::string file = buildMemberPack(out);
    CHECK(!file.empty());
    if (file.empty()) return;
    std::string err;
    PackReview r;
    CHECK(reviewPack(file, r, err));
    CHECK(err.empty());
    CHECK(r.manifest.id == "member-pack-1");
    CHECK(r.manifest.channel == "insider"); // the Library's Member pack shelf finds it by this
    CHECK(r.manifest.license == "CC-BY-4.0" && r.manifest.author == "SculptForge");
    CHECK(!r.manifest.preview.empty() && !r.licenseText.empty());
    CHECK(r.counts[size_t(PackItemType::Brush)] == 8);
    CHECK(r.counts[size_t(PackItemType::Alpha)] == 12);
    CHECK(r.counts[size_t(PackItemType::LitSphere)] == 4);
    CHECK(r.counts[size_t(PackItemType::Material)] == 4);
    CHECK(r.manifest.contents.size() == 28);
    CHECK(fs::file_size(file) < 20u * 1024 * 1024);
    CHECK(r.bytes < 20u * 1024 * 1024);
    for (const PackItem& it : r.manifest.contents) { // names are ours: "Forge ..."
        const std::string name = fs::path(it.path).stem().string();
        CHECK(name.rfind("Forge ", 0) == 0);
    }
    CHECK(r.licenseText.find("Member Pack 1 by SculptForge") != std::string::npos);

    // The brushes: strict file reads, a clean visible mark, and the chisel (cut only) never raises a vertex.
    std::set<std::string> names;
    for (const PackFile& f : r.files) {
        if (f.name.rfind("brushes/", 0) == 0) {
            BrushRecipe b;
            const std::string text(f.data.begin(), f.data.end());
            CHECK(parseBrushText(text, b, err));
            CHECK(err.empty());
            CHECK(names.insert(b.name).second);
            CHECK(!b.description.empty() && b.description.size() <= 110 && b.description.back() == '.');
            const std::unique_ptr<Mesh> m = sculptBrushPreview(&b, 0);
            CHECK(m != nullptr);
            if (!m) continue;
            float rise = 0.0f, sink = 0.0f, lift = 0.0f;
            size_t moved = 0;
            for (const glm::vec3& p : m->positions) {
                const float d = glm::length(p) - kBallRadius;
                rise = std::max(rise, d);
                sink = std::max(sink, -d);
                lift = std::max(lift, std::abs(d));
                if (std::abs(d) > 0.001f) ++moved;
            }
            int folded = 0;
            for (const glm::uvec3& t : m->triangles) {
                const glm::vec3 a = m->positions[t.x], bb = m->positions[t.y], c = m->positions[t.z];
                const glm::vec3 n = glm::cross(bb - a, c - a);
                if (glm::length(n) > 1e-12f && glm::dot(glm::normalize(n), glm::normalize(a + bb + c)) < -0.5f) ++folded;
            }
            CHECK(lift >= 0.0045f && lift <= 0.25f && moved >= 200 && folded == 0);
            if (b.name == "Forge Chisel") { // cut only: nothing rises above the ball
                std::printf("  Forge Chisel: rise %.5f, sink %.4f\n", rise, sink);
                CHECK(rise < 0.0005f);
                CHECK(sink > 0.0045f);
            }
        } else if (f.name.rfind("materials/", 0) == 0) {
            MaterialRecipe m;
            const std::string text(f.data.begin(), f.data.end());
            CHECK(parseMaterialRecipe(text, m, err));
            CHECK(err.empty() && !m.name.empty() && !m.description.empty());
        }
    }
    CHECK(names.size() == 8);

    // It installs, its items show up in the lists, and removing it takes them away again.
    TempPacksRoot root(out / "packs");
    CHECK(installPack(r, err));
    const std::vector<InstalledPack> installed = listInstalledPacks();
    CHECK(installed.size() == 1 && installed[0].manifest.channel == "insider" && installed[0].enabled);
    CHECK(enabledPackItems(PackItemType::Alpha).size() == 12);
    CHECK(enabledPackItems(PackItemType::LitSphere).size() == 4);
    CHECK(enabledPackItems(PackItemType::Material).size() == 4);
    CHECK(enabledPackItems(PackItemType::Brush).size() == 8);
    CHECK(removePack("member-pack-1", err));
    CHECK(enabledPackItems(PackItemType::Alpha).empty());
    std::error_code ec;
    fs::remove_all(out, ec);
    fs::remove_all(fs::path(out.string() + ".again"), ec);
}

#endif // SF_PYTHON_EXE
