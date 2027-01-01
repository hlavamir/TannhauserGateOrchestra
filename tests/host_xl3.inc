// A pretend Launch Control XL 3 turns, slides and presses; the plugin answers. The channel is chosen through a saved state, the
// window does it in host_ui.inc.
static void panelSay(int v, Inst& p) {      // what the state has in the place of the channel, see Plugin::getState
    MemoryStream s; p.comp->getState(&s); const char off[] = {3, 0, 0, 0, 'o', 'f', 'f'}; char* d = s.getData(); char* e = d + s.getSize(); char* at = std::search(d, e, off, off + 7); if (at == e) { std::printf("no channel in the state\n"); std::exit(1); }
    int32 x = v; memcpy(at + 7, &x, 4); s.seek(0, IBStream::kIBSeekSet, nullptr); p.comp->setState(&s);
}
static int panelOf(Inst& p) { MemoryStream s; p.comp->getState(&s); const char off[] = {3, 0, 0, 0, 'o', 'f', 'f'}; char* d = s.getData(); char* e = d + s.getSize(); char* at = std::search(d, e, off, off + 7); int32 x = -1; if (at != e) memcpy(&x, at + 7, 4); return x; }
int xl3Test(VST3::Hosting::Module::Ptr m) {
    [NSApplication sharedApplication]; [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
    Inst p(m); p.go(48000); __block std::vector<std::array<int, 3>> out;
    [NSNotificationCenter.defaultCenter addObserverForName:@"FOTestOut" object:nil queue:nil usingBlock:^(NSNotification* n) { const uint8_t* b = (const uint8_t*)[n.userInfo[@"bytes"] bytes]; out.push_back({b[0], b[1], b[2]}); }];
    const auto in = [](bool modes, std::vector<uint8_t> b) { [NSNotificationCenter.defaultCenter postNotificationName:@"FOTestIn" object:nil userInfo:@{@"modes": @(modes), @"bytes": [NSData dataWithBytes:b.data() length:b.size()]}]; };
    const auto cc = [&](int c, int v) { in(false, {0xb3, (uint8_t)c, (uint8_t)v}); spin(.012); };
    const auto val = [&](const char* k, int pl) { const int i = P(k, pl); return toPlain(def(i), p.ctl->getParamNormalized(idOf(i))); };
    const auto near = [](double a, double b, double e = .012) { return std::fabs(a - b) < e; };
    // off until someone chooses a channel, also in a song from 1.7, where it was on for everyone
    { const double was = val("level", 0); for (int v = 10; v < 100; v += 10) cc(5, v); panelSay(1, p); for (int v = 10; v < 100; v += 10) cc(5, v); spin(.4); CHECK(val("level", 0) == was && p.h.edits.empty() && out.empty() && panelOf(p) == 0, "off by default, also in songs from before"); }
    panelSay(104, p); CHECK(panelOf(p) == 104, "the channel is saved with the song"); for (uint8_t ch : {0xb0, 0xb2, 0xb4, 0xbf}) for (uint8_t v = 10; v < 100; v += 10) in(false, {ch, 5, v}); spin(.4); CHECK(p.h.edits.empty() && out.empty(), "other channels are left alone");
    // faders: value 0.74, fader standing at 0.30. It must not jump, and both must meet at the end
    const double l0 = val("level", 0); cc(5, 38); const double l1 = val("level", 0); cc(5, 40); const double l2 = val("level", 0); for (int v = 42; v <= 127; v++) cc(5, v); const double l3 = val("level", 0); for (int v = 126; v >= 0; v -= 2) cc(5, v); cc(5, 0);
    CHECK(l1 == l0 && l2 > l0 && l2 < l0 + .03 && near(l3, 1, 1e-6) && near(val("level", 0), 0, 1e-6), "a fader picks its player's level up without a jump (%.2f, %.2f, %.2f), reaches both ends", l0, l2, l3);
    const int open = p.h.begin - p.h.end; spin(.8); CHECK(p.h.begin == 1 && p.h.end == 1 && open == 1, "one movement is one gesture for the host");
    // everything is shown on the unit, on the channel it uses
    bool chan = true; std::map<int, int> shown; for (auto& o : out) { chan &= o[0] == 0xb3; shown[o[1]] = o[2]; } CHECK(shown.size() == 40 && chan && shown[13] == 0 && shown[20] == 0 && shown[45] == 127 && shown[37] == 0, "%d encoders and lights set on the unit", (int)shown.size());
    // the macros. A bipolar one finds its middle again, and a new value is shown on the unit
    { const double alien = val("alien", -1), vol = val("volume", -1); cc(13, 74); cc(20, 90); CHECK(near(val("u1", -1), 74 / 127.) && near(val("u8", -1), 90 / 127.) && val("u2", -1) == 0 && val("alien", -1) == alien && val("volume", -1) == vol, "top encoders: the macros (%.2f, %.2f), no longer the main knobs", val("u1", -1), val("u8", -1)); }
    p.ctl->setParamNormalized(idOf(mUserBoth + 1), 1); p.ctl->setParamNormalized(idOf(mUser + 1), .5); spin(.4); { const int mid = shown[14]; for (auto& o : out) if (o[1] == 14) shown[14] = o[2]; const int was = shown[14]; cc(14, 90); const double up = val("u2", -1); cc(14, 64); const double back = val("u2", -1); cc(14, 20); cc(14, 63); CHECK(mid == 0 && was == 64 && near(up, 90 / 127.) && back == .5 && val("u2", -1) == .5, "a bipolar macro stands in the middle (%d) and finds it again (%.3f)", was, back); }
    // middle row: up and down in the picture, shape unchanged
    spin(.5); const int f0 = shown[24]; const double r0 = val("lp", 3) / val("hp", 3), h0 = val("hp", 3); cc(24, f0 + 10); const double h1 = val("hp", 3), r1 = val("lp", 3) / val("hp", 3); for (int v = f0 + 12; v < 127; v += 3) cc(24, v); cc(24, 127); const double top = val("lp", 3), r2 = top / val("hp", 3); for (int v = 124; v >= 0; v -= 4) cc(24, v); cc(24, 0);
    CHECK(h1 > h0 * 1.1 && near(r1 / r0, 1, 1e-6) && near(r2 / r0, 1, 1e-6) && near(top, 18000, 30) && near(val("hp", 3), 20, .1) && near(val("lp", 3) / val("hp", 3) / r0, 1, 1e-6), "middle encoders move a player up (to %.0f Hz) and down without changing its shape", top);
    cc(33, shown[33] + 20); CHECK(near(val("width", 4), .25 + 20 / 127.), "bottom encoders: width %.2f", val("width", 4));
    // buttons that send 127 and 0
    cc(38, 127); cc(38, 0); const double s1 = val("solo", 1); spin(.1); cc(38, 127); cc(38, 0); const double s2 = val("solo", 1); cc(47, 127); cc(47, 0); CHECK(s1 == 1 && s2 == 0 && val("on", 2) == 0, "upper buttons solo, lower buttons switch players off and on");
    cc(39, 127); const double t1 = val("solo", 2); spin(.8); cc(39, 0); CHECK(t1 == 1 && val("solo", 2) == 0, "holding a button is temporary");
    // buttons that change between 127 and 0
    cc(40, 127); const double a1 = val("solo", 3); spin(.9); cc(40, 0); const double a2 = val("solo", 3); spin(.9); cc(40, 127); CHECK(a1 == 1 && a2 == 0 && val("solo", 3) == 1, "buttons set to toggle work too"); spin(.9); cc(40, 0);
    // a unit that sends back what it is told must not start a loop
    { spin(.4); out.clear(); p.ctl->setParamNormalized(idOf(P("solo", 5)), 1); for (int i = 0; i < 40; i++) { spin(.01); auto o = out; out.clear(); for (auto& x : o) in(false, {(uint8_t)x[0], (uint8_t)x[1], (uint8_t)x[2]}); } CHECK(val("solo", 5) == 1, "echoes do not start a loop"); }
    // the window or the host moved a value; the unit ignored the update and carries on from its old position
    { spin(.4); const double before = val("u3", -1); cc(15, 70); const int at = 70; p.ctl->setParamNormalized(idOf(mUser + 2), .9); spin(.6); cc(15, at + 1); const double v = val("u3", -1); CHECK(before == 0 && v > .895 && v < .93, "an encoder that missed an update does not jump (%.2f)", v); }
    // while the unit shows another mode, nothing is sent to it. Back again, it gets everything that changed
    in(true, {0xb6, 30, 7}); spin(.05); out.clear(); p.ctl->setParamNormalized(idOf(P("width", 6)), .9); spin(.4); { const bool quiet = out.empty(); in(true, {0xb6, 30, 9}); spin(.4); bool told = false; for (auto& o : out) told |= o[1] == 35 && o[2] == 114; CHECK(quiet && told, "another mode of the unit gets no values, coming back it gets the new ones"); }
    cc(11, 90); cc(11, 100);
    // a second instance: a copy of the track, then one with a channel of its own
    { Inst q(m); q.go(48000); panelSay(104, q); const int copy = panelOf(q); const double a = val("level", 6); cc(11, 90); const double b = val("level", 6); CHECK(copy == 0 && a != b && q.h.edits.empty(), "a copy of a track does not take the unit away");
      panelSay(105, q); in(false, {0xb4, 11, 40}); in(false, {0xb4, 11, 50}); spin(.05); const double c = val("level", 6); const double own = q.ctl->getParamNormalized(idOf(P("level", 6))); const size_t n = q.h.edits.size(); cc(11, 80); CHECK(b == c && n > 0 && val("level", 6) != c && q.ctl->getParamNormalized(idOf(P("level", 6))) == own, "two orchestras on two channels, each with its own mode"); q.stop(); spin(.05); CHECK(q.h.begin == q.h.end, "switched off, it finishes its gestures"); }
    // what is played on the unit reaches the sound: the host only sends back what it was told
    { std::vector<float> L(512), R(512); p.run(L.data(), R.data(), 512); const double hp = val("hp", 2), lp = val("lp", 2); cc(23, 60); cc(23, 80); p.run(L.data(), R.data(), 512); MemoryStream s; p.comp->getState(&s); const char* d = s.getData(); int32 n; memcpy(&n, d + 8, 4); double a = 0, b = 0; for (int i = 0; i < n; i++) { int32 id; double v; memcpy(&id, d + 12 + i * 12, 4); memcpy(&v, d + 16 + i * 12, 8); if ((uint32)id == idOf(P("hp", 2))) a = v; if ((uint32)id == idOf(P("lp", 2))) b = v; }
      CHECK(val("hp", 2) != hp && std::fabs(a / val("hp", 2) - 1) < 1e-6 && std::fabs(b / val("lp", 2) - 1) < 1e-6 && std::fabs(b / a / (lp / hp) - 1) < 1e-6, "up and down reaches the sound as well as the window"); }
    in(false, {0xf0, 0, 32, 41, 11, 5, 0xf7, 11, 3, 0xb3, 0xfe, 11}); in(false, {106}); spin(.05); CHECK(val("level", 6) > .5, "other messages in between do no harm");
    panelSay(0, p); { const double was = val("level", 1); out.clear(); cc(6, 30); cc(6, 60); spin(.4); CHECK(val("level", 1) == was && out.empty() && panelOf(p) == 0, "off again, it lets go"); }
    p.stop(); spin(.6); CHECK(p.h.begin == p.h.end, "every gesture was finished"); std::printf("%d failed\n", fails); return fails;
}

// The real unit, if one is connected: listens on no channel, only looks at the list of ports.
int unitTest(VST3::Hosting::Module::Ptr m) {
    [NSApplication sharedApplication]; [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory]; Inst p(m); p.go(48000); IPtr<IPlugView> v = owned(p.ctl->createView(ViewType::kEditor));
    NSWindow* w = [[NSWindow alloc] initWithContentRect:NSMakeRect(60, 60, UI_W, UI_H) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO]; w.releasedWhenClosed = NO; [w orderFrontRegardless]; v->attached((__bridge void*)w.contentView, kPlatformTypeNSView); spin(3);
    __block bool done = false; [pageIn(w.contentView) evaluateJavaScript:@"$('#xl').hidden?'not shown, no unit found':$('#xl span').textContent+': '+$('#xl select').selectedOptions[0].text" completionHandler:^(id x, NSError* e) { std::printf("%s\n", [[NSString stringWithFormat:@"%@", x ?: e] UTF8String]); done = true; }]; for (int i = 0; i < 400 && !done; i++) spin(.005);
    v->removed(); v = nullptr; [w close]; return 0;
}
