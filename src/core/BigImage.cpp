// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/BigImage.h"
#include "core/BigImageFormats.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>

#include "core/Utf8Path.h"

namespace sf {

namespace {

// ---------------------------------------------------------------------------------------------------------
// Inflate (RFC 1951), pull-style: read(n) produces the next n bytes, holding a 32 KiB window and the input
// buffer, so a 1 GiB image never exists in memory at once.
// ---------------------------------------------------------------------------------------------------------

constexpr uint16_t kLenBase[29] = {3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23, 27,
                                   31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
constexpr uint8_t kLenExtra[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
constexpr uint16_t kDistBase[30] = {1,   2,   3,   4,   5,   7,    9,    13,   17,   25,   33,   49,   65,    97,    129,
                                    193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
constexpr uint8_t kDistExtra[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};

uint32_t reverseBits(uint32_t v, int n) {
    uint32_t r = 0;
    for (int i = 0; i < n; ++i, v >>= 1) r = (r << 1) | (v & 1);
    return r;
}

// A canonical Huffman code as a lookup table over the next `maxBits` stream bits (LSB first):
// entry = symbol << 4 | length, length 0 = not a code.
struct HuffTable {
    std::vector<uint16_t> table;
    int maxBits = 0;
    bool build(const uint8_t* lengths, int count) {
        int counts[16] = {};
        maxBits = 0;
        for (int i = 0; i < count; ++i) {
            if (lengths[i] > 15) return false;
            ++counts[lengths[i]];
            maxBits = std::max<int>(maxBits, lengths[i]);
        }
        counts[0] = 0;
        int left = 1;
        for (int l = 1; l <= 15; ++l) {
            left = (left << 1) - counts[l];
            if (left < 0) return false; // over-subscribed
        }
        if (maxBits == 0) maxBits = 1;
        int next[16] = {};
        for (int l = 1; l <= 15; ++l) next[l] = (next[l - 1] + counts[l - 1]) << 1;
        table.assign(size_t(1) << maxBits, 0);
        for (int s = 0; s < count; ++s) {
            const int len = lengths[s];
            if (!len) continue;
            const uint32_t code = uint32_t(next[len]++);
            const uint32_t rev = reverseBits(code, len);
            for (size_t i = rev; i < table.size(); i += size_t(1) << len) table[i] = uint16_t(s << 4 | len);
        }
        return true;
    }
};

class Inflater {
public:
    using Source = std::function<size_t(uint8_t*, size_t)>;
    explicit Inflater(Source src) : src_(std::move(src)), in_(1 << 16) {}

    // Produces up to n bytes; fewer at the end of the stream or on an error (failed()).
    size_t read(uint8_t* dst, size_t n) {
        size_t made = 0;
        while (made < n && !failed_) {
            if (matchLen_ > 0) {
                const size_t k = std::min<size_t>(matchLen_, n - made);
                for (size_t i = 0; i < k; ++i) {
                    const uint8_t b = ring_[(wpos_ - matchDist_) & kMask];
                    ring_[wpos_++ & kMask] = b;
                    dst[made++] = b;
                }
                matchLen_ -= int(k);
                continue;
            }
            if (state_ == State::Header) {
                if (last_) {
                    state_ = State::Done;
                    continue;
                }
                if (!readBlockHeader()) break;
                continue;
            }
            if (state_ == State::Done) break;
            if (state_ == State::Stored) {
                if (storedLeft_ == 0) {
                    state_ = State::Header;
                    continue;
                }
                if (!need(8)) return fail("The compressed data ends early"), made;
                const uint8_t b = uint8_t(bits_ & 0xFF);
                bits_ >>= 8;
                nbits_ -= 8;
                ring_[wpos_++ & kMask] = b;
                dst[made++] = b;
                --storedLeft_;
                continue;
            }
            // Huffman block
            if (!fill()) {
                if (nbits_ == 0) return fail("The compressed data ends early"), made;
            }
            const uint16_t e = lit_.table[bits_ & ((uint64_t(1) << lit_.maxBits) - 1)];
            const int len = e & 15;
            if (len == 0 || len > nbits_) return fail("Damaged compressed data"), made;
            bits_ >>= len;
            nbits_ -= len;
            const int sym = e >> 4;
            if (sym < 256) {
                const uint8_t b = uint8_t(sym);
                ring_[wpos_++ & kMask] = b;
                dst[made++] = b;
            } else if (sym == 256) {
                state_ = State::Header;
            } else {
                const int li = sym - 257;
                if (li >= 29) return fail("Damaged compressed data"), made;
                int length = kLenBase[li];
                if (kLenExtra[li]) {
                    if (!need(kLenExtra[li])) return fail("The compressed data ends early"), made;
                    length += int(take(kLenExtra[li]));
                }
                if (!fill() && nbits_ == 0) return fail("The compressed data ends early"), made;
                const uint16_t de = dist_.table[bits_ & ((uint64_t(1) << dist_.maxBits) - 1)];
                const int dl = de & 15;
                if (dl == 0 || dl > nbits_) return fail("Damaged compressed data"), made;
                bits_ >>= dl;
                nbits_ -= dl;
                const int di = de >> 4;
                if (di >= 30) return fail("Damaged compressed data"), made;
                uint32_t dist = kDistBase[di];
                if (kDistExtra[di]) {
                    if (!need(kDistExtra[di])) return fail("The compressed data ends early"), made;
                    dist += take(kDistExtra[di]);
                }
                if (dist > wpos_ || dist > kWindow) return fail("Damaged compressed data"), made;
                matchLen_ = length;
                matchDist_ = dist;
            }
        }
        return made;
    }
    bool failed() const { return failed_; }
    const std::string& error() const { return error_; }

private:
    enum class State { Header, Stored, Huff, Done };
    static constexpr uint32_t kWindow = 32768, kMask = kWindow - 1;

    void fail(const char* why) {
        if (!failed_) error_ = why;
        failed_ = true;
    }
    bool fill() {
        while (nbits_ <= 56) {
            if (inPos_ == inEnd_) {
                inPos_ = 0;
                inEnd_ = inEof_ ? 0 : src_(in_.data(), in_.size());
                if (inEnd_ == 0) {
                    inEof_ = true;
                    return nbits_ > 0;
                }
            }
            bits_ |= uint64_t(in_[inPos_++]) << nbits_;
            nbits_ += 8;
        }
        return true;
    }
    bool need(int k) { return nbits_ >= k || (fill(), nbits_ >= k); }
    uint32_t take(int k) {
        const uint32_t v = uint32_t(bits_ & ((uint64_t(1) << k) - 1));
        bits_ >>= k;
        nbits_ -= k;
        return v;
    }

    bool readBlockHeader() {
        if (!need(3)) return fail("The compressed data ends early"), false;
        last_ = take(1) != 0;
        const uint32_t type = take(2);
        if (type == 0) {
            const int drop = nbits_ & 7;
            bits_ >>= drop;
            nbits_ -= drop;
            if (!need(32)) return fail("The compressed data ends early"), false;
            const uint32_t len = take(16), nlen = take(16);
            if ((len ^ 0xFFFF) != nlen) return fail("Damaged compressed data"), false;
            storedLeft_ = len;
            state_ = State::Stored;
            return true;
        }
        if (type == 1) {
            uint8_t l[288];
            for (int i = 0; i < 144; ++i) l[i] = 8;
            for (int i = 144; i < 256; ++i) l[i] = 9;
            for (int i = 256; i < 280; ++i) l[i] = 7;
            for (int i = 280; i < 288; ++i) l[i] = 8;
            uint8_t d[30];
            std::fill(d, d + 30, uint8_t(5));
            lit_.build(l, 288);
            dist_.build(d, 30);
            state_ = State::Huff;
            return true;
        }
        if (type != 2) return fail("Damaged compressed data"), false;
        if (!need(14)) return fail("The compressed data ends early"), false;
        const int hlit = int(take(5)) + 257, hdist = int(take(5)) + 1, hclen = int(take(4)) + 4;
        if (hlit > 286 || hdist > 30) return fail("Damaged compressed data"), false;
        static const uint8_t order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
        uint8_t cl[19] = {};
        for (int i = 0; i < hclen; ++i) {
            if (!need(3)) return fail("The compressed data ends early"), false;
            cl[order[i]] = uint8_t(take(3));
        }
        HuffTable clt;
        if (!clt.build(cl, 19)) return fail("Damaged compressed data"), false;
        uint8_t lens[320] = {};
        int n = 0;
        while (n < hlit + hdist) {
            if (!fill() && nbits_ == 0) return fail("The compressed data ends early"), false;
            const uint16_t e = clt.table[bits_ & ((uint64_t(1) << clt.maxBits) - 1)];
            const int len = e & 15;
            if (len == 0 || len > nbits_) return fail("Damaged compressed data"), false;
            bits_ >>= len;
            nbits_ -= len;
            const int sym = e >> 4;
            if (sym < 16) {
                lens[n++] = uint8_t(sym);
                continue;
            }
            int rep, val = 0;
            if (sym == 16) {
                if (n == 0 || !need(2)) return fail("Damaged compressed data"), false;
                val = lens[n - 1];
                rep = 3 + int(take(2));
            } else if (sym == 17) {
                if (!need(3)) return fail("The compressed data ends early"), false;
                rep = 3 + int(take(3));
            } else {
                if (!need(7)) return fail("The compressed data ends early"), false;
                rep = 11 + int(take(7));
            }
            if (n + rep > hlit + hdist) return fail("Damaged compressed data"), false;
            while (rep--) lens[n++] = uint8_t(val);
        }
        if (lens[256] == 0) return fail("Damaged compressed data"), false;
        if (!lit_.build(lens, hlit) || !dist_.build(lens + hlit, hdist)) return fail("Damaged compressed data"), false;
        state_ = State::Huff;
        return true;
    }

    Source src_;
    std::vector<uint8_t> in_;
    size_t inPos_ = 0, inEnd_ = 0;
    bool inEof_ = false;
    uint64_t bits_ = 0;
    int nbits_ = 0;
    State state_ = State::Header;
    bool last_ = false, failed_ = false;
    std::string error_;
    HuffTable lit_, dist_;
    uint32_t storedLeft_ = 0;
    int matchLen_ = 0;
    uint32_t matchDist_ = 0;
    uint64_t wpos_ = 0;
    std::array<uint8_t, kWindow> ring_{};
};

// ---------------------------------------------------------------------------------------------------------
// PNG reader
// ---------------------------------------------------------------------------------------------------------

using ByteSource = std::function<size_t(uint8_t*, size_t)>;

uint32_t be32(const uint8_t* p) { return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3]; }

bool readExact(const ByteSource& src, uint8_t* dst, size_t n) {
    size_t got = 0;
    while (got < n) {
        const size_t k = src(dst + got, n - got);
        if (k == 0) return false;
        got += k;
    }
    return true;
}

bool skipBytes(const ByteSource& src, uint64_t n) {
    uint8_t buf[4096];
    while (n) {
        const size_t k = src(buf, size_t(std::min<uint64_t>(n, sizeof buf)));
        if (k == 0) return false;
        n -= k;
    }
    return true;
}

class PngReader final : public BigImageReader {
public:
    static std::unique_ptr<BigImageReader> open(ByteSource src, std::string& error, const BigImageLimits& lim) {
        auto r = std::unique_ptr<PngReader>(new PngReader(std::move(src)));
        if (!r->parseHeader(error, lim)) return nullptr;
        return r;
    }

protected:
    bool decodeRow(uint8_t* raw, std::string& error) override {
        uint8_t* cur = cur_.data();
        if (inflater_->read(cur, cur_.size()) != cur_.size()) {
            error = inflater_->failed() ? "Damaged PNG: " + inflater_->error() : "Damaged PNG: the image data ends early";
            return false;
        }
        const int filter = cur[0];
        uint8_t* x = cur + 1;
        const uint8_t* up = prev_.data();
        const size_t n = stride_;
        const size_t bpp = bytesPerPixel_;
        switch (filter) {
        case 0: break;
        case 1:
            for (size_t i = bpp; i < n; ++i) x[i] = uint8_t(x[i] + x[i - bpp]);
            break;
        case 2:
            for (size_t i = 0; i < n; ++i) x[i] = uint8_t(x[i] + up[i]);
            break;
        case 3:
            for (size_t i = 0; i < n; ++i) {
                const int left = i >= bpp ? x[i - bpp] : 0;
                x[i] = uint8_t(x[i] + ((left + up[i]) >> 1));
            }
            break;
        case 4:
            for (size_t i = 0; i < n; ++i) {
                const int a = i >= bpp ? x[i - bpp] : 0, b = up[i], c = i >= bpp ? up[i - bpp] : 0;
                const int p = a + b - c, pa = std::abs(p - a), pb = std::abs(p - b), pc = std::abs(p - c);
                x[i] = uint8_t(x[i] + (pa <= pb && pa <= pc ? a : pb <= pc ? b : c));
            }
            break;
        default: error = "Damaged PNG: unknown row filter"; return false;
        }
        std::memcpy(prev_.data(), x, n);
        unpack(x, raw);
        return true;
    }

private:
    explicit PngReader(ByteSource src) : src_(std::move(src)) {}

    bool parseHeader(std::string& error, const BigImageLimits& lim) {
        static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
        uint8_t head[8];
        if (!readExact(src_, head, 8) || std::memcmp(head, sig, 8) != 0) {
            error = "Not a PNG file";
            return false;
        }
        bool haveHeader = false;
        for (;;) {
            uint8_t ch[8];
            if (!readExact(src_, ch, 8)) {
                error = "Damaged PNG: no image data";
                return false;
            }
            const uint32_t len = be32(ch);
            const std::string type(reinterpret_cast<char*>(ch + 4), 4);
            if (len > 0x7FFFFFFFu) {
                error = "Damaged PNG: chunk too long";
                return false;
            }
            if (type == "IHDR") {
                uint8_t h[13];
                if (len != 13 || !readExact(src_, h, 13) || !skipBytes(src_, 4)) {
                    error = "Damaged PNG: bad header";
                    return false;
                }
                const uint32_t w = be32(h), hh = be32(h + 4);
                depth_ = h[8];
                colourType_ = h[9];
                if (w == 0 || hh == 0 || w > uint32_t(lim.maxSide) || hh > uint32_t(lim.maxSide) ||
                    uint64_t(w) * hh > lim.maxPixels) {
                    error = "The image is too large (" + std::to_string(w) + " x " + std::to_string(hh) + " pixels)";
                    return false;
                }
                if (h[10] != 0 || h[11] != 0 || h[12] > 1) {
                    error = "Damaged PNG: unknown method";
                    return false;
                }
                if (h[12] == 1) {
                    error = "Interlaced PNGs of this size are not supported: save it without interlacing";
                    return false;
                }
                int srcChannels = 0;
                switch (colourType_) {
                case 0: srcChannels = 1; break;
                case 2: srcChannels = 3; break;
                case 3: srcChannels = 1; break;
                case 4: srcChannels = 2; break;
                case 6: srcChannels = 4; break;
                default: error = "Damaged PNG: unknown colour type"; return false;
                }
                const bool depthOk = colourType_ == 0 || colourType_ == 3 ? (depth_ == 1 || depth_ == 2 || depth_ == 4 || depth_ == 8 || (depth_ == 16 && colourType_ == 0))
                                                                       : (depth_ == 8 || depth_ == 16);
                if (!depthOk) {
                    error = "Damaged PNG: unsupported bit depth";
                    return false;
                }
                srcChannels_ = srcChannels;
                width_ = int(w);
                height_ = int(hh);
                bits_ = depth_ == 16 ? 16 : 8;
                channels_ = colourType_ == 3 ? 3 : srcChannels;
                const uint64_t bitsPerPixel = uint64_t(srcChannels) * depth_;
                bytesPerPixel_ = size_t(std::max<uint64_t>(1, bitsPerPixel / 8));
                stride_ = size_t((uint64_t(w) * bitsPerPixel + 7) / 8);
                haveHeader = true;
                continue;
            }
            if (!haveHeader) {
                error = "Damaged PNG: no header";
                return false;
            }
            if (type == "PLTE") {
                if (len % 3 != 0 || len > 768 || len == 0) {
                    error = "Damaged PNG: bad palette";
                    return false;
                }
                palette_.assign(len, 0);
                if (!readExact(src_, palette_.data(), len) || !skipBytes(src_, 4)) {
                    error = "Damaged PNG: bad palette";
                    return false;
                }
                continue;
            }
            if (type == "tRNS" && colourType_ == 3) {
                if (len > 256) {
                    error = "Damaged PNG: bad transparency";
                    return false;
                }
                alpha_.assign(len, 0);
                if (!readExact(src_, alpha_.data(), len) || !skipBytes(src_, 4)) {
                    error = "Damaged PNG: bad transparency";
                    return false;
                }
                if (len) channels_ = 4;
                continue;
            }
            if (type == "IDAT") {
                if (colourType_ == 3 && palette_.empty()) {
                    error = "Damaged PNG: no palette";
                    return false;
                }
                idatLeft_ = len;
                break;
            }
            if (type == "IEND") {
                error = "Damaged PNG: no image data";
                return false;
            }
            if (!skipBytes(src_, uint64_t(len) + 4)) {
                error = "Damaged PNG: ends early";
                return false;
            }
        }
        cur_.assign(stride_ + 1, 0);
        prev_.assign(stride_, 0);
        inflater_ = std::make_unique<Inflater>([this](uint8_t* dst, size_t n) { return idatBytes(dst, n); });
        // The zlib header (2 bytes) is read through the same input.
        uint8_t z[2];
        if (!readExact([this](uint8_t* dst, size_t n) { return idatBytes(dst, n); }, z, 2) || (z[0] & 15) != 8 ||
            (z[0] >> 4) > 7 || ((z[0] << 8) | z[1]) % 31 != 0 || (z[1] & 0x20)) {
            error = "Damaged PNG: bad compressed data header";
            return false;
        }
        return true;
    }

    // The bytes of the IDAT chunks in a row.
    size_t idatBytes(uint8_t* dst, size_t n) {
        if (idatDone_) return 0;
        while (idatLeft_ == 0) {
            uint8_t ch[8];
            if (!skipBytes(src_, 4) || !readExact(src_, ch, 8) || std::memcmp(ch + 4, "IDAT", 4) != 0) {
                idatDone_ = true;
                return 0;
            }
            idatLeft_ = be32(ch);
            if (idatLeft_ > 0x7FFFFFFFu) {
                idatDone_ = true;
                return 0;
            }
        }
        const size_t k = src_(dst, size_t(std::min<uint64_t>(n, idatLeft_)));
        if (k == 0) idatDone_ = true;
        idatLeft_ -= k;
        return k;
    }

    // One unfiltered row (after the filter byte) -> the row as BigImageReader wants it.
    void unpack(const uint8_t* x, uint8_t* out) const {
        const size_t w = size_t(width_);
        if (colourType_ == 3) {
            const size_t pn = palette_.size() / 3;
            const int c = channels_;
            for (size_t i = 0; i < w; ++i) {
                const unsigned idx = depth_ == 8 ? x[i] : (x[(i * depth_) >> 3] >> (8 - depth_ - ((i * depth_) & 7))) & ((1u << depth_) - 1);
                const unsigned k = idx < pn ? idx : 0;
                out[i * c] = palette_[k * 3];
                out[i * c + 1] = palette_[k * 3 + 1];
                out[i * c + 2] = palette_[k * 3 + 2];
                if (c == 4) out[i * 4 + 3] = k < alpha_.size() ? alpha_[k] : 255;
            }
            return;
        }
        if (depth_ == 16) { // big-endian -> little-endian
            const size_t n = w * size_t(srcChannels_);
            for (size_t i = 0; i < n; ++i) {
                out[i * 2] = x[i * 2 + 1];
                out[i * 2 + 1] = x[i * 2];
            }
            return;
        }
        if (depth_ == 8) {
            std::memcpy(out, x, w * size_t(srcChannels_));
            return;
        }
        // 1, 2, 4 bit grey, scaled to 0..255
        const unsigned max = (1u << depth_) - 1;
        for (size_t i = 0; i < w; ++i) {
            const unsigned v = (x[(i * depth_) >> 3] >> (8 - depth_ - ((i * depth_) & 7))) & max;
            out[i] = uint8_t(v * 255 / max);
        }
    }

    ByteSource src_;
    int depth_ = 8, colourType_ = 0, srcChannels_ = 1;
    size_t stride_ = 0, bytesPerPixel_ = 1;
    std::vector<uint8_t> palette_, alpha_, cur_, prev_;
    uint32_t idatLeft_ = 0;
    bool idatDone_ = false;
    std::unique_ptr<Inflater> inflater_;
};

} // namespace

// ---------------------------------------------------------------------------------------------------------
// BigImageReader: row conversion
// ---------------------------------------------------------------------------------------------------------

bool BigImageReader::readRow(void* out, BigFormat fmt, int wantChannels, std::string& error) {
    if (row_ >= height_) {
        error = "No more rows";
        return false;
    }
    const size_t rawBytes = rawRowBytes();
    if (raw_.size() != rawBytes) raw_.assign(rawBytes, 0);
    if (!decodeRow(raw_.data(), error)) return false;
    ++row_;
    const int want = wantChannels > 0 ? std::min(wantChannels, 4) : channels_;
    const size_t w = size_t(width_);
    const int sc = channels_;
    // Fast paths: same format and channels.
    if (want == sc && !float_ && ((fmt == BigFormat::U8 && bits_ == 8) || (fmt == BigFormat::U16 && bits_ == 16))) {
        std::memcpy(out, raw_.data(), rawBytes);
        return true;
    }
    if (!float_ && bits_ == 8 && fmt == BigFormat::U8 && sc == 3 && want == 4) {
        uint8_t* o = static_cast<uint8_t*>(out);
        for (size_t i = 0; i < w; ++i) {
            o[i * 4] = raw_[i * 3];
            o[i * 4 + 1] = raw_[i * 3 + 1];
            o[i * 4 + 2] = raw_[i * 3 + 2];
            o[i * 4 + 3] = 255;
        }
        return true;
    }
    // General: a pixel as up to four floats (0..1 for integer sources), re-channelled, stored in `fmt`.
    auto fetch = [&](size_t i, int c) -> float {
        if (float_) {
            float f;
            std::memcpy(&f, raw_.data() + (i * size_t(sc) + size_t(c)) * 4, 4);
            return f;
        }
        if (bits_ == 16) {
            uint16_t v;
            std::memcpy(&v, raw_.data() + (i * size_t(sc) + size_t(c)) * 2, 2);
            return float(v) * (1.0f / 65535.0f);
        }
        return float(raw_[i * size_t(sc) + size_t(c)]) * (1.0f / 255.0f);
    };
    auto store = [&](size_t index, float v) {
        switch (fmt) {
        case BigFormat::U8: static_cast<uint8_t*>(out)[index] = uint8_t(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); break;
        case BigFormat::U16: static_cast<uint16_t*>(out)[index] = uint16_t(std::clamp(v, 0.0f, 1.0f) * 65535.0f + 0.5f); break;
        case BigFormat::F32: static_cast<float*>(out)[index] = v; break;
        }
    };
    for (size_t i = 0; i < w; ++i) {
        float p[4] = {0, 0, 0, 1};
        if (sc == 1) p[0] = p[1] = p[2] = fetch(i, 0);
        else if (sc == 2) p[0] = p[1] = p[2] = fetch(i, 0), p[3] = fetch(i, 1);
        else {
            p[0] = fetch(i, 0), p[1] = fetch(i, 1), p[2] = fetch(i, 2);
            if (sc == 4) p[3] = fetch(i, 3);
        }
        const float luma = p[0] * 0.2126f + p[1] * 0.7152f + p[2] * 0.0722f;
        const size_t o = i * size_t(want);
        switch (want) {
        case 1: store(o, sc >= 3 ? luma : p[0]); break;
        case 2: store(o, sc >= 3 ? luma : p[0]), store(o + 1, p[3]); break;
        case 3: store(o, p[0]), store(o + 1, p[1]), store(o + 2, p[2]); break;
        default: store(o, p[0]), store(o + 1, p[1]), store(o + 2, p[2]), store(o + 3, p[3]); break;
        }
    }
    return true;
}

bool BigImageReader::skipRows(int n, std::string& error) {
    for (int i = 0; i < n; ++i) {
        if (row_ >= height_) return true;
        if (raw_.size() != rawRowBytes()) raw_.assign(rawRowBytes(), 0);
        if (!decodeRow(raw_.data(), error)) return false;
        ++row_;
    }
    return true;
}

std::unique_ptr<BigImageReader> openBigImageMemory(const uint8_t* bytes, size_t size, std::string& error,
                                                   const BigImageLimits& limits) {
    auto pos = std::make_shared<size_t>(0);
    ByteSource src = [bytes, size, pos](uint8_t* dst, size_t n) {
        const size_t k = std::min(n, size - *pos);
        if (k) std::memcpy(dst, bytes + *pos, k);
        *pos += k;
        return k;
    };
    if (size >= 8 && std::memcmp(bytes, "\x89PNG", 4) == 0) return PngReader::open(std::move(src), error, limits);
    error = "Unsupported image format (a PNG is expected)";
    return nullptr;
}

std::unique_ptr<BigImageReader> openBigImage(const std::string& path, std::string& error, const BigImageLimits& limits) {
    struct Input { // the buffer outlives the stream that uses it (members are destroyed in reverse order)
        std::vector<char> buf = std::vector<char>(1 << 20);
        std::ifstream file;
    };
    auto in = std::make_shared<Input>();
    in->file.rdbuf()->pubsetbuf(in->buf.data(), std::streamsize(in->buf.size())); // (big reads: the stream's own buffer is small)
    in->file.open(pathFromUtf8(path), std::ios::binary);
    if (!in->file) {
        error = "Cannot open " + path;
        return nullptr;
    }
    uint8_t magic[8] = {};
    in->file.read(reinterpret_cast<char*>(magic), 8);
    if (in->file.gcount() < 8) {
        error = "Cannot read " + path;
        return nullptr;
    }
    in->file.clear();
    in->file.seekg(0);
    ByteSource src = [in](uint8_t* dst, size_t n) {
        in->file.read(reinterpret_cast<char*>(dst), std::streamsize(n));
        return size_t(in->file.gcount());
    };
    if (std::memcmp(magic, "\x89PNG", 4) == 0) return PngReader::open(std::move(src), error, limits);
    in->file.close(); // (the EXR and TIFF readers open the file themselves)
    if (auto r = openExrBigImage(path, error, limits)) return r;
    if (!error.empty()) return nullptr;
    if (auto r = openTiffBigImage(path, error, limits)) return r;
    if (!error.empty()) return nullptr;
    error = "Unsupported image format (PNG, EXR and TIFF are read here)";
    return nullptr;
}

bool probeBigImage(const std::string& path, int& width, int& height, int& channels, std::string& error) {
    auto r = openBigImage(path, error);
    if (!r) return false;
    width = r->width(), height = r->height(), channels = r->channels();
    return true;
}

bool forEachRow(BigImageReader& reader, BigFormat fmt, int wantChannels,
                const std::function<bool(int y, const void* row)>& fn, std::string& error, const BigProgress& progress) {
    const int want = wantChannels > 0 ? wantChannels : reader.channels();
    const size_t elem = fmt == BigFormat::U8 ? 1 : fmt == BigFormat::U16 ? 2 : 4;
    std::vector<uint8_t> row(size_t(reader.width()) * size_t(want) * elem);
    while (!reader.done()) {
        const int y = reader.rowsRead();
        if (!reader.readRow(row.data(), fmt, wantChannels, error)) return false;
        if (!fn(y, row.data())) {
            error = "Cancelled";
            return false;
        }
        if (progress && (y & 63) == 0 && !progress(float(y) / float(reader.height()))) {
            error = "Cancelled";
            return false;
        }
    }
    return true;
}

// ---------------------------------------------------------------------------------------------------------
// PNG writer: filtered rows -> deflate (LZ77 + the fixed Huffman code) -> IDAT chunks of about 1 MiB
// ---------------------------------------------------------------------------------------------------------

namespace {

uint32_t crc32Update(uint32_t crc, const uint8_t* p, size_t n) {
    static const std::array<uint32_t, 256> table = [] {
        std::array<uint32_t, 256> t{};
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t c = i;
            for (int k = 0; k < 8; ++k) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            t[i] = c;
        }
        return t;
    }();
    crc = ~crc;
    for (size_t i = 0; i < n; ++i) crc = table[(crc ^ p[i]) & 0xFF] ^ (crc >> 8);
    return ~crc;
}

} // namespace

struct BigPngWriter::Impl {
    FILE* file = nullptr;
    std::vector<uint8_t>* sink = nullptr; // memory output instead of a file
    std::string path;
    int width = 0, height = 0, channels = 0, bits = 8, rowsWritten = 0;
    size_t stride = 0, bpp = 1;
    // Rows
    std::vector<uint8_t> be, filtered[3], prev;
    // Deflate
    static constexpr int kWindow = 32768, kHashBits = 15, kChain = 12;
    std::vector<uint8_t> win;       // history + current row
    uint64_t base = 0;              // absolute position of win[0]
    std::vector<int64_t> head;
    std::vector<int64_t> chainPrev;
    uint64_t acc = 0;
    int nacc = 0;
    std::vector<uint8_t> out;       // compressed bytes waiting for an IDAT chunk
    uint32_t adlerA = 1, adlerB = 0;
    std::array<uint16_t, 288> litCode{};
    std::array<uint8_t, 288> litLen{};
    bool failed = false;

