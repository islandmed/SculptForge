// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// An EXR written by tinyexr itself: the seed for the fuzz (tests/fuzz/fuzz_parsers.cpp) and the lying-chunk tests
// (tests/test_malformed_files.cpp) of the readers that call tinyexr.
#pragma once

#include "tinyexr.h"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace sf::test {

// Any compression, half or float channels on disk (`pixelType` is what the file stores): `channels` 1, 3 or 4, 9 x 7 pixels. Empty on failure.
inline std::string tinyexrSeed(int channels, int compression, int pixelType) {
    const int w = 9, h = 7;
    std::vector<std::vector<float>> planes(static_cast<size_t>(channels), std::vector<float>(static_cast<size_t>(w) * h));
    for (int c = 0; c < channels; ++c)
        for (size_t i = 0; i < planes[size_t(c)].size(); ++i) planes[size_t(c)][i] = float((i * 7 + size_t(c) * 3) % 13) * 0.1f - 0.2f;
    EXRHeader header;
    InitEXRHeader(&header);
    EXRImage image;
    InitEXRImage(&image);
    header.compression_type = compression;
    image.num_channels = channels;
    image.width = w;
    image.height = h;
    // Channel order on disk is alphabetical: A, B, G, R (the planes run R, G, B, A, so reversed).
    std::vector<float*> ptrs(static_cast<size_t>(channels));
    for (int c = 0; c < channels; ++c) ptrs[size_t(c)] = planes[size_t(channels - 1 - c)].data();
    image.images = reinterpret_cast<unsigned char**>(ptrs.data());
    std::vector<EXRChannelInfo> info(static_cast<size_t>(channels));
    static const char* names3[] = {"B", "G", "R"};
    static const char* names4[] = {"A", "B", "G", "R"};
    for (int c = 0; c < channels; ++c) {
        std::snprintf(info[size_t(c)].name, sizeof(info[size_t(c)].name), "%s", channels == 1 ? "R" : channels == 3 ? names3[c] : names4[c]);
        info[size_t(c)].pixel_type = TINYEXR_PIXELTYPE_FLOAT;
        info[size_t(c)].x_sampling = info[size_t(c)].y_sampling = 1;
    }
    std::vector<int> pixelTypes(static_cast<size_t>(channels), TINYEXR_PIXELTYPE_FLOAT), requested(static_cast<size_t>(channels), pixelType);
    header.num_channels = channels;
    header.channels = info.data();
    header.pixel_types = pixelTypes.data();
    header.requested_pixel_types = requested.data();
    unsigned char* mem = nullptr;
    const char* err = nullptr;
    const size_t n = SaveEXRImageToMemory(&image, &header, &mem, &err);
    if (n == 0) {
        if (err) FreeEXRErrorMessage(err);
        return {};
    }
    std::string out(reinterpret_cast<const char*>(mem), n);
    std::free(mem);
    return out;
}


} // namespace sf::test
