// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The face-point models for Head from face (core/FaceFit.h): fetched on the user's click, after the one-line consent,
// from ONE release of our own repository (tag face-models-1), never at startup or in the background. What it trusts:
//   1. Files come only from https://github.com/islandmed/SculptForge/releases/download/face-models-1/<file>, and a
//      redirect only to GitHub's release asset hosts (the app's Fetch is ai::httpGetRestricted with allowedUrl).
//   2. face-models.json must carry a valid Ed25519 signature (face-models.json.sig) under the updater's compiled-in
//      key (update::kUpdatePublicKeyHex) over kSignedPrefix + the file's exact bytes, so an update signature can never
//      pass for a manifest or the other way round.
//   3. The manifest's serial must not be below the highest one this computer has accepted (stored next to the models).
//   4. The model's size and SHA-256 must be the manifest's. It downloads to "<file>.part" (always from byte 0: no
//      resume) and only a verified file is renamed into place; nothing ever loads a .part.
// One attempt per click; any doubt removes what was written and says why. Nothing is uploaded, nothing is counted.
#pragma once

#include "core/SelfUpdate.h"

#include <cstdint>
#include <string>
#include <vector>

namespace sf::facemodels {

inline constexpr const char* kReleaseTag = "face-models-1";
inline constexpr const char* kManifestFile = "face-models.json";
inline constexpr const char* kSignatureFile = "face-models.json.sig";
inline constexpr const char* kSignedPrefix = "sculptforge-face-models-v1\n";
inline constexpr const char* kSerialFile = "face-models.serial";
inline constexpr size_t kMaxManifestBytes = 64 * 1024;
inline constexpr uint64_t kMaxModelBytes = uint64_t(1750) << 20; // the large model is 1.59 GB
inline constexpr uint64_t kDiskMargin = uint64_t(64) << 20;      // left free after the model

struct Model {
    std::string id;   // "glr-v4-small"
    std::string file; // "glr-v4-small-1.tflite"
    uint64_t bytes = 0;
    std::string sha256; // lowercase hex
    int landmarks = 0;  // 729
    int input[3] = {0, 0, 0};
    std::string minApp; // "" = any
};

struct Manifest {
    int schema = 0;
    uint64_t serial = 0;
    std::vector<Model> models;
    const Model* find(const std::string& id) const;
};

// https://github.com/islandmed/SculptForge/releases/download/face-models-1/<file>; "" for an unsafe name.
std::string fileUrl(const std::string& file);
// The only URLs a face-model fetch may touch: face-models-1's files and GitHub's release asset hosts.
bool allowedUrl(const std::string& url);

// Over kSignedPrefix + manifest (64 raw signature bytes).
bool manifestSignatureValid(const std::string& manifest, const std::string& signature, const uint8_t key[32]);
// Strict: schema 1, a serial >= 1, 1-8 models with unique safe ids and files (^[a-z0-9][a-z0-9.-]*\.tflite$, no ".."),
// 1..kMaxModelBytes bytes, 64 lowercase hex digits. Unknown fields are ignored.
bool parseManifest(const std::string& text, Manifest& out, std::string& error);

// The highest serial accepted in `dir`: true with 0 when there is none yet; false when it exists but can't be read
// (then nothing is downloaded: an unreadable serial must not let an older list back in). Writing replaces it atomically
// and reads it back.
bool readSerial(const std::string& dir, uint64_t& serial);
uint64_t readSerial(const std::string& dir); // 0 when none or unreadable (tests, status)
bool writeSerial(const std::string& dir, uint64_t serial);

// <dir>/<file> when that file exists with the manifest's size (the hash is checked again where it's loaded).
std::string installedPath(const std::string& dir, const Model& m);
// The SHA-256 of the bytes that will be parsed, against the manifest's.
bool bytesMatch(const void* data, size_t size, const Model& m);

// Fetches the manifest and its signature, checks them, then downloads model `id` into `dir`. On success
// `out.staged` is the verified file's path. A copy already in `dir` is hashed and kept when it matches, else replaced.
// A model whose min_app is newer than `appVersion` is refused ("" skips that check). `freeBytes` (tests) replaces the
// disk's free space when set. The loader must hash the bytes it parses (bytesMatch) from a private copy or a mapping
// no one else can write: this check alone can't stop a file changing after it.
void downloadModel(const std::string& id, const std::string& dir, const uint8_t key[32], const update::Fetch& fetch,
                   update::Download& out, const std::string& appVersion = "", int64_t freeBytes = -1);

// "Forget the face models" (the setting's button): removes every model and .part from `dir`. The serial stays, so
// forgetting never lets an older model list back in.
bool forgetModels(const std::string& dir, std::string& error);

} // namespace sf::facemodels
