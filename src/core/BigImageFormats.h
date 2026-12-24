// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The EXR and TIFF readers behind openBigImage (core/BigImage.h): row streams of one channel at the file's depth.
//   EXR  - scanline or tiled (top level), half or float, any compression tinyexr reads; one channel is delivered (Y, else R,
//          else the first). Half is delivered as float. Every channel is decoded together (the format compresses them
//          so), so an EXR over the memory budget is refused with a message saying to save the height as one channel.
//   TIFF - classic and BigTIFF, either byte order, strips or tiles, none / LZW / Deflate / PackBits compression with the
//          horizontal or floating-point predictor, 8, 16 and 32 bit integer or 16 / 32 bit float samples, 1 sample (grey)
//          or 3 / 4 (luma of the first three; alpha ignored). Rows are decoded one strip or tile row at a time.
// Each returns null with `error` empty when the file is not that format, and null with `error` set when it is but cannot
// be read (damaged, unsupported, too big).
#pragma once

#include "core/BigImage.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

namespace sf {

std::unique_ptr<BigImageReader> openExrBigImage(const std::string& path, std::string& error, const BigImageLimits& limits = {});
std::unique_ptr<BigImageReader> openTiffBigImage(const std::string& path, std::string& error, const BigImageLimits& limits = {});

// Channel 0 of an image file (PNG, EXR, TIFF) at its own depth, in tiles: 8 bit 1 byte a texel, 16 bit 2, float 4. Refused
// with a message that names the size when it needs more than 80% of the free memory (a 32K map wants a 16 GB computer).
std::shared_ptr<TiledChannel> loadHeightChannel(const std::string& path, std::string& error, const BigProgress& progress = {});

// Inflate / LZW / PackBits and the predictors, exposed for tests.
bool tiffLzwDecode(const uint8_t* in, size_t inSize, uint8_t* out, size_t outSize);
bool tiffPackBitsDecode(const uint8_t* in, size_t inSize, uint8_t* out, size_t outSize);

} // namespace sf
