// Choosing a setup must not switch off the host's automation. Live reads all values again when a setup arrives, and takes a new one for a change by hand.
int ledWindow(VST3::Hosting::Module::Ptr m) {
    [NSApplication sharedApplication]; [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory]; Inst p(m, true); p.go(48000); IPtr<IPlugView> v = owned(p.ctl->createView(ViewType::kEditor));
    NSWindow* w = [[NSWindow alloc] initWithContentRect:NSMakeRect(90, 60, UI_W, UI_H) styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:NO]; w.releasedWhenClosed = NO; w.level = NSFloatingWindowLevel; w.ignoresMouseEvents = YES; [w orderFrontRegardless]; v->attached((__bridge void*)w.contentView, kPlatformTypeNSView); WKWebView* web = pageIn(w.contentView); std::vector<float> L(512), R(512);
    if (!seen(w)) { v->removed(); return 3; }
    ProcessContext c = {}; p.ctx = &c; const auto live = [&](double s, std::function<void(double)> each = {}) { for (double t = 0; t < s; t += 512. / 48000) { if (each) each(t / s); p.run(L.data(), R.data(), 512); spin(512. / 48000 * .8); } };
    const auto js = [&](NSString* t) { __block NSString* o = nil; __block bool done = false; [web evaluateJavaScript:t completionHandler:^(id x, NSError* e) { o = e ? [NSString stringWithFormat:@"ERROR %@", e.userInfo] : [NSString stringWithFormat:@"%@", x]; done = true; }]; for (int i = 0; i < 600 && !done; i++) spin(.005); return std::string((o ?: @"no answer").UTF8String); };
    const auto now = [&](int ix) { return p.ctl->getParamNormalized(idOf(ix)); }; const auto host = [&](int ix, double n) { p.ctl->setParamNormalized(idOf(ix), n); p.h.queue.push_back({idOf(ix), n}); };
    const auto choose = [&](const char* n) { js([NSString stringWithFormat:@"$('#preset').value='%s';$('#preset').onchange({target:$('#preset')});0", n]); live(.7); }; const auto page = [&](const char* k, int who) { return std::atof(js([NSString stringWithFormat:@"readP([%d,'%s'])", who, k]).c_str()); };
    const int A = mUser + 2, B = mUser + 5, lev = P("level", 3), pl = P("place", 4), hp = P("hp", 4), lp = P("lp", 4); live(1.5);
    // stopped: somebody turns a macro in the host. A setup brings it back to rest
    host(A, .6); live(.3); choose("Glass choir"); CHECK(now(A) != .6, "a macro turned while the song stands still goes back to rest with a new setup (%.2f)", now(A));
    // the song plays, and moves a macro, a level and a player
    c.state = ProcessContext::kPlaying; live(1.5, [&](double t) { host(A, .2 + .5 * t); host(lev, .9 - .3 * t); host(pl, .3 + .3 * t); }); live(.3); const double a = now(A), l = now(lev), u = now(pl); p.h.restarts = 0;
    for (const char* n : {"Event horizon", "Slow brass", "Solar wind"}) { choose(n); CHECK(now(A) == a && now(lev) == l && std::fabs(now(pl) - u) < 1e-9, "%s leaves what the song automates: macro 3 at %.2f, level of 4 at %.2f, place of 5 at %.2f", n, now(A), now(lev), now(pl)); }
    CHECK(p.h.restarts == 3, "the host hears once of each setup (%d)", p.h.restarts); CHECK(std::fabs(page("u3", -1) - toPlain(def(A), a)) < 1e-6 && std::fabs(page("level", 3) - toPlain(def(lev), l)) < 1e-6, "the window shows the same (%.2f, %.2f)", page("u3", -1), page("level", 3));
    { const double f = toPlain(def(hp), now(hp)), g = toPlain(def(lp), now(lp)); CHECK(std::fabs(placeOf(f, g) - u) < 1e-6 && std::fabs(page("lp", 4) / g - 1) < 1e-6, "player 5 has the shape of the new setup where the song wants it (%.0f to %.0f Hz)", f, g); }
    CHECK(std::fabs(toPlain(def(mRoom), now(mRoom)) - 8) < 1e-3, "everything else is the setup's (room %.1f s)", toPlain(def(mRoom), now(mRoom)));
    // saved, opened again, and a setup chosen before the song plays
    const auto s = stateOf(p); c.state = 0; CHECK(openState(p, s), "a song with automation opens"); live(.5); choose("Tears in rain"); CHECK(now(A) == a && now(lev) == l, "and still keeps it with a new setup, before it has played (%.2f, %.2f)", now(A), now(lev)); CHECK(stateOf(p).size() > 100 && s.size() > 16, "saved with %d bytes", (int)s.size());
    // the hand in the window wins: then the host has switched its automation off already
    js(@"S.macros.u3=.9;changed();0"); live(1.3); choose("Pulsar"); CHECK(std::fabs(now(A) - toNorm(def(A), std::atof(js(@"S.macros.u3").c_str()))) < 1e-9 && std::fabs(now(A) - .9) > .01 && std::fabs(now(A) - a) > .01, "a macro turned in the window goes back to rest again (%.2f)", now(A)); CHECK(now(lev) == l, "the others stay with the song");
    // what the window sends comes back a little later, and that is no automation
    c.state = ProcessContext::kPlaying; js(@"S.macros.u6=.3;changed();0"); live(.03); js(@"S.macros.u6=.8;changed();0"); live(.05); p.h.queue.push_back({idOf(B), .3}); live(.03); p.h.queue.push_back({idOf(B), .8}); live(.5); choose("Lost satellite"); CHECK(std::fabs(now(B) - .8) > .01, "late echoes of a hand in the window don't count as automation (%.2f)", now(B));
    v->removed(); [w close]; std::printf("%d failed\n", fails); return fails;
}
