// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
// The CPU shading of a Micro level's changed patches (core/Micro.h MicroShader::shade, what a stroke's frames pay in
// MicroRenderer::sync): ns per grid point for runs of dirty patches, and a hash of everything written, so a change that
// must keep the output can show it did.
//   sf_micro_shade_bench [level=5] [baseTriangles=60000] [patches=600] [rounds=200] [threads=4]
#include "core/Benchmark.h"
#include "core/Commands.h"
#include "core/Micro.h"
#include "core/ThreadPool.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

using namespace sf;
using Clock = std::chrono::steady_clock;

int main(int argc, char** argv) {
    auto arg = [&](int i, long d) { return argc > i ? std::atol(argv[i]) : d; };
    const int level = int(arg(1, 5));
    const size_t baseTris = size_t(arg(2, 60000)), patches = size_t(arg(3, 600)), rounds = size_t(arg(4, 200));
    ThreadPool::setSharedThreadCount(int(arg(5, 4)));
    Mesh mesh = makeBenchSphere(baseTris);
    std::string err;
    if (!microDivide(mesh, level, err)) return std::fprintf(stderr, "divide: %s\n", err.c_str()), 1;
    microNoise(mesh, 0.01f, 10.0f);
    const MicroMesh& mm = *mesh.micro;
    const size_t S = mm.samples;
    std::vector<uint32_t> out(size_t(mm.baseTriangles) * S, 0);
    MicroShader shader;
    std::vector<uint32_t> written, dirty;
    auto into = [&](uint32_t t) { return out.data() + size_t(t) * S; };
    shader.shade(mesh, {}, true, written, into); // all of it once (also the warm-up)
    uint64_t hash = 1469598103934665603ull;
    for (uint32_t v : out) hash = (hash ^ v) * 1099511628211ull;
    std::vector<double> ms;
    size_t points = 0;
    for (size_t r = 0; r < rounds; ++r) {
        dirty.clear();
        const uint32_t first = uint32_t((r * 7919u) % (mm.baseTriangles - patches));
        for (size_t i = 0; i < patches; ++i) dirty.push_back(first + uint32_t(i));
        const auto t0 = Clock::now();
        shader.shade(mesh, dirty, false, written, into);
        ms.push_back(std::chrono::duration<double, std::milli>(Clock::now() - t0).count());
        points += written.size() * S;
    }
    for (uint32_t v : out) hash = (hash ^ v) * 1099511628211ull;
    std::sort(ms.begin(), ms.end());
    const double p50 = ms[ms.size() / 2];
    std::printf("level %d S %zu patches %zu: p50 %.3f ms  min %.3f  p90 %.3f  -> %.1f ns/point (wall, %ld threads)  hash %016llx\n", level, S,
                patches, p50, ms.front(), ms[ms.size() * 9 / 10], p50 * 1e6 / double(patches * S), arg(5, 4), (unsigned long long)hash);
    (void)points;
    return 0;
}
