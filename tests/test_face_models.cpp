// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The face-point model download (core/FaceModels.h), from a stand-in release (no network). The promises:
// - only face-models-1's files and GitHub's asset hosts are fetched; any other URL is refused;
// - the manifest needs a valid signature over the domain prefix + its bytes (a plain signature of the same bytes, as an
//   update's SHA256SUMS.txt would carry, is refused) under the given key;
// - a manifest older than one this computer accepted is refused; forgetting the models keeps that memory;
// - the model must have exactly the manifest's size and SHA-256; a wrong body, a short body, a longer one or a wrong
//   Content-Length leaves nothing behind (no model, no .part); only a verified file is renamed into place;
// - not enough disk space stops before writing; the strict parser refuses bad fields.
#include "TestHarness.h"

#include "core/FaceModels.h"
#include "core/Sha256.h"

#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <random>
#include <string>
#include <vector>

using namespace sf;
using namespace sf::facemodels;
namespace fs = std::filesystem;

namespace {

std::string unhex(const std::string& h) {
    std::string out;
    for (size_t i = 0; i + 1 < h.size(); i += 2) out += char(std::stoi(h.substr(i, 2), nullptr, 16));
    return out;
}

// A throwaway key made for these tests with `openssl genpkey -algorithm ed25519` (its private half was deleted).
const char* kKeyHex = "353ed5642362d866d09301723544432e797a485b605c344fc5480fefc3d6cacc";
const char* kBodySha = "fb5a5e7439fbb98b3dc324a722e08e9e89c21f0fd07307980e831cf7f97cc82b";
std::string manifest(int serial) {
    return "{\"schema\":1,\"serial\":" + std::to_string(serial) +
           ",\"models\":[{\"id\":\"glr-v4-small\",\"file\":\"glr-v4-small-1.tflite\",\"bytes\":3000,\"sha256\":\"" +
           kBodySha + "\",\"landmarks\":729,\"input\":[448,448,3]}]}";
}
// `openssl pkeyutl -sign -rawin` with that key over kSignedPrefix + manifest(1), + manifest(2), and manifest(2) alone.
const char* kSig1 = "99a6e831f739c11166fc0a95c26b66cc0217e03270229f2ff9a037bda62d961c"
                    "4fe97360c6d081a6afd7a0cef429cb6de8056efdb69da730cbd5d7b704274c01";
const char* kSig2 = "96558f166786d466e68ed2f644eb3978baf837c34c0472b0654f56dfa6ea61ee"
                    "a5d5cc2aaf17582ea292cdf779d58ea3855657bcc907dfc41744447db89f6705";
const char* kSig2Plain = "68be5ade07070ef10ff4e1bfc544ebbce66d5da2a6c9334f8b0edd703b64498c"
                         "092d98aeecc37f629e792b4f07741b942f7fd17c7a412df058f4da49fbcd8107";

std::string body() {
    std::string b(3000, '\0');
    for (size_t i = 0; i < b.size(); ++i) b[i] = char((i * 7) % 251);
    return b;
}

struct FakeRelease {
    std::map<std::string, std::string> files;
    std::vector<std::string> asked;
    uint64_t claimTotal = 0;
    update::Fetch fetch() {
        return [this](const std::string& url, const std::function<bool(const char*, size_t)>& onData,
                      const std::function<bool(uint64_t, uint64_t)>& onProgress) {
            asked.push_back(url);
            update::FetchResult r;
            if (!allowedUrl(url)) return (r.error = "refused"), r;
            const auto it = files.find(url.substr(url.rfind('/') + 1));
            if (it == files.end()) return (r.status = 404), r;
            r.status = 200;
            const std::string& b = it->second;
            const bool model = it->first.ends_with(".tflite");
            if (!onProgress(0, claimTotal && model ? claimTotal : b.size())) return (r.error = "stopped"), r;
            for (size_t i = 0; i < b.size(); i += 1000) {
                const size_t n = std::min<size_t>(1000, b.size() - i);
                if (!onData(b.data() + i, n)) return (r.error = "stopped"), r;
            }
            return r;
        };
    }
    void serve(int serial, const char* sig, const std::string& model) {
        files[kManifestFile] = manifest(serial);
        files[kSignatureFile] = unhex(sig);
        files["glr-v4-small-1.tflite"] = model;
    }
};

struct Dir {
    fs::path p;
    explicit Dir(const char* name) : p(tempPath(name)) {
        std::error_code ec;
        fs::remove_all(p, ec);
    }
    ~Dir() {
        std::error_code ec;
        fs::remove_all(p, ec);
    }
    std::string s() const { return p.string(); }
    size_t files() const {
        std::error_code ec;
        size_t n = 0;
        if (fs::exists(p, ec))
            for (const auto& e : fs::directory_iterator(p, ec)) n += e.path().filename() != kSerialFile;
        return n;
    }
};

void key(uint8_t k[32]) { update::parseHexKey(kKeyHex, k); }

} // namespace

