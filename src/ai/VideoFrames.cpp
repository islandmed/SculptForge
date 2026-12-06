// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai/VideoFrames.h"

#include "core/Image.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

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
    // \\server\share and device paths are network or special: only \\?\C:\... (the long-path form of a drive) passes.
    if (startsWithSeparators(path)) {
        const bool longDrive = path.size() >= 6 && path.compare(0, 4, "\\\\?\\") == 0 &&
                               ((path[4] >= 'A' && path[4] <= 'Z') || (path[4] >= 'a' && path[4] <= 'z')) && path[5] == ':';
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
LONG WINAPI traceFilter(EXCEPTION_POINTERS* info) { // names the module a fault happened in (trace mode only)
    const void* at = info->ExceptionRecord->ExceptionAddress;
    HMODULE module = nullptr;
    char name[MAX_PATH] = "?";
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           static_cast<LPCSTR>(at), &module))
        GetModuleFileNameA(module, name, MAX_PATH);
    std::fprintf(stderr, "[mf] FAULT code 0x%08lX at %p in %s + 0x%llX\n",
                 static_cast<unsigned long>(info->ExceptionRecord->ExceptionCode), at, name,
                 static_cast<unsigned long long>(reinterpret_cast<const char*>(at) - reinterpret_cast<const char*>(module)));
    std::fflush(stderr);
    return EXCEPTION_CONTINUE_SEARCH;
}

void trace(const char* stage, long long value = 0) {
    const char* e = std::getenv("SF_VIDEO_TRACE");
    if (!e || *e != '1') return;
    static const bool filtered = (SetUnhandledExceptionFilter(traceFilter), true);
    (void)filtered;
    std::fprintf(stderr, "[mf] %s %lld\n", stage, value);
    std::fflush(stderr);
}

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

// Windows' decoders run inside ReadSample, and a damaged file can make one fault: an access violation there (or in the copy
// of its pixels) is turned into a failure of this read, with the stage and the exception code, never a crash of the app.
// (No C++ objects live in these two functions: SEH and unwinding do not mix.)
HRESULT readSampleGuarded(IMFSourceReader* reader, DWORD* flags, LONGLONG* stamp, IMFSample** sample, DWORD* fault) {
    __try {
        DWORD streamIndex = 0;
        return reader->ReadSample(MF_SOURCE_READER_FIRST_VIDEO_STREAM, 0, &streamIndex, flags, stamp, sample);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        *fault = GetExceptionCode();
        return E_FAIL;
    }
}

// The same for any one call into the OS (opening a damaged MP4 faulted inside mfmp4srcsnk.dll on the CI runner).
template <class F> HRESULT guarded(F&& call, DWORD* fault) {
    __try {
        return call();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        *fault = GetExceptionCode();
        return E_FAIL;
    }
}

bool copyRowsGuarded(const BYTE* top, LONG pitch, int x0, int y0, int w, int h, uint8_t* dst, DWORD* fault) {
    __try {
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
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        *fault = GetExceptionCode();
        return false;
    }
}

// The BGRX pixels of one decoded sample as an opaque RGBA image (the displayed area only).
bool sampleToImage(IMFSample* sample, const FrameFormat& f, Image& out, std::string& error) {
    ComPtr<IMFMediaBuffer> buffer;
    trace("contiguous");
    if (FAILED(sample->ConvertToContiguousBuffer(&buffer)) || !buffer) {
        error = "Windows could not get a decoded frame";
        return false;
    }
    trace("length");
    DWORD have = 0; // the bytes the decoder says the frame holds: never read past them
    if (FAILED(buffer->GetCurrentLength(&have))) {
        error = "Windows returned a frame of the wrong size";
        return false;
    }
    trace("lock");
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
    trace("copy", (long long)lastByte);
    bool ok = true;
    if (rowBytes < size_t(f.width) * 4 || lastByte > size_t(have)) {
        error = "Windows returned a frame of the wrong size";
        ok = false;
    } else {
        out.width = f.cropW;
        out.height = f.cropH;
        out.rgba.resize(size_t(f.cropW) * size_t(f.cropH) * 4);
        DWORD fault = 0;
        if (!copyRowsGuarded(top, pitch, f.cropX, f.cropY, f.cropW, f.cropH, out.rgba.data(), &fault)) {
            error = "Windows' video decoder returned a damaged frame (" + hex(HRESULT(fault)) + ")";
            ok = false;
        }
    }
    trace("unlock");
    if (locked2D) flat->Unlock2D();
    if (locked1D) buffer->Unlock();
    trace("unlocked");
    return ok;
}