    void put(uint32_t value, int n) { // value's n low bits, LSB first
        acc |= uint64_t(value) << nacc;
        nacc += n;
        while (nacc >= 8) {
            out.push_back(uint8_t(acc));
            acc >>= 8;
            nacc -= 8;
        }
    }
    void putCode(uint32_t code, int len) { put(reverseBits(code, len), len); }
    void literal(int sym) { putCode(litCode[size_t(sym)], litLen[size_t(sym)]); }
    void writeChunk(const char* type, const uint8_t* data, size_t n) {
        uint8_t h[8] = {uint8_t(n >> 24), uint8_t(n >> 16), uint8_t(n >> 8), uint8_t(n), uint8_t(type[0]), uint8_t(type[1]), uint8_t(type[2]), uint8_t(type[3])};
        std::vector<uint8_t> td(4 + n);
        std::memcpy(td.data(), type, 4);
        if (n) std::memcpy(td.data() + 4, data, n);
        const uint32_t crc = crc32Update(0, td.data(), td.size());
        uint8_t c[4] = {uint8_t(crc >> 24), uint8_t(crc >> 16), uint8_t(crc >> 8), uint8_t(crc)};
        if (sink) {
            sink->insert(sink->end(), h, h + 8);
            if (n) sink->insert(sink->end(), data, data + n);
            sink->insert(sink->end(), c, c + 4);
        } else if (fwrite(h, 1, 8, file) != 8 || (n && fwrite(data, 1, n, file) != n) || fwrite(c, 1, 4, file) != 4) {
            failed = true;
        }
    }
    void flushIdat(bool force) {
        if (out.size() >= (1u << 20) || (force && !out.empty())) {
            writeChunk("IDAT", out.data(), out.size());
            out.clear();
        }
    }
    static uint32_t hash3(const uint8_t* p) { return ((uint32_t(p[0]) << 10) ^ (uint32_t(p[1]) << 5) ^ p[2]) * 2654435761u >> (32 - kHashBits); }

