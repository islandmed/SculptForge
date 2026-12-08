// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The TIFF reader behind openBigImage (core/BigImageFormats.h). The file stays open and a strip (or a row of tiles) is read
// and decoded when its first row is asked for, so a 16K or 32K map costs a strip of memory beyond what the caller keeps.
// A parser of untrusted input: every offset and size is checked against the file's size before it is read or allocated.
#include "core/BigImageFormats.h"

#include "core/Utf8Path.h"

#define STBI_NO_STDIO
#include "stb_image.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>

namespace sf {

bool tiffLzwDecode(const uint8_t* in, size_t inSize, uint8_t* out, size_t outSize) {
    struct Entry { uint16_t prefix; uint16_t len; uint8_t ch, first; };
    static thread_local Entry table[4096];
    for (int i = 0; i < 256; ++i) table[i] = {0xFFFF, 1, uint8_t(i), uint8_t(i)};
    size_t pos = 0, o = 0;
    uint32_t buf = 0;
    int have = 0, codeBits = 9, next = 258, prev = -1;
    auto emit = [&](int code) { // writes the string of `code` ending at o + len
        const size_t len = table[code].len;
        if (o + len > outSize) return false;
        size_t at = o + len;
        for (int c = code; c != 0xFFFF && at > o; c = table[c].prefix) out[--at] = table[c].ch;
        o += len;
        return true;
    };
    for (;;) {
        while (have < codeBits && pos < inSize) buf = (buf << 8) | in[pos++], have += 8;
        if (have < codeBits) break;
        const int code = int((buf >> (have - codeBits)) & ((1u << codeBits) - 1));
        have -= codeBits;
        buf &= (1u << have) - 1;
        if (code == 257) break;
        if (code == 256) { next = 258, codeBits = 9, prev = -1; continue; }
        if (prev < 0) {
            if (code > 255) return false;
            if (!emit(code)) return o == outSize;
            prev = code;
            continue;
        }
        if (code > next || (code == next && next >= 4096)) return false;
        if (next < 4096) {
            const uint8_t ch = code < next ? table[code].first : table[prev].first;
            table[next] = {uint16_t(prev), uint16_t(table[prev].len + 1), ch, table[prev].first};
            ++next;
        }
        if (!emit(code)) return o == outSize;
        prev = code;
        if (next + 1 >= (1 << codeBits) && codeBits < 12) ++codeBits;
    }
    return true;
}

bool tiffPackBitsDecode(const uint8_t* in, size_t inSize, uint8_t* out, size_t outSize) {
    size_t i = 0, o = 0;
    while (i < inSize && o < outSize) {
        const int n = int(int8_t(in[i++]));
        if (n >= 0) {
            const size_t c = size_t(n) + 1;
            if (i + c > inSize || o + c > outSize) return false;
            std::memcpy(out + o, in + i, c);
            i += c, o += c;
        } else if (n != -128) {
            const size_t c = size_t(1 - n);
            if (i >= inSize || o + c > outSize) return false;
            std::memset(out + o, in[i++], c);
            o += c;
        }
    }
    return true;
}

namespace {

constexpr uint64_t kMaxChunk = uint64_t(1) << 30; // one strip or tile, compressed or not

class TiffReader final : public BigImageReader {
public:
    // false with `error` set when it is a TIFF that cannot be read; `isTiff` false when it is not one.
    bool open(const std::string& path, std::string& error, const BigImageLimits& limits, bool& isTiff) {
        isTiff = false;
        f_.open(pathFromUtf8(path), std::ios::binary | std::ios::ate);
        if (!f_) return true;
        size_ = uint64_t(f_.tellg());
        uint8_t h[16];
        if (!read(0, h, 8)) return true;
        if (h[0] == 'I' && h[1] == 'I') be_ = false;
        else if (h[0] == 'M' && h[1] == 'M') be_ = true;
        else return true;
        const unsigned magic = unsigned(num(h + 2, 2));
        if (magic != 42 && magic != 43) return true;
        isTiff = true;
        big_ = magic == 43;
        uint64_t ifd;
        if (big_) {
            if (!read(0, h, 16) || num(h + 4, 2) != 8) return fail(error, "Damaged BigTIFF header");
            ifd = num(h + 8, 8);
        } else ifd = num(h + 4, 4);
        return parse(ifd, error, limits);
    }

protected:
    bool decodeRow(uint8_t* raw, std::string& error) override {
        const int inChunk = row_ % rowsPerChunk_;
        if (row_ / rowsPerChunk_ != chunkIndex_) {
            if (!loadChunk(row_ / rowsPerChunk_, error)) return false;
        }
        const uint8_t* src = chunk_.data() + size_t(inChunk) * rowBytes_;
        convertRow(src, raw);
        return true;
    }

private:
    std::ifstream f_;
    uint64_t size_ = 0;
    bool be_ = false, big_ = false;
    // Layout
    int spp_ = 1, bps_ = 8, compression_ = 1, predictor_ = 1, photometric_ = 1, sampleFormat_ = 1;
    bool tiled_ = false;
    int tileW_ = 0, tileH_ = 0, rowsPerChunk_ = 1, tilesAcross_ = 1;
    size_t rowBytes_ = 0; // one row of the image as stored (width x spp x bytes)
    std::vector<uint64_t> offsets_, counts_;
    std::vector<uint8_t> chunk_, packed_, tileBuf_;
    int chunkIndex_ = -1;

