// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// loadHeightChannel (core/BigImageFormats.h).
#include "core/BigImageFormats.h"

#include "core/MemoryGuard.h"

#include <algorithm>
#include <cstdio>

namespace sf {

namespace {

std::string gigabytes(uint64_t bytes) {
    char b[32];
    std::snprintf(b, sizeof b, "%.1f GB", double(bytes) / double(1ull << 30));
    return b;
}

} // namespace

std::shared_ptr<TiledChannel> loadHeightChannel(const std::string& path, std::string& error, const BigProgress& progress) {
    auto reader = openBigImage(path, error);
    if (!reader) return nullptr;
    const TiledChannel::Depth depth = reader->isFloat() ? TiledChannel::Depth::F32
                                      : reader->bitsPerChannel() == 16 ? TiledChannel::Depth::U16 : TiledChannel::Depth::U8;
    const uint64_t need = TiledChannel::bytesFor(reader->width(), reader->height(), depth);
    const uint64_t avail = availableMemoryBytes(); // (0 = unknown: no check)
    if (avail && need > avail / 10 * 8) {
        error = "This image (" + std::to_string(reader->width()) + " x " + std::to_string(reader->height()) + ", " +
                (depth == TiledChannel::Depth::F32 ? "32-bit float" : depth == TiledChannel::Depth::U16 ? "16-bit" : "8-bit") +
                ") needs " + gigabytes(need) + " of memory and " + gigabytes(avail) + " is free" +
                (std::max(reader->width(), reader->height()) > 16384 ? "; 32K images need a computer with 16 GB of memory or more" : "") +
                ". Close other programs, or use a smaller or 8-bit image";
        return nullptr;
    }
    auto channel = std::make_shared<TiledChannel>();
    if (!channel->load(*reader, 0, need + (need >> 4), error, progress)) return nullptr;
    return channel;
}

} // namespace sf
