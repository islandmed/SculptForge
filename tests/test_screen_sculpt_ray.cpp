// MeshRay against every point through every dab.
#include "TestHarness.h"
#include "core/BVH.h"
#include "core/Primitives.h"
#include "core/ScreenSculptRay.h"

#include <glm/gtc/matrix_transform.hpp>

#include <chrono>
#include <cmath>
#include <cstdio>

using namespace sf;

TEST(mesh_ray_is_the_ray_at_the_dabbed_mesh) {
    const Mesh start = makeTorus(640, 2.0f);
    BVH tree;
    tree.build(start);
    for (const BrushType type : {BrushType::Standard, BrushType::Clay, BrushType::Crease, BrushType::Pinch, BrushType::Flatten}) {
        for (const float radius : {0.08f, 0.25f, 0.5f}) {
            MeshRay ray;
            ray.begin(start, tree);
            Mesh bent = start;
            BVH bentTree;
            bentTree.build(bent);
            size_t rays = 0, differ = 0, over = 0;
            double worst = 0.0, ms = 0.0;
            // a stroke along the top of the ring, dabs .15 r apart
            glm::vec3 top(0.0f);
            for (int k = 0; k < 43; ++k) {
                const float at = -0.4f + 0.15f * radius * float(k);
                const glm::vec3 way = glm::normalize(glm::vec3(0.1f, -1.0f, 0.15f));
                const glm::vec3 from = glm::vec3(std::cos(at), 0.0f, std::sin(at)) - way * 3.0f;
                RayHit a, b;
                const auto t0 = std::chrono::steady_clock::now();
                const bool hitA = ray.cast(from, way, a);
                const auto t1 = std::chrono::steady_clock::now();
                const bool hitB = bentTree.raycast(bent, from, way, b);
                ms += std::chrono::duration<double, std::milli>(t1 - t0).count();
                // rays round the pen, and beside it
                for (int i = -3; i <= 3; ++i)
                    for (int j = -3; j <= 3; ++j) {
                        const glm::vec3 o = from + glm::vec3(0.45f * radius * float(i), 0.0f, 0.45f * radius * float(j));
                        const bool x = ray.cast(o, way, a), y = bentTree.raycast(bent, o, way, b);
                        ++rays;
                        if (x != y) ++differ;
                        else if (x) {
                            const double e = std::abs(a.t - b.t) / radius;
                            worst = std::max(worst, e), over += e > 1e-4;
                        }
                    }
                if (!hitA || !hitB) continue;
                top = b.position;
                ScreenSculpt::OnMesh d;
                DabParams p;
                p.center = top, p.viewDir = way, p.radius = radius, p.strength = 1.0f;
                p.strokeDelta = glm::vec3(0.0f, 0.0f, 1.0f);
                const glm::vec3 n = glm::normalize(glm::cross(bent.positions[bent.triangles[b.triangle].y] - bent.positions[bent.triangles[b.triangle].x],
                                                              bent.positions[bent.triangles[b.triangle].z] - bent.positions[bent.triangles[b.triangle].x]));
                d.kernel = PlaneKernel::forDab(type, p, n, top);
                ray.add(d);
                for (size_t v = 0; v < bent.vertexCount(); ++v) {
                    ScreenSculpt::Point q;
                    q.x = bent.positions[v], q.from = start.positions[v];
                    if (d.take(q, false)) bent.positions[v] = q.x;
                }
                bentTree.refitAll(bent);
            }
            std::printf("brush %d radius %.2f: %zu rays, hit or miss differs on %zu, depth over 1e-4 r on %zu, worst %.5f r; pen's cast %.3f ms a dab\n", int(type), radius,
                        rays, differ, over, worst, ms / 43.0);
            CHECK(differ == 0);
            CHECK(over == 0);
        }
    }
}
