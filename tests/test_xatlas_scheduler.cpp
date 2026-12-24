// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// xatlas destroyed an atlas by signalling its sleeping workers without their mutex: a worker about to sleep lost the
// signal and the join waited for ever (a frozen unwrap, remesh or Part merge).
#include "TestHarness.h"

#include "../third_party/xatlas/xatlas.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>

TEST(xatlas_destroy_does_not_lose_a_wakeup) {
    using namespace std::chrono_literals;
    xatlas::SetWorkerSleepHook([] { std::this_thread::sleep_for(100ms); });
    std::atomic<bool> done{false};
    std::thread destroys([&] {
        for (int i = 0; i < 5; ++i) {
            xatlas::Atlas* atlas = xatlas::Create();
            if (i % 2) { // as the shape packer does it: a UV mesh, charts, pack, so the workers have run tasks
                const float uvs[] = {0, 0, 1, 0, 0, 1};
                const uint32_t indices[] = {0, 1, 2};
                xatlas::UvMeshDecl decl;
                decl.vertexUvData = uvs;
                decl.vertexCount = 3;
                decl.vertexStride = 2 * sizeof(float);
                decl.indexData = indices;
                decl.indexCount = 3;
                decl.indexFormat = xatlas::IndexFormat::UInt32;
                xatlas::AddUvMesh(atlas, decl);
                xatlas::ComputeCharts(atlas);
                xatlas::PackCharts(atlas);
            }
            std::this_thread::sleep_for(30ms); // the workers are now between "nothing to do" and asleep
            xatlas::Destroy(atlas);
        }
        done = true;
    });
    for (int i = 0; i < 2000 && !done; ++i)
        std::this_thread::sleep_for(10ms);
    if (!done) { // the thread cannot be joined: end the run here, not at the suite's time limit
        std::fprintf(stderr, "xatlas::Destroy hung: a worker lost its wakeup\n");
        std::_Exit(1);
    }
    destroys.join();
    xatlas::SetWorkerSleepHook(nullptr);
}