    static bool fail(std::string& error, const std::string& why) {
        error = why;
        return false;
    }
    uint64_t num(const uint8_t* p, int n) const {
        uint64_t v = 0;
        for (int i = 0; i < n; ++i) v |= uint64_t(p[be_ ? n - 1 - i : i]) << (8 * i);
        return v;
    }
    bool read(uint64_t at, void* dst, uint64_t n) {
        if (at > size_ || n > size_ - at) return false;
        f_.clear();
        f_.seekg(std::streamoff(at));
        f_.read(static_cast<char*>(dst), std::streamsize(n));
        return bool(f_);
    }
    static int typeSize(int type) {
        switch (type) {
        case 1: case 2: case 6: case 7: return 1;
        case 3: case 8: return 2;
        case 4: case 9: case 11: return 4;
        case 5: case 10: case 12: case 16: case 17: case 18: return 8;
        default: return 0;
        }
    }

    // Whether a strip or tile of `bytes` decoded can come out of this file: an uncompressed one lies in it, a compressed one
    // at most about a thousand times its size (Deflate's best ratio), so a few bytes cannot ask for gigabytes of memory.
    bool chunkFits(uint64_t bytes) const {
        return compression_ == 1 ? bytes <= size_ : bytes <= size_ * 1100 + (uint64_t(1) << 20);
    }

    // Values of one tag (up to `limit` of them).
    bool values(uint64_t type, uint64_t count, const uint8_t* valueField, std::vector<uint64_t>& out, uint64_t limit) {
        const int ts = typeSize(int(type));
        if (!ts || ts > 8) return false;
        if (count > limit) count = limit;
        const uint64_t bytes = count * uint64_t(ts);
        std::vector<uint8_t> tmp;
        const uint8_t* p = valueField;
        const uint64_t inlineBytes = big_ ? 8 : 4;
        if (bytes > inlineBytes) {
            const uint64_t at = num(valueField, big_ ? 8 : 4);
            if (at > size_ || bytes > size_ - at) return false; // (before anything is allocated)
            tmp.resize(size_t(bytes));
            if (!read(at, tmp.data(), bytes)) return false;
            p = tmp.data();
        }
        out.resize(size_t(count));
        for (uint64_t i = 0; i < count; ++i) out[size_t(i)] = num(p + i * uint64_t(ts), ts);
        return true;
    }

