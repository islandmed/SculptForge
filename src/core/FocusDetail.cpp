// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Focus Detail (core/FocusDetail.h; design: docs/design/focus-detail.md).
#include "core/FocusDetail.h"

#include "core/Benchmark.h"
#include "core/Micro.h"
#include "core/MicroStore.h"
#include "core/ThreadPool.h"
#include "core/Utf8Path.h"

#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>

#if defined(SF_HAVE_ZSTD) || defined(SF_HAVE_ZSTD_DECODER) // (the decoder alone: third_party/zstd)
#include <zstd.h>
#endif

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <io.h>
#include <windows.h>
#elif defined(__unix__) || defined(__APPLE__)
#define SF_FOCUS_POSIX 1
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace sf {

namespace {

using Clock = std::chrono::steady_clock;
double msSince(Clock::time_point t) { return std::chrono::duration<double, std::milli>(Clock::now() - t).count(); }
// SF_FOCUS_TRACE=1: a line on stderr for each update() or brush promotion over 10 ms (where a frame's time went)
bool focusTrace() {
    static const bool on = [] { const char* e = std::getenv("SF_FOCUS_TRACE"); return e && e[0] == '1'; }();
    return on;
}

// Files by their UTF-8 names (Windows: the wide API, so a name outside the code page works too).
std::FILE* openWrite(const std::string& path) {
#if defined(_WIN32)
    return _wfopen(pathFromUtf8(path).c_str(), L"wb");
#else
    return std::fopen(path.c_str(), "wb");
#endif
}

// On the disk, not only in the cache (after fflush).
bool syncFile(std::FILE* f) {
#if defined(_WIN32)
    return FlushFileBuffers(HANDLE(_get_osfhandle(_fileno(f)))) != 0;
#elif defined(SF_FOCUS_POSIX)
    return ::fsync(fileno(f)) == 0;
#else
    (void)f;
    return true;
#endif
}

// `from` renamed over `to` (Windows refuses while `to` has a mapped view, ours or another's: `to` then stays as it was).
bool replaceFile(const std::string& from, const std::string& to) {
#if defined(_WIN32)
    return MoveFileExW(pathFromUtf8(from).c_str(), pathFromUtf8(to).c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    std::error_code ec;
    std::filesystem::rename(pathFromUtf8(from), pathFromUtf8(to), ec);
    return !ec;
#endif
}

#if defined(_WIN32)
// A regular file on a disk, not through a reparse point (a symlink or junction), as O_NOFOLLOW + S_ISREG; nullptr if
// not. Shared for reading, writing and deleting like a POSIX descriptor (save() writes beside the open view).
HANDLE openRegular(const std::string& path, DWORD access, BY_HANDLE_FILE_INFORMATION& info) {
    HANDLE h = CreateFileW(pathFromUtf8(path).c_str(), access, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (h == INVALID_HANDLE_VALUE) return nullptr;
    if (GetFileType(h) != FILE_TYPE_DISK || !GetFileInformationByHandle(h, &info) ||
        (info.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY))) {
        CloseHandle(h);
        return nullptr;
    }
    return h;
}

// The same file (volume serial + file index, as st_dev + st_ino).
bool sameFile(const BY_HANDLE_FILE_INFORMATION& a, const BY_HANDLE_FILE_INFORMATION& b) {
    return a.dwVolumeSerialNumber == b.dwVolumeSerialNumber && a.nFileIndexHigh == b.nFileIndexHigh &&
           a.nFileIndexLow == b.nFileIndexLow;
}
#endif

constexpr char kMagic[8] = {'S', 'F', 'D', 'E', 'T', 'A', 'I', 'L'};
constexpr uint32_t kVersion = 1, kHeaderBytes = 128;
constexpr uint32_t kCodecZstd = 1, kCodecPack = 2;

// The codec this build writes `codec` tiles in: the same, or its own when it only decodes zstd (third_party/zstd).
uint32_t writableCodec(uint32_t codec) {
#if defined(SF_HAVE_ZSTD)
    return codec;
#else
    return codec == kCodecZstd ? kCodecPack : codec;
#endif
}

uint32_t defaultCodec() {
#if defined(SF_HAVE_ZSTD)
    return kCodecZstd;
#else
    return kCodecPack;
#endif
}

// [offset, offset + bytes) lies past the header and inside a file of `size` bytes (no wrap for crafted offsets).
bool inFile(uint64_t offset, uint64_t bytes, size_t size) {
    return offset >= kHeaderBytes && offset <= size && bytes <= size - offset;
}

uint64_t fnv1a(const uint8_t* p, size_t n) {
    uint64_t h = 1469598103934665603ull;
    for (size_t i = 0; i < n; ++i) h = (h ^ p[i]) * 1099511628211ull;
    return h;
}

// Row-delta coding of a tile (as the undo journal): each point less the one before it in its row, a row's first
// less the point below it. Wrapping 16-bit arithmetic, so it is exact for every value.
void deltaEncode(const int16_t* v, uint32_t n, int16_t* out) {
    uint32_t p = 0;
    for (uint32_t j = 0; j <= n; ++j)
        for (uint32_t i = 0; i + j <= n; ++i, ++p) {
            const int prev = p == 0 ? 0 : i > 0 ? v[p - 1] : v[MicroMesh::index(0, j - 1, n)];
            out[p] = int16_t(uint16_t(uint16_t(v[p]) - uint16_t(prev)));
        }
}

void deltaDecode(int16_t* v, uint32_t n) { // in place
    uint32_t p = 0;
    for (uint32_t j = 0; j <= n; ++j)
        for (uint32_t i = 0; i + j <= n; ++i, ++p) {
            const int prev = p == 0 ? 0 : i > 0 ? v[p - 1] : v[MicroMesh::index(0, j - 1, n)];
            v[p] = int16_t(uint16_t(uint16_t(v[p]) + uint16_t(prev)));
        }
}

// `count` values (`tiles` x `samples`, for the pack codec's per-tile ranges) into `out` (replaced).
void compressValues(uint32_t codec, const int16_t* values, size_t tiles, uint32_t samples, std::vector<uint8_t>& out) {
    out.clear();
#if defined(SF_HAVE_ZSTD)
    if (codec == kCodecZstd) {
        thread_local ZSTD_CCtx* cctx = ZSTD_createCCtx();
        const size_t bytes = tiles * samples * sizeof(int16_t);
        out.resize(ZSTD_compressBound(bytes));
        const size_t r = ZSTD_compressCCtx(cctx, out.data(), out.size(), values, bytes, 3);
        out.resize(ZSTD_isError(r) ? 0 : r);
        return;
    }
#endif
    (void)codec;
    microPackTiles(values, tiles, samples, out);
}

bool decompressValues(uint32_t codec, const uint8_t* data, size_t size, size_t tiles, uint32_t samples, int16_t* out) {
#if defined(SF_HAVE_ZSTD) || defined(SF_HAVE_ZSTD_DECODER)
    if (codec == kCodecZstd) {
        thread_local ZSTD_DCtx* dctx = ZSTD_createDCtx();
        const size_t bytes = tiles * samples * sizeof(int16_t);
        // Exactly the bytes a tile holds: a frame saying otherwise is refused before decoding, and decoding never
        // writes past `bytes` (one pass into `out`: no window buffer, whatever a crafted frame asks for).
        if (!dctx || ZSTD_getFrameContentSize(data, size) != bytes) return false;
        const size_t r = ZSTD_decompressDCtx(dctx, out, bytes, data, size);
        return !ZSTD_isError(r) && r == bytes;
    }
#endif
    if (codec != kCodecPack) return false;
    std::fill_n(out, tiles * samples, int16_t(0));
    return microUnpackTiles(data, size, tiles, samples, out);
}

void compressTile(uint32_t codec, const int16_t* v, uint32_t n, uint32_t samples, std::vector<uint8_t>& out) {
    thread_local std::vector<int16_t> d;
    d.resize(samples);
    deltaEncode(v, n, d.data());
    compressValues(codec, d.data(), 1, samples, out);
}

bool decompressTile(uint32_t codec, const uint8_t* data, size_t size, uint32_t n, uint32_t samples, int16_t* out) {
    if (!decompressValues(codec, data, size, 1, samples, out)) return false;
    deltaDecode(out, n);
    return true;
}

// The coarse grid (cn segments) as a subsample of the full grid (n segments).
void subsample(const int16_t* full, uint32_t n, uint32_t cn, int16_t* coarse) {
    const uint32_t s = n / cn;
    for (uint32_t J = 0; J <= cn; ++J)
        for (uint32_t I = 0; I + J <= cn; ++I) coarse[MicroMesh::index(I, J, cn)] = full[MicroMesh::index(I * s, J * s, n)];
}

// The full grid from the coarse one: exact at the coarse points, linear on each coarse micro triangle in between,
// in integers (a shared edge's points depend only on its two coarse ends, the same sum from either side).
void upsample(const int16_t* coarse, uint32_t cn, uint32_t n, int16_t* full) {
    const int s = int(n / cn);
    int sh = 0;
    while ((1 << sh) < s) ++sh;
    uint32_t p = 0;
    for (uint32_t j = 0; j <= n; ++j)
        for (uint32_t i = 0; i + j <= n; ++i, ++p) {
            const uint32_t I = i >> sh, J = j >> sh;
            const int fi = int(i) & (s - 1), fj = int(j) & (s - 1);
            int sum;
            if (fi + fj <= s) {
                sum = (s - fi - fj) * coarse[MicroMesh::index(I, J, cn)] + (fi ? fi * coarse[MicroMesh::index(I + 1, J, cn)] : 0) +
                      (fj ? fj * coarse[MicroMesh::index(I, J + 1, cn)] : 0);
            } else {
                sum = (fi + fj - s) * coarse[MicroMesh::index(I + 1, J + 1, cn)] + (s - fi) * coarse[MicroMesh::index(I, J + 1, cn)] +
                      (s - fj) * coarse[MicroMesh::index(I + 1, J, cn)];
            }
            // floor((sum + s / 2) / s), also for negative sums
            const int q = sum + s / 2;
            full[p] = int16_t(q >= 0 ? q >> sh : -((-q + s - 1) >> sh));
        }
}

struct TileInfo {
    uint16_t range = 0;
    float coarseErr = 0;
};

// Range and coarse error of a full tile (its coarse grid into `coarse`).
TileInfo analyse(const int16_t* full, uint32_t n, uint32_t samples, uint32_t cn, float step, int16_t* coarse) {
    thread_local std::vector<int16_t> up;
    up.resize(samples);
    subsample(full, n, cn, coarse);
    upsample(coarse, cn, n, up.data());
    int r = 0, e = 0;
    for (uint32_t k = 0; k < samples; ++k) {
        r = std::max(r, std::abs(int(full[k])));
        e = std::max(e, std::abs(int(full[k]) - int(up[k])));
    }
    return {uint16_t(std::min(r, 32767)), float(e) * step};
}

template <class T> void put(std::vector<uint8_t>& b, size_t at, T v) { std::memcpy(b.data() + at, &v, sizeof v); }
template <class T> T get(const uint8_t* b, size_t at) {
    T v;
    std::memcpy(&v, b + at, sizeof v);
    return v;
}

struct Header {
    uint32_t codec = 0, level = 0, coarseLevel = 0, tris = 0, verts = 0, chunkTiles = 0;
    float step = 0;
    uint64_t baseOffset = 0, baseBytes = 0, dirOffset = 0, dirBytes = 0, generation = 0, garbage = 0, dirHash = 0;
};

std::vector<uint8_t> encodeHeader(const Header& h) {
    std::vector<uint8_t> b(kHeaderBytes, 0);
    std::memcpy(b.data(), kMagic, 8);
    put(b, 8, kVersion);
    put(b, 12, h.codec);
    put(b, 16, h.level);
    put(b, 20, h.coarseLevel);
    put(b, 24, h.tris);
    put(b, 28, h.verts);
    put(b, 32, h.step);
    put(b, 36, h.chunkTiles);
    put(b, 40, h.baseOffset);
    put(b, 48, h.baseBytes);
    put(b, 56, h.dirOffset);
    put(b, 64, h.dirBytes);
    put(b, 72, h.generation);
    put(b, 80, h.garbage);
    put(b, 88, h.dirHash);
    return b;
}

bool decodeHeader(const uint8_t* b, size_t size, Header& h, std::string& error) {
    if (size < kHeaderBytes || std::memcmp(b, kMagic, 8) != 0) {
        error = "Not a SculptForge detail file";
        return false;
    }
    if (get<uint32_t>(b, 8) != kVersion) {
        error = "Detail file version not supported";
        return false;
    }
    h.codec = get<uint32_t>(b, 12);
    h.level = get<uint32_t>(b, 16);
    h.coarseLevel = get<uint32_t>(b, 20);
    h.tris = get<uint32_t>(b, 24);
    h.verts = get<uint32_t>(b, 28);
    h.step = get<float>(b, 32);
    h.chunkTiles = get<uint32_t>(b, 36);
    h.baseOffset = get<uint64_t>(b, 40);
    h.baseBytes = get<uint64_t>(b, 48);
    h.dirOffset = get<uint64_t>(b, 56);
    h.dirBytes = get<uint64_t>(b, 64);
    h.generation = get<uint64_t>(b, 72);
    h.garbage = get<uint64_t>(b, 80);
    h.dirHash = get<uint64_t>(b, 88);
    if (h.codec != kCodecZstd && h.codec != kCodecPack) {
        error = "Detail file codec unknown";
        return false;
    }
#if !defined(SF_HAVE_ZSTD) && !defined(SF_HAVE_ZSTD_DECODER)
    if (h.codec == kCodecZstd) {
        error = "This build can't read zstd detail files";
        return false;
    }
#endif
    if (h.level < 1 || h.level > uint32_t(MicroMesh::kMaxLevel) || h.coarseLevel >= h.level || h.chunkTiles == 0 ||
        !(h.step > 0.0f) || !std::isfinite(h.step) || h.tris == 0 || h.verts == 0) {
        error = "Detail file header is invalid";
        return false;
    }
    return true;
}

// The edges of tile t from `from` into the tile across each, for the neighbours `copyInto` picks.
template <class Pick>
void shareEdges(const std::vector<glm::uvec3>& triangles, MicroMesh& mm, uint32_t t, Pick&& copyInto) {
    const uint32_t n = mm.n, S = mm.samples;
    const glm::uvec3 tt = triangles[t];
    for (int ed = 0; ed < 3; ++ed) {
        const uint32_t nb = mm.edgeNeighbor[size_t(t) * 3 + size_t(ed)];
        if (nb == MicroMesh::kNone) continue;
        const uint32_t u = nb >> 2;
        const int f = int(nb & 3);
        int dir = copyInto(u); // +1: t's edge into u, -1: u's edge into t, 0: nothing
        if (!dir) continue;
        int16_t* g = mm.disp.data() + size_t(t) * S;
        int16_t* h = mm.disp.data() + size_t(u) * S;
        const bool reversed = triangles[u][f] != tt[ed];
        for (uint32_t k = 1; k < n; ++k) {
            uint32_t i, j, i2, j2;
            MicroMesh::edgePoint(ed, k, n, i, j);
            MicroMesh::edgePoint(f, reversed ? n - k : k, n, i2, j2);
            int16_t& a = g[MicroMesh::index(i, j, n)];
            int16_t& c = h[MicroMesh::index(i2, j2, n)];
            if (dir > 0) c = a;
            else a = c;
        }
        mm.markDirty(dir > 0 ? u : t);
    }
}

} // namespace

void focusFillRecord(const int16_t* g, uint32_t n, uint32_t cn, int16_t* out) {
    const uint32_t s = n / cn;
    for (uint32_t J = 0; J <= cn; ++J)
        for (uint32_t I = 0; I + J <= cn; ++I) out[MicroMesh::index(I, J, cn)] = g[MicroMesh::index(I * s, J * s, n)];
    int16_t* e = out + (cn + 1) * (cn + 2) / 2;
    for (int ed = 0; ed < 3; ++ed)
        for (uint32_t k = 1; k < n; ++k) {
            uint32_t i, j;
            MicroMesh::edgePoint(ed, k, n, i, j);
            *e++ = g[MicroMesh::index(i, j, n)];
        }
}

int focusRecordValue(const int16_t* rec, uint32_t n, uint32_t cn, uint32_t I, uint32_t J) {
    const uint32_t CS = (cn + 1) * (cn + 2) / 2;
    int e = -1;
    uint32_t k = 0;
    if (J == 0) e = 0, k = I;
    else if (I + J == n) e = 1, k = J;
    else if (I == 0) e = 2, k = n - J;
    if (e >= 0 && k > 0 && k < n) return rec[CS + uint32_t(e) * (n - 1) + k - 1];
    const int s = int(n / cn), sh = std::countr_zero(n / cn);
    const uint32_t ci = I >> sh, cj = J >> sh;
    const int fi = int(I) & (s - 1), fj = int(J) & (s - 1);
    auto C = [&](uint32_t i, uint32_t j) { return int(rec[MicroMesh::index(i, j, cn)]); };
    int sum;
    if (fi + fj <= s) {
        sum = (s - fi - fj) * C(ci, cj);
        if (fi > 0) sum += fi * C(ci + 1, cj);
        if (fj > 0) sum += fj * C(ci, cj + 1);
    } else {
        sum = (fi + fj - s) * C(ci + 1, cj + 1) + (s - fi) * C(ci, cj + 1) + (s - fj) * C(ci + 1, cj);
    }
    const int q = sum + s / 2;
    return q >= 0 ? q >> sh : -((-q + s - 1) >> sh);
}


// ---------------------------------------------------------------------------
// Writing
// ---------------------------------------------------------------------------

bool FocusDetail::write(const std::string& path, const Mesh& baseIn, int level, float step, const TileFn& tile,
                        std::string& error) {
    if (level <= kCoarseLevel || level > MicroMesh::kMaxLevel) {
        error = "Focus Detail needs a micro level above " + std::to_string(kCoarseLevel);
        return false;
    }
    Mesh base = baseIn;
    if (base.normals.size() != base.vertexCount()) base.recomputeAllNormals();
    const uint32_t T = uint32_t(base.triangleCount()), V = uint32_t(base.vertexCount());
    const uint32_t n = 1u << level, S = (n + 1) * (n + 2) / 2, cn = 1u << kCoarseLevel, CS = (cn + 1) * (cn + 2) / 2;
    std::FILE* f = openWrite(path);
    if (!f) {
        error = "Can't write " + path;
        return false;
    }
    Header h;
    h.codec = defaultCodec();
    h.level = uint32_t(level);
    h.coarseLevel = kCoarseLevel;
    h.tris = T;
    h.verts = V;
    h.chunkTiles = kChunk;
    h.step = step;
    h.baseOffset = kHeaderBytes;
    h.baseBytes = uint64_t(V) * 24 + uint64_t(T) * 12;
    bool ok = std::fwrite(encodeHeader(h).data(), 1, kHeaderBytes, f) == kHeaderBytes;
    ok = ok && std::fwrite(base.positions.data(), 12, V, f) == V;
    ok = ok && std::fwrite(base.normals.data(), 12, V, f) == V;
    ok = ok && std::fwrite(base.triangles.data(), 12, T, f) == T;
    uint64_t offset = kHeaderBytes + h.baseBytes;
    std::vector<Entry> dir(T);
    const uint32_t chunks = (T + kChunk - 1) / kChunk;
    std::vector<ChunkEntry> chunkDir(chunks);
    // Batches of whole chunks: tiles generated and compressed in parallel, written in order.
    const uint32_t batch = kChunk * 4;
    std::vector<std::vector<uint8_t>> blobs(batch), chunkBlobs(4);
    std::vector<int16_t> coarse(size_t(batch) * CS);
    for (uint32_t b0 = 0; ok && b0 < T; b0 += batch) {
        const uint32_t b1 = std::min(T, b0 + batch);
        poolFor(b1 - b0, [&](size_t b, size_t e) {
            std::vector<int16_t> v(S);
            MicroTriangle Tr;
            for (size_t k = b; k < e; ++k) {
                const uint32_t t = b0 + uint32_t(k);
                Tr.set(base, t, n);
                std::fill(v.begin(), v.end(), int16_t(0));
                tile(Tr, t, v.data());
                const TileInfo info = analyse(v.data(), n, S, cn, step, coarse.data() + k * CS);
                dir[t].range = info.range;
                dir[t].coarseErr = info.coarseErr;
                compressTile(h.codec, v.data(), n, S, blobs[k]);
            }
        }, 16);
        for (uint32_t t = b0; ok && t < b1; ++t) {
            std::vector<uint8_t>& blob = blobs[t - b0];
            if (blob.empty()) ok = false;
            dir[t].offset = offset;
            dir[t].bytes = uint32_t(blob.size());
            ok = ok && std::fwrite(blob.data(), 1, blob.size(), f) == blob.size();
            offset += blob.size();
        }
        const uint32_t c0 = b0 / kChunk, c1 = (b1 + kChunk - 1) / kChunk;
        poolFor(c1 - c0, [&](size_t b, size_t e) {
            for (size_t c = b; c < e; ++c) {
                const uint32_t first = uint32_t(c0 + c) * kChunk, count = std::min(kChunk, T - first);
                compressValues(h.codec, coarse.data() + size_t(first - b0) * CS, count, CS, chunkBlobs[c]);
            }
        }, 1, 1);
        for (uint32_t c = c0; ok && c < c1; ++c) {
            const std::vector<uint8_t>& blob = chunkBlobs[c - c0];
            chunkDir[c].offset = offset;
            chunkDir[c].bytes = uint32_t(blob.size());
            ok = std::fwrite(blob.data(), 1, blob.size(), f) == blob.size();
            offset += blob.size();
        }
    }
    std::vector<uint8_t> dirBytes(size_t(T) * sizeof(Entry) + size_t(chunks) * sizeof(ChunkEntry));
    std::memcpy(dirBytes.data(), dir.data(), size_t(T) * sizeof(Entry));
    std::memcpy(dirBytes.data() + size_t(T) * sizeof(Entry), chunkDir.data(), size_t(chunks) * sizeof(ChunkEntry));
    h.dirOffset = offset;
    h.dirBytes = dirBytes.size();
    h.dirHash = fnv1a(dirBytes.data(), dirBytes.size());
    ok = ok && std::fwrite(dirBytes.data(), 1, dirBytes.size(), f) == dirBytes.size();
    ok = ok && std::fseek(f, 0, SEEK_SET) == 0 && std::fwrite(encodeHeader(h).data(), 1, kHeaderBytes, f) == kHeaderBytes;
    ok = ok && std::fflush(f) == 0 && syncFile(f);
    ok = std::fclose(f) == 0 && ok;
    if (!ok) error = "Writing " + path + " failed (disk full?)";
    return ok;
}

// ---------------------------------------------------------------------------
// Opening
// ---------------------------------------------------------------------------

FocusDetail::~FocusDetail() { unmap(); }

void FocusDetail::unmap() {
#if defined(_WIN32)
    if (map_) UnmapViewOfFile(map_);
    map_ = nullptr;
    mapBytes_ = 0;
    if (fd_) CloseHandle(HANDLE(fd_));
    fd_ = nullptr;
#elif defined(SF_FOCUS_POSIX)
    if (map_) ::munmap(const_cast<uint8_t*>(map_), mapBytes_);
    map_ = nullptr;
    mapBytes_ = 0;
    if (fd_ >= 0) ::close(fd_);
    fd_ = -1;
#endif
}

bool FocusDetail::mapFile(std::string& error) {
#if defined(_WIN32)
    if (map_) UnmapViewOfFile(map_);
    map_ = nullptr;
    // Read only (save() opens it for writing itself); a regular file, not through a reparse point, a pipe or a device.
    BY_HANDLE_FILE_INFORMATION info{};
    if (!fd_) fd_ = openRegular(path_, GENERIC_READ, info);
    LARGE_INTEGER size{};
    if (!fd_ || !GetFileSizeEx(HANDLE(fd_), &size) || size.QuadPart < LONGLONG(kHeaderBytes)) {
        error = "Can't open " + path_;
        return false;
    }
    mapBytes_ = size_t(size.QuadPart);
    HANDLE section = CreateFileMappingW(HANDLE(fd_), nullptr, PAGE_READONLY, 0, 0, nullptr);
    void* p = section ? MapViewOfFile(section, FILE_MAP_READ, 0, 0, 0) : nullptr;
    if (section) CloseHandle(section); // (the view keeps it)
    if (!p) {
        error = "Can't map " + path_;
        return false;
    }
    map_ = static_cast<const uint8_t*>(p);
    return true;
#elif defined(SF_FOCUS_POSIX)
    if (map_) ::munmap(const_cast<uint8_t*>(map_), mapBytes_);
    map_ = nullptr;
    // Read only (save() opens it for writing itself); a regular file, not through a symlink, a FIFO (nonblocking:
    // opening one waits for a writer) or a device.
    if (fd_ < 0) fd_ = ::open(path_.c_str(), O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK);
    struct stat st {};
    if (fd_ < 0 || ::fstat(fd_, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size < off_t(kHeaderBytes)) {
        error = "Can't open " + path_;
        return false;
    }
    mapBytes_ = size_t(st.st_size);
    void* p = ::mmap(nullptr, mapBytes_, PROT_READ, MAP_SHARED, fd_, 0);
    if (p == MAP_FAILED) {
        error = "Can't map " + path_;
        return false;
    }
    map_ = static_cast<const uint8_t*>(p);
    return true;
#else
    error = "Focus Detail needs a desktop system (memory-mapped files)";
    return false;
#endif
}

bool FocusDetail::loadIndex(std::string& error) {
    const uint8_t* b = map_;
    Header h;
    if (!decodeHeader(b, mapBytes_, h, error)) return false;
    const uint32_t T = h.tris, V = h.verts, chunks = (T + h.chunkTiles - 1) / h.chunkTiles;
    if (h.chunkTiles != kChunk || h.coarseLevel != uint32_t(kCoarseLevel) || h.baseBytes != uint64_t(V) * 24 + uint64_t(T) * 12 ||
        !inFile(h.baseOffset, h.baseBytes, mapBytes_) || !inFile(h.dirOffset, h.dirBytes, mapBytes_) ||
        h.dirBytes != uint64_t(T) * sizeof(Entry) + uint64_t(chunks) * sizeof(ChunkEntry) ||
        fnv1a(b + h.dirOffset, h.dirBytes) != h.dirHash) {
        error = "Detail file is damaged";
        return false;
    }
    level_ = int(h.level);
    n_ = 1u << h.level;
    samples_ = (n_ + 1) * (n_ + 2) / 2;
    coarseN_ = 1u << h.coarseLevel;
    coarseSamples_ = (coarseN_ + 1) * (coarseN_ + 2) / 2;
    codec_ = h.codec;
    writeCodec_ = writableCodec(h.codec);
    step_ = h.step;
    generation_ = h.generation;
    garbage_ = h.garbage;
    baseOffset_ = h.baseOffset;
    dir_.resize(T);
    chunks_.resize(chunks);
    std::memcpy(dir_.data(), b + h.dirOffset, size_t(T) * sizeof(Entry));
    std::memcpy(chunks_.data(), b + h.dirOffset + size_t(T) * sizeof(Entry), size_t(chunks) * sizeof(ChunkEntry));
    for (const Entry& e : dir_)
        if (!inFile(e.offset, e.bytes, mapBytes_)) {
            error = "Detail file is damaged";
            return false;
        }
    for (const ChunkEntry& c : chunks_)
        if (!inFile(c.offset, c.bytes, mapBytes_)) {
            error = "Detail file is damaged";
            return false;
        }
    tris_.resize(T);
    std::memcpy(tris_.data(), b + h.baseOffset + size_t(V) * 24, size_t(T) * 12);
    for (const glm::uvec3& t : tris_)
        if (t.x >= V || t.y >= V || t.z >= V) {
            error = "Detail file is damaged";
            return false;
        }
    baseHash_ = fnv1a(b + h.baseOffset, size_t(V) * 24);
    // Coarse grids (always resident)
    const uint32_t CS = coarseSamples_;
    coarse_.assign(size_t(T) * CS, 0);
    std::atomic<bool> bad{false};
    poolFor(chunks, [&](size_t c0, size_t c1) {
        for (size_t c = c0; c < c1; ++c) {
            const uint32_t first = uint32_t(c) * kChunk, count = std::min(kChunk, T - first);
            if (!decompressValues(codec_, b + chunks_[c].offset, chunks_[c].bytes, count, CS, coarse_.data() + size_t(first) * CS))
                bad = true;
        }
    }, 1, 1);
    if (bad) {
        error = "Detail file is damaged";
        return false;
    }
    return true;
}

bool FocusDetail::attachTo(Mesh& m, std::vector<uint8_t> mask, std::string& error) {
    const uint32_t T = uint32_t(dir_.size()), CS = coarseSamples_, S = samples_;
    MicroStore disp;
    if (microWantsOutOfCore(size_t(T) * S)) {
        std::string why;
        disp.assignMapped(size_t(T) * S, why);
    } else {
        disp = std::vector<int16_t>(size_t(T) * S);
    }
    poolFor(T, [&](size_t t0, size_t t1) {
        for (size_t t = t0; t < t1; ++t) upsample(coarse_.data() + t * CS, coarseN_, n_, disp.data() + t * S);
    }, 64);
    std::shared_ptr<MicroMesh> before = std::move(m.micro);
    if (!microAttach(m, level_, step_, std::move(disp), std::move(mask), error)) {
        m.micro = std::move(before);
        return false;
    }
    MicroMesh& mm = *m.micro;
    mm.rangeMax = 0;
    for (uint32_t t = 0; t < T; ++t) {
        mm.triRange[t] = dir_[t].range; // the full tile's (brushes find triangles with it)
        mm.rangeMax = std::max(mm.rangeMax, mm.triRange[t]);
    }
    state_.assign(T, kCoarse);
    lastWanted_.assign(T, 0);
    parked_.assign(T, {});
    score_.assign(T, 0.0f);
    fullTiles_ = 0;
    stats_ = {};
    stats_.tiles = T;
    return true;
}

std::shared_ptr<FocusDetail> FocusDetail::open(const std::string& path, Mesh& out, std::string& error) {
    std::shared_ptr<FocusDetail> fd(new FocusDetail());
    fd->path_ = path;
    if (!fd->mapFile(error) || !fd->loadIndex(error)) return nullptr;
    // The base mesh
    Mesh m;
    const uint8_t* base = fd->map_ + fd->baseOffset_;
    Header h;
    decodeHeader(fd->map_, fd->mapBytes_, h, error); // (checked by loadIndex)
    m.positions.resize(h.verts);
    m.normals.resize(h.verts);
    std::memcpy(m.positions.data(), base, size_t(h.verts) * 12);
    std::memcpy(m.normals.data(), base + size_t(h.verts) * 12, size_t(h.verts) * 12);
    m.triangles = fd->tris_;
    m.rebuildTopology();
    if (!fd->attachTo(m, {}, error)) return nullptr;
    m.micro->focus = fd;
    out = std::move(m);
    return fd;
}

std::shared_ptr<FocusDetail> FocusDetail::attach(const std::string& path, Mesh& m, std::vector<uint8_t> mask,
                                                 std::string& error) {
    std::shared_ptr<FocusDetail> fd(new FocusDetail());
    fd->path_ = path;
    if (!fd->mapFile(error) || !fd->loadIndex(error)) return nullptr;
    if (fd->tris_ != m.triangles) {
        error = "The detail file " + fileNameUtf8(path) + " belongs to another mesh";
        return nullptr;
    }
    if (m.normals.size() != m.vertexCount()) m.recomputeAllNormals();
    if (!fd->attachTo(m, std::move(mask), error)) return nullptr;
    m.micro->focus = fd;
    return fd;
}

std::shared_ptr<FocusDetail> FocusDetail::create(const std::string& path, Mesh& m, std::string& error) {
    if (!m.micro || m.micro->focus || !microMatches(m)) {
        error = "Nothing to stream: no micro level";
        return nullptr;
    }
    const MicroMesh& mm = *m.micro;
    const uint32_t S = mm.samples;
    if (!write(path, m, mm.level, mm.step,
               [&](const MicroTriangle&, uint32_t t, int16_t* out) { std::memcpy(out, mm.disp.data() + size_t(t) * S, S * 2); },
               error))
        return nullptr;
    std::vector<uint8_t> mask = mm.mask;
    return attach(path, m, std::move(mask), error);
}

// ---------------------------------------------------------------------------
// Promotion and demotion
// ---------------------------------------------------------------------------

bool FocusDetail::readTile(uint32_t t, int16_t* out) const {
    if (!parked_[t].empty()) return decompressTile(writeCodec_, parked_[t].data(), parked_[t].size(), n_, samples_, out);
    const Entry& e = dir_[t];
    if (!map_ || !decompressTile(codec_, map_ + e.offset, e.bytes, n_, samples_, out)) return false;
    if (e.shift) { // in an older step: as MicroMesh::widen divides (truncating; successive divisions compose)
        const int div = e.shift >= 15 ? 32768 : 1 << e.shift;
        for (uint32_t k = 0; k < samples_; ++k) out[k] = int16_t(int(out[k]) / div);
    }
    return true;
}

void FocusDetail::fillCoarse(MicroMesh& mm, uint32_t t) const {
    upsample(coarse_.data() + size_t(t) * coarseSamples_, coarseN_, n_, mm.disp.data() + size_t(t) * samples_);
}

void FocusDetail::promoteLocked(MicroMesh& mm, std::span<const uint32_t> tris, bool edit, bool sync) {
    const auto t0 = Clock::now();
#if defined(_WIN32)
    // The tiles' bytes read in one go before decoding: a mapped view's faults read little at a time on Windows (no
    // readahead as on Linux), so an orbit's fresh tiles stalled the frame on the disk one page at a time.
    if (map_ && tris.size() > 1) {
        thread_local std::vector<WIN32_MEMORY_RANGE_ENTRY> ranges;
        ranges.clear();
        for (uint32_t t : tris)
            if (parked_[t].empty() && dir_[t].bytes)
                ranges.push_back({const_cast<uint8_t*>(map_ + dir_[t].offset), SIZE_T(dir_[t].bytes)});
        if (!ranges.empty()) PrefetchVirtualMemory(GetCurrentProcess(), ranges.size(), ranges.data(), 0);
    }
#endif
    poolFor(tris.size(), [&](size_t b, size_t e) {
        for (size_t k = b; k < e; ++k) {
            const uint32_t t = tris[k];
            if (!readTile(t, mm.disp.data() + size_t(t) * samples_)) fillCoarse(mm, t); // (a damaged tile stays coarse)
        }
    }, 1, 2); // (a tile a block: a frame's batch is a few tiles, each thousands of points)
    // A promoted tile's real edges go into its coarse neighbours (no cracks along the focus border).
    for (uint32_t t : tris) {
        state_[t] = edit ? kDirty : kFull;
        mm.markDirty(t);
        ++fullTiles_;
    }
    if (!tris.empty()) {
        for (uint32_t t : tris)
            shareEdges(tris_, mm, t, [&](uint32_t u) { return state_[u] == kCoarse ? 1 : 0; });
    }
    mm.changed();
    stats_.promoted += tris.size();
    if (sync) stats_.syncPromoted += tris.size();
    stats_.promoteMs += msSince(t0);
}

void FocusDetail::parkLocked(MicroMesh& mm, uint32_t t) {
    if (state_[t] != kDirty) return;
    // keep the edit: compressed in memory until saved, coarse grid refreshed (this tile's own fields only: parallel)
    const int16_t* g = mm.disp.data() + size_t(t) * samples_;
    const TileInfo info = analyse(g, n_, samples_, coarseN_, step_, coarse_.data() + size_t(t) * coarseSamples_);
    dir_[t].coarseErr = info.coarseErr;
    dir_[t].range = std::max(dir_[t].range, info.range);
    compressTile(writeCodec_, g, n_, samples_, parked_[t]);
}

void FocusDetail::demoteLocked(MicroMesh& mm, uint32_t t, bool park, bool fill) {
    if (park) parkLocked(mm, t);
    if (fill) fillCoarse(mm, t);
    state_[t] = kCoarse;
    --fullTiles_;
    mm.markDirty(t);
    // full neighbours keep their real edges: take theirs; coarse ones take this tile's upsampled edges
    shareEdges(tris_, mm, t, [&](uint32_t u) { return state_[u] == kCoarse ? 1 : -1; });
    ++stats_.demoted;
}

void FocusDetail::ensureFull(MicroMesh& mm, std::span<const uint32_t> tris, bool edit) {
    const auto t0 = Clock::now();
    brushWaiting_.fetch_add(1, std::memory_order_acq_rel); // (update() stops between batches and lets this in)
    std::unique_lock<std::mutex> lock(mutex_);
    brushWaiting_.fetch_sub(1, std::memory_order_acq_rel);
    const double waited = msSince(t0);
    std::vector<uint32_t> need;
    for (uint32_t t : tris) {
        if (t >= state_.size()) continue;
        lastWanted_[t] = frame_;
        if (state_[t] == kCoarse) need.push_back(t);
        else if (edit) state_[t] = kDirty;
    }
    const bool busy = ThreadPool::shared().busy();
    if (!need.empty()) promoteLocked(mm, need, edit, true);
    if (focusTrace() && msSince(t0) > 10.0)
        std::fprintf(stderr, "focus ensureFull %.1f ms: waited %.1f, %zu of %zu tiles promoted (pool %s)\n", msSince(t0), waited,
                     need.size(), tris.size(), busy ? "busy" : "free");
}

void FocusDetail::hold(int by) {
    brushWaiting_.fetch_add(1, std::memory_order_acq_rel); // (as ensureFull(): update() stops between batches and lets this in)
    std::unique_lock<std::mutex> lock(mutex_);
    brushWaiting_.fetch_sub(1, std::memory_order_acq_rel);
    held_ += by;
}

void FocusDetail::ensureAllFull(MicroMesh& mm, bool edit) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<uint32_t> need;
    for (uint32_t t = 0; t < uint32_t(state_.size()); ++t) {
        lastWanted_[t] = frame_;
        if (state_[t] == kCoarse) need.push_back(t);
        else if (edit) state_[t] = kDirty;
    }
    if (!need.empty()) promoteLocked(mm, need, edit, true);
}

void FocusDetail::rescale(MicroMesh& mm, int doublings) {
    if (doublings <= 0) return;
    std::lock_guard<std::mutex> lock(mutex_);
    const int div = 1 << doublings;
    const uint32_t T = uint32_t(state_.size());
    poolFor(coarse_.size(), [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i) coarse_[i] = int16_t(int(coarse_[i]) / div);
    }, 1 << 16);
    poolFor(T, [&](size_t b, size_t e) {
        std::vector<int16_t> g(samples_);
        for (size_t t = b; t < e; ++t) {
            Entry& d = dir_[t];
            d.shift = uint16_t(std::min(int(d.shift) + doublings, 15));
            d.range = uint16_t(std::min(int(d.range) / div + 1, 32767));
            if (parked_[t].empty() || !decompressTile(writeCodec_, parked_[t].data(), parked_[t].size(), n_, samples_, g.data())) continue;
            for (int16_t& v : g) v = int16_t(int(v) / div);
            compressTile(writeCodec_, g.data(), n_, samples_, parked_[t]);
        }
    }, 64);
    step_ *= float(div);
    rescaled_ = true;
    // widen divided the coarse tiles' upsampled values, which rounds unlike upsampling the divided coarse grid:
    // upsampled again, then the real edges of their full neighbours.
    poolFor(T, [&](size_t b, size_t e) {
        for (size_t t = b; t < e; ++t)
            if (state_[t] == kCoarse) fillCoarse(mm, uint32_t(t));
    }, 64);
    for (uint32_t t = 0; t < T; ++t)
        if (state_[t] != kCoarse) shareEdges(tris_, mm, t, [&](uint32_t u) { return state_[u] == kCoarse ? 1 : 0; });
    // (not markAllDirty: the same surface, re-rounded; widen's `rescaled` has the renderer re-send every tile's heights
    // and keep the shading, MicroFocus::resendHeights. #184: all of it re-shaded, a 1-2 s frame on a 2.6M base.)
}

bool FocusDetail::unsaved() const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (rescaled_) return true;
    for (size_t t = 0; t < state_.size(); ++t)
        if (state_[t] == kDirty || !parked_[t].empty()) return true;
    return false;
}

