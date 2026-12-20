// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/FaceModels.h"

#include "core/Ed25519.h"
#include "core/Json.h"
#include "core/Sha256.h"
#include "core/UpdateCheck.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <vector>

namespace sf::facemodels {

namespace fs = std::filesystem;
using update::Download;
using update::Fetch;
using update::FetchResult;

namespace {

constexpr const char* kPrefix = "https://github.com/islandmed/SculptForge/releases/download/";

fs::path fsPath(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
std::string pathString(const fs::path& p) {
    const std::u8string u = p.u8string();
    return std::string(u.begin(), u.end());
}

bool lowerAlnum(char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'); }

bool safeId(const std::string& s) {
    return !s.empty() && s.size() <= 40 && lowerAlnum(s[0]) &&
           std::all_of(s.begin(), s.end(), [](char c) { return lowerAlnum(c) || c == '-'; });
}

// Windows opens a device, not a file, for these stems (also with any extension after them: "nul.x.tflite").
bool windowsDevice(const std::string& s) {
    const std::string stem = s.substr(0, s.find('.'));
    for (const char* d : {"con", "prn", "aux", "nul", "conin$", "conout$"})
        if (stem == d) return true;
    return stem.size() == 4 && (stem.compare(0, 3, "com") == 0 || stem.compare(0, 3, "lpt") == 0) &&
           stem[3] >= '0' && stem[3] <= '9';
}

// ^[a-z0-9][a-z0-9.-]*\.tflite$, at most 64 characters, no "..", no Windows device name.
bool safeFile(const std::string& s) {
    const std::string ext = ".tflite";
    return s.size() > ext.size() && !windowsDevice(s) && s.size() <= 64 && lowerAlnum(s[0]) && s.find("..") == std::string::npos &&
           s.compare(s.size() - ext.size(), ext.size(), ext) == 0 &&
           std::all_of(s.begin(), s.end(), [](char c) { return lowerAlnum(c) || c == '.' || c == '-'; });
}

bool hex64(const std::string& s) {
    return s.size() == 64 && std::all_of(s.begin(), s.end(), [](char c) {
               return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
           });
}

// A whole number in [lo, hi] (JSON numbers are doubles: exact up to 2^53).
bool wholeNumber(const Json& j, double lo, double hi, double& out) {
    if (!j.isNumber()) return false;
    const double v = j.asNumber();
    if (!std::isfinite(v) || v != std::floor(v) || v < lo || v > hi) return false;
    out = v;
    return true;
}

bool fetchSmall(const Fetch& fetch, const std::string& url, size_t cap, Download& d, std::string& out) {
    out.clear();
    bool tooBig = false;
    const FetchResult r = fetch(
        url,
        [&](const char* data, size_t n) {
            if (n > cap - out.size()) return !(tooBig = true);
            out.append(data, n);
            return !d.cancel.load();
        },
        [&](uint64_t, uint64_t total) {
            if (total > cap) return !(tooBig = true);
            return !d.cancel.load();
        });
    const std::string name = url.substr(url.rfind('/') + 1);
    if (d.cancel) d.error = "cancelled";
    else if (tooBig) d.error = name + " is too large";
    else if (!r.error.empty()) d.error = r.error;
    else if (r.status != 200) d.error = "the server answered " + std::to_string(r.status) + " for " + name;
    return d.error.empty();
}

} // namespace

const Model* Manifest::find(const std::string& id) const {
    for (const Model& m : models)
        if (m.id == id) return &m;
    return nullptr;
}

std::string fileUrl(const std::string& file) {
    if (file != kManifestFile && file != kSignatureFile && !safeFile(file)) return {};
    return std::string(kPrefix) + kReleaseTag + "/" + file;
}

bool allowedUrl(const std::string& url) {
    const std::string own = std::string(kPrefix) + kReleaseTag + "/";
    if (url.compare(0, own.size(), own) == 0) {
        const std::string file = url.substr(own.size());
        return !file.empty() && fileUrl(file) == url;
    }
    return update::isReleaseAssetHostUrl(url);
}

bool manifestSignatureValid(const std::string& manifest, const std::string& signature, const uint8_t key[32]) {
    if (signature.size() != 64 || manifest.empty()) return false;
    const std::string message = std::string(kSignedPrefix) + manifest;
    return ed25519Verify(reinterpret_cast<const uint8_t*>(signature.data()), message.data(), message.size(), key);
}

namespace {
bool parseInto(const std::string& text, Manifest& out, std::string& error);
}

bool parseManifest(const std::string& text, Manifest& out, std::string& error) {
    Manifest m;
    if (!parseInto(text, m, error)) {
        out = Manifest();
        return false;
    }
    out = std::move(m);
    return true;
}

namespace {
bool parseInto(const std::string& text, Manifest& out, std::string& error) {
    if (text.size() > kMaxManifestBytes) return (error = "the model list is too large"), false;
    Json j;
    if (!Json::parseStrict(text, j, error)) return (error = "the model list isn't valid JSON: " + error), false;
    if (!j.isObject()) return (error = "the model list isn't an object"), false;
    double v = 0;
    if (!wholeNumber(j["schema"], 1, 1, v)) return (error = "the model list's schema isn't 1"), false;
    out.schema = 1;
    if (!wholeNumber(j["serial"], 1, 9007199254740991.0, v)) return (error = "the model list has no valid serial"), false;
    out.serial = uint64_t(v);
    const Json& models = j["models"];
    if (!models.isArray() || models.size() < 1 || models.size() > 8) return (error = "the model list needs 1-8 models"), false;
    std::set<std::string> ids, files;
    for (const Json& e : models.items()) {
        Model m;
        if (!e.isObject() || !e["id"].isString() || !e["file"].isString() || !e["sha256"].isString())
            return (error = "a model entry lacks id, file or sha256"), false;
        m.id = e["id"].asString();
        m.file = e["file"].asString();
        m.sha256 = e["sha256"].asString();
        if (!safeId(m.id)) return (error = "a model id isn't safe"), false;
        if (!safeFile(m.file)) return (error = "model " + m.id + " has an unsafe file name"), false;
        if (!hex64(m.sha256)) return (error = "model " + m.id + " has no valid sha256"), false;
        if (!wholeNumber(e["bytes"], 1, double(kMaxModelBytes), v)) return (error = "model " + m.id + " has no valid size"), false;
        m.bytes = uint64_t(v);
        if (e.has("landmarks")) {
            if (!wholeNumber(e["landmarks"], 1, 100000, v)) return (error = "model " + m.id + " has a bad landmark count"), false;
            m.landmarks = int(v);
        }
        if (e.has("input")) {
            const Json& in = e["input"];
            if (!in.isArray() || in.size() != 3) return (error = "model " + m.id + " has a bad input shape"), false;
            for (int k = 0; k < 3; ++k) {
                if (!wholeNumber(in[size_t(k)], 1, 8192, v)) return (error = "model " + m.id + " has a bad input shape"), false;
                m.input[k] = int(v);
            }
        }
        if (e.has("min_app")) {
            if (!e["min_app"].isString() || !update::safeVersion(e["min_app"].asString()))
                return (error = "model " + m.id + " has a bad min_app"), false;
            m.minApp = e["min_app"].asString();
        }
        if (!ids.insert(m.id).second || !files.insert(m.file).second)
            return (error = "model " + m.id + " is listed twice"), false;
        out.models.push_back(std::move(m));
    }
    return true;
}
} // namespace

bool readSerial(const std::string& dir, uint64_t& serial) {
    serial = 0;
    const fs::path p = fsPath(dir) / kSerialFile;
    std::error_code ec;
    if (!fs::exists(p, ec)) return !ec; // none yet (an error asking is not "none")
    std::ifstream f(p, std::ios::binary);
    std::string s;
    if (!f || !std::getline(f, s)) return false;
    if (!s.empty() && s.back() == '\r') s.pop_back();
    if (s.empty() || s.size() > 16) return false;
    for (char c : s) {
        if (c < '0' || c > '9') return false;
        serial = serial * 10 + uint64_t(c - '0');
    }
    return true;
}

uint64_t readSerial(const std::string& dir) {
    uint64_t v = 0;
    return readSerial(dir, v) ? v : 0;
}

bool writeSerial(const std::string& dir, uint64_t serial) {
    std::error_code ec;
    fs::create_directories(fsPath(dir), ec);
    const fs::path tmp = fsPath(dir) / (std::string(kSerialFile) + ".tmp"), dst = fsPath(dir) / kSerialFile;
    bool written = false;
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        f << serial << '\n';
        f.flush();
        f.close();
        written = !f.fail();
    }
    uint64_t back = 0;
    std::ifstream check(tmp, std::ios::binary);
    std::string line;
    written = written && check && std::getline(check, line) && line == std::to_string(serial);
    check.close();
    if (written) fs::rename(tmp, dst, ec);
    if (!written || ec) {
        fs::remove(tmp, ec);
        return false;
    }
    return readSerial(dir, back) && back == serial;
}

std::string installedPath(const std::string& dir, const Model& m) {
    if (!safeFile(m.file)) return {};
    const fs::path p = fsPath(dir) / m.file;
    std::error_code ec;
    const fs::file_status st = fs::symlink_status(p, ec);
    if (ec || !fs::is_regular_file(st)) return {};
    if (fs::file_size(p, ec) != m.bytes || ec) return {};
    return pathString(p);
}

bool bytesMatch(const void* data, size_t size, const Model& m) {
    return data && size == m.bytes && sha256Hex(data, size) == m.sha256;
}

namespace {
bool fileMatches(const std::string& path, const Model& m) {
    std::ifstream f(fsPath(path), std::ios::binary);
    if (!f) return false;
    Sha256 h;
    std::vector<char> buf(1 << 20);
    uint64_t total = 0;
    while (f) {
        f.read(buf.data(), std::streamsize(buf.size()));
        const std::streamsize n = f.gcount();
        if (n <= 0) break;
        h.update(buf.data(), size_t(n));
        total += uint64_t(n);
    }
    return !f.bad() && total == m.bytes && h.hex() == m.sha256;
}
} // namespace

void downloadModel(const std::string& id, const std::string& dir, const uint8_t key[32], const Fetch& fetch,
                   Download& d, const std::string& appVersion, int64_t freeBytes) {
    struct Done {
        Download& d;
        ~Done() { d.done = true; }
    } done{d};
    d.done = false;
    d.ok = false;
    d.error.clear();
    d.staged.clear();
    d.sha256.clear();
    d.received = 0;
    d.total = 0;

    std::string manifest, sig;
    if (!fetchSmall(fetch, fileUrl(kManifestFile), kMaxManifestBytes, d, manifest) ||
        !fetchSmall(fetch, fileUrl(kSignatureFile), 1024, d, sig))
        return;
    if (!manifestSignatureValid(manifest, sig, key)) {
        d.error = "the model list's signature doesn't match: nothing was downloaded";
        return;
    }
    Manifest list;
    std::string why;
    if (!parseManifest(manifest, list, why)) {
        d.error = why;
        return;
    }
    uint64_t seen = 0;
    if (!readSerial(dir, seen)) {
        d.error = "can't read " + std::string(kSerialFile) + " in " + dir + ": nothing was downloaded";
        return;
    }
    if (list.serial < seen) {
        d.error = "the model list is older than one this computer already has: nothing was downloaded";
        return;
    }
    if (list.serial > seen && !writeSerial(dir, list.serial)) {
        d.error = "can't write to " + dir;
        return;
    }
    const Model* m = list.find(id);
    if (!m) {
        d.error = "the model list has no " + id;
        return;
    }
    if (!m->minApp.empty() && !appVersion.empty() && compareVersions(appVersion, m->minApp) < 0) {
        d.error = "this face model needs SculptForge " + m->minApp + " or newer";
        return;
    }
    d.sha256 = m->sha256;
    if (const std::string have = installedPath(dir, *m); !have.empty()) {
        // Already here: hashed again (the loader hashes the bytes it parses once more); a damaged copy is replaced.
        if (fileMatches(have, *m)) {
            d.staged = have;
            d.ok = true;
            return;
        }
        std::error_code rm;
        fs::remove(fsPath(have), rm);
    }

    const fs::path folder = fsPath(dir), part = folder / (m->file + ".part"), dst = folder / m->file;
    std::error_code ec;
    fs::create_directories(folder, ec);
    fs::remove(part, ec); // always from byte 0
    if (fs::exists(part, ec)) {
        d.error = "can't replace " + pathString(part);
        return;
    }
    uint64_t avail = UINT64_MAX; // unknown: the write itself fails when the disk fills
    if (freeBytes >= 0) {
        avail = uint64_t(freeBytes);
    } else {
        std::error_code sec;
        const fs::space_info sp = fs::space(folder, sec);
        if (!sec && sp.available != static_cast<std::uintmax_t>(-1)) avail = uint64_t(sp.available);
    }
    if (avail < m->bytes + kDiskMargin) {
        d.error = "not enough free disk space for the face model (" +
                  std::to_string((m->bytes + kDiskMargin + (1 << 20) - 1) >> 20) + " MB needed)";
        return;
    }
    std::ofstream out(part, std::ios::binary | std::ios::trunc);
    if (!out) {
        d.error = "can't write to " + dir;
        return;
    }
    Sha256 hash;
    uint64_t received = 0;
    bool tooBig = false, writeFailed = false;
    d.total = m->bytes;
    const FetchResult r = fetch(
        fileUrl(m->file),
        [&](const char* data, size_t n) {
            if (n > m->bytes - received) return !(tooBig = true);
            out.write(data, std::streamsize(n));
            if (!out) return !(writeFailed = true);
            hash.update(data, n);
            received += n;
            d.received = received;
            return !d.cancel.load();
        },
        [&](uint64_t, uint64_t total) {
            if (total > m->bytes) return !(tooBig = true);
            return !d.cancel.load();
        });
    out.close();
    if (d.cancel) d.error = "cancelled";
    else if (tooBig) d.error = "the face model isn't the size the model list says: nothing was kept";
    else if (writeFailed || !out) d.error = "couldn't write the face model (is the disk full?)";
    else if (!r.error.empty()) d.error = r.error;
    else if (r.status != 200) d.error = "the server answered " + std::to_string(r.status) + " for " + m->file;
    else if (received != m->bytes) d.error = "the download was cut short";
    else if (hash.hex() != m->sha256) d.error = "the face model doesn't match the model list's checksum: nothing was kept";
    if (d.error.empty()) {
        fs::rename(part, dst, ec);
        if (ec) d.error = "can't write to " + dir;
    }
    if (!d.error.empty()) {
        fs::remove(part, ec);
        return;
    }
    d.staged = pathString(dst);
    d.ok = true;
}

bool forgetModels(const std::string& dir, std::string& error) {
    error.clear();
    std::error_code ec;
    const fs::path folder = fsPath(dir);
    if (!fs::exists(folder, ec)) {
        if (ec) error = "couldn't read " + dir;
        return !ec;
    }
    bool ok = true;
    fs::directory_iterator it(folder, ec), end;
    for (; !ec && it != end; it.increment(ec)) {
        const std::string name = pathString(it->path().filename());
        if (!name.ends_with(".tflite") && !name.ends_with(".tflite.part")) continue; // the serial stays
        std::error_code rm;
        if (!fs::remove(it->path(), rm) || rm) {
            ok = false;
            error = "couldn't remove " + name;
        }
    }
    if (ec) return (error = "couldn't read " + dir), false;
    return ok;
}

} // namespace sf::facemodels
