// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Importing a material set (core/MaterialSet.h) from a folder or files the user picks: the channel of each file from
// its name, PNG only (8 and 16 bit), every image decoded under the parser rules (header size, decoded bytes), downscaled
// to the library size, written to <library>/<id>/ with its set.sfmaterial. Reads only the files given; writes only
// inside the library.
#include "core/MaterialSet.h"

#include "core/BakeImage.h"
#include "core/Image.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>

namespace sf {

namespace fs = std::filesystem;

namespace {

fs::path utf8Path(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
std::string pathString(const fs::path& p) {
    const std::u8string s = p.u8string();
    return std::string(s.begin(), s.end());
}

bool isPngName(const std::string& name) {
    if (name.size() < 4) return false;
    std::string ext = name.substr(name.size() - 4);
    for (char& c : ext) c = char(std::tolower(static_cast<unsigned char>(c)));
    return ext == ".png";
}

// The name's tokens: lower case, split at anything but letters and digits, between letters and digits, and at a
// CamelCase step ("NormalGL" -> normal, gl; "Color2k" -> color, 2k is dropped as a size).
std::vector<std::string> tokens(const std::string& name) {
    std::string stem = name;
    if (const size_t dot = stem.rfind('.'); dot != std::string::npos) stem.resize(dot);
    std::vector<std::string> out;
    std::string cur;
    const auto flush = [&] {
        if (!cur.empty()) out.push_back(cur);
        cur.clear();
    };
    char prev = 0;
    for (char ch : stem) {
        const unsigned char c = static_cast<unsigned char>(ch);
        if (!std::isalnum(c) || c >= 128) {
            flush();
            prev = 0;
            continue;
        }
        const bool upperStep = std::isupper(c) && prev && std::islower(static_cast<unsigned char>(prev));
        const bool digitStep = prev && (std::isdigit(c) != std::isdigit(static_cast<unsigned char>(prev)));
        if (upperStep || digitStep) flush();
        cur += char(std::tolower(c));
        prev = ch;
    }
    flush();
    return out;
}

struct Alias {
    const char* token;
    Channel channel;
};
const Alias kAliases[] = {
    {"basecolor", Channel::BaseColor}, {"basecolour", Channel::BaseColor}, {"albedo", Channel::BaseColor}, {"diffuse", Channel::BaseColor},
    {"diff", Channel::BaseColor},      {"col", Channel::BaseColor},        {"color", Channel::BaseColor},  {"colour", Channel::BaseColor},
    {"roughness", Channel::Roughness}, {"rough", Channel::Roughness},      {"rgh", Channel::Roughness},
    {"metallic", Channel::Metallic},   {"metalness", Channel::Metallic},   {"metal", Channel::Metallic},   {"met", Channel::Metallic},
    {"mtl", Channel::Metallic},        {"normal", Channel::Normal},        {"normals", Channel::Normal},   {"nrm", Channel::Normal},
    {"nor", Channel::Normal},          {"norm", Channel::Normal},          {"nrml", Channel::Normal},      {"height", Channel::Height},
    {"disp", Channel::Height},         {"displacement", Channel::Height},  {"displace", Channel::Height},  {"bump", Channel::Height},
    {"ao", Channel::AO},               {"occlusion", Channel::AO},         {"ambientocclusion", Channel::AO},
    {"emissive", Channel::Emissive},   {"emission", Channel::Emissive},    {"emit", Channel::Emissive},    {"emis", Channel::Emissive},
    {"glow", Channel::Emissive},       {"opacity", Channel::Opacity},      {"alpha", Channel::Opacity},    {"transparency", Channel::Opacity},
};

} // namespace

bool detectMaterialChannel(const std::string& fileName, Channel& out, int& normalGreen) {
    normalGreen = -1;
    const std::string name = pathString(utf8Path(fileName).filename());
    std::vector<std::string> toks = tokens(name);
    // "base color" and "ambient occlusion" as two words.
    for (size_t i = 0; i + 1 < toks.size(); ++i) {
        if (toks[i] == "base" && (toks[i + 1] == "color" || toks[i + 1] == "colour")) toks[i] = "basecolor", toks.erase(toks.begin() + long(i) + 1);
        else if (toks[i] == "ambient" && toks[i + 1] == "occlusion") toks[i] = "ao", toks.erase(toks.begin() + long(i) + 1);
    }
    uint32_t found = 0;
    Channel first = Channel::BaseColor;
    for (const std::string& t : toks) {
        for (const Alias& a : kAliases)
            if (t == a.token) {
                if (!found) first = a.channel;
                found |= channelBit(a.channel);
            }
        if (t == "gl" || t == "ogl" || t == "opengl") normalGreen = 0;
        else if (t == "dx" || t == "directx") normalGreen = 1;
    }
    if (found == 0 || (found & (found - 1)) != 0) { // none, or two channels: not guessed
        normalGreen = -1;
        return false;
    }
    out = first;
    if (out != Channel::Normal) normalGreen = -1;
    return true;
}

int MaterialImportPlan::recognised() const {
    int n = 0;
    for (const MaterialImportFile& f : files) n += f.recognised ? 1 : 0;
    return n;
}

MaterialImportPlan planMaterialImport(const std::vector<std::string>& paths) {
    MaterialImportPlan plan;
    std::vector<std::string> files;
    for (const std::string& p : paths) {
        std::error_code ec;
        if (fs::is_directory(utf8Path(p), ec)) {
            for (fs::directory_iterator it(utf8Path(p), ec), end; !ec && it != end; it.increment(ec)) { // (++ would throw)
                std::error_code entry;
                if (it->is_regular_file(entry)) files.push_back(pathString(it->path()));
            }
        } else {
            files.push_back(p);
        }
    }
    std::sort(files.begin(), files.end());
    files.erase(std::unique(files.begin(), files.end()), files.end());
    if (files.size() > 64) files.resize(64);
    std::array<int, kChannelCount> taken;
    taken.fill(-1);
    for (const std::string& f : files) {
        MaterialImportFile mf;
        mf.path = f;
        const std::string name = pathString(utf8Path(f).filename());
        if (!isPngName(name)) {
            mf.note = "not a PNG (material sets take PNG images, 8 or 16 bit)";
            plan.files.push_back(std::move(mf));
            continue;
        }
        int green = -1;
        Channel c;
        if (!detectMaterialChannel(name, c, green)) {
            mf.note = "channel not recognised from the name (basecolor, roughness, metallic, normal, height, ao, emissive, opacity)";
            plan.files.push_back(std::move(mf));
            continue;
        }
        if (taken[size_t(c)] >= 0) {
            mf.note = std::string("a second ") + channelFormat(c).label + " image (" +
                      pathString(utf8Path(plan.files[size_t(taken[size_t(c)])].path).filename()) + " is used)";
            plan.files.push_back(std::move(mf));
            continue;
        }
        mf.channel = c;
        mf.recognised = true;
        taken[size_t(c)] = int(plan.files.size());
        if (c == Channel::Normal) plan.normalGreen = green;
        plan.files.push_back(std::move(mf));
    }
    return plan;
}

namespace {

bool readAll(const std::string& path, std::vector<uint8_t>& bytes, std::string& error) {
    std::error_code ec;
    const auto size = fs::file_size(utf8Path(path), ec);
    if (ec) {
        error = "Cannot open " + path;
        return false;
    }
    if (size > (size_t(1) << 30)) {
        error = path + " is larger than 1 GB";
        return false;
    }
    std::ifstream f(utf8Path(path), std::ios::binary);
    if (!f) {
        error = "Cannot open " + path;
        return false;
    }
    bytes.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    return true;
}

// A 16-bit grey image box-filtered so its longer side is `maxSide`.
void downscale16(MaterialImage& img, int maxSide) {
    if (std::max(img.width, img.height) <= maxSide) return;
    const float f = float(std::max(img.width, img.height)) / float(maxSide);
    const int w = std::max(1, int(float(img.width) / f)), h = std::max(1, int(float(img.height) / f));
    std::vector<uint16_t> out(size_t(w) * size_t(h));
    const uint16_t* src = reinterpret_cast<const uint16_t*>(img.bytes.data());
    for (int y = 0; y < h; ++y) {
        const int sy0 = int(float(y) * f), sy1 = std::max(sy0 + 1, int(float(y + 1) * f));
        for (int x = 0; x < w; ++x) {
            const int sx0 = int(float(x) * f), sx1 = std::max(sx0 + 1, int(float(x + 1) * f));
            double sum = 0.0;
            int n = 0;
            for (int sy = sy0; sy < sy1 && sy < img.height; ++sy)
                for (int sx = sx0; sx < sx1 && sx < img.width; ++sx) sum += src[size_t(sy) * size_t(img.width) + size_t(sx)], ++n;
            out[size_t(y) * size_t(w) + size_t(x)] = uint16_t(std::lround(sum / std::max(n, 1)));
        }
    }
    img.width = w, img.height = h;
    img.bytes.resize(out.size() * 2);
    std::memcpy(img.bytes.data(), out.data(), img.bytes.size());
}

} // namespace

bool importMaterialSet(const std::vector<std::string>& paths, const std::string& name, int normalGreen,
                       MaterialImportResult& out, std::string& error) {
    out = MaterialImportResult();
    const MaterialImportPlan plan = planMaterialImport(paths);
    if (plan.recognised() == 0) {
        error = plan.files.empty() ? "No files to import" : "No image was recognised as a channel: name the files basecolor, roughness, metallic, normal, height, ao, emissive or opacity (PNG)";
        for (const MaterialImportFile& f : plan.files)
            if (!f.note.empty()) out.notes.push_back(pathString(utf8Path(f.path).filename()) + ": " + f.note);
        return false;
    }
    std::string setName = name;
    if (setName.empty()) { // the folder's name, or the first file's stem
        const fs::path first = utf8Path(paths.front());
        std::error_code ec;
        setName = pathString(fs::is_directory(first, ec) ? first.filename() : first.stem());
        if (setName.empty()) setName = "Material";
    }
    cutUtf8(setName, 80);
    MaterialSet set;
    set.id = uniqueMaterialSetId(setName);
    set.name = setName;
    set.normalGreenDown = plan.normalGreen >= 0 ? plan.normalGreen == 1 : normalGreen == 1;
    if (plan.normalGreen < 0 && normalGreen < 0 && std::any_of(plan.files.begin(), plan.files.end(), [](const MaterialImportFile& f) {
            return f.recognised && f.channel == Channel::Normal;
        }))
        out.notes.push_back("The normal image's name doesn't say OpenGL or DirectX: read as OpenGL (green up); normal_green=down if bumps look inverted");
    const std::string lib = materialLibraryDir();
    const std::string folder = lib + "/" + set.id;
    std::error_code ec;
    fs::create_directories(utf8Path(folder), ec);
    if (ec || !fs::is_directory(utf8Path(folder), ec)) {
        error = "Cannot create " + folder;
        return false;
    }
    const auto fail = [&](const std::string& why) {
        std::error_code e2;
        fs::remove_all(utf8Path(folder), e2);
        error = why;
        return false;
    };
    int64_t budget = kMaterialSetMaxDecodedBytes;
    for (const MaterialImportFile& f : plan.files) {
        const std::string fileName = pathString(utf8Path(f.path).filename());
        if (!f.recognised) {
            out.notes.push_back(fileName + ": " + f.note);
            continue;
        }
        std::vector<uint8_t> bytes;
        std::string err;
        if (!readAll(f.path, bytes, err)) return fail(err);
        MaterialImage img;
        const bool height = f.channel == Channel::Height;
        if (!decodeMaterialImage(bytes.data(), bytes.size(), height, budget, img, err)) return fail(fileName + ": " + err);
        const std::string outName = std::string(channelFormat(f.channel).id) + ".png";
        const int side = std::max(img.width, img.height);
        if (height) {
            if (side > kMaterialSetStoreSide) {
                downscale16(img, kMaterialSetStoreSide);
                out.notes.push_back(fileName + ": " + std::to_string(side) + " px, stored at " + std::to_string(std::max(img.width, img.height)) + " px");
            }
            std::vector<uint16_t> px(size_t(img.width) * size_t(img.height));
            std::memcpy(px.data(), img.bytes.data(), px.size() * 2);
            if (!savePng16(folder + "/" + outName, img.width, img.height, 1, px, err)) return fail(err);
        } else {
            Image rgba;
            rgba.width = img.width, rgba.height = img.height;
            rgba.rgba = std::move(img.bytes);
            if (side > kMaterialSetStoreSide) {
                rgba = rgba.downscaled(kMaterialSetStoreSide);
                out.notes.push_back(fileName + ": " + std::to_string(side) + " px, stored at " + std::to_string(std::max(rgba.width, rgba.height)) + " px");
            }
            const int comps = channelFormat(f.channel).components;
            if (comps == 1) { // scalar channels: one grey component (the red one)
                std::vector<uint16_t> px(size_t(rgba.width) * size_t(rgba.height));
                for (size_t i = 0; i < px.size(); ++i) px[i] = uint16_t(rgba.rgba[i * 4] * 257);
                if (!savePng16(folder + "/" + outName, rgba.width, rgba.height, 1, px, err)) return fail(err);
            } else {
                for (size_t i = 3; i < rgba.rgba.size(); i += 4) rgba.rgba[i] = 255; // (alpha carries nothing a channel reads)
                if (!rgba.savePng(folder + "/" + outName, err)) return fail(err);
            }
        }
        set.images[size_t(f.channel)].file = outName;
    }
    set.source = "imported";
    set.folder = folder;
    {
        std::ofstream f(utf8Path(folder + "/" + kMaterialSetFile), std::ios::binary);
        f << materialSetText(set);
        if (!f) return fail("Cannot write " + folder + "/" + kMaterialSetFile);
    }
    forgetMaterialSetPlanes(set.id);
    refreshMaterialSets();
    out.id = set.id;
    return true;
}

} // namespace sf