void FocusDetail::update(Mesh& m, const FocusView& view, const FocusBrush& brush, double budgetMs) {
    if (!m.micro || m.micro->focus.get() != this) return;
    const auto t0 = Clock::now();
    MicroMesh& mm = *m.micro;
    const uint32_t T = uint32_t(state_.size());
    // A brush's promotion (ensureFull on the stroke thread) holds or wants the lock: this frame doesn't wait for it
    // (that wait was the 120 px stroke's 80-150 ms frames); the next frame goes on. At most kGiveWay frames in a row,
    // then it waits (demotions keep a long stroke within the budget).
    constexpr int kGiveWay = 4;
    std::unique_lock<std::mutex> lock(mutex_, std::defer_lock);
    if (gaveWay_ < kGiveWay && (brushWaiting_.load(std::memory_order_acquire) > 0 || !lock.try_lock())) {
        ++gaveWay_;
        lastMs_.store(msSince(t0), std::memory_order_relaxed);
        return;
    }
    if (!lock.owns_lock()) lock.lock();
    const double lockWait = msSince(t0);
    if (held_ > 0) { // (a stroke reads the heights: the next frames go on)
        lastMs_.store(msSince(t0), std::memory_order_relaxed);
        return;
    }
    gaveWay_ = 0;
    double promoteMs = 0.0, demoteMs = 0.0;
    size_t promotedNow = 0, parkedNow = 0;
    // Scoring looks at every tile (2.5M base triangles: most of a floor-tier frame, every frame, #184). The same
    // view, brush, detail and budget, within the budget, want the same tiles: skipped (or the last list's rest promoted),
    // but rescored every kRescore updates (a backstop: the app names base changes in view.baseRevision / baseMoving;
    // a rescore at 2.5M base is ~30 ms on floor, so not often).
    constexpr uint32_t kRescore = 600;
    const auto sameView = [](const FocusView& a, const FocusView& b) {
        return a.valid == b.valid && a.viewProj == b.viewProj && a.eye == b.eye && a.focalPx == b.focalPx && a.errorPx == b.errorPx &&
               a.baseRevision == b.baseRevision && !a.baseMoving && !b.baseMoving;
    };
    const auto sameBrush = [](const FocusBrush& a, const FocusBrush& b) {
        if (a.present != b.present) return false;
        if (!a.present) return true;
        const float still = 1e-3f * std::max(a.radius, 1e-12f); // (the app's smoothed velocity only tends to zero)
        const bool stillA = glm::length(a.velocity) < still, stillB = glm::length(b.velocity) < still;
        return a.position == b.position && a.radius == b.radius && a.mirrorX == b.mirrorX &&
               (stillA && stillB ? true : a.velocity == b.velocity);
    };
    const size_t maxFull = std::max<size_t>(budgetBytes / (size_t(samples_) * 2), 1);
    const bool inBudget = fullTiles_ <= maxFull; // (else demotions wait on frames)
    // The view moving (an orbit): demotions wait for a frame at rest unless the full tiles reach twice the budget (#184:
    // a batch a frame cost an orbit after a long stroke ~10% of its frame rate on the floor tier).
    const bool viewMoving = scored_.valid && !sameView(scored_.view, view);
    const bool unchanged = scored_.valid && scored_.frames < kRescore && inBudget && !mm.stroking && scored_.revision == mm.revision &&
                           scored_.fullTiles == fullTiles_ && scored_.budgetBytes == budgetBytes && sameView(scored_.view, view) &&
                           sameBrush(scored_.brush, brush);
    if (unchanged && (stats_.lastPending == 0 || scored_.stalled)) {
        ++scored_.frames;
        ++stats_.skippedUpdates;
        stats_.lastUpdateMs = msSince(t0);
        lastMs_.store(stats_.lastUpdateMs, std::memory_order_relaxed);
        return;
    }
    // Still promoting what the last scoring wanted (a view after strokes: tens of thousands of tiles, a batch a
    // frame): the rest of its list, in its order, without scoring again (a full budget demotes what it no longer wants).
    const bool fromQueue = unchanged;
    size_t wanted = stats_.lastWanted;
    if (fromQueue) {
        scratch_.erase(scratch_.begin(), scratch_.end() - std::ptrdiff_t(stats_.lastPending));
        std::erase_if(scratch_, [&](uint32_t t) { return state_[t] != kCoarse; }); // (a brush promoted it meanwhile)
        ++stats_.skippedUpdates;
    } else {
        ++frame_;
        lruValid_ = false;
        // Frustum planes (Gribb & Hartmann) for the visibility test.
        glm::vec4 planes[6];
        if (view.valid) {
            const glm::mat4 M = glm::transpose(view.viewProj);
            planes[0] = M[3] + M[0], planes[1] = M[3] - M[0], planes[2] = M[3] + M[1];
            planes[3] = M[3] - M[1], planes[4] = M[3] + M[2], planes[5] = M[3] - M[2];
            for (glm::vec4& p : planes) p /= glm::length(glm::vec3(p));
        }
        const glm::vec3 b0 = brush.position, b1 = brush.position + brush.velocity * lookaheadSeconds;
        const float reach = brush.radius * brushReach;
        poolFor(T, [&](size_t s, size_t e) {
            for (size_t t = s; t < e; ++t) {
                // (from the base as it is now: Move on a micro level moves the base cage)
                const glm::uvec3 tr = tris_[t];
                const glm::vec3 a = m.positions[tr.x], b = m.positions[tr.y], cc = m.positions[tr.z];
                const glm::vec3 c = (a + b + cc) / 3.0f;
                const glm::vec4 bs(c, std::sqrt(std::max({glm::dot(a - c, a - c), glm::dot(b - c, b - c), glm::dot(cc - c, cc - c)})) +
                                          mm.bulgeMax + float(mm.triRange[t]) * mm.step);
                float score = 0.0f;
                if (brush.present) { // distance to the brush's path ahead (and its mirror's)
                    for (int k = 0; k < (brush.mirrorX ? 2 : 1); ++k) {
                        const glm::vec3 q = k ? glm::vec3(-c.x, c.y, c.z) : c;
                        const glm::vec3 d = b1 - b0;
                        const float len2 = glm::dot(d, d);
                        const float u = len2 > 0.0f ? std::clamp(glm::dot(q - b0, d) / len2, 0.0f, 1.0f) : 0.0f;
                        const float dist = glm::distance(q, b0 + d * u) - bs.w;
                        if (dist < reach) score = std::max(score, 1e6f - dist);
                    }
                }
                if (score == 0.0f && view.valid) {
                    bool in = true;
                    for (const glm::vec4& p : planes)
                        if (glm::dot(glm::vec3(p), c) + p.w < -bs.w) in = false;
                    if (in) {
                        const float px = dir_[t].coarseErr * view.focalPx / std::max(glm::distance(c, view.eye) - bs.w, 1e-4f);
                        if (px > view.errorPx) score = px;
                    }
                }
                score_[t] = score;
            }
        }, 4096);
        scratch_.clear();
        wanted = 0;
        for (uint32_t t = 0; t < T; ++t)
            if (score_[t] > 0.0f) {
                ++wanted;
                lastWanted_[t] = frame_;
                if (state_[t] == kCoarse) scratch_.push_back(t);
            }
        std::sort(scratch_.begin(), scratch_.end(), [&](uint32_t a, uint32_t b) { return score_[a] > score_[b] || (score_[a] == score_[b] && a < b); });
    }
    // Demotion candidates: full tiles not wanted for kLinger frames, least recently wanted first (never a dirty
    // one while stroking: a dab on the solver thread may be writing it).
    constexpr uint32_t kLinger = 8;
    std::vector<uint32_t>& lru = lru_;
    auto demoteFor = [&](size_t room) {
        if (fullTiles_ + room <= maxFull) return true;
        if (viewMoving && fullTiles_ + room <= 2 * maxFull) return false; // (before the list: it scans every tile)
        if (!lruValid_) {
            lruValid_ = true;
            lru.clear();
            for (uint32_t t = 0; t < T; ++t)
                if (state_[t] != kCoarse && lastWanted_[t] + kLinger < frame_ && !(mm.stroking && state_[t] == kDirty)) lru.push_back(t);
            std::sort(lru.begin(), lru.end(), [&](uint32_t a, uint32_t b) { return lastWanted_[a] > lastWanted_[b] || (lastWanted_[a] == lastWanted_[b] && a > b); });
        }
        // The tiles to demote first, then their edits compressed in parallel (after strokes a new view demotes
        // hundreds of dirty tiles at once: one by one that was a 389 ms frame on Windows), then demoted in order.
        // At most kDirtyBatch edited tiles a batch, more batches while the frame's budget lasts: the rest on the
        // next frames (promotions wait while over the budget; one batch was still a 214 ms frame).
        constexpr size_t kDirtyBatch = 64;
        std::vector<uint32_t>& victims = victims_;
        do {
            const bool busy = ThreadPool::shared().busy(); // (a stroke's dabs have the pool: this batch runs here alone)
            const double left = budgetMs - msSince(t0);
            const size_t maxDirty = parkMs_[busy] > 0.0 ? size_t(std::clamp(left / parkMs_[busy], 1.0, double(kDirtyBatch)))
                                                        : (busy ? 1 : 16);
            // (an unedited tile costs its coarse grid's upsampling into the full grid: 10-135 ms frames under a 120 px
            // stroke when every victim went in one batch)
            const size_t maxVictims = demoteMs_[busy] > 0.0 ? size_t(std::clamp(left / demoteMs_[busy], 1.0, 4096.0))
                                                            : (busy ? 4 : 64);
            victims.clear();
            size_t dirty = 0;
            for (size_t full = fullTiles_; full + room > maxFull && !lru.empty() && victims.size() < maxVictims;) { // (back = oldest)
                const uint32_t t = lru.back();
                if (t < T && state_[t] == kDirty && dirty == maxDirty) break;
                lru.pop_back();
                if (t < T && state_[t] != kCoarse) victims.push_back(t), --full, dirty += state_[t] == kDirty;
            }
            const auto p0 = Clock::now();
            poolFor(victims.size(), [&](size_t b, size_t e) {
                for (size_t k = b; k < e; ++k) parkLocked(mm, victims[k]);
            }, 1, 2);
            parkedNow += dirty;
            if (dirty > 0) {
                const double per = msSince(p0) / double(dirty);
                parkMs_[busy] = parkMs_[busy] > 0.0 ? 0.7 * parkMs_[busy] + 0.3 * per : per;
            }
            const auto f0 = Clock::now();
            poolFor(victims.size(), [&](size_t b, size_t e) { // (each tile's own grid: in parallel; edges after, in order)
                for (size_t k = b; k < e; ++k) fillCoarse(mm, victims[k]);
            }, 1, 2);
            for (uint32_t t : victims) demoteLocked(mm, t, false, false);
            if (!victims.empty()) mm.changed(); // (their coarse heights are other heights)
            if (!victims.empty()) {
                const double per = msSince(f0) / double(victims.size());
                demoteMs_[busy] = demoteMs_[busy] > 0.0 ? 0.7 * demoteMs_[busy] + 0.3 * per : per;
            }
            demoteMs += msSince(p0);
        } while (fullTiles_ + room > maxFull && !victims.empty() && !lru.empty() && msSince(t0) <= budgetMs);
        return fullTiles_ + room <= maxFull;
    };
    size_t done = 0;
    constexpr size_t kBatch = 64;
    while (done < scratch_.size()) {
        // Batches sized to what is left of the budget at the recent cost a tile (64 big tiles were 50-180 ms frames
        // at level 7 on Windows, run on this thread alone while a stroke had the pool): at least one tile a frame.
        const bool busy = ThreadPool::shared().busy(); // (a stroke's dabs have the pool: this batch runs here alone)
        const double left = budgetMs - msSince(t0);
        const size_t fit = tileMs_[busy] > 0.0 ? size_t(std::clamp(left / tileMs_[busy], 1.0, double(kBatch))) : (busy ? 1 : 8);
        size_t count = std::min(fit, scratch_.size() - done);
        const bool mustHave = score_[scratch_[done]] >= 1e5f; // the brush's tiles go in over the budget
        if (!demoteFor(count) && !mustHave) {
            count = std::min(count, maxFull - std::min(maxFull, fullTiles_));
            if (count == 0) break;
        }
        const auto b0 = Clock::now();
        promoteLocked(mm, std::span<const uint32_t>(scratch_.data() + done, count), false, false);
        promoteMs += msSince(b0), promotedNow += count;
        const double per = msSince(b0) / double(count);
        tileMs_[busy] = tileMs_[busy] > 0.0 ? 0.7 * tileMs_[busy] + 0.3 * per : per;
        done += count;
        if (msSince(t0) > budgetMs) break;
        if (brushWaiting_.load(std::memory_order_acquire) > 0) break; // a brush's ensureFull goes first (demotions still run)
    }
    demoteFor(0);
    scored_ = {true, view, brush, mm.revision, fullTiles_, budgetBytes, fromQueue ? scored_.frames + 1 : 0, done == 0 && !scratch_.empty()};
    stats_.lastWanted = wanted;
    stats_.lastPending = scratch_.size() - done;
    stats_.lastUpdateMs = msSince(t0);
    lastMs_.store(stats_.lastUpdateMs, std::memory_order_relaxed);
    lastPending_.store(stats_.lastPending, std::memory_order_relaxed);
    if (focusTrace() && stats_.lastUpdateMs > 10.0)
        std::fprintf(stderr, "focus update %.1f ms: lock wait %.1f, promote %zu tiles %.1f, demote (%zu parked) %.1f, %s, pending %zu\n",
                     stats_.lastUpdateMs, lockWait, promotedNow, promoteMs, parkedNow, demoteMs, fromQueue ? "queue" : "scored",
                     stats_.lastPending);
}

