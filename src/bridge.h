// What the page and the plugin tell each other, the same on every system. The window (view_mac.mm, view_win.cpp) derives from it,
// runs the scripts it returns in the page, and passes on what the page posts. Main thread only.
#pragma once
#include "json.h"
#include "plugin.h"
#include "xl3.h"

namespace fo {
class Bridge {
  public:
    explicit Bridge(Plugin* p) : plug(p) { fresh(); }
    virtual ~Bridge() = default;

    // To run before anything in the page does
    static std::string intro() {
        std::string t = "window.FO={enums:"; t += ENUMS_JSON; t += ",params:[";
        for (int i = 0; i < NPAR; i++) t += (i ? ",[" : "[") + std::to_string(playerOf(i)) + ",\"" + def(i).key + "\"," + (canMod(i) ? "1,\"" : "0,\"") + def(i).title + "\"]";
        t += "],version:\"" FO_VERSION; if (*FO_TAG) t += " " FO_TAG; return t + "\"};";
    }
    void fresh() { std::fill(known, known + NPAR, NAN); knownRec = 0; knownMod = knownNames = 0; }      // a page that has just loaded knows nothing yet
    // To run about 30 times a second while the window can be seen
    std::string tick() {
        std::vector<double> p; for (int i = 0; i < NPAR; i++) { const double v = plug->shown(i); if (!isPlace(i) && !(std::fabs(v - known[i]) < 1e-9)) { known[i] = v; p.push_back(i); p.push_back(v); } }
        std::vector<float> r(NP * TELE), s(NSRC); for (int i = 0; i < NP * TELE; i++) r[(size_t)i] = plug->tele(i); for (int k = 0; k < NSRC; k++) s[(size_t)k] = plug->sourceNow(k);
        std::vector<double> y(NLFO); for (int k = 0; k < NLFO; k++) y[(size_t)k] = plug->turns(k);
        std::string o = "window.FO&&FO.tick&&FO.tick({"; const auto put = [&](const char* k, const auto& v) { if (o.back() != '{') o += ','; o += '"'; o += k; o += "\":"; add(o, v); };
        put("p", p); put("r", r); put("n", plug->notesNow()); put("h", plug->heldKeys()); put("m", plug->midiHere()); put("q", plug->inputLevel()); put("l", plug->lingering()); put("name", plug->setupName()); put("k", plug->storedName()); put("v", s); put("y", y);
        if (const int k = plug->recordingVersion(); k != knownRec) {
            knownRec = k; const auto q = plug->recording(); std::vector<double> peaks; for (float x : q.peaks) peaks.push_back(std::round(x * 1000) / 1000);
            o += ",\"rec\":{"; put("name", q.name); put("path", q.path); put("seconds", q.seconds); put("missing", q.missing); put("peaks", peaks); o += '}';
        }
        if (const uint32_t k = plug->assignments(); k != knownMod) { knownMod = k; std::vector<double> a; for (auto& x : plug->assigned()) for (double v : {(double)x.ix, (double)x.place, (double)x.s.src, (double)x.s.amt}) a.push_back(v); put("mod", a); }
        if (const uint32_t k = plug->namings(); k != knownNames) { knownNames = k; o += ",\"names\":["; for (auto& t : plug->macroNames()) { if (o.back() != '[') o += ','; add(o, t); } o += ']'; }
        if (ticks++ % 30 == 0) unit = xl3::here(); put("x", std::vector<int>{unit, plug->panel.load()});
        if (!news.empty()) { put("say", news); news.clear(); }
        return o + "});0";
    }
    void message(const std::string& json) {      // the page posted this
        Json m; if (!Json::parse(json, m) || m.kind != Json::kObject) return;
        if (m["set"]) {
            const auto v = m["set"].numbers(); std::vector<std::pair<int, double>> c; for (size_t i = 0; i + 1 < v.size(); i += 2) c.push_back({(int)v[i], v[i + 1]});
            plug->edit(c, m["bulk"].yes(), m["name"].s);
            for (auto& x : c) if (x.first >= 0 && x.first < NPAR) { const double v = plug->shown(x.first); known[x.first] = std::fabs(v - x.second) <= 1e-6 * std::max(1., std::fabs(v)) ? v : x.second; }      // the page already shows these, unless the plugin kept a value of its own
        }
        if (m["mod"]) {
            const auto v = m["mod"].numbers(); std::vector<Plugin::Assigned> c; for (size_t i = 0; i + 3 < v.size(); i += 4) c.push_back({(int)v[i], (int)v[i + 1], {(int32_t)v[i + 2], (float)v[i + 3]}});
            const bool same = knownMod == plug->assignments(); plug->assign(c, m["all"].yes()); if (same) knownMod = plug->assignments();      // the page already shows these
        }
        if (m["names"]) {      // a setup brings all eight
            std::vector<std::string> t; for (auto& x : m["names"].a) t.push_back(x.s); const bool same = knownNames == plug->namings(); plug->nameMacros(t); if (same) knownNames = plug->namings();
        }
        if (m["call"].kind == Json::kNumber) { plug->nameMacro((int)m["call"].n, m["text"].s); }
        if (m["typing"]) typing = m["typing"].yes();
        if (m["load"]) choose();
        if (m["touch"]) plug->touch(m["touch"].yes());
        if (m["store"]) plug->store();
        if (m["restore"]) news = plug->restore();
        if (m["release"]) plug->letGoOfAll();
        if (m["xl"].kind == Json::kNumber) plug->setPanel((int)clampd(m["xl"].n, 0, 16));
        if (m["held"]) { std::vector<int> k; for (double x : m["held"].numbers()) k.push_back((int)x); plug->hold(k); }
        if (m["grip"].kind == Json::kNumber) grip((int)m["grip"].n);
        if (const auto s = m["size"].numbers(); s.size() == 1) ask(s[0]);
    }
    void take(const std::string& path) { news = plug->loadSample(path, true); }      // a recording, chosen or dropped on the window. In UTF-8

  protected:
    virtual void choose() = 0;               // ask for a recording, then take() it
    virtual void grip(int k) = 0;            // the corner of the page: 1 pressed, 2 dragged, 0 let go
    virtual void ask(double width) = 0;      // the page wants the window this wide
    // The window always keeps its shape
    static double along(double w, double h) { return UI_W * (w * UI_W + h * UI_H) / (UI_W * (double)UI_W + UI_H * (double)UI_H); }      // nearest width on the line of fixed shape
    static int widthFor(double w) { return (int)clampd(std::round(w), UI_MIN_W, UI_MAX_W); }
    static int widthFor(double w, double h, int oldW, int oldH) { return widthFor(h == oldH ? w : w == oldW ? h * UI_W / UI_H : along(w, h)); }      // follow the side that was dragged, or the corner
    Plugin* plug; bool typing = false;      // typing: the user is writing a name, so letters and space are not for the host

  private:
    std::string news; int knownRec = 0, ticks = 0; uint32_t knownMod = 0, knownNames = 0; bool unit = false; double known[NPAR];
};
}  // namespace fo
