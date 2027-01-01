// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/PickedFile.h"

#include "io/BridgeProtocol.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>
#include <string_view>
#include <vector>

namespace sf::dialogs {

namespace {

std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    return s;
}

uint32_t u16(std::string_view b, size_t at) { return uint8_t(b[at]) | uint32_t(uint8_t(b[at + 1])) << 8; }
uint32_t u32(std::string_view b, size_t at) { return u16(b, at) | u16(b, at + 2) << 16; }

// A ZIP: ours or a USDZ package, by its first entry (both are written that way).
std::string zipKind(std::string_view b) {
    if (b.size() < 30) return {};
    const size_t nameLen = u16(b, 26), dataAt = 30 + nameLen + u16(b, 28);
    if (b.size() < dataAt) return {};
    const std::string first = lower(std::string(b.substr(30, nameLen)));
    if (first == "manifest.json") return b.substr(dataAt, 65536).find("\"SculptForge project\"") != b.npos ? "sfproj" : "";
    for (const char* usd : {".usda", ".usdc", ".usd"})
        if (first.ends_with(usd)) return "usdz";
    return {};
}

// Formats that begin with bytes of their own: these are believed over the name's ending.
std::string signedKind(std::string_view b) {
    if (b.starts_with(std::string_view("PK\3\4", 4))) return zipKind(b);
    if (b.starts_with("SFDETAIL")) return "sfdetail";
    if (b.starts_with("glTF")) return "glb";
    if (b.starts_with("Kaydara FBX Binary")) return "fbx";
    if (b.starts_with("ply\n") || b.starts_with("ply\r")) return "ply";
    if (b.starts_with(bridgefile::kMagic)) return std::string(bridgefile::kExtLower).substr(1);
    if (b.starts_with("#usda")) return "usda";
    if (b.starts_with("PXR-USDC")) return "usd"; // (its loader says how to save it as text)
    return {};
}

// OBJ has no signature: every line must be an OBJ line, one of them a vertex. A last line cut off by the head is not judged.
bool looksLikeObj(std::string_view b) {
    if (b.starts_with("\xEF\xBB\xBF")) b.remove_prefix(3);
    if (b.find('\0') != b.npos) return false;
    static constexpr std::string_view kWords[] = {"v", "vn", "vt", "vp", "f", "l", "p", "o", "g", "s", "mtllib", "usemtl",
                                                "bevel", "lod", "usemap", "maplib", "c_interp", "d_interp", "shadow_obj", "trace_obj"};
    bool vertex = false, continues = false; // (a line that ends in a backslash goes on in the next)
    std::istringstream in{std::string(b)};
    for (std::string line; std::getline(in, line);) {
        if (in.eof() && b.size() >= kPickedHeadBytes) break;
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        const bool part = continues;
        continues = line.ends_with('\\');
        if (part) continue;
        std::istringstream words(line);
        std::string word;
        if (!(words >> word) || word[0] == '#') continue;
        if (std::find(std::begin(kWords), std::end(kWords), word) == std::end(kWords)) return false;
        double x, y, z;
        if (word == "v") {
            if (!(words >> x >> y >> z)) return false;
            vertex = true;
        }
    }
    return vertex;
}

// The rest: only asked when the name's ending says nothing.
std::string likelyKind(std::string_view b, uint64_t size) {
    if (b.starts_with("\x89PNG")) return "png";
    if (b.starts_with("\xFF\xD8\xFF")) return "jpg";
    if (b.starts_with("GIF8")) return "gif";
    if (b.starts_with("8BPS")) return "psd";
    if (b.starts_with("BM") && b.size() >= 6 && u32(b, 2) == size) return "bmp";
    if (b.starts_with("#?RADIANCE") || b.starts_with("#?RGBE")) return "hdr";
    if (b.starts_with(std::string_view("\x76\x2f\x31\x01", 4))) return "exr";
    if (b.size() >= 84 && u32(b, 80) > 0 && 84 + uint64_t(u32(b, 80)) * 50 == size) return "stl"; // (as StlIO: the size decides)
    const size_t text = b.find_first_not_of(" \t\r\n");
    if (text == b.npos) return {};
    if (b.substr(text).starts_with("solid") && b.find("facet") != b.npos) return "stl";
    if (b[text] == '{' && b.find("\"asset\"") != b.npos) return "gltf";
    return looksLikeObj(b) ? "obj" : "";
}

// Another app's name for the file: its last part only, nothing a path or a shell could trip over, never hidden, not endless.
std::string safeName(std::string n) {
    n = n.substr(n.find_last_of('/') + 1);
    for (char& c : n)
        if (uint8_t(c) < 32 || c == 127 || std::string_view("\\:*?\"<>|").find(c) != std::string_view::npos) c = '_';
    n.erase(0, std::min(n.find_first_not_of(". "), n.size()));
    while (!n.empty() && (n.back() == '.' || n.back() == ' ')) n.pop_back();
    return n;
}

void cutTo(std::string& s, size_t most) {
    if (s.size() <= most) return;
    while (most > 0 && (uint8_t(s[most]) & 0xC0) == 0x80) --most; // (never half a character)
    s.resize(most);
}

bool sameContent(const std::filesystem::path& a, const std::filesystem::path& b) {
    std::error_code ea, eb;
    if (std::filesystem::file_size(a, ea) != std::filesystem::file_size(b, eb) || ea || eb) return false;
    std::ifstream fa(a, std::ios::binary), fb(b, std::ios::binary);
    std::vector<char> ba(1 << 16), bb(1 << 16);
    while (fa && fb) {
        fa.read(ba.data(), std::streamsize(ba.size()));
        fb.read(bb.data(), std::streamsize(bb.size()));
        if (fa.gcount() != fb.gcount() || !std::equal(ba.begin(), ba.begin() + fa.gcount(), bb.begin())) return false;
    }
    return fa.eof() && fb.eof();
}

} // namespace