    // Compresses win[from, win.size()).
    void deflate(size_t from) {
        const size_t end = win.size();
        size_t i = from;
        while (i < end) {
            int bestLen = 0;
            uint32_t bestDist = 0;
            if (i + 3 <= end) {
                const uint32_t h = hash3(&win[i]);
                const int64_t abs = int64_t(base + i);
                int64_t cand = head[h];
                const size_t maxLen = std::min<size_t>(258, end - i);
                for (int chain = 0; chain < kChain && cand >= 0 && abs - cand <= kWindow && cand >= int64_t(base); ++chain) {
                    const uint8_t* a = &win[size_t(cand - int64_t(base))];
                    const uint8_t* b = &win[i];
                    size_t l = 0;
                    while (l < maxLen && a[l] == b[l]) ++l;
                    if (int(l) > bestLen) {
                        bestLen = int(l);
                        bestDist = uint32_t(abs - cand);
                        if (l >= maxLen || l >= 64) break;
                    }
                    const int64_t next = chainPrev[size_t(cand) & (kWindow - 1)];
                    if (next >= cand) break;
                    cand = next;
                }
                chainPrev[size_t(abs) & (kWindow - 1)] = head[h];
                head[h] = abs;
            }
            if (bestLen >= 4 || (bestLen == 3 && bestDist < 4096)) {
                int li = 28;
                while (kLenBase[li] > bestLen) --li;
                literal(257 + li);
                if (kLenExtra[li]) put(uint32_t(bestLen - kLenBase[li]), kLenExtra[li]);
                int di = 29;
                while (kDistBase[di] > bestDist) --di;
                putCode(uint32_t(di), 5);
                if (kDistExtra[di]) put(bestDist - kDistBase[di], kDistExtra[di]);
                for (int k = 1; k < bestLen; ++k) { // index the positions inside the match
                    const size_t p = i + size_t(k);
                    if (p + 3 <= end) {
                        const uint32_t h = hash3(&win[p]);
                        chainPrev[size_t(base + p) & (kWindow - 1)] = head[h];
                        head[h] = int64_t(base + p);
                    }
                }
                i += size_t(bestLen);
            } else {
                literal(win[i]);
                ++i;
            }
            if (out.size() >= (1u << 20)) flushIdat(false);
        }
    }
    void addRaw(const uint8_t* p, size_t n) {
        for (size_t k = 0; k < n; ++k) {
            adlerA = (adlerA + p[k]) % 65521;
            adlerB = (adlerB + adlerA) % 65521;
        }
        const size_t from = win.size();
        win.insert(win.end(), p, p + n);
        deflate(from);
        // Keep the last window of history.
        if (win.size() > size_t(kWindow) * 2) {
            const size_t drop = win.size() - kWindow;
            win.erase(win.begin(), win.begin() + std::ptrdiff_t(drop));
            base += drop;
        }
    }
};

BigPngWriter::BigPngWriter() : impl_(std::make_unique<Impl>()) {}
BigPngWriter::~BigPngWriter() { abort(); }

bool BigPngWriter::open(const std::string& path, int width, int height, int channels, int bits, std::string& error) {
    Impl& s = *impl_;
    if (width <= 0 || height <= 0 || channels < 1 || channels > 4 || (bits != 8 && bits != 16)) {
        error = "Bad image settings";
        return false;
    }
#if defined(_WIN32)
    s.file = _wfopen(pathFromUtf8(path).c_str(), L"wb");
#else
    s.file = fopen(pathFromUtf8(path).c_str(), "wb");
#endif
    if (!s.file) {
        error = "Cannot write " + path;
        return false;
    }
    return begin(path, width, height, channels, bits, error);
}

bool BigPngWriter::openMemory(std::vector<uint8_t>& sink, int width, int height, int channels, int bits, std::string& error) {
    if (width <= 0 || height <= 0 || channels < 1 || channels > 4 || (bits != 8 && bits != 16)) {
        error = "Bad image settings";
        return false;
    }
    sink.clear();
    impl_->sink = &sink;
    return begin("memory", width, height, channels, bits, error);
}

bool BigPngWriter::begin(const std::string& path, int width, int height, int channels, int bits, std::string& error) {
    Impl& s = *impl_;
    s.path = path;
    s.width = width, s.height = height, s.channels = channels, s.bits = bits;
    s.stride = size_t(width) * size_t(channels) * size_t(bits / 8);
    s.bpp = size_t(channels) * size_t(bits / 8);
    for (auto& f : s.filtered) f.assign(s.stride + 1, 0);
    s.prev.assign(s.stride, 0);
    s.be.assign(s.stride, 0);
    s.head.assign(size_t(1) << Impl::kHashBits, -1);
    s.chainPrev.assign(Impl::kWindow, -1);
    for (int i = 0; i < 288; ++i) {
        if (i < 144) s.litCode[size_t(i)] = uint16_t(0x30 + i), s.litLen[size_t(i)] = 8;
        else if (i < 256) s.litCode[size_t(i)] = uint16_t(0x190 + i - 144), s.litLen[size_t(i)] = 9;
        else if (i < 280) s.litCode[size_t(i)] = uint16_t(i - 256), s.litLen[size_t(i)] = 7;
        else s.litCode[size_t(i)] = uint16_t(0xC0 + i - 280), s.litLen[size_t(i)] = 8;
    }
    static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    if (s.sink) s.sink->insert(s.sink->end(), sig, sig + 8);
    else if (fwrite(sig, 1, 8, s.file) != 8) {
        error = "Cannot write " + path;
        abort();
        return false;
    }
    const uint8_t type = uint8_t(channels == 1 ? 0 : channels == 2 ? 4 : channels == 3 ? 2 : 6);
    uint8_t h[13] = {uint8_t(uint32_t(width) >> 24), uint8_t(uint32_t(width) >> 16), uint8_t(uint32_t(width) >> 8), uint8_t(width),
                     uint8_t(uint32_t(height) >> 24), uint8_t(uint32_t(height) >> 16), uint8_t(uint32_t(height) >> 8), uint8_t(height),
                     uint8_t(bits), type, 0, 0, 0};
    s.writeChunk("IHDR", h, 13);
    // zlib header, then one non-final fixed-Huffman block for the whole image.
    s.out.push_back(0x78);
    s.out.push_back(0x01);
    s.put(0, 1); // BFINAL = 0
    s.put(1, 2); // BTYPE = fixed
    if (s.failed) {
        error = "Cannot write " + path;
        abort();
        return false;
    }
    return true;
}

bool BigPngWriter::writeRow(const void* row, std::string& error) {
    Impl& s = *impl_;
    if ((!s.file && !s.sink) || s.rowsWritten >= s.height) {
        error = "No more rows expected";
        return false;
    }
    const uint8_t* src = static_cast<const uint8_t*>(row);
    if (s.bits == 16) {
        const uint16_t* v = static_cast<const uint16_t*>(row);
        const size_t n = s.stride / 2;
        for (size_t i = 0; i < n; ++i) {
            s.be[i * 2] = uint8_t(v[i] >> 8);
            s.be[i * 2 + 1] = uint8_t(v[i]);
        }
        src = s.be.data();
    }
    // Filter: None, Sub or Up, whichever has the smallest sum of absolute values.
    uint8_t* f0 = s.filtered[0].data() + 1;
    uint8_t* f1 = s.filtered[1].data() + 1;
    uint8_t* f2 = s.filtered[2].data() + 1;
    const size_t n = s.stride, bpp = s.bpp;
    uint64_t sum0 = 0, sum1 = 0, sum2 = 0;
    for (size_t i = 0; i < n; ++i) {
        f0[i] = src[i];
        f1[i] = uint8_t(src[i] - (i >= bpp ? src[i - bpp] : 0));
        f2[i] = uint8_t(src[i] - s.prev[i]);
        sum0 += std::abs(int8_t(f0[i]));
        sum1 += std::abs(int8_t(f1[i]));
        sum2 += std::abs(int8_t(f2[i]));
    }
    int best = 0;
    if (sum1 < sum0 && sum1 <= sum2) best = 1;
    else if (sum2 < sum0) best = 2;
    s.filtered[best][0] = uint8_t(best);
    s.addRaw(s.filtered[best].data(), n + 1);
    std::memcpy(s.prev.data(), src, n);
    ++s.rowsWritten;
    s.flushIdat(false);
    if (s.failed) {
        error = "Cannot write " + s.path + " (disk full?)";
        return false;
    }
    return true;
}

bool BigPngWriter::finish(std::string& error) {
    Impl& s = *impl_;
    if ((!s.file && !s.sink) || s.rowsWritten != s.height) {
        error = "The image is incomplete";
        abort();
        return false;
    }
    s.literal(256); // end of the open block
    s.put(1, 1);    // an empty final fixed block
    s.put(1, 2);
    s.literal(256);
    if (s.nacc > 0) s.put(0, 8 - s.nacc);
    const uint32_t adler = (s.adlerB << 16) | s.adlerA;
    for (int i = 3; i >= 0; --i) s.out.push_back(uint8_t(adler >> (i * 8)));
    s.flushIdat(true);
    s.writeChunk("IEND", nullptr, 0);
    if (s.sink) {
        s.sink = nullptr;
        return !s.failed;
    }
    const bool closed = fclose(s.file) == 0; // (always close: a failed write leaves no open file behind)
    const bool ok = !s.failed && closed;
    s.file = nullptr;
    if (!ok) {
        error = "Cannot write " + s.path + " (disk full?)";
        std::error_code ec;
        std::filesystem::remove(pathFromUtf8(s.path), ec);
    }
    return ok;
}

void BigPngWriter::abort() {
    Impl& s = *impl_;
    if (s.sink) {
        s.sink->clear();
        s.sink = nullptr;
        return;
    }
    if (!s.file) return;
    fclose(s.file);
    s.file = nullptr;
    std::error_code ec;
    std::filesystem::remove(pathFromUtf8(s.path), ec);
}

// ---------------------------------------------------------------------------------------------------------
// TiledChannel
// ---------------------------------------------------------------------------------------------------------

namespace {
size_t depthBytes(TiledChannel::Depth d) { return d == TiledChannel::Depth::U8 ? 1 : d == TiledChannel::Depth::U16 ? 2 : 4; }
}

uint64_t TiledChannel::bytesFor(int width, int height, Depth depth) {
    if (width <= 0 || height <= 0) return 0;
    const uint64_t tx = uint64_t(width + kTile - 1) / kTile, ty = uint64_t(height + kTile - 1) / kTile;
    return tx * ty * kTile * kTile * depthBytes(depth);
}

bool TiledChannel::allocate(int width, int height, Depth depth, uint64_t budgetBytes, std::string& error) {
    *this = TiledChannel();
    if (width <= 0 || height <= 0 || width > 131072 || height > 131072) {
        error = "Bad map size";
        return false;
    }
    const uint64_t need = bytesFor(width, height, depth);
    if (budgetBytes && need > budgetBytes) {
        error = "The " + std::to_string(width) + " x " + std::to_string(height) + " map needs about " +
                std::to_string((need + (1u << 29)) >> 30) + " GB of memory, more than is available for it";
        return false;
    }
    try {
        data_.assign(size_t(need), 0);
    } catch (const std::bad_alloc&) {
        error = "Not enough memory for the " + std::to_string(width) + " x " + std::to_string(height) + " map";
        data_.clear();
        return false;
    }
    width_ = width, height_ = height, depth_ = depth;
    tilesX_ = (width + kTile - 1) / kTile, tilesY_ = (height + kTile - 1) / kTile;
    return true;
}

size_t TiledChannel::offset(int x, int y) const {
    const size_t tile = size_t(y / kTile) * size_t(tilesX_) + size_t(x / kTile);
    return (tile * kTile * kTile + size_t(y % kTile) * kTile + size_t(x % kTile)) * depthBytes(depth_);
}

float TiledChannel::texel(int x, int y) const {
    if (width_ <= 0) return 0.0f;
    x = std::clamp(x, 0, width_ - 1), y = std::clamp(y, 0, height_ - 1);
    const uint8_t* p = &data_[offset(x, y)];
    switch (depth_) {
    case Depth::U8: return float(*p) * (1.0f / 255.0f);
    case Depth::U16: {
        uint16_t v;
        std::memcpy(&v, p, 2);
        return float(v) * (1.0f / 65535.0f);
    }
    case Depth::F32: {
        float v;
        std::memcpy(&v, p, 4);
        return v;
    }
    }
    return 0.0f;
}

void TiledChannel::set(int x, int y, float value) {
    if (x < 0 || y < 0 || x >= width_ || y >= height_) return;
    uint8_t* p = &data_[offset(x, y)];
    switch (depth_) {
    case Depth::U8: *p = uint8_t(std::clamp(value, 0.0f, 1.0f) * 255.0f + 0.5f); break;
    case Depth::U16: {
        const uint16_t v = uint16_t(std::clamp(value, 0.0f, 1.0f) * 65535.0f + 0.5f);
        std::memcpy(p, &v, 2);
        break;
    }
    case Depth::F32: std::memcpy(p, &value, 4); break;
    }
}

float TiledChannel::sample(float u, float v) const {
    if (width_ <= 0) return 0.0f;
    const float fx = u * float(width_) - 0.5f, fy = v * float(height_) - 0.5f;
    if (!std::isfinite(fx) || !std::isfinite(fy)) return 0.0f; // (a NaN would survive the clamps and the int casts)
    const float x0f = std::floor(fx), y0f = std::floor(fy);
    const int x0 = int(std::clamp(x0f, -1.0f, float(width_))), y0 = int(std::clamp(y0f, -1.0f, float(height_)));
    const float tx = std::clamp(fx - x0f, 0.0f, 1.0f), ty = std::clamp(fy - y0f, 0.0f, 1.0f);
    const float a = texel(x0, y0), b = texel(x0 + 1, y0), c = texel(x0, y0 + 1), d = texel(x0 + 1, y0 + 1);
    return (a * (1 - tx) + b * tx) * (1 - ty) + (c * (1 - tx) + d * tx) * ty;
}

bool TiledChannel::load(BigImageReader& reader, int channel, uint64_t budgetBytes, std::string& error,
                        const BigProgress& progress, const Depth* depthIn) {
    const Depth depth = depthIn ? *depthIn : reader.isFloat() ? Depth::F32 : reader.bitsPerChannel() == 16 ? Depth::U16 : Depth::U8;
    if (channel < 0 || channel >= reader.channels()) {
        error = "The image has no channel " + std::to_string(channel);
        return false;
    }
    if (!allocate(reader.width(), reader.height(), depth, budgetBytes, error)) return false;
    const BigFormat fmt = depth == Depth::U8 ? BigFormat::U8 : depth == Depth::U16 ? BigFormat::U16 : BigFormat::F32;
    const size_t elem = depthBytes(depth), sc = size_t(reader.channels());
    std::vector<uint8_t> row(size_t(width_) * sc * elem);
    const size_t T = kTile;
    while (!reader.done()) {
        const int y = reader.rowsRead();
        if (!reader.readRow(row.data(), fmt, 0, error)) {
            *this = TiledChannel();
            return false;
        }
        // Scatter this row's texels of the channel into their tiles, a tile's run at a time.
        for (int tx = 0; tx < tilesX_; ++tx) {
            const int x0 = tx * int(T), x1 = std::min(width_, x0 + int(T));
            uint8_t* dst = &data_[offset(x0, y)];
            if (sc == 1) std::memcpy(dst, row.data() + size_t(x0) * elem, size_t(x1 - x0) * elem);
            else
                for (int x = x0; x < x1; ++x)
                    std::memcpy(dst + size_t(x - x0) * elem, row.data() + (size_t(x) * sc + size_t(channel)) * elem, elem);
        }
        if (progress && (y & 63) == 0 && !progress(float(y) / float(height_))) {
            error = "Cancelled";
            *this = TiledChannel();
            return false;
        }
    }
    return true;
}

bool TiledChannel::loadFile(const std::string& path, int channel, uint64_t budgetBytes, std::string& error,
                            const BigProgress& progress, const BigImageLimits& limits) {
    auto r = openBigImage(path, error, limits);
    return r && load(*r, channel, budgetBytes, error, progress);
}

} // namespace sf