    bool parse(uint64_t ifd, std::string& error, const BigImageLimits& limits) {
        uint8_t b[8];
        uint64_t n;
        const int cs = big_ ? 8 : 2, es = big_ ? 20 : 12;
        if (!read(ifd, b, size_t(cs))) return fail(error, "Damaged TIFF: the directory is past the end of the file");
        n = num(b, cs);
        if (n == 0 || n > 4096 || !(ifd + uint64_t(cs) + n * uint64_t(es) <= size_)) return fail(error, "Damaged TIFF directory");
        std::vector<uint8_t> dir(size_t(n) * size_t(es));
        if (!read(ifd + uint64_t(cs), dir.data(), dir.size())) return fail(error, "Damaged TIFF directory");
        uint64_t width = 0, height = 0, rps = 0, tw = 0, th = 0, planar = 1;
        std::vector<uint64_t> bits, fmts, stripOff, stripCnt, tileOff, tileCnt, tmp;
        bool haveStrips = false, haveTiles = false;
        // First pass: layout (the offset arrays are sized from it).
        for (uint64_t i = 0; i < n; ++i) {
            const uint8_t* e = dir.data() + size_t(i) * size_t(es);
            const unsigned tag = unsigned(num(e, 2)), type = unsigned(num(e + 2, 2));
            const uint64_t count = big_ ? num(e + 4, 8) : num(e + 4, 4);
            const uint8_t* vf = e + (big_ ? 12 : 8);
            auto one = [&](uint64_t& dst) { if (values(type, 1, vf, tmp, 1) && !tmp.empty()) dst = tmp[0]; };
            switch (tag) {
            case 256: one(width); break;
            case 257: one(height); break;
            case 258: values(type, count, vf, bits, 8); break;
            case 259: { uint64_t c = 1; one(c); compression_ = int(c); break; }
            case 262: { uint64_t c = 1; one(c); photometric_ = int(c); break; }
            case 277: { uint64_t c = 1; one(c); spp_ = int(c); break; }
            case 278: one(rps); break;
            case 284: one(planar); break;
            case 317: { uint64_t c = 1; one(c); predictor_ = int(c); break; }
            case 322: one(tw); break;
            case 323: one(th); break;
            case 339: values(type, count, vf, fmts, 8); break;
            default: break;
            }
        }
        if (width == 0 || height == 0 || width > uint64_t(limits.maxSide) || height > uint64_t(limits.maxSide) ||
            width * height > limits.maxPixels)
            return fail(error, "The TIFF is empty or too large (" + std::to_string(width) + " x " + std::to_string(height) + ")");
        if (bits.empty()) bits.push_back(1);
        bps_ = int(bits[0]);
        for (uint64_t v : bits) if (int(v) != bps_) return fail(error, "TIFF with different bit depths per channel is not supported");
        sampleFormat_ = fmts.empty() ? 1 : int(fmts[0]);
        if (planar != 1) return fail(error, "TIFF with separate colour planes is not supported");
        if (photometric_ == 3) return fail(error, "TIFF with a colour palette is not supported (use a grey or RGB height map)");
        if (spp_ != 1 && spp_ != 3 && spp_ != 4 && spp_ != 2) return fail(error, "Unsupported number of TIFF channels");
        if (sampleFormat_ != 1 && sampleFormat_ != 3) return fail(error, "Unsupported TIFF sample format (signed or undefined integers): save it as unsigned or float");
        const bool okDepth = (sampleFormat_ == 3 && (bps_ == 16 || bps_ == 32)) || (sampleFormat_ != 3 && (bps_ == 8 || bps_ == 16 || bps_ == 32));
        if (!okDepth) return fail(error, "Unsupported TIFF sample format (" + std::to_string(bps_) + " bits)");
        if (compression_ != 1 && compression_ != 5 && compression_ != 8 && compression_ != 32946 && compression_ != 32773)
            return fail(error, "Unsupported TIFF compression (" + std::to_string(compression_) + "): save it uncompressed, LZW or Deflate");
        if (predictor_ != 1 && predictor_ != 2 && predictor_ != 3) return fail(error, "Unsupported TIFF predictor");
        if (predictor_ == 3 && sampleFormat_ != 3) return fail(error, "Damaged TIFF: floating point predictor on integer samples");
        width_ = int(width), height_ = int(height), channels_ = 1;
        rowBytes_ = size_t(width) * size_t(spp_) * size_t(bps_ / 8);
        tiled_ = false;
        // Second pass: the offset arrays.
        const bool hasTileTags = tw > 0 && th > 0;
        for (uint64_t i = 0; i < n; ++i) {
            const uint8_t* e = dir.data() + size_t(i) * size_t(es);
            const unsigned tag = unsigned(num(e, 2)), type = unsigned(num(e + 2, 2));
            const uint64_t count = big_ ? num(e + 4, 8) : num(e + 4, 4);
            const uint8_t* vf = e + (big_ ? 12 : 8);
            if (hasTileTags) {
                if (tag == 324) haveTiles = values(type, count, vf, tileOff, 1u << 24);
                if (tag == 325) values(type, count, vf, tileCnt, 1u << 24);
            } else {
                if (tag == 273) haveStrips = values(type, count, vf, stripOff, 1u << 24);
                if (tag == 279) values(type, count, vf, stripCnt, 1u << 24);
            }
        }
        if (hasTileTags) {
            if (!haveTiles || tw > 65536 || th > 65536 || tw % 16 || th % 16) return fail(error, "Damaged TIFF tile layout");
            tiled_ = true;
            tileW_ = int(tw), tileH_ = int(th);
            tilesAcross_ = int((width + tw - 1) / tw);
            rowsPerChunk_ = int(std::min<uint64_t>(th, height)); // (a tile row taller than the image holds only its rows)
            const uint64_t down = (height + th - 1) / th;
            if (tileOff.size() < uint64_t(tilesAcross_) * down) return fail(error, "Damaged TIFF: too few tiles");
            offsets_ = std::move(tileOff);
            counts_ = std::move(tileCnt);
            if (uint64_t(tileW_) * uint64_t(tileH_) * uint64_t(spp_) * uint64_t(bps_ / 8) > kMaxChunk) return fail(error, "TIFF tiles are too big");
            if (uint64_t(rowsPerChunk_) * rowBytes_ > kMaxChunk) return fail(error, "The TIFF's tiles are too big");
            if (!chunkFits(uint64_t(tileW_) * uint64_t(tileH_) * uint64_t(spp_) * uint64_t(bps_ / 8)) || !chunkFits(uint64_t(rowsPerChunk_) * rowBytes_))
                return fail(error, "Damaged TIFF: the tiles are far bigger than the file can hold");
            tileBuf_.resize(size_t(tileW_) * size_t(tileH_) * size_t(spp_) * size_t(bps_ / 8));
        } else {
            if (!haveStrips) return fail(error, "Damaged TIFF: no image data");
            if (rps == 0 || rps > height) rps = height;
            rowsPerChunk_ = int(rps);
            const uint64_t strips = (height + rps - 1) / rps;
            if (stripOff.size() < strips) return fail(error, "Damaged TIFF: too few strips");
            if (uint64_t(rowsPerChunk_) * rowBytes_ > kMaxChunk) return fail(error, "The TIFF's strips are too big");
            if (!chunkFits(uint64_t(rowsPerChunk_) * rowBytes_)) return fail(error, "Damaged TIFF: the strips are far bigger than the file can hold");
            offsets_ = std::move(stripOff);
            counts_ = std::move(stripCnt);
        }
        if (compression_ != 1 && counts_.size() < offsets_.size()) return fail(error, "Damaged TIFF: no strip sizes");
        // What the rows are delivered as.
        if (sampleFormat_ == 3 || bps_ == 32) bits_ = 32, float_ = true;
        else bits_ = bps_;
        chunk_.assign(size_t(rowsPerChunk_) * rowBytes_, 0);
        return true;
    }