bool decode(const std::string& video, const std::string& dir, const VideoFrameLimits& limits, const std::function<bool()>& shouldStop,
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
    ComPtr<IMFMediaType> native, current;
    DWORD fault = 0;
    // A fault inside Windows' own parser or decoder (a damaged file) ends this read as a failure. What the OS code held is
    // then left alone (leaked, never released: releasing it could fault again).
    auto faulted = [&] {
        reader.Detach();
        stream.Detach();
        native.Detach();
        current.Detach();
        return fail("Windows' video reader failed on this file (code " + hex(HRESULT(fault)) + "): it may be damaged");
    };
    hr = guarded([&] { return api.createReader(stream.Get(), attributes.Get(), &reader); }, &fault);
    if (fault) return faulted();
    if (FAILED(hr) || !reader) return fail("Windows cannot read this video file (" + hex(hr) + "): it is not a format it knows");

    // Only the first video stream: no audio, tags, subtitles or other streams are read or decoded.
    hr = guarded(
        [&] {
            reader->SetStreamSelection(MF_SOURCE_READER_ALL_STREAMS, FALSE);
            HRESULT h = reader->SetStreamSelection(MF_SOURCE_READER_FIRST_VIDEO_STREAM, TRUE);
            if (FAILED(h)) return h;
            return reader->GetNativeMediaType(MF_SOURCE_READER_FIRST_VIDEO_STREAM, 0, &native);
        },
        &fault);
    if (fault) return faulted();
    if (FAILED(hr) || !native) return fail("This file has no video stream");
    GUID subtype = {};
    if (SUCCEEDED(native->GetGUID(MF_MT_SUBTYPE, &subtype))) hevc = isHevc(subtype);
    FrameFormat format;
    if (!queryFormat(native.Get(), format)) return fail("Windows could not tell the size of this video");
    if (format.width > limits.maxSourceSide || format.height > limits.maxSourceSide)
        return fail("This video is too large (" + std::to_string(format.width) + " x " + std::to_string(format.height) +
                    " px; the limit is " + std::to_string(limits.maxSourceSide) + " px a side)");

    ComPtr<IMFMediaType> wanted;
    if (FAILED(api.createMediaType(&wanted)) || !wanted) return fail("Windows could not start its video reader");
    wanted->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
    wanted->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_RGB32);
    hr = guarded(
        [&] {
            HRESULT h = reader->SetCurrentMediaType(MF_SOURCE_READER_FIRST_VIDEO_STREAM, nullptr, wanted.Get());
            if (FAILED(h)) return h;
            return reader->GetCurrentMediaType(MF_SOURCE_READER_FIRST_VIDEO_STREAM, &current);
        },
        &fault);
    if (fault) return faulted();
    if (FAILED(hr)) return fail("Windows cannot decode this video's format (" + hex(hr) + ")");
    if (!current || !queryFormat(current.Get(), format)) return fail("Windows could not tell the size of this video");
    if (format.width > limits.maxSourceSide || format.height > limits.maxSourceSide)
        return fail("This video is too large (" + std::to_string(format.width) + " x " + std::to_string(format.height) +
                    " px; the limit is " + std::to_string(limits.maxSourceSide) + " px a side)");

    FrameSampler sampler(limits.fps);
    uint64_t written = 0;
    for (;;) {
        if (shouldStop && shouldStop()) {
            result.cancelled = true;
            return true;
        }
        if (elapsed() > limits.maxSeconds)
            return fail("Reading the video took longer than " + std::to_string(int(limits.maxSeconds)) + " seconds");
        DWORD flags = 0;
        fault = 0;
        LONGLONG stamp = 0;
        ComPtr<IMFSample> sample;
        trace("read", result.frames);
        hr = readSampleGuarded(reader.Get(), &flags, &stamp, sample.GetAddressOf(), &fault);
        if (fault) return faulted();
        if (FAILED(hr)) return fail("Windows stopped reading the video (" + hex(hr) + ")");
        if (flags & MF_SOURCE_READERF_ERROR) return fail("Windows stopped reading the video (a damaged file?)");
        if (flags & MF_SOURCE_READERF_ENDOFSTREAM) break;
        if (flags & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED) {
            current.Reset();
            if (FAILED(reader->GetCurrentMediaType(MF_SOURCE_READER_FIRST_VIDEO_STREAM, &current)) || !current ||
                !queryFormat(current.Get(), format))
                return fail("The video changes its size in a way Windows cannot follow");
            if (format.width > limits.maxSourceSide || format.height > limits.maxSourceSide)
                return fail("This video changes to a size over the limit of " + std::to_string(limits.maxSourceSide) + " px");
        }
        if (!sample) continue; // a gap in the stream
        if (!sampler.take(double(stamp) / 1.0e7)) continue;

        trace("convert", result.frames);
        Image frame;
        std::string error;
        if (!sampleToImage(sample.Get(), format, frame, error)) return fail(error);
        trace("save", result.frames);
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

bool readVideoFrames(const std::string& video, const std::string& dir, const VideoFrameLimits& limits,
                     const std::function<bool()>& shouldStop, const std::function<void(int)>& onFrame,
                     VideoFramesResult& result) {
    result = VideoFramesResult();
    if (!checkVideoFile(video, limits, result.error)) return false;
    trace("start");
    if (!mf().ok) {
        result.error = "This Windows has no Media Foundation (a Windows N edition needs the Media Feature Pack)";
        return false;
    }
    bool ok = false;
    {
        ComScope scope; // outlives every COM object of decode()
        const HRESULT hr = scope.init();
        if (FAILED(hr)) {
            result.error = "Windows could not start its video reader (" + hex(hr) + ")";
            return false;
        }
        ok = decode(video, dir, limits, shouldStop, onFrame, result);
        trace("decoded", ok);
    }
    trace("closed");
    return ok;
}

#endif // _WIN32

} // namespace sf::ai
