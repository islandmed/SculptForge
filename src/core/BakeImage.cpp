// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/BakeImage.h"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>

// Declarations only: the implementations are compiled in core/Image.cpp.
#define STBI_NO_STDIO
#include "stb_image.h"
// Compiled with stb_image_write's implementation in core/Image.cpp (not declared by its header).
extern "C" unsigned char* stbi_zlib_compress(unsigned char* data, int data_len, int* out_len, int quality);

namespace sf {

namespace {

std::filesystem::path fsPath(const std::string& s) { return std::filesystem::path(std::u8string(s.begin(), s.end())); }

bool writeFile(const std::string& path, const std::vector<uint8_t>& bytes, std::string& error) {
    std::ofstream f(fsPath(path), std::ios::binary);
    if (f) f.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
    if (!f) {
        error = "Cannot write " + path;
        return false;
    }
    return true;
}

bool readFile(const std::string& path, std::vector<uint8_t>& bytes, std::string& error) {
    std::ifstream f(fsPath(path), std::ios::binary);
    if (!f) {
        error = "Cannot open " + path;
        return false;
    }
    bytes.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    return true;
}

// --- PNG ---

uint32_t crc32(const uint8_t* data, size_t n, uint32_t crc = 0) {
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
    for (size_t i = 0; i < n; ++i) crc = table[(crc ^ data[i]) & 0xFF] ^ (crc >> 8);
    return ~crc;
}

void putBe32(std::vector<uint8_t>& out, uint32_t v) {
    out.insert(out.end(), {uint8_t(v >> 24), uint8_t(v >> 16), uint8_t(v >> 8), uint8_t(v)});
}

void chunk(std::vector<uint8_t>& out, const char* type, const uint8_t* data, size_t n) {
    putBe32(out, uint32_t(n));
    const size_t start = out.size();
    out.insert(out.end(), type, type + 4);
    if (n) out.insert(out.end(), data, data + n);
    putBe32(out, crc32(&out[start], n + 4));
}

// --- EXR ---

void put32(std::vector<uint8_t>& out, uint32_t v) {
    out.insert(out.end(), {uint8_t(v), uint8_t(v >> 8), uint8_t(v >> 16), uint8_t(v >> 24)});
}
void putF(std::vector<uint8_t>& out, float f) {
    uint32_t v;
    std::memcpy(&v, &f, 4);
    put32(out, v);
}
void attribute(std::vector<uint8_t>& out, const char* name, const char* type, const std::vector<uint8_t>& value) {
    out.insert(out.end(), name, name + std::strlen(name) + 1);
    out.insert(out.end(), type, type + std::strlen(type) + 1);
    put32(out, uint32_t(value.size()));
    out.insert(out.end(), value.begin(), value.end());
}

float halfToFloat(uint16_t h) {
    const uint32_t s = uint32_t(h >> 15) << 31, e = (h >> 10) & 0x1F, m = h & 0x3FF;
    uint32_t bits;
    if (e == 0) {
        if (m == 0) {
            bits = s;
        } else { // subnormal
            int ee = -1;
            uint32_t mm = m;
            do {
                ++ee;
                mm <<= 1;
            } while (!(mm & 0x400));
            bits = s | (uint32_t(127 - 15 - ee) << 23) | ((mm & 0x3FF) << 13);
        }
    } else if (e == 31) {
        bits = s | 0x7F800000u | (m << 13);
    } else {
        bits = s | ((e + 127 - 15) << 23) | (m << 13);
    }
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}

// The EXR channel names for `channels` values per pixel, in the file's (alphabetical) order, and where each
// comes from in an interleaved pixel.
std::vector<std::pair<const char*, int>> exrChannels(int channels) {
    if (channels == 1) return {{"Y", 0}};
    return {{"B", 2}, {"G", 1}, {"R", 0}};
}

} // namespace

bool savePng16(const std::string& path, int width, int height, int channels, const std::vector<uint16_t>& px,
               std::string& error) {
    std::vector<uint8_t> out;
    if (!encodePng16(width, height, channels, px, out, error)) return false;
    return writeFile(path, out, error);
}

bool decodePng16(const uint8_t* bytes, size_t size, int& width, int& height, int& channels, std::vector<uint16_t>& pixels,
                 std::string& error, int wantChannels) {
    int w = 0, h = 0, n = 0;
    stbi_us* data = size > 0 && size < (size_t(1) << 31) ? stbi_load_16_from_memory(bytes, int(size), &w, &h, &n, wantChannels) : nullptr;
    if (!data) {
        error = "Cannot decode the 16-bit PNG";
        return false;
    }
    width = w, height = h, channels = wantChannels ? wantChannels : n;
    pixels.assign(data, data + size_t(w) * size_t(h) * size_t(channels));
    stbi_image_free(data);
    return true;
}

bool encodePng16(int width, int height, int channels, const std::vector<uint16_t>& px, std::vector<uint8_t>& out,
                 std::string& error) {
    if (width <= 0 || height <= 0 || channels < 1 || channels > 4 ||
        px.size() != size_t(width) * size_t(height) * size_t(channels)) {
        error = "Bad 16-bit image";
        return false;
    }
    // Rows with the "Up" filter (good for smooth maps), samples big-endian.
    const size_t rowBytes = size_t(width) * size_t(channels) * 2;
    std::vector<uint8_t> raw((rowBytes + 1) * size_t(height));
    std::vector<uint8_t> prev(rowBytes, 0), cur(rowBytes);
    for (int y = 0; y < height; ++y) {
        const uint16_t* src = &px[size_t(y) * size_t(width) * size_t(channels)];
        for (size_t i = 0; i < size_t(width) * size_t(channels); ++i) {
            cur[i * 2] = uint8_t(src[i] >> 8);
            cur[i * 2 + 1] = uint8_t(src[i]);
        }
        uint8_t* dst = &raw[size_t(y) * (rowBytes + 1)];
        dst[0] = 2; // Up
        for (size_t i = 0; i < rowBytes; ++i) dst[i + 1] = uint8_t(cur[i] - prev[i]);
        prev.swap(cur);
    }
    int zlen = 0;
    unsigned char* z = stbi_zlib_compress(raw.data(), int(raw.size()), &zlen, 6);
    if (!z) {
        error = "PNG compression failed";
        return false;
    }
    out = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
    std::vector<uint8_t> ihdr;
    putBe32(ihdr, uint32_t(width));
    putBe32(ihdr, uint32_t(height));
    static const uint8_t kColorType[5] = {0, 0, 4, 2, 6}; // grey, grey + alpha, RGB, RGBA
    ihdr.insert(ihdr.end(), {16, kColorType[channels], 0, 0, 0});
    chunk(out, "IHDR", ihdr.data(), ihdr.size());
    chunk(out, "IDAT", z, size_t(zlen));
    std::free(z);
    chunk(out, "IEND", nullptr, 0);
    return true;
}

bool loadPng16(const std::string& path, int& width, int& height, int& channels, std::vector<uint16_t>& pixels,
               std::string& error) {
    std::vector<uint8_t> bytes;
    if (!readFile(path, bytes, error)) return false;
    int w = 0, h = 0, n = 0;
    stbi_us* data = stbi_load_16_from_memory(bytes.data(), int(bytes.size()), &w, &h, &n, 0);
    if (!data) {
        error = "Cannot decode " + path;
        return false;
    }
    width = w, height = h, channels = n;
    pixels.assign(data, data + size_t(w) * size_t(h) * size_t(n));
    stbi_image_free(data);
    return true;
}

// The EXR header (magic to the end of the attributes) for an uncompressed float scanline image.
static std::vector<uint8_t> exrHeaderBytes(int width, int height, int channels) {
    const auto chans = exrChannels(channels);
    std::vector<uint8_t> out;
    put32(out, 20000630); // magic
    put32(out, 2);        // version 2, single-part scanline
    std::vector<uint8_t> v;
    for (const auto& [name, src] : chans) {
        v.insert(v.end(), name, name + std::strlen(name) + 1);
        put32(v, 2);                        // FLOAT
        v.insert(v.end(), {0, 0, 0, 0});    // pLinear + reserved
        put32(v, 1);                        // x sampling
        put32(v, 1);                        // y sampling
    }
    v.push_back(0);
    attribute(out, "channels", "chlist", v);
    attribute(out, "compression", "compression", {0});
    v.clear();
    for (int i : {0, 0, width - 1, height - 1}) put32(v, uint32_t(i));
    attribute(out, "dataWindow", "box2i", v);
    attribute(out, "displayWindow", "box2i", v);
    attribute(out, "lineOrder", "lineOrder", {0});
    v.clear();
    putF(v, 1.0f);
    attribute(out, "pixelAspectRatio", "float", v);
    v.clear();
    putF(v, 0.0f);
    putF(v, 0.0f);
    attribute(out, "screenWindowCenter", "v2f", v);
    v.clear();
    putF(v, 1.0f);
    attribute(out, "screenWindowWidth", "float", v);
    out.push_back(0); // end of header
    return out;
}

bool saveExr(const std::string& path, int width, int height, int channels, const std::vector<float>& px, std::string& error) {
    if (width <= 0 || height <= 0 || (channels != 1 && channels != 3) ||
        px.size() != size_t(width) * size_t(height) * size_t(channels)) {
        error = "Bad float image";
        return false;
    }
    const auto chans = exrChannels(channels);
    std::vector<uint8_t> out = exrHeaderBytes(width, height, channels);
    const size_t lineBytes = size_t(width) * size_t(channels) * 4;
    const size_t table = out.size(), first = table + size_t(height) * 8;
    out.resize(first + size_t(height) * (8 + lineBytes));
    for (int y = 0; y < height; ++y) {
        const uint64_t off = first + size_t(y) * (8 + lineBytes);
        for (int b = 0; b < 8; ++b) out[table + size_t(y) * 8 + size_t(b)] = uint8_t(off >> (8 * b));
        uint8_t* p = &out[off];
        const uint32_t hdr[2] = {uint32_t(y), uint32_t(lineBytes)};
        for (int k = 0; k < 2; ++k)
            for (int b = 0; b < 4; ++b) *p++ = uint8_t(hdr[k] >> (8 * b));
        for (const auto& [name, src] : chans)
            for (int x = 0; x < width; ++x) {
                const float f = px[(size_t(y) * size_t(width) + size_t(x)) * size_t(channels) + size_t(src)];
                std::memcpy(p, &f, 4); // EXR is little-endian, as every platform we build for
                p += 4;
            }
    }
    return writeFile(path, out, error);
}

struct ExrRowWriter::Impl {
    FILE* file = nullptr;
    std::string path;
    int width = 0, height = 0, channels = 0, rows = 0;
    std::vector<uint8_t> line;
};

ExrRowWriter::ExrRowWriter() : impl_(std::make_unique<Impl>()) {}
ExrRowWriter::~ExrRowWriter() { abort(); }

bool ExrRowWriter::open(const std::string& path, int width, int height, int channels, std::string& error) {
    Impl& s = *impl_;
    if (width <= 0 || height <= 0 || (channels != 1 && channels != 3)) {
        error = "Bad float image";
        return false;
    }
    std::vector<uint8_t> head = exrHeaderBytes(width, height, channels);
    const size_t lineBytes = size_t(width) * size_t(channels) * 4;
    const uint64_t first = head.size() + uint64_t(height) * 8;
    for (int y = 0; y < height; ++y) {
        const uint64_t off = first + uint64_t(y) * (8 + lineBytes);
        for (int b = 0; b < 8; ++b) head.push_back(uint8_t(off >> (8 * b)));
    }
#if defined(_WIN32)
    s.file = _wfopen(fsPath(path).c_str(), L"wb");
#else
    s.file = std::fopen(fsPath(path).c_str(), "wb");
#endif
    if (!s.file || std::fwrite(head.data(), 1, head.size(), s.file) != head.size()) {
        error = "Cannot write " + path;
        abort();
        return false;
    }
    s.path = path;
    s.width = width, s.height = height, s.channels = channels;
    s.line.assign(8 + lineBytes, 0);
    return true;
}

bool ExrRowWriter::writeRow(const float* row, std::string& error) {
    Impl& s = *impl_;
    if (!s.file || s.rows >= s.height) {
        error = "No more rows expected";
        return false;
    }
    const size_t lineBytes = size_t(s.width) * size_t(s.channels) * 4;
    uint8_t* p = s.line.data();
    const uint32_t hdr[2] = {uint32_t(s.rows), uint32_t(lineBytes)};
    for (int k = 0; k < 2; ++k)
        for (int b = 0; b < 4; ++b) *p++ = uint8_t(hdr[k] >> (8 * b));
    for (const auto& [name, src] : exrChannels(s.channels))
        for (int x = 0; x < s.width; ++x) {
            std::memcpy(p, &row[size_t(x) * size_t(s.channels) + size_t(src)], 4); // (EXR is little-endian, as every platform we build for)
            p += 4;
        }
    if (std::fwrite(s.line.data(), 1, s.line.size(), s.file) != s.line.size()) {
        error = "Cannot write " + s.path + " (disk full?)";
        return false;
    }
    ++s.rows;
    return true;
}

bool ExrRowWriter::finish(std::string& error) {
    Impl& s = *impl_;
    if (!s.file || s.rows != s.height) {
        error = "The image is incomplete";
        abort();
        return false;
    }
    const bool ok = std::fclose(s.file) == 0;
    s.file = nullptr;
    if (!ok) {
        error = "Cannot write " + s.path + " (disk full?)";
        std::error_code ec;
        std::filesystem::remove(fsPath(s.path), ec);
    }
    return ok;
}

void ExrRowWriter::abort() {
    Impl& s = *impl_;
    if (!s.file) return;
    std::fclose(s.file);
    s.file = nullptr;
    std::error_code ec;
    std::filesystem::remove(fsPath(s.path), ec);
}

namespace {

constexpr size_t kMaxExrChannels = 64;
constexpr int64_t kMaxExrPixels = int64_t(1) << 27; // 16384 x 8192

struct ExrHeader {
    struct Chan {
        std::string name;
        int type;
    };
    std::vector<Chan> chans;
    int compression = -1, x0 = 0, y0 = 0, width = 0, height = 0;
    size_t table = 0;      // where the scanline offset table starts
    size_t pixelBytes = 0; // per pixel, all channels of one scanline's x
};

// The header of a scanline EXR: everything loadExr and probeExr need before they touch a pixel. `b` may be only the
// start of the file (probeExr): the data's own size is checked by loadExr.
bool parseExrHeader(const uint8_t* b, size_t size, const std::string& path, ExrHeader& h, std::string& error) {
    size_t pos = 0;
    auto bad = [&](const char* why) {
        error = std::string("Not a supported EXR (") + why + "): " + path;
        return false;
    };
    auto u32 = [&](size_t at) {
        return uint32_t(b[at]) | uint32_t(b[at + 1]) << 8 | uint32_t(b[at + 2]) << 16 | uint32_t(b[at + 3]) << 24;
    };
    if (size < 8 || u32(0) != 20000630) return bad("magic");
    if ((u32(4) & 0xFF) != 2 || (u32(4) & 0x1E00)) return bad("only single-part scanline files");
    pos = 8;
    int64_t x0 = 0, y0 = 0, x1 = -1, y1 = -1; // (64 bits)
    for (;;) {
        if (pos >= size) return bad("truncated header");
        if (b[pos] == 0) {
            ++pos;
            break;
        }
        auto str = [&]() {
            std::string s;
            while (pos < size && b[pos]) s += char(b[pos++]);
            ++pos;
            return s;
        };
        const std::string name = str(), type = str();
        if (size - std::min(pos, size) < 4) return bad("truncated header"); // (checked by subtraction, also on 32 bits)
        const uint32_t attr = u32(pos);
        pos += 4;
        if (attr > size - pos) return bad("truncated header");
        const size_t end = pos + attr;
        if (name == "channels") {
            while (pos < end && b[pos]) {
                if (h.chans.size() >= kMaxExrChannels) return bad("too many channels");
                ExrHeader::Chan c;
                c.name = str();
                if (pos > end || end - pos < 16) return bad("channel list");
                c.type = int(u32(pos));
                h.chans.push_back(c);
                pos += 16;
            }
        } else if (name == "compression") {
            if (attr < 1) return bad("compression"); // (the value is read: it must be there)
            h.compression = b[pos];
        } else if (name == "dataWindow" && attr == 16) {
            x0 = int32_t(u32(pos)), y0 = int32_t(u32(pos + 4)), x1 = int32_t(u32(pos + 8)), y1 = int32_t(u32(pos + 12));
        }
        pos = end;
    }
    if (h.compression != 0) {
        static const char* const kNames[] = {"none", "RLE", "ZIPS", "ZIP", "PIZ", "PXR24", "B44", "B44A", "DWAA", "DWAB"};
        const std::string name = h.compression >= 0 && h.compression < 10 ? kNames[h.compression] : "unknown";
        error = "This EXR uses " + name + " compression, which SculptForge can't read yet: save it uncompressed or as .hdr: " + path;
        return false;
    }
    const int64_t w = x1 - x0 + 1, ht = y1 - y0 + 1;
    if (w <= 0 || ht <= 0 || h.chans.empty() || w > 65536 || ht > 65536 || w * ht > kMaxExrPixels) return bad("size");
    h.width = int(w), h.height = int(ht), h.x0 = int(x0), h.y0 = int(y0);
    for (const ExrHeader::Chan& c : h.chans) {
        if (c.type != 1 && c.type != 2) return bad("unsupported pixel type");
        h.pixelBytes += c.type == 1 ? 2 : 4;
    }
    h.table = pos;
    return true;
}

} // namespace

bool probeExr(const std::string& path, int& width, int& height, std::string& error) {
    std::ifstream f(fsPath(path), std::ios::binary);
    if (!f) {
        error = "Cannot open " + path;
        return false;
    }
    std::vector<uint8_t> head(size_t(1) << 16); // (a header is a few hundred bytes)
    f.read(reinterpret_cast<char*>(head.data()), std::streamsize(head.size()));
    head.resize(size_t(f.gcount()));
    ExrHeader h;
    if (!parseExrHeader(head.data(), head.size(), path, h, error)) return false;
    width = h.width;
    height = h.height;
    return true;
}

bool loadExr(const std::string& path, int& width, int& height, int& channels, std::vector<float>& pixels,
             std::string& error, int64_t maxPixels) {
    std::vector<uint8_t> b;
    if (!readFile(path, b, error)) return false;
    ExrHeader h;
    if (!parseExrHeader(b.data(), b.size(), path, h, error)) return false;
    auto bad = [&](const char* why) {
        error = std::string("Not a supported EXR (") + why + "): " + path;
        return false;
    };
    auto u32 = [&](size_t at) {
        return uint32_t(b[at]) | uint32_t(b[at + 1]) << 8 | uint32_t(b[at + 2]) << 16 | uint32_t(b[at + 3]) << 24;
    };
    width = h.width, height = h.height;
    if (maxPixels > 0 && int64_t(width) * int64_t(height) > maxPixels) return bad("too large");
    const int y0 = h.y0;
    // Map file channels to output channels: Y alone -> 1, else R, G, B -> 3.
    std::map<std::string, int> slot = {{"Y", 0}, {"R", 0}, {"G", 1}, {"B", 2}};
    const bool rgb = h.chans.size() >= 3;
    channels = rgb ? 3 : 1;
    const size_t pixelBytes = h.pixelBytes, table = h.table;
    // An uncompressed file holds every pixel: a header that claims more than the file has is refused first.
    if (table > b.size() || size_t(height) > (b.size() - table) / 8 ||
        (b.size() - table - size_t(height) * 8) / size_t(height) < pixelBytes * size_t(width))
        return bad("offset table");
    pixels.assign(size_t(width) * size_t(height) * size_t(channels), 0.0f);
    for (int line = 0; line < height; ++line) {
        uint64_t off = 0;
        for (int k = 0; k < 8; ++k) off |= uint64_t(b[table + size_t(line) * 8 + size_t(k)]) << (8 * k);
        // (compared by subtraction)
        if (off > b.size() || b.size() - size_t(off) < 8 + pixelBytes * size_t(width)) return bad("scanline");
        const int64_t y64 = int64_t(int32_t(u32(size_t(off)))) - y0;
        if (y64 < 0 || y64 >= height) return bad("scanline y");
        const int y = int(y64);
        size_t p = size_t(off) + 8;
        for (const ExrHeader::Chan& c : h.chans) {
            const auto it = slot.find(c.name);
            const int dst = it == slot.end() || (!rgb && c.name != "Y" && h.chans.size() > 1) ? -1 : it->second;
            for (int x = 0; x < width; ++x) {
                float f;
                if (c.type == 2) {
                    std::memcpy(&f, &b[p], 4);
                    p += 4;
                } else {
                    f = halfToFloat(uint16_t(b[p] | b[p + 1] << 8));
                    p += 2;
                }
                if (dst >= 0 && dst < channels) pixels[(size_t(y) * size_t(width) + size_t(x)) * size_t(channels) + size_t(dst)] = f;
            }
        }
    }
    return true;
}

} // namespace sf