PickedFile pickedFile(const std::string& shown, std::span<const uint8_t> head, uint64_t size, const std::string& patterns) {
    if (size == 0) return {{}, kPickedEmpty};
    std::vector<std::string> opens;
    std::istringstream list(lower(patterns));
    for (std::string e; std::getline(list, e, ';');)
        if (!e.empty() && e != "*") opens.push_back(e);
    const auto accepts = [&](const std::string& e) { return !e.empty() && std::find(opens.begin(), opens.end(), e) != opens.end(); };
    const auto sameLoader = [](const std::string& a, const std::string& b) {
        const auto family = [](const std::string& e) { return e == "gltf" ? "glb" : e == "usda" ? "usd" : e; };
        return family(a) == family(b);
    };

    std::string stem = safeName(shown), ending;
    if (const size_t dot = stem.find_last_of('.'); dot != std::string::npos && stem.size() - dot <= 24) { // (longer: no ending)
        ending = stem.substr(dot);
        stem.resize(dot);
    }
    std::string kind = ending.empty() ? std::string() : lower(ending.substr(1));
    const auto named = [&](const std::string& s, const std::string& end) {
        std::string n = s.empty() ? "picked" : s;
        cutTo(n, 120 - end.size());
        return PickedFile{n + end, nullptr};
    };

    const std::string_view bytes(reinterpret_cast<const char*>(head.data()), head.size());
    const std::string whole = stem + ending;
    if (const std::string is = signedKind(bytes); accepts(is)) {
        if (accepts(kind)) return named(stem, sameLoader(kind, is) ? ending : "." + is);
        return named(whole, "." + is);
    }
    if (accepts(kind)) return named(stem, ending);
    if (const std::string is = likelyKind(bytes, size); accepts(is)) return named(whole, "." + is);
    if (accepts("obj")) return {{}, kPickedUnknown};                          // the model dialogs: every kind was looked for
    if (opens.empty() || !ending.empty()) return named(stem, ending);          // its loader answers
    if (opens.size() == 1 && opens[0] != "sfproj") return named(stem, "." + opens[0]); // a dialog for one kind
    return {{}, kPickedUnknown};
}

Keep keepChoice(bool sameContent, bool saveWritesBack, bool takenNow) {
    if (sameContent) return Keep::Same;
    return saveWritesBack || takenNow ? Keep::Number : Keep::Replace;
}

bool saveWritesBack(const std::string& name) {
    const std::string n = lower(name);
    return n.ends_with(".sfproj") || n.ends_with(".sfdetail");
}

KeptFile keepPicked(const std::filesystem::path& incoming, const std::filesystem::path& dir, const std::string& name,
                    const std::vector<std::string>& taken) {
    const auto full = [&](const std::string& n) { return dir / std::filesystem::path(std::u8string(n.begin(), n.end())); };
    const auto text = [](const std::filesystem::path& p) { const std::u8string u = p.u8string(); return std::string(u.begin(), u.end()); };
    const bool work = saveWritesBack(name);
    KeptFile kept;
    std::error_code ec;
    std::filesystem::path to = full(name);
    for (int n = 2;; ++n) {
        const bool there = std::filesystem::exists(to, ec);
        if (ec) return {}; // (can't tell: never risk the file that may be there)
        if (!there) break;
        const bool now = std::find(taken.begin(), taken.end(), text(to)) != taken.end();
        const Keep choice = keepChoice(sameContent(incoming, to), work, now);
        if (choice == Keep::Same) {
            std::filesystem::remove(incoming, ec);
            kept.path = text(to);
            return kept;
        }
        if (choice == Keep::Replace) break;
        if (work && !now) kept.note = kPickedKeptSaved;
        to = full(std::to_string(n) + " " + name);
    }
    std::filesystem::rename(incoming, to, ec);
    if (ec) return {};
    kept.path = text(to);
    return kept;
}

} // namespace sf::dialogs
