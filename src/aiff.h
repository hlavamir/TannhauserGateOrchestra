// Reads AIFF and AIFF-C without compression, for systems that can't do it themselves. Needs nothing from the system.
// Every size in the file is only believed as far as the file really goes.
#pragma once
#include "source.h"
#include <cstring>
#include <istream>

namespace fo {
inline bool isAiff(std::istream& f) { char h[12] = {}; f.clear(); f.seekg(0); f.read(h, 12); return f.gcount() == 12 && !std::memcmp(h, "FORM", 4) && (!std::memcmp(h + 8, "AIFF", 4) || !std::memcmp(h + 8, "AIFC", 4)); }

// Up to two minutes, as they are: the loudness is left alone. False: damaged, or a kind it doesn't know.
inline bool readAiff(std::istream& f, Sample& s, bool& cut) {
    const auto whole = [](const unsigned char* p, int n) { uint64_t v = 0; while (n--) v = v << 8 | *p++; return v; };
    if (!isAiff(f)) return false;
    uint64_t ch = 0, frames = 0, bits = 0, data = 0, bytes = 0; char kind[5] = "NONE"; bool known = false;
    for (uint64_t at = 12; !(known && data);) {      // the parts of the file, in any order
        unsigned char h[8], c[22] = {}; f.clear(); f.seekg((std::streamoff)at); if (!f.read((char*)h, 8)) break;
        const uint64_t size = whole(h + 4, 4);
        if (!std::memcmp(h, "COMM", 4)) {
            f.read((char*)c, (std::streamsize)std::min<uint64_t>(size, 22)); if (f.gcount() < 18) return false;
            ch = whole(c, 2); frames = whole(c + 2, 4); bits = whole(c + 6, 2); s.sr = std::ldexp((double)whole(c + 10, 8), (int)(whole(c + 8, 2) & 0x7fff) - 16383 - 63); if (f.gcount() == 22) std::memcpy(kind, c + 18, 4); known = true;
        } else if (!std::memcmp(h, "SSND", 4)) { if (!f.read((char*)c, 8)) return false; const uint64_t skip = 8 + whole(c, 4); data = at + 8 + skip; bytes = size > skip ? size - skip : 0; }
        at += 8 + size + (size & 1);
    }
    const auto is = [&](const char* k) { return !std::memcmp(kind, k, 4); }; const bool little = is("sowt"), real = is("fl32") || is("FL32") || is("fl64") || is("FL64");
    if (!known || !data || !(is("NONE") || is("twos") || is("in24") || is("in32") || little || real) || ch < 1 || ch > 64 || !(s.sr >= 4000 && s.sr <= 400000)) return false;
    const int w = real ? (kind[2] == '6' ? 8 : 4) : is("in24") ? 3 : is("in32") ? 4 : (int)(bits + 7) / 8; if (w < 1 || (!real && w > 4)) return false;
    const auto value = [&](const unsigned char* p) -> float {
        if (real) { const uint64_t u = whole(p, w); double d; if (w == 8) std::memcpy(&d, &u, 8); else { const uint32_t v = (uint32_t)u; float x; std::memcpy(&x, &v, 4); d = x; } return std::isfinite(d) && std::fabs(d) < 1e6 ? (float)d : 0; }
        uint32_t u = 0; for (int i = 0; i < w; i++) u = u << 8 | p[little ? w - 1 - i : i]; return (float)((double)(int32_t)(u << (32 - 8 * w)) / 2147483648.);      // the highest byte to the top, for the sign
    };
    const size_t step = (size_t)w * (size_t)ch, most = (size_t)(s.sr * 120); uint64_t left = std::min(frames, bytes / step); std::vector<unsigned char> b(step * 4096); f.clear(); f.seekg((std::streamoff)data);
    while (left && s.l.size() < most) {
        const size_t want = (size_t)std::min<uint64_t>({left, 4096, most - s.l.size()}); f.read((char*)b.data(), (std::streamsize)(want * step)); const size_t got = (size_t)f.gcount() / step;
        for (size_t i = 0; i < got; i++) { const unsigned char* p = &b[i * step]; const float x = value(p); s.l.push_back(x); s.r.push_back(ch > 1 ? value(p + w) : x); }
        if (got < want) break;
        left -= got;
    }
    cut = s.l.size() >= most; return s.l.size() > 8;
}
}  // namespace fo
