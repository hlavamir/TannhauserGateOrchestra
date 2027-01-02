// What the host sees: a short list in a fixed order, and Up/Down, which moves two filters at once.
int automationTest(VST3::Hosting::Module::Ptr m) {
    { Inst p(m); std::string all, bad; int can = 0; for (int i = 0; i < p.ctl->getParameterCount(); i++) { ParameterInfo q; p.ctl->getParameterInfo(i, q); char t[128]; int k = 0; for (; q.title[k]; k++) t[k] = (char)q.title[k]; t[k] = 0; can += (q.flags & ParameterInfo::kCanAutomate) != 0; all += std::string(t) + "|"; if (((q.flags & ParameterInfo::kCanAutomate) != 0) != (i < NHOST)) bad += t; }
      std::string want; for (int i = 1; i <= 8; i++) want += "Macro " + std::to_string(i) + "|"; for (int i = 1; i <= 8; i++) want += std::to_string(i) + " Level|"; want += "Alien|Motion|Attack|Distance|Room length|Space guard|Dry/Wet|Volume|"; for (const char* k : {"Up/Down", "Width", "Solo", "On"}) for (int i = 1; i <= 8; i++) want += std::to_string(i) + " " + k + "|"; want += "Sustain pedal|Pitch bend|Modulation wheel|";
      CHECK(can == 56 && bad.empty() && all == want, "the host can move %d parameters, in the right order %s", can, all == want ? "" : all.c_str()); }
    const auto val = [](Inst& p, const char* k, int pl) { const int i = P(k, pl); return toPlain(def(i), p.ctl->getParamNormalized(idOf(i))); };
    const auto saved = [](Inst& p) { MemoryStream s; p.comp->getState(&s); std::map<int, double> o; const char* d = s.getData(); int32 n; memcpy(&n, d + 8, 4); for (int i = 0; i < n; i++) { int32 id; double v; memcpy(&id, d + 12 + i * 12, 4); memcpy(&v, d + 16 + i * 12, 8); o[ixOf((uint32)id)] = v; } return o; };      // what the sound engine works with
    std::vector<float> L(512), R(512); const auto run = [&](Inst& p) { p.run(L.data(), R.data(), 512); };
    { // the host moves players up and down
      Inst p(m); p.go(48000); const double r0 = val(p, "lp", 3) / val(p, "hp", 3); double off = 0, top = 0, low = 0, twice = 0;
      for (int k = 0; k <= 400; k++) { const double v = k < 200 ? k / 199. : k == 400 ? .25 : 1 - (k - 200) / 199.; setP(p, P("place", 3), v); run(p); auto s = saved(p); const double hp = s[P("hp", 3)], lp = s[P("lp", 3)]; off = std::max({off, std::fabs(lp / hp / r0 - 1), std::fabs(val(p, "lp", 3) / lp - 1), std::fabs(placeOf(hp, lp) - v)}); if (k == 199) top = lp; if (k == 399) low = hp; if (k == 400) twice = hp; }
      CHECK(off < 1e-6 && std::fabs(top - 18000) < 1 && std::fabs(low - 20) < .1 && twice > 25, "Up/Down moves a player from %.0f to %.0f Hz and keeps its shape, in the sound and in the window (error %.0e)", low, top, off);
      CHECK(p.h.edits.empty(), "and does not talk back to the host"); }
    { // as wide as it can be: nowhere to go
      Inst p(m); p.go(48000); setP(p, P("hp", 2), 20); setP(p, P("lp", 2), 18000); run(p); for (double v : {0., 1., .3}) { setP(p, P("place", 2), v); run(p); } auto s = saved(p); CHECK(std::fabs(s[P("hp", 2)] - 20) < .01 && std::fabs(s[P("lp", 2)] - 18000) < 1, "a player that fills the whole range stays (%.0f to %.0f Hz)", s[P("hp", 2)], s[P("lp", 2)]); }
    { // saved and opened again, also from a set that did not know it
      Inst p(m); p.go(48000); setP(p, P("place", 5), .8); setP(p, P("hp", 1), 300); run(p); MemoryStream s; p.comp->getState(&s); s.seek(0, IBStream::kIBSeekSet, nullptr); Inst q(m); q.comp->setState(&s); double w = 0; for (int i = 0; i < NP; i++) w = std::max(w, std::fabs(val(q, "place", i) - placeOf(val(q, "hp", i), val(q, "lp", i)))); CHECK(w < 1e-9 && std::fabs(val(q, "place", 5) - .8) < 1e-6 && std::fabs(val(q, "hp", 1) - 300) < 1e-6, "it fits the filters when a set is opened"); }
    std::printf("%d failed\n", fails); return fails;
}