    // Decodes chunk `c` (a strip, or a row of tiles) into chunk_ (rows of the image as stored, native-endian).
    bool loadChunk(int c, std::string& error) {
        chunkIndex_ = -1;
        const int rows = std::min(rowsPerChunk_, height_ - c * rowsPerChunk_);
        std::fill(chunk_.begin(), chunk_.end(), uint8_t(0));
        if (!tiled_) {
            if (!decodeBlock(size_t(c), size_t(rows) * rowBytes_, chunk_.data(), rows, width_, error)) return false;
        } else {
            const size_t bytesPerTexel = size_t(spp_) * size_t(bps_ / 8);
            for (int tx = 0; tx < tilesAcross_; ++tx) {
                const size_t index = size_t(c) * size_t(tilesAcross_) + size_t(tx);
                if (!decodeBlock(index, tileBuf_.size(), tileBuf_.data(), tileH_, tileW_, error)) return false;
                const int x0 = tx * tileW_, w = std::min(tileW_, width_ - x0);
                for (int r = 0; r < rows; ++r)
                    std::memcpy(chunk_.data() + size_t(r) * rowBytes_ + size_t(x0) * bytesPerTexel,
                                tileBuf_.data() + size_t(r) * size_t(tileW_) * bytesPerTexel, size_t(w) * bytesPerTexel);
            }
        }
        chunkIndex_ = c;
        return true;
    }

