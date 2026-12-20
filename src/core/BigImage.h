// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Big images (16K and more) without a whole-image copy.
//
//  - BigImageReader: rows, top-down, one at a time, decoded straight from the file (PNG 1-16 bit, every colour
//    type, not interlaced; other formats plug in by subclassing: EXR / TIFF readers live in their own files and
//    are added to openBigImage). A row is converted on request to 8-bit, 16-bit or float samples with the
//    channel count the caller wants, so a 16K PNG becomes a texture or a displacement map with only a row of
//    memory beyond the result.
//  - BigPngWriter: the same the other way: rows in, PNG out (8 or 16 bit, 1-4 channels), compressed as it goes.
//  - TiledChannel: one channel of a big map at its native depth (8/16-bit or float) in 256 x 256 tiles, with
//    texel() and bilinear sample() for the CPU samplers of displacement and bakes. A memory budget refuses a
//    map that does not fit before anything is allocated.
//
// Everything that reads files here is a parser of untrusted input: dimensions and sizes are checked against
// limits before any allocation, every read is bounded, and a damaged stream is an error, never a crash
// (tests/fuzz/fuzz_parsers.cpp covers openBigImage).
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace sf {

// Progress 0..1; return false to cancel.
using BigProgress = std::function<bool(float)>;

// The sample format a row is delivered in. U8/U16: 0..max; F32: 0..1 for integer sources, the stored value for
// float sources (EXR).
enum class BigFormat : uint8_t { U8, U16, F32 };

struct BigImageLimits {
    int maxSide = 65536;               // width and height
    uint64_t maxPixels = 1ull << 32;   // 64K x 64K
};

class BigImageReader {
public:
    virtual ~BigImageReader() = default;
    int width() const { return width_; }
    int height() const { return height_; }
    int channels() const { return channels_; }       // as stored: 1 grey, 2 grey+alpha, 3 RGB, 4 RGBA
    int bitsPerChannel() const { return bits_; }     // 8, 16 or 32 (float) as delivered by the file (1-4 bit PNGs report 8)
    bool isFloat() const { return float_; }
    int rowsRead() const { return row_; }
    bool done() const { return row_ >= height_; }

    // Reads the next row (top row first) into `out`, `width() * wantChannels` samples of `fmt`.
    // wantChannels: 0 = as stored; 1..4 converts (grey <-> RGB by luma / replication, alpha added as opaque,
    // dropped when not wanted). Returns false with `error` on a damaged stream or after the last row.
    bool readRow(void* out, BigFormat fmt, int wantChannels, std::string& error);
    // Skips `n` rows (they are decoded and dropped: streams cannot seek).
    bool skipRows(int n, std::string& error);

protected:
    int width_ = 0, height_ = 0, channels_ = 0, bits_ = 8;
    bool float_ = false;
    int row_ = 0;
    // Subclasses fill `raw` with the next row as stored: width * channels samples, 8-bit bytes, 16-bit
    // little-endian values, or 32-bit floats, according to bits_ / float_.
    virtual bool decodeRow(uint8_t* raw, std::string& error) = 0;
    size_t rawRowBytes() const { return size_t(width_) * size_t(channels_) * size_t(bits_ / 8); }

private:
    std::vector<uint8_t> raw_;
};

// Opens by content (PNG today; EXR / TIFF readers are added here as they land). The header is read and
// checked against `limits`; no pixel memory is allocated beyond one row.
std::unique_ptr<BigImageReader> openBigImage(const std::string& path, std::string& error,
                                             const BigImageLimits& limits = {});
// The same over bytes in memory (tests, fuzzing).
std::unique_ptr<BigImageReader> openBigImageMemory(const uint8_t* bytes, size_t size, std::string& error,
                                                   const BigImageLimits& limits = {});
// Width and height (and channels) from the header alone.
bool probeBigImage(const std::string& path, int& width, int& height, int& channels, std::string& error);

// Reads the rest of the image, row by row, calling fn(y, row) with rows of `fmt` x `wantChannels` samples
// (valid only during the call). Stops with "Cancelled" when progress returns false.
bool forEachRow(BigImageReader& reader, BigFormat fmt, int wantChannels,
                const std::function<bool(int y, const void* row)>& fn, std::string& error,
                const BigProgress& progress = {});

class BigPngWriter {
public:
    BigPngWriter();
    ~BigPngWriter();
    BigPngWriter(const BigPngWriter&) = delete;
    BigPngWriter& operator=(const BigPngWriter&) = delete;
    // `bits` 8 or 16 (16-bit rows are host-order uint16_t), `channels` 1-4.
    bool open(const std::string& path, int width, int height, int channels, int bits, std::string& error);
    // The same into a byte vector (a project file's blob): memory stays the compressed size.
    bool openMemory(std::vector<uint8_t>& sink, int width, int height, int channels, int bits, std::string& error);
    // The next row, top-down: width * channels samples.
    bool writeRow(const void* row, std::string& error);
    // Writes the end of the file (all rows must have been written). Without it the file is removed.
    bool finish(std::string& error);
    // Gives up: closes and removes the partial file.
    void abort();

private:
    bool begin(const std::string& path, int width, int height, int channels, int bits, std::string& error);
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

// One channel of a big map, kept at its native depth in 256 x 256 tiles (row 0 = the top of the image).
class TiledChannel {
public:
    enum class Depth : uint8_t { U8, U16, F32 };
    static constexpr int kTile = 256;

    // Bytes a width x height channel of `depth` takes (tile padding included).
    static uint64_t bytesFor(int width, int height, Depth depth);
    // False with `error` when the map would take more than `budgetBytes` (0 = no limit).
    bool allocate(int width, int height, Depth depth, uint64_t budgetBytes, std::string& error);
    // Fills the channel from a reader: channel `channel` of each row (0-based, as stored), at the file's depth
    // (8-bit files -> U8, 16-bit -> U16, float -> F32) unless `depth` is given. Allocates itself.
    bool load(BigImageReader& reader, int channel, uint64_t budgetBytes, std::string& error,
              const BigProgress& progress = {}, const Depth* depth = nullptr);
    // Convenience: open + load a file.
    bool loadFile(const std::string& path, int channel, uint64_t budgetBytes, std::string& error,
                  const BigProgress& progress = {}, const BigImageLimits& limits = {});

    int width() const { return width_; }
    int height() const { return height_; }
    Depth depth() const { return depth_; }
    uint64_t bytes() const { return data_.size(); }
    bool empty() const { return width_ <= 0; }

    // The texel as a float: 0..1 for U8/U16, the stored value for F32. Coordinates clamp to the image.
    float texel(int x, int y) const;
    void set(int x, int y, float value);
    // Bilinear at u, v in 0..1 (v = 0 at the top row; texel centres at (x + 0.5) / width), edges clamp.
    float sample(float u, float v) const;

private:
    size_t offset(int x, int y) const;
    int width_ = 0, height_ = 0, tilesX_ = 0, tilesY_ = 0;
    Depth depth_ = Depth::U8;
    std::vector<uint8_t> data_;
};

} // namespace sf
