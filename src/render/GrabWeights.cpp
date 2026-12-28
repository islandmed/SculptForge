// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "render/GrabWeights.h"

#include "core/AtomicRef.h"
#include "core/ThreadPool.h"

#include <SDL3/SDL_log.h>

#include <algorithm>
#include <chrono>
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

bool GrabWeights::set(const GrabField& field, const UploadOrder& order) {
    return begin(field, order) && more(field, order, 1e9) == Sent::Done;
}

bool GrabWeights::begin(const GrabField& field, const UploadOrder& order, bool rest) {
    on_ = formula_ = elastic_ = false;
    const size_t entries = field.words.size() / 2, rows = (entries + kRow - 1) / kRow;
    GLint maxSize = 0;
    gl::GetIntegerv(GL_MAX_TEXTURE_SIZE, &maxSize);
    if (entries == 0 || rows > size_t(std::max(maxSize, 0)) || maxSize < GLint(kRow)) return false;
    const auto clusters = order.clusters();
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
    // The touched clusters' slots, side by side ones as one run (a cluster's range is padded to whole blocks).
    if (capacity_ != slots_ || coded_.size() != (slots_ + kBlock - 1) / kBlock) coded_.assign((slots_ + kBlock - 1) / kBlock, 1); // (a new buffer holds anything)
    runs_.clear();
    std::vector<uint8_t> now(coded_.size(), 0);
    for (size_t c = 0; c < clusters.size(); ++c) {
        const size_t b = clusters[c].firstVertex, e = c + 1 < clusters.size() ? size_t(clusters[c + 1].firstVertex) : slots_;
        bool goes = touched_[c] != 0;
        for (size_t k = b / kBlock; k * kBlock < e; ++k)
            if (touched_[c]) now[k] = 1;
            else if (rest && coded_[k]) goes = true;
        if (!goes) continue;
        if (!runs_.empty() && runs_.back().end == b) runs_.back().end = e;
        else runs_.push_back({b, e});
    }
    for (size_t k = 0; k < now.size(); ++k) coded_[k] |= now[k];
    rest_ = rest;
    willBe_ = std::move(now);
    for (int i = 0; i < 16 && gl::GetError() != GL_NO_ERROR; ++i) {} // (what somebody else left; bounded: a lost context says it for ever)
    if (!codes_) gl::GenBuffers(1, &codes_);
    if (capacity_ != slots_) {
        gl::BindBuffer(GL_ARRAY_BUFFER, codes_);
        gl::BufferData(GL_ARRAY_BUFFER, GLsizeiptr(slots_ * sizeof(uint32_t)), nullptr, GL_DYNAMIC_DRAW);
        gl::BindBuffer(GL_ARRAY_BUFFER, 0);
        capacity_ = slots_;
    }
    if (!words_) gl::GenTextures(1, &words_);
    gl::BindTexture(GL_TEXTURE_2D, words_);
    gl::TexImage2D(GL_TEXTURE_2D, 0, GLint(kRG32UI), GLsizei(kRow), GLsizei(rows), 0, kRGInteger, GL_UNSIGNED_INT, nullptr);
    for (GLenum f : {GL_TEXTURE_MIN_FILTER, GL_TEXTURE_MAG_FILTER}) gl::TexParameteri(GL_TEXTURE_2D, f, GLint(GL_NEAREST));
    for (GLenum w : {GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T}) gl::TexParameteri(GL_TEXTURE_2D, w, GLint(GL_CLAMP_TO_EDGE));
    gl::BindTexture(GL_TEXTURE_2D, 0);
    run_ = row_ = 0;
    slot_ = runs_.empty() ? 0 : runs_[0].begin;
    return true;
}

GrabWeights::Sent GrabWeights::more(const GrabField& field, const UploadOrder& order, double ms) {
    constexpr size_t kSlots = 262144, kRows = 64; // (a megabyte of codes, two of entries)
    const auto from = std::chrono::steady_clock::now();
    const auto late = [&] { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count() >= ms; };
    if (!codes_ || !words_ || slots_ != order.size() || touched_.size() != order.clusters().size()) return Sent::Refused; // (laid out anew since begin)
    const auto slots = order.fromGpu();
    while (run_ < runs_.size()) {
        // As many runs as fill one piece, or a piece of a long one.
        size_t total = 0;
        struct Part {
            size_t at, slot, count;
        };
        std::vector<Part> parts;
        while (run_ < runs_.size() && total < kSlots) {
            const size_t n = std::min(runs_[run_].end - slot_, kSlots - total);
            parts.push_back({total, slot_, n});
            total += n, slot_ += n;
            if (slot_ == runs_[run_].end && ++run_ < runs_.size()) slot_ = runs_[run_].begin;
        }
        staging_.resize(total);
        for (const Part& p : parts)
            poolFor(p.count, [&](size_t b, size_t e) {
                for (size_t i = b; i < e; ++i) {
                    const uint32_t v = slots[p.slot + i];
                    staging_[p.at + i] = v < field.code.size() ? field.code[v] : 0u;
                }
            }, 16384);
        upload_.stage(staging_.data(), total * sizeof(uint32_t));
        for (const Part& p : parts) upload_.copy(codes_, p.at * sizeof(uint32_t), p.slot * sizeof(uint32_t), p.count * sizeof(uint32_t));
        BufferUpload::done();
        if (late()) return Sent::More;
    }
    const size_t entries = field.words.size() / 2, rows = (entries + kRow - 1) / kRow, whole = entries / kRow;
    while (row_ < rows) {
        gl::BindTexture(GL_TEXTURE_2D, words_);
        gl::PixelStorei(GL_UNPACK_ALIGNMENT, 4);
        const size_t n = row_ < whole ? std::min(whole - row_, kRows) : 1;
        gl::TexSubImage2D(GL_TEXTURE_2D, 0, 0, GLint(row_), GLsizei(row_ < whole ? kRow : entries % kRow), GLsizei(n), kRGInteger, GL_UNSIGNED_INT, field.words.data() + row_ * kRow * 2);
        gl::BindTexture(GL_TEXTURE_2D, 0);
        row_ += n;
        if (row_ < rows && late()) return Sent::More;
    }
    if (const GLenum e = gl::GetError(); e != GL_NO_ERROR || refuse()) { // (no room: up to 130 MB on 28 million triangles; the mesh moves with the pen instead)
        SDL_Log("move: the graphics card refused the weights (0x%x), %zu MB", unsigned(e), (slots_ * sizeof(uint32_t) + rows * kRow * 8) >> 20);
        release();
        return Sent::Refused;
    }
    if (rest_) coded_ = std::move(willBe_); // (all of it is up; until then the old marks stand beside the new)
    on_ = true;
    return Sent::Done;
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

void GrabWeights::setElastic(const UploadOrder& order, bool shares) {
    slots_ = order.size();
    touched_.assign(order.clusters().size(), 0); // (reachElastic says which it moves)
    on_ = elastic_ = true;
    formula_ = !shares;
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
