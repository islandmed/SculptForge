// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai/VideoFrames.h"

#include "ai/Process.h"
#include "core/Image.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <iterator>
#include <fstream>
#include <thread>
#include <vector>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>

#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>
#endif

namespace sf::ai {

namespace fs = std::filesystem;

namespace {

fs::path u8path(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
std::string pathString(const fs::path& p) {
    const auto s = p.u8string();
    return std::string(s.begin(), s.end());
}

#if defined(_WIN32)
constexpr bool kWindows = true;
#else
constexpr bool kWindows = false;
#endif

bool startsWithSeparators(const std::string& s) {
    return s.size() >= 2 && (s[0] == '\\' || s[0] == '/') && (s[1] == '\\' || s[1] == '/');
}

} // namespace

bool FrameSampler::take(double seconds) {
    constexpr double slack = 0.002; // a 30 fps stamp that lands a hair before the tick still counts
    if (first_) {
        first_ = false;
        next_ = seconds + period_;
        return true;
    }
    if (seconds + slack < next_) return false;
    while (next_ <= seconds + slack) next_ += period_;
    return true;
}

bool checkVideoFile(const std::string& path, const VideoFrameLimits& limits, std::string& error) {
    if (path.empty()) {
        error = "No video file given";
        return false;
    }
    if (path.find("://") != std::string::npos) {
        error = "Only a video file on this computer can be read, not a web address";
        return false;
    }
    // \\server\share, \\.\ device paths and the NT forms (\??\UNC\server\share, which Win32 passes through) are network or
    // special: only a drive letter path or \\?\C:\... (the long-path form of a drive) passes. On Windows any path that
    // starts with a separator is refused for that reason (elsewhere a leading / is an ordinary absolute path).
    const bool leadingSeparator = !path.empty() && (path[0] == '\\' || path[0] == '/');
    if (startsWithSeparators(path) || (kWindows && leadingSeparator)) {
        const bool longDrive = path.size() >= 7 && path.compare(0, 4, "\\\\?\\") == 0 &&
                               ((path[4] >= 'A' && path[4] <= 'Z') || (path[4] >= 'a' && path[4] <= 'z')) && path[5] == ':' &&
                               (path[6] == '\\' || path[6] == '/');
        if (!longDrive) {
            error = "Only a video file on this computer can be read, not one on the network";
            return false;
        }
    }
    std::error_code ec;
    const fs::path p = u8path(path);
    if (!fs::is_regular_file(p, ec)) {
        error = "Video file not found: " + path;
        return false;
    }
    const uint64_t size = fs::file_size(p, ec);
    if (ec) {
        error = "Cannot read the size of " + path;
        return false;
    }
    if (size == 0) {
        error = "The video file is empty";
        return false;
    }
    if (size > limits.maxFileBytes) {
        error = "The video file is too large (" + std::to_string(size >> 20) + " MB; the limit is " +
                std::to_string(limits.maxFileBytes >> 20) + " MB)";
        return false;
    }
    return true;
}

#if !defined(_WIN32)

bool videoFramesAvailable() { return false; }

bool readVideoFrames(const std::string& video, const std::string&, const VideoFrameLimits& limits, const std::function<bool()>&,
                     const std::function<void(int)>&, VideoFramesResult& result) {
    result = VideoFramesResult();
    if (!checkVideoFile(video, limits, result.error)) return false;
    result.error = "Reading a video without ffmpeg is only available on Windows";
    return false;
}

#else // Windows: Media Foundation

namespace {

using Microsoft::WRL::ComPtr;

// mfplat.dll and mfreadwrite.dll are missing on N editions of Windows without the Media Feature Pack: a static import
// would stop the whole app from starting there. They are loaded here, from the system folder, on first use.
struct MfApi {
    HMODULE plat = nullptr, readwrite = nullptr;
    HRESULT(WINAPI* startup)(ULONG, DWORD) = nullptr;
    HRESULT(WINAPI* shutdown)() = nullptr;
    HRESULT(WINAPI* createAttributes)(IMFAttributes**, UINT32) = nullptr;
    HRESULT(WINAPI* createMediaType)(IMFMediaType**) = nullptr;
    HRESULT(WINAPI* createFile)(MF_FILE_ACCESSMODE, MF_FILE_OPENMODE, MF_FILE_FLAGS, LPCWSTR, IMFByteStream**) = nullptr;
    HRESULT(WINAPI* createReader)(IMFByteStream*, IMFAttributes*, IMFSourceReader**) = nullptr;
    bool ok = false;
};

const MfApi& mf() {
    static const MfApi api = [] {
        MfApi a;
        a.plat = LoadLibraryExW(L"mfplat.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        a.readwrite = LoadLibraryExW(L"mfreadwrite.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!a.plat || !a.readwrite) return a;
        auto sym = [](HMODULE m, const char* name) { return reinterpret_cast<void*>(GetProcAddress(m, name)); };
        a.startup = reinterpret_cast<decltype(a.startup)>(sym(a.plat, "MFStartup"));
        a.shutdown = reinterpret_cast<decltype(a.shutdown)>(sym(a.plat, "MFShutdown"));
        a.createAttributes = reinterpret_cast<decltype(a.createAttributes)>(sym(a.plat, "MFCreateAttributes"));
        a.createMediaType = reinterpret_cast<decltype(a.createMediaType)>(sym(a.plat, "MFCreateMediaType"));
        a.createFile = reinterpret_cast<decltype(a.createFile)>(sym(a.plat, "MFCreateFile"));
        a.createReader = reinterpret_cast<decltype(a.createReader)>(sym(a.readwrite, "MFCreateSourceReaderFromByteStream"));
        a.ok = a.startup && a.shutdown && a.createAttributes && a.createMediaType && a.createFile && a.createReader;
        return a;
    }();
    return api;
}

// SF_VIDEO_TRACE=1 (the tests set it): the stages of a read on stderr, to see where a decoder fault happened.
std::string hex(HRESULT hr) {
    char text[16];
    std::snprintf(text, sizeof text, "0x%08lX", static_cast<unsigned long>(hr));
    return text;
}

// HEVC / H.265 has a few FOURCCs; they all share the FOURCC base GUID, so the first word tells them apart.
bool isHevc(const GUID& subtype) {
    const unsigned long d = subtype.Data1;
    return d == 0x43564548ul /* HEVC */ || d == 0x31637668ul /* hvc1 */ || d == 0x31766568ul /* hev1 */ ||
           d == 0x35363248ul /* H265 */;
}

std::string hevcMessage() {
    return "Windows cannot decode this HEVC (H.265) video, as iPhone .mov files are. Install the free \"HEVC Video "
           "Extensions\" from the Microsoft Store (Windows N editions also need the Media Feature Pack)";
}

struct ComScope { // COM in the multithreaded apartment of the worker thread, and Media Foundation, for this read only
    bool com = false, mfStarted = false;
    HRESULT init() {
        const HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        if (SUCCEEDED(hr)) com = true;           // S_OK or S_FALSE: ours to undo
        else if (hr != RPC_E_CHANGED_MODE) return hr; // (already another apartment: use it, don't undo it)
        const HRESULT m = mf().startup(MF_VERSION, MFSTARTUP_LITE);
        if (FAILED(m)) return m;
        mfStarted = true;
        return S_OK;
    }
    ~ComScope() {
        if (mfStarted) mf().shutdown();
        if (com) CoUninitialize();
    }
};

struct FrameFormat {
    int width = 0, height = 0;
    int cropX = 0, cropY = 0, cropW = 0, cropH = 0; // the displayed area inside the decoded frame
    LONG stride = 0;                                // bytes per row; negative = bottom-up in memory
};

bool queryFormat(IMFMediaType* type, FrameFormat& f) {
    UINT32 w = 0, h = 0;
    if (FAILED(MFGetAttributeSize(type, MF_MT_FRAME_SIZE, &w, &h)) || w == 0 || h == 0) return false;
    f.width = int(std::min<UINT32>(w, 1u << 20));
    f.height = int(std::min<UINT32>(h, 1u << 20));
    f.cropX = f.cropY = 0;
    f.cropW = f.width;
    f.cropH = f.height;
    MFVideoArea area = {};
    if (SUCCEEDED(type->GetBlob(MF_MT_MINIMUM_DISPLAY_APERTURE, reinterpret_cast<UINT8*>(&area), sizeof area, nullptr))) {
        const int x = std::max<int>(0, area.OffsetX.value), y = std::max<int>(0, area.OffsetY.value);
        const int cw = std::min<int>(area.Area.cx, f.width - x), ch = std::min<int>(area.Area.cy, f.height - y);
        if (cw > 0 && ch > 0) {
            f.cropX = x;
            f.cropY = y;
            f.cropW = cw;
            f.cropH = ch;
        }
    }
    UINT32 s = 0;
    f.stride = SUCCEEDED(type->GetUINT32(MF_MT_DEFAULT_STRIDE, &s)) ? LONG(INT32(s)) : LONG(f.width) * 4;
    return true;
}

// The pixels of one frame as opaque RGBA, the displayed area only (rows read from the top; pitch < 0 = the image is bottom-up).
void copyRows(const BYTE* top, LONG pitch, int x0, int y0, int w, int h, uint8_t* dst) {
    for (int y = 0; y < h; ++y) {
        const BYTE* src = top + ptrdiff_t(y + y0) * pitch + ptrdiff_t(x0) * 4;
        uint8_t* row = dst + size_t(y) * size_t(w) * 4;
        for (int x = 0; x < w; ++x, src += 4, row += 4) {
            row[0] = src[2]; // RGB32 is B, G, R, unused
            row[1] = src[1];
            row[2] = src[0];
            row[3] = 255;
        }
    }
}

// The BGRX pixels of one decoded sample as an opaque RGBA image (the displayed area only).
bool sampleToImage(IMFSample* sample, const FrameFormat& f, Image& out, std::string& error) {
    ComPtr<IMFMediaBuffer> buffer;
    if (FAILED(sample->ConvertToContiguousBuffer(&buffer)) || !buffer) {
        error = "Windows could not get a decoded frame";
        return false;
    }
    DWORD have = 0; // the bytes the decoder says the frame holds: never read past them
    if (FAILED(buffer->GetCurrentLength(&have))) {
        error = "Windows returned a frame of the wrong size";
        return false;
    }
    const BYTE* top = nullptr; // the first (top) row
    LONG pitch = 0;
    ComPtr<IMF2DBuffer> flat;
    bool locked2D = false, locked1D = false;
    if (SUCCEEDED(buffer.As(&flat)) && flat) {
        BYTE* p = nullptr;
        if (SUCCEEDED(flat->Lock2D(&p, &pitch)) && p) {
            top = p;
            locked2D = true;
        }
    }
    if (!locked2D) {
        BYTE* p = nullptr;
        DWORD maxLen = 0, curLen = 0;
        if (FAILED(buffer->Lock(&p, &maxLen, &curLen)) || !p) {
            error = "Windows could not read a decoded frame";
            return false;
        }
        locked1D = true;
        have = curLen;
        pitch = f.stride;
        const size_t rowBytes = size_t(pitch < 0 ? -pitch : pitch);
        top = pitch < 0 ? p + rowBytes * size_t(f.height - 1) : p; // bottom-up: the first row in memory is the last on screen
    }
    // The last byte a row-by-row read touches must lie inside what the decoder gave us.
    const size_t rowBytes = size_t(pitch < 0 ? -pitch : pitch);
    const size_t lastByte = rowBytes * size_t(f.cropY + f.cropH - 1) + size_t(f.cropX + f.cropW) * 4;
    bool ok = true;
    if (rowBytes < size_t(f.width) * 4 || lastByte > size_t(have)) {
        error = "Windows returned a frame of the wrong size";
        ok = false;
    } else {
        out.width = f.cropW;
        out.height = f.cropH;
        out.rgba.resize(size_t(f.cropW) * size_t(f.cropH) * 4);
        copyRows(top, pitch, f.cropX, f.cropY, f.cropW, f.cropH, out.rgba.data());
    }
    if (locked2D) flat->Unlock2D();
    if (locked1D) buffer->Unlock();
    return ok;
}

bool decodeInProcess(const std::string& video, const std::string& dir, const VideoFrameLimits& limits, const std::function<bool()>& shouldStop,
            const std::function<void(int)>& onFrame, VideoFramesResult& result) {
    const auto started = std::chrono::steady_clock::now();
    auto elapsed = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count(); };
    const MfApi& api = mf();
    bool hevc = false;
    auto fail = [&](const std::string& why) {
        result.error = hevc ? hevcMessage() : why;
        return false;
    };

