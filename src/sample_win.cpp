// Reads any audio file Windows understands: WAV, FLAC, MP3, M4A, WMA. AIFF, which it doesn't, is read in aiff.h.
#include "aiff.h"
#include <windows.h>
#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>
#include <fstream>

namespace fo {
namespace {
using Microsoft::WRL::ComPtr;
std::wstring wide(const std::string& s) { std::wstring w((size_t)MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), (int)s.size(), nullptr, 0), 0); MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), (int)w.size()); return w; }

std::wstring full(const std::wstring& p) {      // Windows needs paths of 260 letters and more in a special form
    if (p.size() < 248 || p.compare(0, 4, L"\\\\?\\") == 0) return p;
    std::wstring w(32768, 0); w.resize(GetFullPathNameW(p.c_str(), (DWORD)w.size(), w.data(), nullptr)); return w.compare(0, 2, L"\\\\") == 0 ? L"\\\\?\\UNC" + w.substr(1) : L"\\\\?\\" + w;
}

struct Media {      // some editions of Windows come without it. Its libraries are only looked for here (/DELAYLOAD), or the whole plugin would not load there
    bool com = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)), on = false;      // the host usually has set up this thread already, its way is fine too
    Media() { on = LoadLibraryExW(L"mfplat.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32) && LoadLibraryExW(L"mfreadwrite.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32) && SUCCEEDED(MFStartup(MF_VERSION, MFSTARTUP_LITE)); }
    ~Media() { if (on) MFShutdown(); if (com) CoUninitialize(); }
};
constexpr DWORD FIRST = (DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM;

bool format(IMFSourceReader* r, UINT32& ch, UINT32& rate) {
    ComPtr<IMFMediaType> t; GUID sub = {}; UINT32 bits = 0; ch = rate = 0;
    return SUCCEEDED(r->GetCurrentMediaType(FIRST, &t)) && SUCCEEDED(t->GetGUID(MF_MT_SUBTYPE, &sub)) && sub == MFAudioFormat_Float && SUCCEEDED(t->GetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, &bits)) && bits == 32
        && SUCCEEDED(t->GetUINT32(MF_MT_AUDIO_NUM_CHANNELS, &ch)) && SUCCEEDED(t->GetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, &rate)) && rate >= 4000 && rate <= 400000 && ch >= 1 && ch <= 64;
}
bool read(const std::wstring& path, Sample& s, bool& cut) {      // up to two minutes, as they are
    ComPtr<IMFByteStream> file; ComPtr<IMFSourceReader> r; ComPtr<IMFMediaType> want; UINT32 ch, rate;
    if (FAILED(MFCreateFile(MF_ACCESSMODE_READ, MF_OPENMODE_FAIL_IF_NOT_EXIST, MF_FILEFLAGS_NONE, path.c_str(), &file)) || FAILED(MFCreateSourceReaderFromByteStream(file.Get(), nullptr, &r))) return false;
    if (FAILED(r->SetStreamSelection((DWORD)MF_SOURCE_READER_ALL_STREAMS, FALSE)) || FAILED(r->SetStreamSelection(FIRST, TRUE))) return false;
    if (FAILED(MFCreateMediaType(&want)) || FAILED(want->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio)) || FAILED(want->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_Float)) || FAILED(r->SetCurrentMediaType(FIRST, nullptr, want.Get())) || !format(r.Get(), ch, rate)) return false;
    s.sr = rate; const size_t most = (size_t)rate * 120;
    for (;;) {
        DWORD flags = 0; ComPtr<IMFSample> piece; if (FAILED(r->ReadSample(FIRST, 0, nullptr, &flags, nullptr, &piece)) || flags & MF_SOURCE_READERF_ERROR) return s.l.size() > 8;      // damaged further on: keep the beginning
        if (flags & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED) { UINT32 now; if (!format(r.Get(), ch, now)) return false; if (now != rate) { if (!s.l.empty()) return true; s.sr = rate = now; } }
        if (piece) {
            ComPtr<IMFMediaBuffer> b; BYTE* data; DWORD bytes; if (FAILED(piece->ConvertToContiguousBuffer(&b)) || FAILED(b->Lock(&data, nullptr, &bytes))) return s.l.size() > 8;
            const float* f = (const float*)data; const size_t n = bytes / 4 / ch; for (size_t i = 0; i < n && s.l.size() < most; i++) { const float x = f[i * ch], y = ch > 1 ? f[i * ch + 1] : x; s.l.push_back(std::isfinite(x) ? x : 0); s.r.push_back(std::isfinite(y) ? y : 0); }
            b->Unlock(); if (s.l.size() >= most) { cut = true; return true; }
        }
        if (flags & MF_SOURCE_READERF_ENDOFSTREAM) return true;
    }
}
}  // namespace

bool loadAudio(const std::string& path, Sample& s, bool& cut) {
    cut = false; s.l.clear(); s.r.clear(); const std::wstring w = full(wide(path)); if (w.empty()) return false;
    if (std::ifstream f(w.c_str(), std::ios::binary); f && isAiff(f)) { if (!readAiff(f, s, cut)) return false; }
    else { f.close(); Media m; if (!m.on || !read(w, s, cut)) return false; }
    float top = 0; for (auto* v : {&s.l, &s.r}) for (float x : *v) top = std::max(top, std::fabs(x));
    if (s.l.size() < 64 || top < 1e-4f) return false;
    const float g = .4f / top; for (auto* v : {&s.l, &s.r}) for (float& x : *v) x *= g;
    return true;
}
}  // namespace fo
