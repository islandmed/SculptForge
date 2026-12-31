// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// macOS and iPadOS: AVAssetWriter -> MP4 (H.264 through VideoToolbox, the Mac's / iPad's hardware encoder). Frames go
// in as BGRA pixel buffers (VideoToolbox converts to YUV itself; BT.709 tagged).
#include "ai/OsVideoEncoder.h"

#import <AVFoundation/AVFoundation.h>
#import <CoreVideo/CoreVideo.h>

#include <chrono>
#include <cstring>
#include <thread>

namespace sf::ai {

namespace {

std::string say(NSError* e) { return e ? std::string([[e localizedDescription] UTF8String]) : std::string(); }

class AvEncoder final : public OsVideoEncoder {
public:
    ~AvEncoder() override { cancel(); }
    const char* name() const override { return "AVFoundation"; }

    bool start(const OsVideoSpec& spec, std::string& error) override {
        @autoreleasepool {
            spec_ = spec;
            NSURL* url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:spec.output.c_str()]];
            [[NSFileManager defaultManager] removeItemAtURL:url error:nil]; // (AVAssetWriter refuses an existing file)
            NSError* e = nil;
            writer_ = [[AVAssetWriter alloc] initWithURL:url fileType:AVFileTypeMPEG4 error:&e];
            if (!writer_) return fail(error, "Creating the MP4 writer failed: " + say(e));
            writer_.shouldOptimizeForNetworkUse = YES; // faststart: the index first, plays while it downloads (ffmpeg's +faststart)
            const double bitrate = double(spec.width) * spec.height * spec.fps * spec.bitsPerPixel;
            NSDictionary* settings = @{
                AVVideoCodecKey : AVVideoCodecTypeH264,
                AVVideoWidthKey : @(spec.width),
                AVVideoHeightKey : @(spec.height),
                AVVideoColorPropertiesKey : @{
                    AVVideoColorPrimariesKey : AVVideoColorPrimaries_ITU_R_709_2,
                    AVVideoTransferFunctionKey : AVVideoTransferFunction_ITU_R_709_2,
                    AVVideoYCbCrMatrixKey : AVVideoYCbCrMatrix_ITU_R_709_2,
                },
                AVVideoCompressionPropertiesKey : @{
                    AVVideoAverageBitRateKey : @(bitrate),
                    AVVideoProfileLevelKey : AVVideoProfileLevelH264HighAutoLevel,
                    AVVideoExpectedSourceFrameRateKey : @(spec.fps),
                    AVVideoMaxKeyFrameIntervalKey : @(spec.fps * 2),
                },
            };
            input_ = [[AVAssetWriterInput alloc] initWithMediaType:AVMediaTypeVideo outputSettings:settings];
            input_.expectsMediaDataInRealTime = NO;
            NSDictionary* attrs = @{
                (NSString*)kCVPixelBufferPixelFormatTypeKey : @(kCVPixelFormatType_32BGRA),
                (NSString*)kCVPixelBufferWidthKey : @(spec.width),
                (NSString*)kCVPixelBufferHeightKey : @(spec.height),
            };
            adaptor_ = [[AVAssetWriterInputPixelBufferAdaptor alloc] initWithAssetWriterInput:input_ sourcePixelBufferAttributes:attrs];
            if (![writer_ canAddInput:input_]) return fail(error, "The H.264 encoder refused " + std::to_string(spec.width) + "x" + std::to_string(spec.height));
            [writer_ addInput:input_];
            if (![writer_ startWriting]) return fail(error, "Starting the MP4 failed: " + say(writer_.error));
            [writer_ startSessionAtSourceTime:kCMTimeZero];
            return true;
        }
    }