    // The file is opened by us (never a URL: MFCreateFile takes a file path only), then the reader gets the byte stream.
    std::error_code ec;
    const fs::path full = fs::absolute(u8path(video), ec);
    ComPtr<IMFByteStream> stream;
    HRESULT hr = api.createFile(MF_ACCESSMODE_READ, MF_OPENMODE_FAIL_IF_NOT_EXIST, MF_FILEFLAGS_NONE, full.c_str(), &stream);
    if (FAILED(hr) || !stream) return fail("Windows could not open the video file (" + hex(hr) + ")");

    ComPtr<IMFAttributes> attributes;
    if (FAILED(api.createAttributes(&attributes, 2)) || !attributes) return fail("Windows could not start its video reader");
    attributes->SetUINT32(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, TRUE); // YUV (NV12 ...) -> RGB32 by the reader itself
    ComPtr<IMFSourceReader> reader;
    hr = api.createReader(stream.Get(), attributes.Get(), &reader);
    if (FAILED(hr) || !reader) return fail("Windows cannot read this video file (" + hex(hr) + "): it is not a format it knows");

    // Only the first video stream: no audio, tags, subtitles or other streams are read or decoded.
    reader->SetStreamSelection(MF_SOURCE_READER_ALL_STREAMS, FALSE);
    if (FAILED(reader->SetStreamSelection(MF_SOURCE_READER_FIRST_VIDEO_STREAM, TRUE)))
        return fail("This file has no video stream");
    ComPtr<IMFMediaType> native;
    if (FAILED(reader->GetNativeMediaType(MF_SOURCE_READER_FIRST_VIDEO_STREAM, 0, &native)) || !native)
        return fail("This file has no video stream");
    GUID subtype = {};
    if (SUCCEEDED(native->GetGUID(MF_MT_SUBTYPE, &subtype))) hevc = isHevc(subtype);
    FrameFormat format;
    if (!queryFormat(native.Get(), format)) return fail("Windows could not tell the size of this video");
    auto tooLarge = [&] {
        return format.width > limits.maxSourceSide || format.height > limits.maxSourceSide;
    };
    auto tooLargeMessage = [&] {
        return "This video is too large (" + std::to_string(format.width) + " x " + std::to_string(format.height) +
               " px; the limit is " + std::to_string(limits.maxSourceSide) + " px a side)";
    };
    if (tooLarge()) return fail(tooLargeMessage());

