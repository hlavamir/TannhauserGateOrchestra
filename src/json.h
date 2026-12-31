// Just enough JSON for the messages between the page and the plugin. Never depends on the language of the system:
// a host may have switched the decimal point to a comma.
#pragma once
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <locale>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace fo {
struct Json {
    enum Kind { kNull, kBool, kNumber, kText, kList, kObject } kind = kNull;
    double n = 0; std::string s; std::vector<Json> a; std::map<std::string, Json> o;
    explicit operator bool() const { return kind != kNull; }      // is it there at all
    bool yes() const { return n != 0; }
    const Json& operator[](const char* k) const { static const Json none; const auto i = o.find(k); return i == o.end() ? none : i->second; }
    std::vector<double> numbers() const { std::vector<double> v; for (auto& x : a) if (x.kind == kNumber || x.kind == kBool) v.push_back(x.n); return v; }

    static bool parse(const std::string& t, Json& out) { const char *p = t.data(), *e = p + t.size(); out = Json(); const bool ok = value(p, e, out, 0); skip(p, e); if (ok && p == e) return true; out = Json(); return false; }

  private:
    static void skip(const char*& p, const char* e) { while (p < e && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')) p++; }
    static bool word(const char*& p, const char* e, const char* w) { const char* q = p; while (*w) if (q == e || *q++ != *w++) return false; p = q; return true; }
    static bool hex(const char*& p, const char* e, unsigned& u) { u = 0; for (int i = 0; i < 4; i++, p++) { if (p == e) return false; const char c = *p; const int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; if (d < 0) return false; u = u * 16 + (unsigned)d; } return true; }
    static void utf8(std::string& s, unsigned u) {
        if (u < 0x80) s += (char)u; else if (u < 0x800) { s += (char)(0xc0 | u >> 6); s += (char)(0x80 | (u & 63)); }
        else if (u < 0x10000) { s += (char)(0xe0 | u >> 12); s += (char)(0x80 | (u >> 6 & 63)); s += (char)(0x80 | (u & 63)); }
        else { s += (char)(0xf0 | u >> 18); s += (char)(0x80 | (u >> 12 & 63)); s += (char)(0x80 | (u >> 6 & 63)); s += (char)(0x80 | (u & 63)); }
    }
    static bool text(const char*& p, const char* e, std::string& s) {
        if (p == e || *p++ != '"') return false;
        while (p < e && *p != '"') {
            if (*p != '\\') { s += *p++; continue; }
            if (++p == e) return false;
            const char c = *p++;
            if (c == 'u') {
                unsigned u, v; if (!hex(p, e, u)) return false;
                if (u >= 0xd800 && u < 0xdc00) { if (!word(p, e, "\\u") || !hex(p, e, v) || v < 0xdc00 || v > 0xdfff) return false; u = 0x10000 + ((u - 0xd800) << 10) + (v - 0xdc00); }
                utf8(s, u);
            } else if (c == 'n') s += '\n'; else if (c == 't') s += '\t'; else if (c == 'r') s += '\r'; else if (c == 'b') s += '\b'; else if (c == 'f') s += '\f'; else if (c == '"' || c == '\\' || c == '/') s += c; else return false;
        }
        return p < e && *p++ == '"';
    }
    static bool value(const char*& p, const char* e, Json& v, int depth) {
        skip(p, e); if (p == e || depth > 20) return false;
        if (*p == '"') { v.kind = kText; return text(p, e, v.s); }
        if (*p == '[') { v.kind = kList; p++; skip(p, e); if (p < e && *p == ']') { p++; return true; } for (;;) { v.a.emplace_back(); if (!value(p, e, v.a.back(), depth + 1)) return false; skip(p, e); if (p == e) return false; const char c = *p++; if (c == ']') return true; if (c != ',') return false; } }
        if (*p == '{') { v.kind = kObject; p++; skip(p, e); if (p < e && *p == '}') { p++; return true; } for (;;) { std::string k; skip(p, e); if (!text(p, e, k)) return false; skip(p, e); if (p == e || *p++ != ':' || !value(p, e, v.o[k], depth + 1)) return false; skip(p, e); if (p == e) return false; const char c = *p++; if (c == '}') return true; if (c != ',') return false; } }
        if (word(p, e, "null")) return true;
        if (word(p, e, "true")) { v.kind = kBool; v.n = 1; return true; }
        if (word(p, e, "false")) { v.kind = kBool; return true; }
        const char* q = p; while (q < e && ((*q >= '0' && *q <= '9') || *q == '-' || *q == '+' || *q == '.' || *q == 'e' || *q == 'E')) q++;
        if (q == p) return false;
        std::istringstream in(std::string(p, q)); in.imbue(std::locale::classic()); p = q; v.kind = kNumber; return (bool)(in >> v.n) && in.peek() == EOF;
    }
};

// Writing: add(out, …) appends one value
inline void add(std::string& o, double v, int digits = 17) { char b[40]; std::snprintf(b, sizeof b, "%.*g", digits, std::isfinite(v) ? v : 0.); for (char* c = b; *c; c++) if (*c == ',') *c = '.'; o += b; }
inline void add(std::string& o, float v) { add(o, (double)v, 9); }
inline void add(std::string& o, int v) { o += std::to_string(v); }
inline void add(std::string& o, bool v) { o += v ? "true" : "false"; }
inline void add(std::string& o, const std::string& s) {      // UTF-8. Bytes that are none become question marks
    o += '"';
    for (size_t i = 0; i < s.size();) {
        const unsigned char c = (unsigned char)s[i]; size_t n = c < 0x80 ? 1 : c >= 0xc2 && c < 0xe0 ? 2 : c >= 0xe0 && c < 0xf0 ? 3 : c >= 0xf0 && c < 0xf5 ? 4 : 0; bool ok = n && i + n <= s.size(); for (size_t k = 1; ok && k < n; k++) ok = ((unsigned char)s[i + k] & 0xc0) == 0x80;
        if (ok && n == 3) { const unsigned char d = (unsigned char)s[i + 1]; ok = !(c == 0xe0 && d < 0xa0) && !(c == 0xed && d > 0x9f); } if (ok && n == 4) { const unsigned char d = (unsigned char)s[i + 1]; ok = !(c == 0xf0 && d < 0x90) && !(c == 0xf4 && d > 0x8f); }
        if (!ok) { o += '?'; i++; continue; }
        if (c == '"' || c == '\\') { o += '\\'; o += (char)c; } else if (c < 0x20) { char b[8]; std::snprintf(b, sizeof b, "\\u%04x", c); o += b; } else o.append(s, i, n);
        i += n;
    }
    o += '"';
}
template <class T> void add(std::string& o, const std::vector<T>& v) { o += '['; for (size_t i = 0; i < v.size(); i++) { if (i) o += ','; add(o, v[i]); } o += ']'; }
}  // namespace fo