    // One strip or tile: read, decompress to `outBytes`, undo the predictor, put the samples in native order.
    // `rows` x `cols` texels of it.
    bool decodeBlock(size_t index, size_t outBytes, uint8_t* out, int rows, int cols, std::string& error) {
        if (index >= offsets_.size()) return fail(error, "Damaged TIFF: a strip is missing");
        const uint64_t at = offsets_[index];
        uint64_t count = compression_ == 1 ? outBytes : (index < counts_.size() ? counts_[index] : 0);
        if (count > kMaxChunk || at > size_ || count > size_ - at) return fail(error, "Damaged TIFF: a strip is past the end of the file");
        if (compression_ == 1) {
            if (!read(at, out, outBytes)) return fail(error, "Damaged TIFF: a strip is past the end of the file");
        } else {
            packed_.resize(size_t(count));
            if (!read(at, packed_.data(), count)) return fail(error, "Damaged TIFF: a strip is past the end of the file");
            std::memset(out, 0, outBytes);
            bool ok = true;
            if (compression_ == 5) ok = tiffLzwDecode(packed_.data(), packed_.size(), out, outBytes);
            else if (compression_ == 32773) ok = tiffPackBitsDecode(packed_.data(), packed_.size(), out, outBytes);
            else {
                const int got = stbi_zlib_decode_buffer(reinterpret_cast<char*>(out), int(std::min<size_t>(outBytes, 0x7FFFFFFF)),
                                                        reinterpret_cast<const char*>(packed_.data()), int(packed_.size()));
                ok = got > 0;
            }
            if (!ok) return fail(error, "Damaged TIFF: a strip does not decompress");
        }
        const size_t rb = size_t(cols) * size_t(spp_) * size_t(bps_ / 8);
        const int bytes = bps_ / 8;
        if (predictor_ == 3) {
            std::vector<uint8_t> tmp(rb);
            const size_t wc = size_t(cols) * size_t(spp_);
            for (int r = 0; r < rows; ++r) {
                uint8_t* row = out + size_t(r) * rb;
                for (size_t i = size_t(spp_); i < rb; ++i) row[i] = uint8_t(row[i] + row[i - size_t(spp_)]);
                std::memcpy(tmp.data(), row, rb);
                for (size_t k = 0; k < wc; ++k)
                    for (int b = 0; b < bytes; ++b) row[k * size_t(bytes) + size_t(b)] = tmp[size_t(bytes - b - 1) * wc + k];
            }
        } else {
            // Native (little-endian) samples first, then the horizontal predictor on them.
            if (be_ && bytes > 1)
                for (size_t i = 0; i + size_t(bytes) <= outBytes; i += size_t(bytes)) std::reverse(out + i, out + i + bytes);
            if (predictor_ == 2) {
                for (int r = 0; r < rows; ++r) {
                    uint8_t* row = out + size_t(r) * rb;
                    for (int x = 1; x < cols; ++x)
                        for (int s = 0; s < spp_; ++s) {
                            uint8_t* p = row + (size_t(x) * size_t(spp_) + size_t(s)) * size_t(bytes);
                            const uint8_t* q = p - size_t(spp_) * size_t(bytes);
                            if (bytes == 1) *p = uint8_t(*p + *q);
                            else if (bytes == 2) { uint16_t a, b; std::memcpy(&a, p, 2); std::memcpy(&b, q, 2); a = uint16_t(a + b); std::memcpy(p, &a, 2); }
                            else { uint32_t a, b; std::memcpy(&a, p, 4); std::memcpy(&b, q, 4); a += b; std::memcpy(p, &a, 4); }
                        }
                }
            }
        }
        return true;
    }