    bool write(const uint8_t* rgba, std::string& error) override {
        @autoreleasepool {
            if (!writer_) return false;
            // Wait (bounded) until the encoder takes more: not real time, so it only waits while it works.
            const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(30);
            while (!input_.readyForMoreMediaData) {
                if (writer_.status == AVAssetWriterStatusFailed) return fail(error, "Encoding failed: " + say(writer_.error));
                if (std::chrono::steady_clock::now() > until) return fail(error, "The encoder stopped taking frames for 30 s");
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
            }
            CVPixelBufferRef pb = nullptr;
            CVPixelBufferPoolRef pool = adaptor_.pixelBufferPool;
            const CVReturn made = pool ? CVPixelBufferPoolCreatePixelBuffer(nullptr, pool, &pb) : kCVReturnError;
            if (made != kCVReturnSuccess || !pb) {
                if (pb) CVPixelBufferRelease(pb);
                return fail(error, "No frame buffer from the encoder (" + (pool ? "CVReturn " + std::to_string(made) : std::string("no pool")) + ") " + say(writer_.error));
            }
            const CVReturn locked = osVideoLockFailsForTest(frame_) ? kCVReturnError : CVPixelBufferLockBaseAddress(pb, 0);
            uint8_t* base = locked == kCVReturnSuccess ? static_cast<uint8_t*>(CVPixelBufferGetBaseAddress(pb)) : nullptr;
            const size_t stride = CVPixelBufferGetBytesPerRow(pb);
            if (!base || stride < size_t(spec_.width) * 4) { // (nothing to write the frame to)
                if (locked == kCVReturnSuccess) CVPixelBufferUnlockBaseAddress(pb, 0);
                CVPixelBufferRelease(pb);
                return fail(error, "The buffer of frame " + std::to_string(frame_) + " couldn't be opened (CVReturn " + std::to_string(locked) + ")");
            }
            for (int y = 0; y < spec_.height; ++y) { // RGBA -> BGRA, row by row (the pool's rows may be padded)
                const uint8_t* s = rgba + size_t(y) * size_t(spec_.width) * 4;
                uint8_t* d = base + size_t(y) * stride;
                for (int x = 0; x < spec_.width; ++x, s += 4, d += 4) d[0] = s[2], d[1] = s[1], d[2] = s[0], d[3] = 255;
            }
            CVPixelBufferUnlockBaseAddress(pb, 0);
            const BOOL ok = [adaptor_ appendPixelBuffer:pb withPresentationTime:CMTimeMake(frame_, spec_.fps)];
            CVPixelBufferRelease(pb);
            if (!ok) return fail(error, "Encoding frame " + std::to_string(frame_) + " failed: " + say(writer_.error));
            ++frame_;
            return true;
        }
    }

    bool finish(std::string& error) override {
        @autoreleasepool {
            if (!writer_) return false;
            [input_ markAsFinished];
            [writer_ endSessionAtSourceTime:CMTimeMake(frame_, spec_.fps)];
            dispatch_semaphore_t done = dispatch_semaphore_create(0);
            [writer_ finishWritingWithCompletionHandler:^{ dispatch_semaphore_signal(done); }];
            if (dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, int64_t(180) * NSEC_PER_SEC)) != 0)
                return fail(error, "Finishing the MP4 took more than 3 minutes");
            const bool ok = writer_.status == AVAssetWriterStatusCompleted;
            if (!ok) error = "Finishing the MP4 failed: " + say(writer_.error);
            writer_ = nil, input_ = nil, adaptor_ = nil;
            return ok;
        }
    }

    void cancel() override {
        @autoreleasepool {
            if (writer_ && writer_.status == AVAssetWriterStatusWriting) [writer_ cancelWriting];
            writer_ = nil, input_ = nil, adaptor_ = nil;
        }
    }

private:
    bool fail(std::string& error, const std::string& m) {
        error = m;
        cancel();
        return false;
    }
    OsVideoSpec spec_;
    AVAssetWriter* writer_ = nil;
    AVAssetWriterInput* input_ = nil;
    AVAssetWriterInputPixelBufferAdaptor* adaptor_ = nil;
    long frame_ = 0;
};

} // namespace

bool osVideoEncoderAvailable() { return !osVideoEncoderDisabled(); }

std::unique_ptr<OsVideoEncoder> makeOsVideoEncoder() {
    if (osVideoEncoderDisabled()) return nullptr;
    return std::make_unique<AvEncoder>();
}

} // namespace sf::ai
