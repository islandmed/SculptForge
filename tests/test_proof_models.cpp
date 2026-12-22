// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The meshes remesh trials run on (tests/ProofModels.h) must be sound themselves: a tear or a second fan in the input would be
// counted against the remesh. Small sizes; sf_remesh_proof runs the real ones.
#include "TestHarness.h"

#include "ProofModels.h"
#include "core/QRemesh.h"

#include <cstdio>
#include <string>

using namespace sf;

TEST(proof_models_are_manifold_and_as_dense_as_asked) {
    for (const proof::ModelInfo& info : proof::models()) {
        const std::string name = info.name;
        if (name == "creature" || name == "groove" || name == "body") continue; // (strokes and passes: too slow for every run)
        const proof::Model m = proof::makeModel(name, 200000);
        const TopologyReport t = topologyReport(m.mesh);
        std::printf("  %s: %zu triangles, %zu open edges\n", info.name, m.mesh.triangleCount(), t.boundaryEdges);
        CHECK(t.manifold());
        CHECK(m.mesh.triangleCount() > 190000 && m.mesh.triangleCount() < 215000);
        const bool open = name == "ear" || name == "hand" || name == "horns" || name == "pits" || name == "open" || name == "head" || name == "head-sym" || name == "bust";
        CHECK(open == (t.boundaryEdges > 0));
        CHECK(!m.spots.empty());
    }
}

TEST(proof_models_are_the_same_every_time) {
    const Mesh a = proof::makeModel("teeth", 30000).mesh, b = proof::makeModel("teeth", 30000).mesh;
    CHECK(a.positions == b.positions);
    CHECK(a.triangles == b.triangles);
}
