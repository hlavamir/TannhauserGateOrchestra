// Reads any audio file macOS understands: WAV, AIFF, FLAC, MP3, M4A, CAF.
#import <AudioToolbox/AudioToolbox.h>
#import <Foundation/Foundation.h>
#include "source.h"

namespace fo {
bool loadAudio(const std::string& path, Sample& s, bool& cut) {
    @autoreleasepool {
        NSString* p = [NSString stringWithUTF8String:path.c_str()]; NSURL* u = p.length ? [NSURL fileURLWithPath:p] : nil; ExtAudioFileRef f = nullptr;
        if (!u || ExtAudioFileOpenURL((__bridge CFURLRef)u, &f) != noErr) return false;
        AudioStreamBasicDescription in = {}, out = {}; UInt32 z = sizeof in; bool ok = ExtAudioFileGetProperty(f, kExtAudioFileProperty_FileDataFormat, &z, &in) == noErr && in.mSampleRate >= 4000 && in.mSampleRate <= 400000 && in.mChannelsPerFrame >= 1 && in.mChannelsPerFrame <= 64;
        const UInt32 ch = in.mChannelsPerFrame; out.mSampleRate = in.mSampleRate; out.mFormatID = kAudioFormatLinearPCM; out.mFormatFlags = kAudioFormatFlagsNativeFloatPacked; out.mChannelsPerFrame = ch; out.mBitsPerChannel = 32; out.mFramesPerPacket = 1; out.mBytesPerFrame = out.mBytesPerPacket = 4 * ch;
        ok = ok && ExtAudioFileSetProperty(f, kExtAudioFileProperty_ClientDataFormat, sizeof out, &out) == noErr;
        const size_t most = ok ? (size_t)(in.mSampleRate * 120) : 0; std::vector<float> b(8192 * (ok ? ch : 1)); cut = false; s.l.clear(); s.r.clear(); s.sr = in.mSampleRate;
        while (ok) {
            AudioBufferList l; l.mNumberBuffers = 1; l.mBuffers[0] = {ch, (UInt32)(b.size() * 4), b.data()}; UInt32 n = 8192; if (ExtAudioFileRead(f, &n, &l) != noErr) { ok = s.l.size() > 8; break; } if (!n) break;
            for (UInt32 i = 0; i < n && s.l.size() < most; i++) { const float x = b[i * ch], y = ch > 1 ? b[i * ch + 1] : x; s.l.push_back(std::isfinite(x) ? x : 0); s.r.push_back(std::isfinite(y) ? y : 0); }
            if (s.l.size() >= most) { cut = true; break; }
        }
        ExtAudioFileDispose(f); float top = 0; for (auto* v : {&s.l, &s.r}) for (float x : *v) top = std::max(top, std::fabs(x));
        if (!ok || s.l.size() < 64 || top < 1e-4f) return false;
        const float g = .4f / top; for (auto* v : {&s.l, &s.r}) for (float& x : *v) x *= g;
        return true;
    }
}
}  // namespace fo