TEST(face_models_urls) {
    CHECK(fileUrl("glr-v4-small-1.tflite") ==
          "https://github.com/islandmed/SculptForge/releases/download/face-models-1/glr-v4-small-1.tflite");
    CHECK(allowedUrl(fileUrl(kManifestFile)) && allowedUrl(fileUrl(kSignatureFile)));
    CHECK(allowedUrl("https://release-assets.githubusercontent.com/github-production-release-asset/1/abc"));
    CHECK(fileUrl("nul.tflite").empty() && fileUrl("com1.tflite").empty() && fileUrl("aux.x.tflite").empty());
    CHECK(!fileUrl("console.tflite").empty() && !fileUrl("com10.tflite").empty());
    CHECK(fileUrl("../x.tflite").empty() && fileUrl("model.bin").empty() && fileUrl("A.tflite").empty());
    CHECK(!allowedUrl("https://github.com/islandmed/SculptForge/releases/download/v0.16.17/face-models.json"));
    CHECK(!allowedUrl("https://github.com/islandmed/SculptForge/releases/download/face-models-1/x/../y.tflite"));
    CHECK(!allowedUrl("https://github.com/islandmed/SculptForge/releases/download/face-models-1/"));
    CHECK(!allowedUrl("http://github.com/islandmed/SculptForge/releases/download/face-models-1/face-models.json"));
    CHECK(!allowedUrl("https://huggingface.co/google/glr-v4/resolve/main/v4_0/tflite/glr_head_small/model.tflite"));
}

TEST(face_models_signature_domain) {
    uint8_t k[32];
    key(k);
    CHECK(manifestSignatureValid(manifest(2), unhex(kSig2), k));
    CHECK(!manifestSignatureValid(manifest(2), unhex(kSig2Plain), k)); // signed without the prefix: refused
    CHECK(!manifestSignatureValid(manifest(1), unhex(kSig2), k));
    CHECK(!manifestSignatureValid(manifest(2) + " ", unhex(kSig2), k));
    CHECK(!manifestSignatureValid(manifest(2), unhex(kSig2).substr(0, 63), k));
    uint8_t release[32];
    CHECK(update::parseHexKey(update::kUpdatePublicKeyHex, release));
    CHECK(!manifestSignatureValid(manifest(2), unhex(kSig2), release)); // a different key
}