    ComPtr<IMFMediaType> wanted;
    if (FAILED(api.createMediaType(&wanted)) || !wanted) return fail("Windows could not start its video reader");
    wanted->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
    wanted->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_RGB32);
    hr = reader->SetCurrentMediaType(MF_SOURCE_READER_FIRST_VIDEO_STREAM, nullptr, wanted.Get());
    if (FAILED(hr)) return fail("Windows cannot decode this video's format (" + hex(hr) + ")");
    ComPtr<IMFMediaType> current;
    if (FAILED(reader->GetCurrentMediaType(MF_SOURCE_READER_FIRST_VIDEO_STREAM, &current)) || !current ||
        !queryFormat(current.Get(), format))
        return fail("Windows could not tell the size of this video");
    if (tooLarge()) return fail(tooLargeMessage());

    FrameSampler sampler(limits.fps);
    uint64_t written = 0;
    for (;;) {
        if (shouldStop && shouldStop()) {
            result.cancelled = true;
            return true;
        }
        if (elapsed() > limits.maxSeconds)
            return fail("Reading the video took longer than " + std::to_string(int(limits.maxSeconds)) + " seconds");
        DWORD streamIndex = 0, flags = 0;
        LONGLONG stamp = 0;
        ComPtr<IMFSample> sample;
        hr = reader->ReadSample(MF_SOURCE_READER_FIRST_VIDEO_STREAM, 0, &streamIndex, &flags, &stamp, &sample);
        if (FAILED(hr)) return fail("Windows stopped reading the video (" + hex(hr) + ")");
        if (flags & MF_SOURCE_READERF_ERROR) return fail("Windows stopped reading the video (a damaged file?)");
        if (flags & MF_SOURCE_READERF_ENDOFSTREAM) break;
        if (flags & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED) {
            current.Reset();
            if (FAILED(reader->GetCurrentMediaType(MF_SOURCE_READER_FIRST_VIDEO_STREAM, &current)) || !current ||
                !queryFormat(current.Get(), format))
                return fail("The video changes its size in a way Windows cannot follow");
            if (tooLarge()) return fail(tooLargeMessage());
        }
        if (!sample) continue; // a gap in the stream
        if (!sampler.take(double(stamp) / 1.0e7)) continue;

        Image frame;
        std::string error;
        if (!sampleToImage(sample.Get(), format, frame, error)) return fail(error);
        const Image scaled = frame.downscaled(limits.maxOutputSide);
        char name[16];
        std::snprintf(name, sizeof name, "%05d.jpg", result.frames + 1);
        const fs::path file = u8path(dir) / name;
        if (!scaled.saveJpg(pathString(file), limits.jpgQuality, error)) return fail(error);
        const uintmax_t bytes = fs::file_size(file, ec);
        if (!ec) written += bytes;
        ++result.frames;
        if (onFrame) onFrame(result.frames);
        if (written > limits.maxOutputBytes) return fail("The frames of this video are too large to keep");
        if (result.frames >= limits.maxFrames) break;
    }
    if (result.frames == 0) return fail("No video frames could be read from this file");
    return true;
}

} // namespace