    static float halfToFloat(uint16_t h) {
        const uint32_t sign = uint32_t(h >> 15) << 31;
        uint32_t exp = (h >> 10) & 0x1F, man = h & 0x3FF, bits;
        if (exp == 0) {
            if (man == 0) bits = sign;
            else {
                exp = 127 - 14;
                while (!(man & 0x400)) man <<= 1, --exp;
                bits = sign | (exp << 23) | ((man & 0x3FF) << 13);
            }
        } else if (exp == 31) bits = sign | 0x7F800000u | (man << 13);
        else bits = sign | ((exp + 127 - 15) << 23) | (man << 13);
        float f;
        std::memcpy(&f, &bits, 4);
        return f;
    }

    // One texel's sample `s` as a float 0..1 (integers) or the stored value (floats).
    float sampleAt(const uint8_t* p) const {
        if (sampleFormat_ == 3) {
            if (bps_ == 16) { uint16_t h; std::memcpy(&h, p, 2); return halfToFloat(h); }
            float f; std::memcpy(&f, p, 4); return f;
        }
        if (bps_ == 8) return float(*p) * (1.0f / 255.0f);
        if (bps_ == 16) { uint16_t v; std::memcpy(&v, p, 2); return float(v) * (1.0f / 65535.0f); }
        uint32_t v; std::memcpy(&v, p, 4); return float(double(v) / 4294967295.0);
    }

    void convertRow(const uint8_t* src, uint8_t* raw) const {
        const size_t bytes = size_t(bps_ / 8);
        const bool invert = photometric_ == 0 && sampleFormat_ != 3;
        const bool intNative = !float_; // 8 / 16-bit integer samples stay as they are
        for (int x = 0; x < width_; ++x) {
            const uint8_t* p = src + size_t(x) * size_t(spp_) * bytes;
            if (intNative && spp_ <= 2) { // (grey, or grey + alpha)
                if (bps_ == 8) raw[x] = invert ? uint8_t(255 - *p) : *p;
                else {
                    uint16_t v; std::memcpy(&v, p, 2);
                    if (invert) v = uint16_t(65535 - v);
                    raw[size_t(x) * 2] = uint8_t(v & 0xFF), raw[size_t(x) * 2 + 1] = uint8_t(v >> 8);
                }
                continue;
            }
            float v;
            if (spp_ >= 3) v = 0.2126f * sampleAt(p) + 0.7152f * sampleAt(p + bytes) + 0.0722f * sampleAt(p + 2 * bytes);
            else v = sampleAt(p);
            if (invert) v = 1.0f - v;
            if (float_) {
                if (!std::isfinite(v)) v = 0.0f;
                std::memcpy(raw + size_t(x) * 4, &v, 4);
            } else if (bps_ == 8) raw[x] = uint8_t(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f);
            else {
                const uint16_t q = uint16_t(std::clamp(v, 0.0f, 1.0f) * 65535.0f + 0.5f);
                raw[size_t(x) * 2] = uint8_t(q & 0xFF), raw[size_t(x) * 2 + 1] = uint8_t(q >> 8);
            }
        }
    }
};

} // namespace

std::unique_ptr<BigImageReader> openTiffBigImage(const std::string& path, std::string& error, const BigImageLimits& limits) {
    auto r = std::make_unique<TiffReader>();
    bool isTiff = false;
    if (!r->open(path, error, limits, isTiff) || !isTiff) return nullptr;
    return r;
}

} // namespace sf