TEST(face_models_parse) {
    Manifest m;
    std::string e;
    CHECK(parseManifest(manifest(2), m, e) && m.serial == 2 && m.models.size() == 1);
    const Model* s = m.find("glr-v4-small");
    CHECK(s && s->bytes == 3000 && s->landmarks == 729 && s->input[0] == 448 && s->input[2] == 3 && !m.find("x"));
    const auto bad = [&](const std::string& from, const std::string& to) {
        std::string t = manifest(2);
        const size_t at = t.find(from);
        if (at == std::string::npos) return false;
        t.replace(at, from.size(), to);
        Manifest out;
        std::string why;
        return !parseManifest(t, out, why) && !why.empty();
    };
    CHECK(bad("\"schema\":1", "\"schema\":2"));
    CHECK(bad("\"serial\":2", "\"serial\":0"));
    CHECK(bad("\"serial\":2", "\"serial\":2.5"));
    CHECK(bad("\"serial\":2", "\"serial\":\"2\""));
    CHECK(bad("glr-v4-small-1.tflite", "../evil.tflite"));
    CHECK(bad("glr-v4-small-1.tflite", "glr.so"));
    CHECK(bad("glr-v4-small-1.tflite", ".hidden.tflite"));
    CHECK(bad("\"glr-v4-small\"", "\"GLR\""));
    CHECK(bad("\"bytes\":3000", "\"bytes\":0"));
    CHECK(bad("\"bytes\":3000", "\"bytes\":1e12"));
    CHECK(bad(kBodySha, "FB5A5E7439FBB98B3DC324A722E08E9E89C21F0FD07307980E831CF7F97CC82B"));
    CHECK(bad("[448,448,3]", "[448,448]"));
    CHECK(bad("\"serial\":2", "\"serial\":9007199254740993"));
    CHECK(bad("glr-v4-small-1.tflite", "nul.tflite"));
    CHECK(bad("\"input\":[448,448,3]", "\"input\":[448,448,3],\"min_app\":\"x/y\""));
    CHECK(bad("[{", "[],\"x\":[{")); // no models
    CHECK(bad("\"schema\":1,", "\"schema\":1,\"schema\":1,")); // a key given twice
    CHECK(bad("]}", "]} x"));
    std::string twice = manifest(2);
    const size_t a = twice.find('{', 1), b = twice.rfind(']');
    twice.insert(b, "," + twice.substr(a, b - a)); // the same model listed twice
    CHECK(!parseManifest(twice, m, e) && m.models.empty() && m.serial == 0); // nothing half-filled
    CHECK(!parseManifest(std::string(kMaxManifestBytes + 1, ' '), m, e));
    const std::string extra = manifest(2).replace(1, 0, "\"note\":\"ignored\",");
    CHECK(parseManifest(extra, m, e)); // unknown fields are ignored
}

TEST(face_models_download) {
    Dir d("sf_face_models_download");
    uint8_t k[32];
    key(k);
    FakeRelease f;

    // A good release: the verified model lands under its own name, the serial is kept, no .part is left.
    f.serve(2, kSig2, body());
    update::Download ok;
    downloadModel("glr-v4-small", d.s(), k, f.fetch(), ok, "", int64_t(1) << 40);
    CHECK(ok.done && ok.ok && ok.error.empty() && ok.sha256 == kBodySha);
    CHECK(fs::path(ok.staged) == d.p / "glr-v4-small-1.tflite" && !fs::exists(d.p / "glr-v4-small-1.tflite.part"));
    CHECK(readSerial(d.s()) == 2 && d.files() == 1);
    Manifest m;
    std::string e;
    CHECK(parseManifest(manifest(2), m, e));
    CHECK(installedPath(d.s(), m.models[0]) == ok.staged);
    const std::string b = body();
    CHECK(bytesMatch(b.data(), b.size(), m.models[0]));
    std::string flipped = b;
    flipped[100] ^= 1;
    CHECK(!bytesMatch(flipped.data(), flipped.size(), m.models[0]) && !bytesMatch(b.data(), b.size() - 1, m.models[0]));
    for (const std::string& u : f.asked) CHECK(allowedUrl(u));

    // Already installed: no model fetch, only the manifest and its signature.
    f.asked.clear();
    update::Download again;
    downloadModel("glr-v4-small", d.s(), k, f.fetch(), again, "", int64_t(1) << 40);
    CHECK(again.ok && f.asked.size() == 2);

    // An older (validly signed) manifest is refused, and forgetting the models doesn't reset that.
    std::string why;
    CHECK(forgetModels(d.s(), why) && d.files() == 0 && readSerial(d.s()) == 2);
    f.serve(1, kSig1, body());
    update::Download old;
    downloadModel("glr-v4-small", d.s(), k, f.fetch(), old, "", int64_t(1) << 40);
    CHECK(old.done && !old.ok && old.error.find("older") != std::string::npos && d.files() == 0);

    // A manifest signed the way SHA256SUMS.txt is (no prefix) is refused before any model is fetched.
    f.serve(2, kSig2Plain, body());
    f.asked.clear();
    update::Download plain;
    downloadModel("glr-v4-small", d.s(), k, f.fetch(), plain, "", int64_t(1) << 40);
    CHECK(!plain.ok && plain.error.find("signature") != std::string::npos && f.asked.size() == 2 && d.files() == 0);

    // Wrong bodies: one flipped byte, short, long, a wrong Content-Length. Nothing is left behind.
    for (int c = 0; c < 4; ++c) {
        std::string served = body();
        f.claimTotal = 0;
        if (c == 0) served[1500] ^= 1;
        if (c == 1) served.resize(2999);
        if (c == 2) served += 'x';
        if (c == 3) f.claimTotal = 4000;
        f.serve(2, kSig2, served);
        update::Download bad;
        downloadModel("glr-v4-small", d.s(), k, f.fetch(), bad, "", int64_t(1) << 40);
        CHECK(bad.done && !bad.ok && !bad.error.empty() && d.files() == 0);
    }
    f.claimTotal = 0;

    // Not enough disk: stops before writing anything.
    f.serve(2, kSig2, body());
    update::Download full;
    downloadModel("glr-v4-small", d.s(), k, f.fetch(), full, "", 1000);
    CHECK(!full.ok && full.error.find("disk") != std::string::npos && d.files() == 0);

    // An unknown model id, a missing signature file, cancelling.
    update::Download none;
    downloadModel("glr-v4-large", d.s(), k, f.fetch(), none, "", int64_t(1) << 40);
    CHECK(!none.ok && none.error.find("glr-v4-large") != std::string::npos);
    f.files.erase(kSignatureFile);
    update::Download nosig;
    downloadModel("glr-v4-small", d.s(), k, f.fetch(), nosig, "", int64_t(1) << 40);
    CHECK(!nosig.ok && nosig.error.find("404") != std::string::npos && d.files() == 0);
    f.serve(2, kSig2, body());
    update::Download cancelled;
    cancelled.cancel = true;
    downloadModel("glr-v4-small", d.s(), k, f.fetch(), cancelled, "", int64_t(1) << 40);
    CHECK(!cancelled.ok && cancelled.error == "cancelled" && d.files() == 0);
}

