// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Quad Remesh at a high Target with Symmetry, at the size a member hit it (a 2.8M-triangle sculpt, 1.46M quads): the legacy
// method's graph was cut off at 4 million triangles a half and came out full of holes, so both methods' results were torn.
// Nightly: it needs the real size.
#include "TestHarness.h"

#include "core/Commands.h"
#include "core/Document.h"
#include "core/QRemesh.h"

#include <cstdio>
#include <string>

using namespace sf;

TEST(nightly_qremesh_seam_high_target_with_symmetry_is_sound) {
    Document d;
    CommandRegistry reg;
    CHECK(reg.execute(d, "new_starter_mesh", {{"name", std::string("human-head")}, {"levels", 5.0}}).ok);
    QRemeshOptions o;
    o.targetQuads = 1'460'000;
    o.symmetryAxis = 0;
    o.measureQuality = false;
    QRemeshStats st;
    Mesh out;
    std::string error;
    const bool ok = qremesh(d.mesh, o, out, error, {}, &st);
    const TopologyReport t = topologyReport(out);
    std::printf("quads %zu, open edges %zu, non-manifold %zu+%zu, %.0f s %s\n", st.quads, t.boundaryEdges, t.nonManifoldEdges,
                t.nonManifoldVertices, st.seconds, error.c_str());
    CHECK(ok);
    CHECK(t.nonManifoldEdges == 0);
    CHECK(t.boundaryEdges < 1500); // the neck's rim alone (about 900); a torn result has thousands
}
