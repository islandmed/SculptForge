// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The EXR reader behind openBigImage (core/BigImageFormats.h).
#include "core/BigImageFormats.h"

#include "core/MemoryGuard.h"
#include "core/Utf8Path.h"

#include "tinyexr.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>

namespace sf {

namespace {

float halfToFloat(uint16_t h) {
    const uint32_t sign = uint32_t(h >> 15) << 31;
    uint32_t exp = (h >> 10) & 0x1F, man = h & 0x3FF, bits;
    if (exp == 0) {
        if (man == 0) bits = sign;
        else { // subnormal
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

class ExrReader final : public BigImageReader {
public:
    bool open(const std::string& path, std::string& error, const BigImageLimits& limits, bool& isExr) {
        isExr = false;
        std::ifstream f(pathFromUtf8(path), std::ios::binary | std::ios::ate);
        if (!f) return true; // (not ours: openBigImage reports the unreadable file)
        const std::streamoff size = f.tellg();
        f.seekg(0);
        unsigned char magic[4] = {};
        f.read(reinterpret_cast<char*>(magic), 4);
        if (size < 8 || magic[0] != 0x76 || magic[1] != 0x2F || magic[2] != 0x31 || magic[3] != 0x01) return true;
        isExr = true;
        f.seekg(0);
        std::vector<unsigned char> bytes(static_cast<size_t>(size));
        f.read(reinterpret_cast<char*>(bytes.data()), size);
        if (!f) {
            error = "Cannot read the EXR file";
            return false;
        }
        EXRVersion version;
        EXRHeader header;
        InitEXRHeader(&header);
        const char* err = nullptr;
        const bool parsed = ParseEXRVersionFromMemory(&version, bytes.data(), bytes.size()) == TINYEXR_SUCCESS &&
                            ParseEXRHeaderFromMemory(&header, &version, bytes.data(), bytes.size(), &err) == TINYEXR_SUCCESS;
        struct HeaderFree { EXRHeader* h; ~HeaderFree() { FreeEXRHeader(h); } } hf{&header};
        if (!parsed) {
            error = std::string("Can't read the EXR header") + (err ? std::string(": ") + err : "");
            if (err) FreeEXRErrorMessage(err);
            return false;
        }
        if (version.multipart || version.non_image || header.num_channels <= 0) {
            error = "Multi-part and deep EXR files are not supported";
            return false;
        }
        const int64_t w = int64_t(header.data_window.max_x) - header.data_window.min_x + 1;
        const int64_t h = int64_t(header.data_window.max_y) - header.data_window.min_y + 1;
        if (w <= 0 || h <= 0 || w > limits.maxSide || h > limits.maxSide || uint64_t(w) * uint64_t(h) > limits.maxPixels) {
            error = "The EXR is empty or too large (" + std::to_string(w) + " x " + std::to_string(h) + ")";
            return false;
        }
        // The channel: Y, else R, else the first.
        int pick = -1;
        for (int c = 0; c < header.num_channels && pick < 0; ++c) if (std::string(header.channels[c].name) == "Y") pick = c;
        for (int c = 0; c < header.num_channels && pick < 0; ++c) if (std::string(header.channels[c].name) == "R") pick = c;
        if (pick < 0) pick = 0;
        // Every channel is decoded together: check it fits before tinyexr allocates.
        uint64_t perPixel = 0;
        for (int c = 0; c < header.num_channels; ++c) perPixel += header.requested_pixel_types[c] == TINYEXR_PIXELTYPE_HALF ? 2 : 4;
        const uint64_t need = uint64_t(w) * uint64_t(h) * perPixel + uint64_t(w) * uint64_t(h) * 4;
        const size_t avail = availableMemoryBytes();
        if (avail && need > uint64_t(avail) * 7 / 10) {
            error = "This EXR (" + std::to_string(w) + " x " + std::to_string(h) + ", " + std::to_string(header.num_channels) +
                    " channels) needs about " + std::to_string(need >> 30) + " GB to read and " + std::to_string(avail >> 30) +
                    " GB is free: save the height map as a one-channel EXR (or a 16-bit PNG or TIFF) to load it here";
            return false;
        }
        // tinyexr reads an uncompressed (and a lying) chunk without checking its length against the file: a chunk that starts near the end
        // reads on past it (the ASan fuzz of this reader found it). The file sits in a buffer with a zero tail as long as the biggest chunk
        // (32 scanlines, or a tile), so such a read stays inside memory and gives zeros; the true size is what tinyexr is told.
        uint64_t filePerPixel = 0;
        for (int c = 0; c < header.num_channels; ++c) filePerPixel += header.pixel_types[c] == TINYEXR_PIXELTYPE_HALF ? 2 : 4;
        const uint64_t chunkTexels = std::max<uint64_t>(uint64_t(w) * 32, header.tiled ? uint64_t(std::max(header.tile_size_x, 0)) * uint64_t(std::max(header.tile_size_y, 0)) : 0);
        const uint64_t slack = chunkTexels * filePerPixel + 65536;
        if (slack > (uint64_t(1) << 30)) {
            error = "The EXR's tiles are too big";
            return false;
        }
        const size_t fileSize = bytes.size();
        bytes.resize(fileSize + size_t(slack), 0);
        EXRImage image;
        InitEXRImage(&image);
        err = nullptr;
        if (LoadEXRImageFromMemory(&image, &header, bytes.data(), fileSize, &err) != TINYEXR_SUCCESS) {
            error = std::string("Can't read the EXR") + (err ? std::string(": ") + err : "");
            if (err) FreeEXRErrorMessage(err);
            return false;
        }
        struct ImageFree { EXRImage* i; ~ImageFree() { FreeEXRImage(i); } } imf{&image};
        bytes = {}; // (the file's bytes go before the plane is built)
        width_ = int(w), height_ = int(h), channels_ = 1, bits_ = 32, float_ = true;
        const int type = header.pixel_types[pick];
        const size_t texels = size_t(w) * size_t(h);
        plane_.assign(texels, 0.0f);
        auto put = [&](size_t index, const unsigned char* src, size_t i) {
            float v = 0.0f;
            if (type == TINYEXR_PIXELTYPE_HALF) { uint16_t hv; std::memcpy(&hv, src + i * 2, 2); v = halfToFloat(hv); }
            else if (type == TINYEXR_PIXELTYPE_FLOAT) std::memcpy(&v, src + i * 4, 4);
            else { uint32_t u; std::memcpy(&u, src + i * 4, 4); v = float(u); }
            plane_[index] = std::isfinite(v) ? v : 0.0f;
        };
        if (image.images) {
            for (size_t i = 0; i < texels; ++i) put(i, image.images[pick], i);
        } else if (image.tiles) {
            for (int t = 0; t < image.num_tiles; ++t) {
                const EXRTile& tile = image.tiles[t];
                if (tile.level_x != 0 || tile.level_y != 0) continue;
                for (int y = 0; y < tile.height; ++y)
                    for (int x = 0; x < tile.width; ++x) {
                        const int X = tile.offset_x * header.tile_size_x + x, Y = tile.offset_y * header.tile_size_y + y;
                        if (X < 0 || Y < 0 || X >= width_ || Y >= height_) continue;
                        put(size_t(Y) * size_t(width_) + size_t(X), tile.images[pick], size_t(y) * size_t(tile.width) + size_t(x));
                    }
            }
        } else {
            error = "The EXR has no pixel data";
            return false;
        }
        return true;
    }

protected:
    bool decodeRow(uint8_t* raw, std::string&) override {
        std::memcpy(raw, plane_.data() + size_t(row_) * size_t(width_), size_t(width_) * 4);
        return true;
    }

private:
    std::vector<float> plane_;
};

} // namespace

std::unique_ptr<BigImageReader> openExrBigImage(const std::string& path, std::string& error, const BigImageLimits& limits) {
    auto r = std::make_unique<ExrReader>();
    bool isExr = false;
    if (!r->open(path, error, limits, isExr) || !isExr) return nullptr;
    return r;
}

} // namespace sf
