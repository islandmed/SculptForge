// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "render/GrabWeights.h"

#include "core/AtomicRef.h"
#include "core/ThreadPool.h"

#include <SDL3/SDL_log.h>

#include <algorithm>
#include <cstdlib>

namespace sf {

namespace {
constexpr size_t kRow = 4096;
constexpr GLenum kRG32UI = 0x823C, kRGInteger = 0x8228;
bool refuse() { // (tests: SF_MOVE_REFUSE=1, a card without room)
    const char* v = std::getenv("SF_MOVE_REFUSE");
    return v && *v == '1';
}
} // namespace

bool GrabWeights::set(const GrabField& field, const UploadOrder& order) { return send(field, order, false); }

bool GrabWeights::send(const GrabField& field, const UploadOrder& order, bool rest) {
    on_ = formula_ = elastic_ = false;
    const size_t entries = field.words.size() / 2, rows = (entries + kRow - 1) / kRow;
    GLint maxSize = 0;
    gl::GetIntegerv(GL_MAX_TEXTURE_SIZE, &maxSize);
    if (entries == 0 || rows > size_t(std::max(maxSize, 0)) || maxSize < GLint(kRow)) return false;
    const auto clusters = order.clusters();
    const auto slots = order.fromGpu();
    slots_ = order.size();
    touched_.assign(clusters.size(), 0);
    poolFor(field.verts.size(), [&](size_t b, size_t e) {
        std::vector<uint32_t> copies;
        uint32_t last = UploadOrder::kNone;
        const auto mark = [&](uint32_t slot) {
            if (last != UploadOrder::kNone && slot >= clusters[last].firstVertex && slot < clusters[last].firstVertex + clusters[last].vertexCount) return;
            last = order.clusterOfSlot(slot);
            AtomicRef<uint8_t>(touched_[last]).store(1, std::memory_order_relaxed);
        };
        for (size_t i = b; i < e; ++i) {
            const uint32_t v = field.verts[i], slot = order.toGpu(v);
            if (slot == UploadOrder::kNone) continue;
            mark(slot);
            if (!order.shared(v)) continue;
            copies.clear();
            order.slotsOf(v, copies);
            for (uint32_t s : copies) mark(s);
        }
    });
    if (capacity_ != slots_ || coded_.size() != (slots_ + kBlock - 1) / kBlock) coded_.assign((slots_ + kBlock - 1) / kBlock, 1); // (a new buffer holds anything)
    // The touched clusters' slots, side by side ones as one run (a cluster's range is padded to whole blocks).
    struct Run {
        size_t begin, end, at;
    };
    std::vector<Run> runs;
    size_t total = 0;
    std::vector<uint8_t> now(coded_.size(), 0);
    for (size_t c = 0; c < clusters.size(); ++c) {
        const size_t b = clusters[c].firstVertex, e = c + 1 < clusters.size() ? size_t(clusters[c + 1].firstVertex) : slots_;
        if (touched_[c])
            for (size_t k = b / kBlock; k * kBlock < e; ++k) now[k] = 1;
        bool old = false;
        if (rest && !touched_[c])
            for (size_t k = b / kBlock; k * kBlock < e && !old; ++k) old = coded_[k] != 0;
        if (!touched_[c] && !old) continue;
        if (!runs.empty() && runs.back().end == b) runs.back().end = e;
        else runs.push_back({b, e, total});
        total += e - b;
    }
    staging_.resize(total);
    for (const Run& r : runs)
        poolFor(r.end - r.begin, [&](size_t b, size_t e) {
            for (size_t i = b; i < e; ++i) {
                const uint32_t v = slots[r.begin + i];
                staging_[r.at + i] = v < field.code.size() ? field.code[v] : 0u;
            }
        }, 16384);
    for (int i = 0; i < 16 && gl::GetError() != GL_NO_ERROR; ++i) {} // (what somebody else left; bounded: a lost context says it for ever)
    if (!codes_) gl::GenBuffers(1, &codes_);
    if (capacity_ != slots_) {
        gl::BindBuffer(GL_ARRAY_BUFFER, codes_);
        gl::BufferData(GL_ARRAY_BUFFER, GLsizeiptr(slots_ * sizeof(uint32_t)), nullptr, GL_DYNAMIC_DRAW);
        gl::BindBuffer(GL_ARRAY_BUFFER, 0);
        capacity_ = slots_;
    }
    if (total) {
        upload_.stage(staging_.data(), total * sizeof(uint32_t));
        for (const Run& r : runs) upload_.copy(codes_, r.at * sizeof(uint32_t), r.begin * sizeof(uint32_t), (r.end - r.begin) * sizeof(uint32_t));
        BufferUpload::done();
    }
    if (!words_) gl::GenTextures(1, &words_);
    gl::BindTexture(GL_TEXTURE_2D, words_);
    gl::PixelStorei(GL_UNPACK_ALIGNMENT, 4);
    gl::TexImage2D(GL_TEXTURE_2D, 0, GLint(kRG32UI), GLsizei(kRow), GLsizei(rows), 0, kRGInteger, GL_UNSIGNED_INT, nullptr);
    const size_t whole = entries / kRow;
    if (whole) gl::TexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, GLsizei(kRow), GLsizei(whole), kRGInteger, GL_UNSIGNED_INT, field.words.data());
    if (entries % kRow)
        gl::TexSubImage2D(GL_TEXTURE_2D, 0, 0, GLint(whole), GLsizei(entries % kRow), 1, kRGInteger, GL_UNSIGNED_INT, field.words.data() + whole * kRow * 2);
    for (GLenum f : {GL_TEXTURE_MIN_FILTER, GL_TEXTURE_MAG_FILTER}) gl::TexParameteri(GL_TEXTURE_2D, f, GLint(GL_NEAREST));
    for (GLenum w : {GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T}) gl::TexParameteri(GL_TEXTURE_2D, w, GLint(GL_CLAMP_TO_EDGE));
    gl::BindTexture(GL_TEXTURE_2D, 0);
    if (const GLenum e = gl::GetError(); e != GL_NO_ERROR || refuse()) { // (no room: up to 130 MB on 28 million triangles; the mesh moves with the pen instead)
        SDL_Log("move: the graphics card refused the weights (0x%x), %zu MB", unsigned(e), (slots_ * sizeof(uint32_t) + rows * kRow * 8) >> 20);
        release();
        return false;
    }
    for (size_t k = 0; k < now.size(); ++k) coded_[k] = rest ? now[k] : uint8_t(coded_[k] | now[k]);
    on_ = true;
    return true;
}