FocusStats FocusDetail::stats() const {
    std::lock_guard<std::mutex> lock(mutex_);
    FocusStats s = stats_;
    s.fullTiles = fullTiles_;
    s.dirtyTiles = size_t(std::count(state_.begin(), state_.end(), uint8_t(kDirty)));
    for (const auto& p : parked_)
        if (!p.empty()) ++s.parkedTiles, s.parkedBytes += p.size();
    s.fullBytes = fullTiles_ * size_t(samples_) * 2;
    s.fileBytes = mapBytes_;
    return s;
}

// ---------------------------------------------------------------------------
// Saving: changed tiles only
// ---------------------------------------------------------------------------

bool FocusDetail::save(const Mesh& m, std::string& error) {
#if defined(SF_FOCUS_POSIX) || defined(_WIN32)
    if (!m.micro || m.micro->focus.get() != this) {
        error = "Not this detail file's mesh";
        return false;
    }
    MicroMesh& mm = *m.micro;
    std::lock_guard<std::mutex> lock(mutex_);
    const uint32_t T = uint32_t(state_.size()), S = samples_, CS = coarseSamples_;
    std::vector<uint32_t> tiles;
    uint64_t replaced = 0;
    for (uint32_t t = 0; t < T; ++t)
        if (state_[t] == kDirty || !parked_[t].empty()) {
            tiles.push_back(t);
            replaced += dir_[t].bytes;
        }
    // Compaction: a fresh file once the garbage would pass half of it. Windows refuses the rename while another view
    // maps the file (a second Part streaming it): then appended in place as usual, compacted on a later save.
    // A file in a codec this build only reads (zstd on Windows and macOS) is written afresh in this build's own.
    // (Only the base cage moved: no tiles to write, in place as usual.)
    const bool recode = writeCodec_ != codec_ && (!tiles.empty() || rescaled_);
    if ((garbage_ + replaced) * 2 > mapBytes_ || recode) {
        bool busy = false;
        const bool compacted = saveAsLocked(m, path_, error, &busy);
        if (compacted || !busy || recode) return compacted;
        error.clear();
    }
    // The base cage moved (Move on a micro level): its block goes too.
    std::vector<uint8_t> baseBlock;
    if (m.normals.size() == m.vertexCount()) {
        baseBlock.resize(m.vertexCount() * 24 + tris_.size() * 12);
        std::memcpy(baseBlock.data(), m.positions.data(), m.vertexCount() * 12);
        std::memcpy(baseBlock.data() + m.vertexCount() * 12, m.normals.data(), m.vertexCount() * 12);
        std::memcpy(baseBlock.data() + m.vertexCount() * 24, tris_.data(), tris_.size() * 12);
        if (fnv1a(baseBlock.data(), m.vertexCount() * 24) == baseHash_) baseBlock.clear();
    }
    if (tiles.empty() && baseBlock.empty() && !rescaled_) return true;
    std::vector<std::vector<uint8_t>> blobs(tiles.size());
    poolFor(tiles.size(), [&](size_t b, size_t e) {
        for (size_t k = b; k < e; ++k) {
            const uint32_t t = tiles[k];
            if (state_[t] == kDirty) {
                const int16_t* g = mm.disp.data() + size_t(t) * S;
                const TileInfo info = analyse(g, n_, S, coarseN_, step_, coarse_.data() + size_t(t) * CS);
                dir_[t].coarseErr = info.coarseErr;
                dir_[t].range = info.range;
                compressTile(writeCodec_, g, n_, S, blobs[k]);
            } else {
                blobs[k] = parked_[t];
            }
        }
    }, 8);
    std::vector<uint32_t> chunkList;
    if (rescaled_) { // every coarse grid changed
        for (uint32_t c = 0; c < uint32_t(chunks_.size()); ++c) chunkList.push_back(c);
    } else {
        for (uint32_t t : tiles)
            if (chunkList.empty() || chunkList.back() != t / kChunk) chunkList.push_back(t / kChunk);
    }
    std::vector<std::vector<uint8_t>> chunkBlobs(chunkList.size());
    poolFor(chunkList.size(), [&](size_t b, size_t e) {
        for (size_t k = b; k < e; ++k) {
            const uint32_t first = chunkList[k] * kChunk, count = std::min(kChunk, T - first);
            compressValues(writeCodec_, coarse_.data() + size_t(first) * CS, count, CS, chunkBlobs[k]);
        }
    }, 1);
    // Append blobs, then the directory; the header last.
    uint64_t offset = mapBytes_;
    std::vector<Entry> dir = dir_;
    std::vector<ChunkEntry> chunkDir = chunks_;
    uint64_t garbage = garbage_;
    std::vector<uint8_t> tail;
    for (size_t k = 0; k < tiles.size(); ++k) {
        garbage += dir[tiles[k]].bytes;
        dir[tiles[k]].offset = offset + tail.size();
        dir[tiles[k]].bytes = uint32_t(blobs[k].size());
        dir[tiles[k]].shift = 0;
        tail.insert(tail.end(), blobs[k].begin(), blobs[k].end());
    }
    for (size_t k = 0; k < chunkList.size(); ++k) {
        garbage += chunkDir[chunkList[k]].bytes;
        chunkDir[chunkList[k]].offset = offset + tail.size();
        chunkDir[chunkList[k]].bytes = uint32_t(chunkBlobs[k].size());
        tail.insert(tail.end(), chunkBlobs[k].begin(), chunkBlobs[k].end());
    }
    Header h;
    if (!decodeHeader(map_, mapBytes_, h, error)) return false;
    garbage += h.dirBytes;
    if (!baseBlock.empty()) {
        garbage += h.baseBytes;
        h.baseOffset = offset + tail.size();
        tail.insert(tail.end(), baseBlock.begin(), baseBlock.end());
    }
    const size_t dirAt = tail.size();
    tail.resize(dirAt + size_t(T) * sizeof(Entry) + chunkDir.size() * sizeof(ChunkEntry));
    std::memcpy(tail.data() + dirAt, dir.data(), size_t(T) * sizeof(Entry));
    std::memcpy(tail.data() + dirAt + size_t(T) * sizeof(Entry), chunkDir.data(), chunkDir.size() * sizeof(ChunkEntry));
    h.dirOffset = offset + dirAt;
    h.dirBytes = tail.size() - dirAt;
    h.dirHash = fnv1a(tail.data() + dirAt, h.dirBytes);
    h.generation = generation_ + 1;
    h.garbage = garbage;
    h.step = step_;
    // Written through its own descriptor, only when it is still the file we read (same inode, not a symlink).
#if defined(_WIN32)
    BY_HANDLE_FILE_INFORMATION was{}, now{};
    HANDLE wfd = openRegular(path_, GENERIC_WRITE, now);
    if (!wfd || !GetFileInformationByHandle(HANDLE(fd_), &was) || !sameFile(was, now)) {
        if (wfd) CloseHandle(wfd);
        error = "Can't write " + path_;
        return false;
    }
    auto pwriteAll = [&](const uint8_t* p, size_t size, uint64_t at) {
        while (size) {
            OVERLAPPED o{}; // (the offset to write at; the handle itself is synchronous)
            o.Offset = DWORD(at);
            o.OffsetHigh = DWORD(at >> 32);
            DWORD w = 0;
            if (!WriteFile(wfd, p, DWORD(std::min<size_t>(size, size_t(1) << 30)), &w, &o) || w == 0) return false;
            p += w, size -= size_t(w), at += uint64_t(w);
        }
        return true;
    };
    auto syncW = [&] { return FlushFileBuffers(wfd) != 0; };
    auto closeW = [&] { CloseHandle(wfd); };
#else
    struct stat was {}, now {};
    const int wfd = ::open(path_.c_str(), O_WRONLY | O_NOFOLLOW | O_CLOEXEC);
    if (wfd < 0 || ::fstat(fd_, &was) != 0 || ::fstat(wfd, &now) != 0 || was.st_dev != now.st_dev || was.st_ino != now.st_ino) {
        if (wfd >= 0) ::close(wfd);
        error = "Can't write " + path_;
        return false;
    }
    auto pwriteAll = [&](const uint8_t* p, size_t size, uint64_t at) {
        while (size) {
            const ssize_t w = ::pwrite(wfd, p, size, off_t(at));
            if (w <= 0) return false;
            p += w, size -= size_t(w), at += uint64_t(w);
        }
        return true;
    };
    auto syncW = [&] { return ::fsync(wfd) == 0; };
    auto closeW = [&] { ::close(wfd); };
#endif
    const std::vector<uint8_t> head = encodeHeader(h);
    const bool written = pwriteAll(tail.data(), tail.size(), offset) && syncW() &&
                         pwriteAll(head.data(), head.size(), 0) && syncW();
    closeW();
    if (!written) {
        error = "Saving " + path_ + " failed (disk full?)";
        return false;
    }
    dir_ = std::move(dir);
    chunks_ = std::move(chunkDir);
    garbage_ = garbage;
    generation_ = h.generation;
    baseOffset_ = h.baseOffset;
    rescaled_ = false;
    if (!baseBlock.empty()) baseHash_ = fnv1a(baseBlock.data(), m.vertexCount() * 24);
    for (uint32_t t : tiles) {
        if (state_[t] == kDirty) state_[t] = kFull;
        std::vector<uint8_t>().swap(parked_[t]);
    }
    return mapFile(error);
#else
    error = "Focus Detail needs a desktop system (memory-mapped files)";
    return false;
#endif
}