bool videoFramesAvailable() { return mf().ok; }

namespace {

// The file must live on a disk of this computer. checkVideoFile refuses network paths by their spelling; this one follows
// the file itself (a symbolic link or junction to a share) to its real location, and refuses a remote drive.
bool onLocalDisk(const std::string& path, std::string& error) {
    const HANDLE h = CreateFileW(u8path(path).c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                 OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        error = "Video file not found: " + path;
        return false;
    }
    wchar_t final[MAX_PATH * 4];
    const DWORD n = GetFinalPathNameByHandleW(h, final, DWORD(std::size(final)), VOLUME_NAME_DOS);
    CloseHandle(h);
    const std::wstring f(final, n > 0 && n < std::size(final) ? n : 0);
    const bool drive = f.size() >= 7 && f.compare(0, 4, L"\\\\?\\") == 0 && iswalpha(f[4]) && f[5] == L':';
    if (!drive || f.compare(0, 8, L"\\\\?\\UNC\\") == 0) {
        error = "Only a video file on this computer can be read, not one on the network";
        return false;
    }
    const wchar_t root[4] = {f[4], L':', L'\\', 0};
    if (GetDriveTypeW(root) == DRIVE_REMOTE) {
        error = "Only a video file on this computer can be read, not one on a network drive";
        return false;
    }
    return true;
}

std::string wideToUtf8(const wchar_t* w, int n = -1) {
    const int bytes = WideCharToMultiByte(CP_UTF8, 0, w, n, nullptr, 0, nullptr, nullptr);
    if (bytes <= 0) return {};
    std::string out(size_t(bytes), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w, n, out.data(), bytes, nullptr, nullptr);
    while (!out.empty() && out.back() == '\0') out.pop_back();
    return out;
}

// The limits travel to the helper as key=value arguments.
std::vector<std::string> limitArguments(const VideoFrameLimits& l) {
    return {"fps=" + std::to_string(l.fps),
            "maxFrames=" + std::to_string(l.maxFrames),
            "maxSourceSide=" + std::to_string(l.maxSourceSide),
            "maxOutputSide=" + std::to_string(l.maxOutputSide),
            "maxSeconds=" + std::to_string(l.maxSeconds),
            "maxFileBytes=" + std::to_string(l.maxFileBytes),
            "maxOutputBytes=" + std::to_string(l.maxOutputBytes),
            "jpgQuality=" + std::to_string(l.jpgQuality)};
}

// A limit from the command line may only tighten the defaults: never above them, and NaN, infinity and huge values are ignored
// (converting those to an integer is undefined).
void applyLimit(VideoFrameLimits& l, const std::string& arg) {
    const size_t eq = arg.find('=');
    if (eq == std::string::npos) return;
    const std::string key = arg.substr(0, eq);
    const double v = std::strtod(arg.c_str() + eq + 1, nullptr);
    if (!std::isfinite(v) || std::fabs(v) > 1.0e15) return;
    const VideoFrameLimits cap;
    auto lowered = [&](double value, double most) { return std::min(value, most); };
    if (key == "fps" && v > 0.0) l.fps = lowered(v, cap.fps);
    else if (key == "maxFrames" && v >= 1.0) l.maxFrames = int(lowered(v, cap.maxFrames));
    else if (key == "maxSourceSide" && v >= 1.0) l.maxSourceSide = int(lowered(v, cap.maxSourceSide));
    else if (key == "maxOutputSide" && v >= 1.0) l.maxOutputSide = int(lowered(v, cap.maxOutputSide));
    else if (key == "maxSeconds") l.maxSeconds = lowered(v, cap.maxSeconds);
    else if (key == "maxFileBytes" && v >= 1.0) l.maxFileBytes = uint64_t(lowered(v, double(cap.maxFileBytes)));
    else if (key == "maxOutputBytes" && v >= 1.0) l.maxOutputBytes = uint64_t(lowered(v, double(cap.maxOutputBytes)));
    else if (key == "jpgQuality" && v >= 1.0) l.jpgQuality = int(lowered(v, cap.jpgQuality));
}

} // namespace

