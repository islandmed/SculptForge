// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Windows: Media Foundation's sink writer -> MP4 (H.264, the encoder MFT Windows ships; a GPU's hardware encoder
// when the driver offers one). Frames go in as NV12 (rgbaToNv12): the H.264 encoder takes no RGB, and converting here
// keeps the colours the same on every machine (no driver colour converter in the path).
#include "ai/OsVideoEncoder.h"

#include "ai/MfLoad.h"

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <codecapi.h>

#include <cstdio>
#include <cstring>

namespace sf::ai {

namespace {

std::wstring widen(const std::string& s) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0);
    std::wstring w(size_t(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), w.data(), n);
    return w;
}

std::string hr(const char* what, HRESULT h) {
    char buf[160];
    std::snprintf(buf, sizeof buf, "%s failed (0x%08lX)", what, static_cast<unsigned long>(h));
    return buf;
}

template <class T> void release(T*& p) {
    if (p) p->Release();
    p = nullptr;
}

class MfEncoder final : public OsVideoEncoder {
public:
    ~MfEncoder() override { cancel(); }
    const char* name() const override { return "Media Foundation"; }

    bool start(const OsVideoSpec& spec, std::string& error) override {
        spec_ = spec;
        if (!mediaFoundationPresent()) // (no Media Foundation call before this: the DLLs are delay-loaded)
            return fail(error, "MP4 needs Windows' Media Feature Pack or ffmpeg (Windows \"N\" editions come without the pack)");
        HRESULT h = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        comInit_ = SUCCEEDED(h); // (S_FALSE: already on; RPC_E_CHANGED_MODE: an STA thread, MF works there too)
        h = MFStartup(MF_VERSION, MFSTARTUP_LITE);
        if (FAILED(h)) return fail(error, h == E_NOTIMPL || h == MF_E_BAD_STARTUP_VERSION
                                              ? std::string("Media Foundation isn't installed (a Windows \"N\" edition needs the free Media Feature Pack)")
                                              : hr("MFStartup", h));
        mfInit_ = true;
        IMFAttributes* attrs = nullptr;
        MFCreateAttributes(&attrs, 3);
        if (attrs) {
            attrs->SetUINT32(MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS, TRUE); // the GPU's encoder when there is one
            attrs->SetUINT32(MF_SINK_WRITER_DISABLE_THROTTLING, FALSE);       // (write blocks rather than queueing every frame)
            attrs->SetGUID(MF_TRANSCODE_CONTAINERTYPE, MFTranscodeContainerType_MPEG4);
            // (no MF_MPEG4SINK_MOOV_BEFORE_MDAT: with a URL sink writer it fails Finalize with E_ACCESSDENIED, Windows CI 12-17;
            // the index stays at the end, which every player and site takes)
        }
        h = MFCreateSinkWriterFromURL(widen(spec.output).c_str(), nullptr, attrs, &writer_);
        release(attrs);
        if (FAILED(h)) return fail(error, hr("Creating the MP4 writer", h));

        const UINT32 bitrate = UINT32(double(spec.width) * spec.height * spec.fps * spec.bitsPerPixel);
        IMFMediaType* out = nullptr;
        h = MFCreateMediaType(&out);
        if (FAILED(h) || !out) return fail(error, hr("The MP4's format", h));
        out->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
        out->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_H264);
        out->SetUINT32(MF_MT_AVG_BITRATE, bitrate);
        out->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);
        // BT.709 limited range in the stream's VUI, so players don't guess (12-17 PC: untagged without these)
        out->SetUINT32(MF_MT_VIDEO_NOMINAL_RANGE, MFNominalRange_16_235);
        out->SetUINT32(MF_MT_YUV_MATRIX, MFVideoTransferMatrix_BT709);
        out->SetUINT32(MF_MT_VIDEO_PRIMARIES, MFVideoPrimaries_BT709);
        out->SetUINT32(MF_MT_TRANSFER_FUNCTION, MFVideoTransFunc_709);
        out->SetUINT32(MF_MT_MPEG2_PROFILE, eAVEncH264VProfile_High);
        MFSetAttributeSize(out, MF_MT_FRAME_SIZE, UINT32(spec.width), UINT32(spec.height));
        MFSetAttributeRatio(out, MF_MT_FRAME_RATE, UINT32(spec.fps), 1);
        MFSetAttributeRatio(out, MF_MT_PIXEL_ASPECT_RATIO, 1, 1);
        h = writer_->AddStream(out, &stream_);
        if (FAILED(h)) { // (some encoders refuse High: Main plays everywhere too)
            out->SetUINT32(MF_MT_MPEG2_PROFILE, eAVEncH264VProfile_Main);
            h = writer_->AddStream(out, &stream_);
        }
        release(out);
        if (FAILED(h))
            return fail(error, hr(("The H.264 encoder at " + std::to_string(spec.width) + "x" + std::to_string(spec.height)).c_str(), h));

        IMFMediaType* in = nullptr;
        h = MFCreateMediaType(&in);
        if (FAILED(h) || !in) return fail(error, hr("The frames' format", h));
        in->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
        in->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_NV12);
        in->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);
        in->SetUINT32(MF_MT_VIDEO_NOMINAL_RANGE, MFNominalRange_16_235);
        in->SetUINT32(MF_MT_YUV_MATRIX, MFVideoTransferMatrix_BT709);
        in->SetUINT32(MF_MT_DEFAULT_STRIDE, UINT32(spec.width));
        MFSetAttributeSize(in, MF_MT_FRAME_SIZE, UINT32(spec.width), UINT32(spec.height));
        MFSetAttributeRatio(in, MF_MT_FRAME_RATE, UINT32(spec.fps), 1);
        MFSetAttributeRatio(in, MF_MT_PIXEL_ASPECT_RATIO, 1, 1);
        h = writer_->SetInputMediaType(stream_, in, nullptr);
        release(in);
        if (FAILED(h)) return fail(error, hr("The H.264 encoder's input (NV12)", h));
        h = writer_->BeginWriting();
        if (FAILED(h)) return fail(error, hr("Starting the MP4", h));
        frameTicks_ = 10'000'000LL / spec.fps; // (100 ns units)
        return true;
    }

    bool write(const uint8_t* rgba, std::string& error) override {
        if (!writer_) return false;
        rgbaToNv12(rgba, spec_.width, spec_.height, nv12_);
        IMFMediaBuffer* buffer = nullptr;
        HRESULT h = MFCreateMemoryBuffer(DWORD(nv12_.size()), &buffer);
        if (FAILED(h) || !buffer) return fail(error, hr("A frame buffer", h));
        BYTE* data = nullptr;
        h = osVideoLockFailsForTest(frame_) ? E_FAIL : buffer->Lock(&data, nullptr, nullptr);
        if (FAILED(h) || !data) { // (nothing to write the frame to)
            if (SUCCEEDED(h)) buffer->Unlock();
            release(buffer);
            return fail(error, hr(("Opening the buffer of frame " + std::to_string(frame_)).c_str(), h));
        }
        std::memcpy(data, nv12_.data(), nv12_.size());
        buffer->Unlock();
        buffer->SetCurrentLength(DWORD(nv12_.size()));
        IMFSample* sample = nullptr;
        h = MFCreateSample(&sample);
        if (SUCCEEDED(h) && sample) h = sample->AddBuffer(buffer);
        if (FAILED(h) || !sample) {
            release(sample);
            release(buffer);
            return fail(error, hr(("Making the sample of frame " + std::to_string(frame_)).c_str(), h));
        }
        sample->SetSampleTime(LONGLONG(frame_) * 10'000'000LL / spec_.fps);
        sample->SetSampleDuration(frameTicks_);
        h = writer_->WriteSample(stream_, sample);
        release(sample);
        release(buffer);
        if (FAILED(h)) return fail(error, hr(("Encoding frame " + std::to_string(frame_)).c_str(), h));
        ++frame_;
        return true;
    }

    bool finish(std::string& error) override {
        if (!writer_) return false;
        const HRESULT h = writer_->Finalize();
        release(writer_);
        shutdown();
        if (FAILED(h)) return fail(error, hr("Finishing the MP4", h));
        return true;
    }

    void cancel() override {
        release(writer_); // (not finalized: the caller deletes the partial file)
        shutdown();
    }

private:
    bool fail(std::string& error, const std::string& m) {
        error = m;
        cancel();
        return false;
    }
    void shutdown() {
        if (mfInit_) MFShutdown();
        if (comInit_) CoUninitialize();
        mfInit_ = comInit_ = false;
    }
    OsVideoSpec spec_;
    IMFSinkWriter* writer_ = nullptr;
    DWORD stream_ = 0;
    LONGLONG frameTicks_ = 0;
    long frame_ = 0;
    std::vector<uint8_t> nv12_;
    bool comInit_ = false, mfInit_ = false;
};

} // namespace

bool osVideoEncoderAvailable() {
    if (osVideoEncoderDisabled() || !mediaFoundationPresent()) return false;
    static const bool started = [] { // (an "N" edition without the Media Feature Pack has no Media Foundation)
        if (FAILED(MFStartup(MF_VERSION, MFSTARTUP_LITE))) return false;
        MFShutdown();
        return true;
    }();
    return started;
}

std::unique_ptr<OsVideoEncoder> makeOsVideoEncoder() {
    if (osVideoEncoderDisabled()) return nullptr;
    return std::make_unique<MfEncoder>();
}

} // namespace sf::ai
#endif