void GrabWeights::setFormula(const GrabField& field, const UploadOrder& order, std::span<const ClusterBounds> bounds) {
    slots_ = order.size();
    touched_.assign(order.clusters().size(), 0);
    for (size_t c = 0; c < touched_.size() && c < bounds.size(); ++c)
        for (const glm::vec3& at : field.centers)
            if (bounds[c].radius >= 0.0f && glm::distance(bounds[c].center, at) < bounds[c].radius + field.radius) touched_[c] = 1;
    on_ = formula_ = true;
    elastic_ = false;
}

bool GrabWeights::setElastic(const UploadOrder& order, const GrabField* shares) {
    if (shares && !send(*shares, order, true)) return false;
    slots_ = order.size();
    touched_.assign(order.clusters().size(), 0); // (reachElastic says which it moves)
    on_ = elastic_ = true;
    formula_ = !shares;
    return true;
}

void GrabWeights::reachElastic(std::span<const ClusterBounds> bounds, std::span<const glm::vec3> centers, float cut) {
    if (centers.empty()) return;
    poolFor(std::min(touched_.size(), bounds.size()), [&](size_t b, size_t e) {
        for (size_t c = b; c < e; ++c)
            for (size_t i = 0; i < centers.size() && !touched_[c]; ++i)
                if (bounds[c].radius >= 0.0f && glm::distance(bounds[c].center, centers[i]) < bounds[c].radius + cut) touched_[c] = 1;
    }, 4096);
}

void GrabWeights::bind() const {
    if (formula_) return;
    gl::BindBuffer(GL_ARRAY_BUFFER, codes_);
    gl::EnableVertexAttribArray(kAttribute);
    gl::VertexAttribIPointer(kAttribute, 1, GL_UNSIGNED_INT, sizeof(uint32_t), nullptr);
    gl::BindBuffer(GL_ARRAY_BUFFER, 0);
    gl::ActiveTexture(GL_TEXTURE0 + kUnit);
    gl::BindTexture(GL_TEXTURE_2D, words_);
    gl::ActiveTexture(GL_TEXTURE0);
}

void GrabWeights::unbind() const {
    if (formula_) return;
    gl::DisableVertexAttribArray(kAttribute);
    gl::ActiveTexture(GL_TEXTURE0 + kUnit);
    gl::BindTexture(GL_TEXTURE_2D, 0);
    gl::ActiveTexture(GL_TEXTURE0);
}

void GrabWeights::release() {
    if (codes_) gl::DeleteBuffers(1, &codes_), codes_ = 0;
    if (words_) gl::DeleteTextures(1, &words_), words_ = 0;
    upload_.release();
    capacity_ = slots_ = 0;
    coded_.clear();
    on_ = false;
}

} // namespace sf