bool isVideoFramesHelper(int argc, char** argv) { return argc >= 5 && std::string(argv[1]) == "--read-video-frames"; }

// The helper: runs in a process of its own, so a fault inside Windows' parsers or decoders (a damaged file can cause
// one) or a decoder that never returns costs this process only. VIDEO DIR RESULT-FILE [limits...] come from the command line
// as the wide string Windows keeps (the narrow argv would lose non-English folder names).
int runVideoFramesHelper() {
    int count = 0;
    LPWSTR* wide = CommandLineToArgvW(GetCommandLineW(), &count);
    if (!wide) return 3;
    std::vector<std::string> args;
    for (int i = 0; i < count; ++i) args.push_back(wideToUtf8(wide[i]));
    LocalFree(wide);
    size_t at = 0;
    while (at < args.size() && args[at] != "--read-video-frames") ++at;
    if (at + 3 >= args.size()) return 3;
    const std::string video = args[at + 1], dir = args[at + 2], resultFile = args[at + 3];
    VideoFrameLimits limits;
    for (size_t i = at + 4; i < args.size(); ++i) applyLimit(limits, args[i]);

    VideoFramesResult result;
    bool ok = false;
    if (!checkVideoFile(video, limits, result.error) || !onLocalDisk(video, result.error)) {
        ok = false;
    } else {
        ComScope scope;
        const HRESULT hr = scope.init();
        if (FAILED(hr)) result.error = "Windows could not start its video reader (" + hex(hr) + ")";
        else ok = decodeInProcess(video, dir, limits, {}, {}, result);
    }
    std::ofstream out(u8path(resultFile), std::ios::binary | std::ios::trunc);
    if (ok) out << "ok " << result.frames << "\n";
    else out << "error\n" << result.error << "\n";
    return ok ? 0 : 2;
}