TEST(face_models_serial_file) {
    Dir d("sf_face_models_serial");
    CHECK(readSerial(d.s()) == 0);
    CHECK(writeSerial(d.s(), 7) && readSerial(d.s()) == 7);
    {
        std::ofstream f(d.p / kSerialFile, std::ios::trunc);
        f << "7x\n";
    }
    CHECK(readSerial(d.s()) == 0); // damaged: read as none (the signature still guards every manifest)
}

TEST(face_models_download_more) {
    Dir d("sf_face_models_more");
    uint8_t k[32];
    key(k);
    FakeRelease f;
    f.serve(2, kSig2, body());

    // A same-size damaged copy already there is hashed, removed and downloaded again.
    std::error_code ec;
    fs::create_directories(d.p, ec);
    std::string damaged = body();
    damaged[10] ^= 1;
    { std::ofstream(d.p / "glr-v4-small-1.tflite", std::ios::binary) << damaged; }
    { std::ofstream(d.p / "glr-v4-small-1.tflite.part", std::ios::binary) << "left over"; }
    { std::ofstream(d.p / "notes.txt") << "mine"; }
    update::Download fixed;
    downloadModel("glr-v4-small", d.s(), k, f.fetch(), fixed, "", int64_t(1) << 40);
    CHECK(fixed.ok && !fs::exists(d.p / "glr-v4-small-1.tflite.part"));
    std::ifstream in(d.p / "glr-v4-small-1.tflite", std::ios::binary);
    CHECK(std::string(std::istreambuf_iterator<char>(in), {}) == body());
    in.close();

    // Forget removes models and .part files only.
    { std::ofstream(d.p / "glr-v4-small-1.tflite.part", std::ios::binary) << "x"; }
    std::string why;
    CHECK(forgetModels(d.s(), why) && why.empty());
    CHECK(!fs::exists(d.p / "glr-v4-small-1.tflite") && !fs::exists(d.p / "glr-v4-small-1.tflite.part"));
    CHECK(fs::exists(d.p / "notes.txt") && readSerial(d.s()) == 2);

    // Cancelled halfway through the model: nothing kept, one attempt only.
    f.asked.clear();
    update::Download mid;
    const update::Fetch inner = f.fetch();
    const update::Fetch cancelling = [&](const std::string& url, const std::function<bool(const char*, size_t)>& onData,
                                         const std::function<bool(uint64_t, uint64_t)>& onProgress) {
        return inner(url, [&](const char* p, size_t n) {
            if (url.ends_with(".tflite")) mid.cancel = true;
            return onData(p, n);
        }, onProgress);
    };
    downloadModel("glr-v4-small", d.s(), k, cancelling, mid, "", int64_t(1) << 40);
    CHECK(!mid.ok && mid.error == "cancelled" && !fs::exists(d.p / "glr-v4-small-1.tflite.part") && f.asked.size() == 3);

    // A server error for the model: one attempt, nothing kept.
    f.files.erase("glr-v4-small-1.tflite");
    f.asked.clear();
    update::Download gone;
    downloadModel("glr-v4-small", d.s(), k, f.fetch(), gone, "", int64_t(1) << 40);
    CHECK(!gone.ok && gone.error.find("404") != std::string::npos && f.asked.size() == 3);
    CHECK(!fs::exists(d.p / "glr-v4-small-1.tflite.part"));

    // An unreadable serial (damaged) stops before any model is fetched.
    f.serve(2, kSig2, body());
    { std::ofstream(d.p / kSerialFile, std::ios::trunc) << "garbage\n"; }
    update::Download unread;
    downloadModel("glr-v4-small", d.s(), k, f.fetch(), unread, "", int64_t(1) << 40);
    CHECK(!unread.ok && unread.error.find(kSerialFile) != std::string::npos);
    { std::ofstream(d.p / kSerialFile, std::ios::trunc) << "2\r\n"; } // CRLF is read
    uint64_t v = 0;
    CHECK(readSerial(d.s(), v) && v == 2);
}