bool FocusDetail::saveAs(const Mesh& m, const std::string& path, std::string& error) {
    if (!m.micro || m.micro->focus.get() != this) {
        error = "Not this detail file's mesh";
        return false;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    return saveAsLocked(m, path, error);
}

bool FocusDetail::saveAsLocked(const Mesh& m, const std::string& path, std::string& error, bool* renameRefused) {
#if defined(SF_FOCUS_POSIX) || defined(_WIN32)
    MicroMesh& mm = *m.micro;
    const uint32_t T = uint32_t(state_.size()), S = samples_, CS = coarseSamples_, V = uint32_t(m.vertexCount());
    const std::string tmp = path + ".part";
    std::FILE* f = openWrite(tmp);
    if (!f) {
        error = "Can't write " + tmp;
        return false;
    }
    Header h;
    h.codec = writeCodec_;
    h.level = uint32_t(level_);
    h.coarseLevel = kCoarseLevel;
    h.tris = T;
    h.verts = V;
    h.chunkTiles = kChunk;
    h.step = step_;
    h.baseOffset = kHeaderBytes;
    h.baseBytes = uint64_t(V) * 24 + uint64_t(T) * 12;
    h.generation = generation_ + 1;
    std::vector<glm::vec3> normals = m.normals;
    if (normals.size() != V) {
        Mesh copy;
        copy.positions = m.positions;
        copy.triangles = m.triangles;
        copy.recomputeAllNormals();
        normals = std::move(copy.normals);
    }
    bool ok = std::fwrite(encodeHeader(h).data(), 1, kHeaderBytes, f) == kHeaderBytes;
    ok = ok && std::fwrite(m.positions.data(), 12, V, f) == V;
    ok = ok && std::fwrite(normals.data(), 12, V, f) == V;
    ok = ok && std::fwrite(tris_.data(), 12, T, f) == T;
    uint64_t offset = kHeaderBytes + h.baseBytes;
    std::vector<Entry> dir = dir_;
    std::vector<ChunkEntry> chunkDir(chunks_.size());
    // Tiles in batches: edited ones compressed in parallel, parked ones as they are, the rest copied as stored (or
    // decoded and compressed again when the codec changes).
    const uint32_t batch = kChunk * 4;
    const bool recode = writeCodec_ != codec_;
    std::vector<std::vector<uint8_t>> blobs(batch);
    for (uint32_t b0 = 0; ok && b0 < T; b0 += batch) {
        const uint32_t b1 = std::min(T, b0 + batch);
        poolFor(b1 - b0, [&](size_t b, size_t e) {
            for (size_t k = b; k < e; ++k) {
                const uint32_t t = b0 + uint32_t(k);
                blobs[k].clear();
                if (state_[t] == kDirty) {
                    const int16_t* g = mm.disp.data() + size_t(t) * S;
                    const TileInfo info = analyse(g, n_, S, coarseN_, step_, coarse_.data() + size_t(t) * CS);
                    dir[t].coarseErr = info.coarseErr;
                    dir[t].range = info.range;
                    dir[t].shift = 0;
                    compressTile(writeCodec_, g, n_, S, blobs[k]);
                } else if (!parked_[t].empty()) {
                    dir[t].shift = 0;
                } else if (recode) { // (the values as stored: their shift stays)
                    thread_local std::vector<int16_t> g;
                    g.resize(S);
                    if (!decompressTile(codec_, map_ + dir_[t].offset, dir_[t].bytes, n_, S, g.data())) {
                        // A damaged tile: its coarse grid, as it shows (never a save that can't happen).
                        upsample(coarse_.data() + size_t(t) * CS, coarseN_, n_, g.data());
                        dir[t].shift = 0;
                    }
                    compressTile(writeCodec_, g.data(), n_, S, blobs[k]);
                }
            }
        }, 16);
        for (uint32_t t = b0; ok && t < b1; ++t) {
            const uint8_t* p;
            size_t bytes;
            if (state_[t] == kDirty || (recode && parked_[t].empty())) p = blobs[t - b0].data(), bytes = blobs[t - b0].size();
            else if (!parked_[t].empty()) p = parked_[t].data(), bytes = parked_[t].size();
            else p = map_ + dir_[t].offset, bytes = dir_[t].bytes;
            dir[t].offset = offset;
            dir[t].bytes = uint32_t(bytes);
            ok = bytes && std::fwrite(p, 1, bytes, f) == bytes;
            offset += bytes;
        }
    }
    std::vector<std::vector<uint8_t>> chunkBlobs(chunks_.size());
    poolFor(chunks_.size(), [&](size_t b, size_t e) {
        for (size_t c = b; c < e; ++c) {
            const uint32_t first = uint32_t(c) * kChunk, count = std::min(kChunk, T - first);
            compressValues(writeCodec_, coarse_.data() + size_t(first) * CS, count, CS, chunkBlobs[c]);
        }
    }, 1);
    for (size_t c = 0; ok && c < chunkBlobs.size(); ++c) {
        chunkDir[c].offset = offset;
        chunkDir[c].bytes = uint32_t(chunkBlobs[c].size());
        ok = std::fwrite(chunkBlobs[c].data(), 1, chunkBlobs[c].size(), f) == chunkBlobs[c].size();
        offset += chunkBlobs[c].size();
    }
    std::vector<uint8_t> dirBytes(size_t(T) * sizeof(Entry) + chunkDir.size() * sizeof(ChunkEntry));
    std::memcpy(dirBytes.data(), dir.data(), size_t(T) * sizeof(Entry));
    std::memcpy(dirBytes.data() + size_t(T) * sizeof(Entry), chunkDir.data(), chunkDir.size() * sizeof(ChunkEntry));
    h.dirOffset = offset;
    h.dirBytes = dirBytes.size();
    h.dirHash = fnv1a(dirBytes.data(), dirBytes.size());
    ok = ok && std::fwrite(dirBytes.data(), 1, dirBytes.size(), f) == dirBytes.size();
    ok = ok && std::fseek(f, 0, SEEK_SET) == 0 && std::fwrite(encodeHeader(h).data(), 1, kHeaderBytes, f) == kHeaderBytes;
    ok = ok && std::fflush(f) == 0 && syncFile(f);
    ok = std::fclose(f) == 0 && ok;
    std::error_code ec;
    if (!ok) {
        std::filesystem::remove(pathFromUtf8(tmp), ec);
        error = "Writing " + path + " failed (disk full?)";
        return false;
    }
#if defined(_WIN32)
    unmap(); // (Windows refuses to rename over a file with a live view: this one when compacting)
#endif
    if (!replaceFile(tmp, path)) {
        std::filesystem::remove(pathFromUtf8(tmp), ec);
        error = "Writing " + path + " failed (open in another program?)";
        // The old file stays as it was; back to it.
        if (!map_ && !mapFile(error)) return false;
        if (renameRefused) *renameRefused = true;
        return false;
    }
    // Continue in the new file (an old one stays as it was saved).
    unmap();
    path_ = path;
    if (!mapFile(error)) return false;
    dir_ = std::move(dir);
    chunks_ = std::move(chunkDir);
    garbage_ = 0;
    generation_ = h.generation;
    baseOffset_ = h.baseOffset;
    baseHash_ = fnv1a(map_ + h.baseOffset, size_t(V) * 24);
    rescaled_ = false;
    codec_ = writeCodec_;
    for (uint32_t t = 0; t < T; ++t) {
        if (state_[t] == kDirty) state_[t] = kFull;
        std::vector<uint8_t>().swap(parked_[t]);
    }
    return true;
#else
    (void)m;
    (void)path;
    (void)renameRefused;
    error = "Focus Detail needs a desktop system (memory-mapped files)";
    return false;
#endif
}

// ---------------------------------------------------------------------------
// The synthetic asset
// ---------------------------------------------------------------------------

namespace {

float hash3(int x, int y, int z, uint32_t seed) {
    uint32_t h = uint32_t(x) * 0x8da6b343u ^ uint32_t(y) * 0xd8163841u ^ uint32_t(z) * 0xcb1ab31fu ^ seed * 0x9E3779B9u;
    h ^= h >> 13;
    h *= 0x85EBCA6Bu;
    h ^= h >> 16;
    return float(h & 0xFFFFFF) / float(0xFFFFFF) * 2.0f - 1.0f;
}

float noise3(const glm::vec3& p, uint32_t seed) {
    const glm::vec3 f = glm::floor(p), t = p - f, u = t * t * (3.0f - 2.0f * t);
    const int x = int(f.x), y = int(f.y), z = int(f.z);
    auto h = [&](int dx, int dy, int dz) { return hash3(x + dx, y + dy, z + dz, seed); };
    const float a = glm::mix(glm::mix(h(0, 0, 0), h(1, 0, 0), u.x), glm::mix(h(0, 1, 0), h(1, 1, 0), u.x), u.y);
    const float b = glm::mix(glm::mix(h(0, 0, 1), h(1, 0, 1), u.x), glm::mix(h(0, 1, 1), h(1, 1, 1), u.x), u.y);
    return glm::mix(a, b, u.z);
}

} // namespace

bool focusWriteSyntheticHead(const std::string& path, size_t baseTriangles, int level, std::string& error) {
    Mesh base = makeBenchHead(baseTriangles);
    if (base.normals.size() != base.vertexCount()) base.recomputeAllNormals();
    double edge = 0.0;
    for (const glm::uvec3& t : base.triangles)
        edge += double(glm::distance(base.positions[t.x], base.positions[t.y]));
    const float avgEdge = float(edge / double(std::max<size_t>(base.triangleCount(), 1)));
    const float step = std::max(avgEdge / 4096.0f, 1e-12f);
    // Skin: ridged wrinkles a few base edges long, pores a few dozen micro edges apart (only the full level has them).
    const float wrinkleF = 0.8f / avgEdge, poreF = 12.0f / avgEdge, wrinkleA = 0.05f * avgEdge, poreA = 0.012f * avgEdge;
    const uint32_t n = 1u << level;
    return FocusDetail::write(path, base, level, step, [&](const MicroTriangle& T, uint32_t, int16_t* out) {
        uint32_t idx = 0;
        for (uint32_t j = 0; j <= n; ++j)
            for (uint32_t i = 0; i + j <= n; ++i, ++idx) {
                glm::vec3 s, nn;
                T.eval(i, j, s, nn);
                const float w = 1.0f - 2.0f * std::abs(noise3(s * wrinkleF, 7) * 0.7f + noise3(s * wrinkleF * 2.1f, 8) * 0.3f);
                const float pore = noise3(s * poreF, 9);
                const float d = wrinkleA * w - poreA * std::max(0.0f, pore) * std::max(0.0f, pore) * 2.0f;
                out[idx] = int16_t(std::clamp(std::lround(d / step), -32767L, 32767L));
            }
    }, error);
}

bool microWantsFocus(size_t microTriangles, int level) {
#if defined(SF_FOCUS_POSIX) || defined(_WIN32)
    if (level <= FocusDetail::kCoarseLevel) return false;
    if (const char* e = std::getenv("SF_FOCUS_DETAIL"); e && *e) return e[0] == '1';
    return microTriangles > kFocusTriangles;
#else
    (void)microTriangles;
    (void)level;
    return false;
#endif
}

std::string focusUnsavedPath() {
    namespace fs = std::filesystem;
    const fs::path dir = pathFromUtf8(MicroStore::swapFolder());
    std::error_code ec;
    fs::create_directories(dir, ec);
    focusRemoveStaleUnsaved();
    static std::atomic<uint32_t> serial{0};
    const auto now = std::chrono::system_clock::now().time_since_epoch();
    char name[96];
    std::snprintf(name, sizeof name, "unsaved-%lld-%u.sfdetail",
                  (long long)std::chrono::duration_cast<std::chrono::milliseconds>(now).count(), unsigned(serial++));
    return pathToUtf8(dir / name);
}

void focusRemoveStaleUnsaved() {
    namespace fs = std::filesystem;
    std::error_code ec;
    const auto old = fs::file_time_type::clock::now() - std::chrono::hours(24 * 7);
    // (Native names: any name in the folder compares, none converted. A file another SculptForge still streams is
    // refused on Windows (mapped); it goes on a later run.)
    const fs::path::string_type prefix = fs::path("unsaved-").native();
    for (fs::directory_iterator it(pathFromUtf8(MicroStore::swapFolder()), ec), end; !ec && it != end; it.increment(ec)) {
        if (it->path().filename().native().rfind(prefix, 0) != 0) continue;
        std::error_code e2;
        if (const auto t = it->last_write_time(e2); !e2 && t < old) fs::remove(it->path(), e2);
    }
}

std::string focusStandard1bPath(std::string& error, const std::function<void(const std::string&)>& log) {
    namespace fs = std::filesystem;
    const fs::path dir = pathFromUtf8(MicroStore::swapFolder());
    std::error_code ec;
    fs::create_directories(dir, ec);
    const fs::path path = dir / "standard-1b-v1.sfdetail";
#if defined(_WIN32)
    if (std::FILE* f = _wfopen(path.c_str(), L"rb")) {
#else
    if (std::FILE* f = std::fopen(path.c_str(), "rb")) {
#endif // (the header is written last: a valid one = a whole file)
        uint8_t head[kHeaderBytes];
        Header h;
        std::string why;
        const bool ok = std::fread(head, 1, kHeaderBytes, f) == kHeaderBytes && decodeHeader(head, kHeaderBytes, h, why) &&
                        h.dirOffset > 0;
        std::fclose(f);
        if (ok) return pathToUtf8(path);
    }
    if (log) log("Writing the standard-1b asset (once): " + pathToUtf8(path));
    const std::string tmp = pathToUtf8(path) + ".tmp";
    if (!focusWriteSyntheticHead(tmp, 61035, 7, error) || !replaceFile(tmp, pathToUtf8(path))) {
        if (error.empty()) error = "Can't write " + pathToUtf8(path);
        return {};
    }
    return pathToUtf8(path);
}

} // namespace sf