bool readVideoFrames(const std::string& video, const std::string& dir, const VideoFrameLimits& limits,
                     const std::function<bool()>& shouldStop, const std::function<void(int)>& onFrame, VideoFramesResult& result) {
    result = VideoFramesResult();
    if (!checkVideoFile(video, limits, result.error) || !onLocalDisk(video, result.error)) return false;
    if (!mf().ok) {
        result.error = "This Windows has no Media Foundation (a Windows N edition needs the Media Feature Pack)";
        return false;
    }
    wchar_t exe[MAX_PATH * 4];
    const DWORD n = GetModuleFileNameW(nullptr, exe, DWORD(std::size(exe)));
    if (n == 0 || n >= std::size(exe)) {
        result.error = "Windows could not start its video reader";
        return false;
    }
    std::error_code ec;
    const fs::path resultFile = u8path(dir) / "read.result";
    fs::remove(resultFile, ec);
    std::vector<std::string> args = {"--read-video-frames", video, dir, pathString(resultFile)};
    for (const std::string& a : limitArguments(limits)) args.push_back(a);
    ChildProcess child;
    std::string error;
    if (!child.start(wideToUtf8(exe, int(n)), args, pathString(u8path(dir) / "read.log"), {}, error)) {
        result.error = "Windows could not start its video reader (" + error + ")";
        return false;
    }
    const auto started = std::chrono::steady_clock::now();
    int shown = 0;
    while (child.running()) {
        const double elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
        if (shouldStop && shouldStop()) {
            child.kill();
            result.cancelled = true;
            return true;
        }
        if (elapsed > limits.maxSeconds + 10.0) { // the helper checks its own budget between frames; this is for one that hangs
            child.kill();
            result.error = "Reading the video took longer than " + std::to_string(int(limits.maxSeconds)) + " seconds";
            return false;
        }
        if (onFrame) {
            int files = 0;
            for (const auto& e : fs::directory_iterator(u8path(dir), ec))
                if (e.path().extension() == ".jpg") ++files;
            if (files != shown) onFrame(shown = files);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    std::ifstream in(resultFile, std::ios::binary);
    std::string head;
    std::getline(in, head);
    if (head.rfind("ok ", 0) == 0) {
        result.frames = std::atoi(head.c_str() + 3);
        if (result.frames > 0) {
            if (onFrame && result.frames != shown) onFrame(result.frames); // (the folder is polled: the last count is always reported)
            return true;
        }
        result.error = "No video frames could be read from this file";
        return false;
    }
    if (head == "error") {
        std::getline(in, result.error);
        if (result.error.empty()) result.error = "Windows could not read this video";
        return false;
    }
    // No answer: the helper died inside Windows' own code.
    result.error = "Windows' video reader stopped on this file (code " + hex(HRESULT(child.exitCode())) +
                   "): the file may be damaged";
    return false;
}

#endif // _WIN32

} // namespace sf::ai