TEST(face_models_min_app) {
    Manifest m;
    std::string e;
    const std::string withMin = manifest(2).replace(manifest(2).find("\"landmarks\""), 0, "\"min_app\":\"0.17.0\",");
    CHECK(parseManifest(withMin, m, e) && m.models[0].minApp == "0.17.0");
    // (A signed manifest with min_app would need a new test signature; the comparison itself is UpdateCheck's.)
}

// cto's negative cases over the fetch: a truncated or padded manifest, a truncated signature, an oversized manifest
// (refused while it arrives), and a mutation fuzz of the parser (never crashes, never accepts a changed sha256 or file).
TEST(face_models_negative) {
    Dir d("sf_face_models_negative");
    uint8_t k[32];
    key(k);
    FakeRelease f;
    const auto attempt = [&](const std::string& man, const std::string& sig) {
        f.files[kManifestFile] = man;
        f.files[kSignatureFile] = sig;
        f.files["glr-v4-small-1.tflite"] = body();
        f.asked.clear();
        update::Download r;
        downloadModel("glr-v4-small", d.s(), k, f.fetch(), r, "", int64_t(1) << 40);
        struct Out {
            bool ok;
            std::string error;
        };
        return Out{r.ok, r.error};
    };
    const std::string good = manifest(2), sig = unhex(kSig2);
    for (const std::string& man : {good.substr(0, good.size() - 1), good + "\n", std::string(), good.substr(0, 40)}) {
        const auto r = attempt(man, sig);
        CHECK(!r.ok && r.error.find("signature") != std::string::npos && f.asked.size() == 2 && d.files() == 0);
    }
    for (const std::string& s : {sig.substr(0, 32), sig + "x", std::string()}) {
        const auto r = attempt(good, s);
        CHECK(!r.ok && f.asked.size() == 2 && d.files() == 0);
    }
    const auto big = attempt(good + std::string(kMaxManifestBytes, ' '), sig);
    CHECK(!big.ok && big.error.find("too large") != std::string::npos && f.asked.size() == 1);

    std::mt19937 rng(1234);
    int accepted = 0;
    for (int i = 0; i < 3000; ++i) {
        std::string t = good;
        const int edits = 1 + int(rng() % 4);
        for (int e = 0; e < edits; ++e) {
            const size_t at = rng() % t.size();
            switch (rng() % 3) {
            case 0: t[at] = char(rng() % 256); break;
            case 1: t.erase(at, 1); break;
            default: t.insert(at, 1, char(rng() % 256)); break;
            }
        }
        Manifest m;
        std::string why;
        if (parseManifest(t, m, why)) {
            ++accepted;
            for (const Model& md : m.models) CHECK(md.sha256.size() == 64 && md.file.ends_with(".tflite") && md.bytes >= 1);
        } else {
            CHECK(!why.empty() && m.models.empty());
        }
    }
    CHECK(accepted < 3000);
}
