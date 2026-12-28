// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Every mesh shader variant the renderer can build (Renderer::meshProgramKey over all feature bits) is listed, with its
// #defines, in tests/data/mesh_variants.txt, which tools/dev/check_gles_shaders.py (ctest gles_shaders) compiles and links
// stage by stage: a new variant or a changed define fails here until the table is rewritten (SF_WRITE_MESH_VARIANTS=1).
#include "TestHarness.h"

#include "render/Renderer.h"

#include <cstdlib>
#include <fstream>
#include <set>
#include <sstream>

using namespace sf;

namespace {

std::string variantTable() {
    std::set<int> keys;
    for (int f = 0; f < Renderer::kVariants; ++f) keys.insert(Renderer::meshProgramKey(f));
    std::ostringstream out;
    out << "# key: #defines (tests/test_mesh_variants.cpp writes this with SF_WRITE_MESH_VARIANTS=1)\n";
    for (int k : keys) {
        const std::string d = Renderer::meshProgramDefines(k);
        std::string names;
        for (size_t at = 0; (at = d.find("#define ", at)) != std::string::npos;) {
            const size_t end = d.find('\n', at);
            names += " " + d.substr(at + 8, end - at - 8);
            at = end;
        }
        out << k << ":" << names << "\n";
    }
    return out.str();
}

} // namespace

TEST(mesh_variants_table_is_current) {
    const std::string path = std::string(SF_TEST_DATA_DIR) + "/mesh_variants.txt", want = variantTable();
    if (std::getenv("SF_WRITE_MESH_VARIANTS")) std::ofstream(path, std::ios::binary) << want;
    std::ifstream in(path, std::ios::binary);
    std::stringstream have;
    have << in.rdbuf();
    CHECK(have.str() == want);
}

TEST(mesh_variants_keys_are_stable) {
    for (int f = 0; f < Renderer::kVariants; ++f) {
        const int k = Renderer::meshProgramKey(f), simpler = Renderer::simplerMeshFeatures(k);
        CHECK(Renderer::meshProgramKey(k) == k);
        CHECK(Renderer::meshProgramKey(simpler) == simpler);
    }
}

TEST(micro_focus_variants_never_paint) {
    // 33 = micro + Focus, 49 = micro + flat + Focus: the fragment shader read vPaint, which the micro vertex shader never
    // writes, and Apple's linker refused both (Focus Detail drew nothing on a Mac).
    for (int f : {33, 49, 33 | 128, 49 | 64}) {
        const std::string d = Renderer::meshProgramDefines(f);
        CHECK(d.find("FOCUS") != std::string::npos);
        CHECK(d.find("PAINT") == std::string::npos);
    }
}
