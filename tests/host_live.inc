// What the host sees: a short list in a fixed order, and Up/Down, which moves two filters at once.
int automationTest(VST3::Hosting::Module::Ptr m) {
    { Inst p(m); std::string all, bad; int can = 0; for (int i = 0; i < p.ctl->getParameterCount(); i++) { ParameterInfo q; p.ctl->getParameterInfo(i, q); char t[128]; int k = 0; for (; q.title[k]; k++) t[k] = (char)q.title[k]; t[k] = 0; can += (q.flags & ParameterInfo::kCanAutomate) != 0; all += std::string(t) + "|"; if (((q.flags & ParameterInfo::kCanAutomate) != 0) != (i < NHOST)) bad += t; }
      std::string want = "Alien|Motion|Attack|Distance|Room length|Space guard|Dry/Wet|Volume|"; for (const char* k : {"Level", "Up/Down", "Width", "Solo", "On"}) for (int i = 1; i <= 8; i++) want += std::to_string(i) + " " + k + "|"; want += "Sustain pedal|Pitch bend|Modulation wheel|";
      CHECK(can == 48 && bad.empty() && all == want, "the host can move %d parameters, in the right order %s", can, all == want ? "" : all.c_str()); }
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

// What is really on the screen. The page's own snapshot function is no proof: it paints a background even where the window shows through.
#include <dlfcn.h>
static NSBitmapImageRep* screen(NSWindow* w) {
    typedef CGImageRef (*Fn)(CGRect, uint32_t, uint32_t, uint32_t); static Fn f = (Fn)dlsym(RTLD_DEFAULT, "CGWindowListCreateImage"); if (!f) return nil;
    CGImageRef i = f(CGRectNull, 8, (uint32_t)w.windowNumber, 1 | 8); if (!i) return nil; NSBitmapImageRep* r = [[NSBitmapImageRep alloc] initWithCGImage:i]; CGImageRelease(i); return r;      // this window only, without its shadow
}
static void rgb(NSBitmapImageRep* r, double x, double y, double* o) { NSColor* c = [[r colorAtX:(NSInteger)(x * r.pixelsWide) y:(NSInteger)(y * r.pixelsHigh)] colorUsingColorSpace:NSColorSpace.sRGBColorSpace]; o[0] = c.redComponent * 255; o[1] = c.greenComponent * 255; o[2] = c.blueComponent * 255; }

// Resizes the window the way a hand does, and looks at the real screen all the time: the picture must always fill the window,
// the window must follow the mouse, and the background must be opaque.
static NSPoint fakeMouse; static NSPoint fakeLocation(id, SEL) { return fakeMouse; }
struct Pic { static constexpr int W = 52, H = 40; float v[W * H]; bool ok = false; };
static Pic small(NSWindow* w) {
    Pic p; NSBitmapImageRep* r = screen(w); if (!r) return p; std::vector<uint8_t> b(Pic::W * Pic::H * 4); CGColorSpaceRef cs = CGColorSpaceCreateWithName(kCGColorSpaceSRGB); CGContextRef g = CGBitmapContextCreate(b.data(), Pic::W, Pic::H, 8, Pic::W * 4, cs, kCGImageAlphaPremultipliedLast);
    CGContextSetInterpolationQuality(g, kCGInterpolationHigh); CGContextDrawImage(g, CGRectMake(0, 0, Pic::W, Pic::H), r.CGImage); CGContextRelease(g); CGColorSpaceRelease(cs); for (int i = 0; i < Pic::W * Pic::H; i++) p.v[i] = (b[i * 4] + b[i * 4 + 1] + b[i * 4 + 2]) / 3.f; p.ok = true; return p;
}
static double differs(const Pic& a, const Pic& b) { double s = 0; int n = 0; for (int y = 0; y < Pic::H; y++) for (int x = 0; x < Pic::W; x++) { if (x < 36 && y > 3 && y < 19) continue; s += std::fabs(a.v[y * Pic::W + x] - b.v[y * Pic::W + x]); n++; } return s / n; }      // without the visualizer, which moves
int resize(VST3::Hosting::Module::Ptr m, NSString* prefix) {
    [NSApplication sharedApplication]; [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory]; Inst p(m); p.go(48000); IPtr<IPlugView> v = owned(p.ctl->createView(ViewType::kEditor));
    Frame f; f.w = [[NSWindow alloc] initWithContentRect:NSMakeRect(1200, 300, UI_W, UI_H) styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:NO]; f.w.releasedWhenClosed = NO; f.w.backgroundColor = NSColor.greenColor; [f.w orderFrontRegardless]; v->setFrame(&f); v->attached((__bridge void*)f.w.contentView, kPlatformTypeNSView); spin(3);
    { WKWebView* page = pageIn(f.w.contentView); __block bool up = false; for (int i = 0; i < 40 && !up; i++) { [page evaluateJavaScript:@"drawn>0&&playing" completionHandler:^(id x, NSError*) { up = [x boolValue]; }]; spin(.25); } CHECK(up, "the page is drawn"); spin(.5); }      // on a busy computer it takes a while
    const auto save = [&](NSString* n) { NSBitmapImageRep* r = screen(f.w); if (r) [[r representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:[NSString stringWithFormat:@"%@_%@.png", prefix, n] atomically:YES]; };
    const Pic still = small(f.w); if (!still.ok) { std::printf("The screen cannot be read here, nothing checked.\n"); return 3; }
    double c[3]; rgb(screen(f.w), .8, .55, c); CHECK(c[1] < 40 && std::fabs(c[1] - c[0]) < 8, "background is opaque and dark (%.0f %.0f %.0f), the window behind it is green", c[0], c[1], c[2]); save(@"still");
    WKWebView* web = pageIn(f.w.contentView); static std::string got; const auto js = [&](NSString* s) { __block bool d = false; [web evaluateJavaScript:s completionHandler:^(id x, NSError* e) { got = [NSString stringWithFormat:@"%@", x ?: e].UTF8String; d = true; }]; for (int i = 0; i < 400 && !d; i++) spin(.004); return got; };
    // the host drags an edge
    double worst = 0; int seen = 0; bool kept = false; const auto look = [&] { const Pic q = small(f.w); if (!q.ok) return; const double d = differs(still, q); seen++; if (d > worst) worst = d; if (d > 4 && !kept) { kept = true; save(@"bad"); } };
    const auto host = [&](int w) { ViewRect r(0, 0, w, heightFor(w)); f.resizeView(v, &r); };
    for (int i = 0; i <= 70; i++) { host(1040 + (int)(420 * std::sin(i * .13))); spin(.006); look(); } const double moving = worst; worst = 0; host(1300); for (int i = 0; i < 45; i++) { spin(.012); look(); }
    CHECK(moving < 4, "while the size changes the picture fills the window (difference at most %.1f, %d looks)", moving, seen); CHECK(worst < 4, "nothing jumps when it comes to rest (at most %.1f)", worst); spin(.5); CHECK(js(@"innerWidth+'x'+innerHeight") == "1300x" + std::to_string(heightFor(1300)), "then the page is laid out for the new size (%s)", got.c_str()); save(@"large");
    // the handle in the corner, with a pretend mouse; positions in the page are nonsense on purpose
    method_setImplementation(class_getClassMethod([NSEvent class], @selector(mouseLocation)), (IMP)fakeLocation); fakeMouse = NSMakePoint(2000, 500); worst = 0;
    js(@"window.G=(k,x)=>{const g=document.querySelector('#grip');g.setPointerCapture=()=>{};g.dispatchEvent(new PointerEvent(k,{screenX:x,screenY:-x,pointerId:1,bubbles:true}))};G('pointerdown',5);0"); std::vector<int> ws; double off = 0;
    for (int i = 1; i <= 60; i++) { const double d = 300 * std::sin(i * .08); fakeMouse = NSMakePoint(2000 - d, 500 + d * UI_H / UI_W); js([NSString stringWithFormat:@"G('pointermove',%d);0", (i * 7919) % 900]); spin(.004); ViewRect r; v->getSize(&r); ws.push_back(r.getWidth()); off = std::max(off, std::fabs(r.getWidth() - (1300 - d))); look(); }
    js(@"G('pointerup',5);0"); for (int i = 0; i < 40; i++) { spin(.012); look(); } spin(.4); CHECK(off <= 1, "the window follows the mouse on the handle (at most %.1f points off)", off); CHECK(worst < 4, "the picture follows too (at most %.1f)", worst);
    ViewRect r; v->getSize(&r); CHECK(js(@"innerWidth") == std::to_string(r.getWidth()), "page laid out after letting go (%s)", got.c_str()); CHECK(js(@"document.elementFromPoint(innerWidth-5,innerHeight-5).id") == "grip", "handle is where it belongs");
    // sizes the host may ask for
    const auto fit = [&](int w, int h) { ViewRect q(0, 0, w, h); v->checkSizeConstraint(&q); return std::make_pair(q.getWidth(), q.getHeight()); }; const int w0 = r.getWidth(), h0 = r.getHeight(); const auto a = fit(w0 + 100, h0), b = fit(w0, h0 + 100), d = fit(w0 + 130, heightFor(w0 + 130)), e = fit(100, 100), g = fit(9000, 9000);
    CHECK(a.first == w0 + 100 && std::abs(b.second - h0 - 100) <= 1 && std::abs(d.first - w0 - 130) <= 1 && e.first == UI_MIN_W && g.first == UI_MAX_W && a.second == heightFor(a.first), "edges and corner keep the shape");
    // closing in the middle of it
    host(900); spin(.27); v->removed(); v->setFrame(nullptr); v = nullptr; spin(1); [f.w close]; std::printf("%d failed\n", fails); return fails;
}

// Latch: what the players follow after the keys are let go.
int latchTest(VST3::Hosting::Module::Ptr m) {
    [NSApplication sharedApplication]; [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory]; Inst p(m); p.go(48000); IPtr<IPlugView> v = owned(p.ctl->createView(ViewType::kEditor));
    NSWindow* w = [[NSWindow alloc] initWithContentRect:NSMakeRect(20, 760, UI_W, UI_H) styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:NO]; w.releasedWhenClosed = NO; [w orderFrontRegardless]; v->attached((__bridge void*)w.contentView, kPlatformTypeNSView); WKWebView* web = pageIn(w.contentView);
    Synth syn(48000); std::vector<float> L(512), R(512); const auto run = [&](double s) { for (double t = 0; t < s; t += 512. / 48000) { syn.run(L.data(), R.data(), 512); p.run(L.data(), R.data(), 512); spin(.0045); } };      // about twice real speed
    static std::string got; const auto js = [&](NSString* s) { __block bool d = false; [web evaluateJavaScript:s completionHandler:^(id x, NSError* e) { got = [NSString stringWithFormat:@"%@", x ?: e].UTF8String; d = true; }]; for (int i = 0; i < 400 && !d; i++) spin(.004); return got; }; const auto chord = [&] { spin(.08); return js(@"chordNow.join()"); };
    const auto key = [&](const std::vector<uint8_t>& b) { p.keys(b); };
    spin(2); syn.chord({48, 52, 55}); run(.5); CHECK(js(@"$('#latch').getAttribute('aria-pressed')") == "true", "latch is on from the start");
    key({0x90, 48, 90, 52, 90, 55, 90}); run(.5); key({0x80, 48, 0}); run(.06); key({0x80, 55, 0}); run(.05); key({0x80, 52, 0}); run(1.5); CHECK(chord() == "48,52,55", "the chord stays after the keys are let go (%s)", got.c_str());
    key({0x90, 53, 90}); run(.03); key({0x90, 57, 90, 60, 90}); run(.4); key({0x80, 53, 0, 57, 0, 60, 0}); run(.5); CHECK(chord() == "53,57,60", "the next chord replaces it (%s)", got.c_str());
    key({0x90, 50, 90, 55, 90, 59, 90}); run(.4); key({0x90, 48, 90, 52, 90, 57, 90}); run(.08); key({0x80, 50, 0, 55, 0, 59, 0}); run(.4); CHECK(chord() == "48,52,57", "overlapping chords do not pile up (%s)", got.c_str());
    key({0x80, 52, 0}); run(.4); CHECK(chord() == "48,57", "lifting one finger takes its note out (%s)", got.c_str()); key({0x90, 53, 90}); run(.3); key({0x80, 48, 0, 57, 0, 53, 0}); run(.5); CHECK(chord() == "48,53,57", "adding one adds it (%s)", got.c_str());
    key({0xb0, 64, 127, 0x90, 60, 90, 0x80, 60, 0, 0x90, 64, 90, 0x80, 64, 0}); run(.5); CHECK(chord() == "60,64", "the pedal collects notes (%s)", got.c_str()); key({0xb0, 64, 0}); run(.5); CHECK(chord() == "60,64", "and they stay when it is let go (%s)", got.c_str());
    run(10); CHECK(chord() == "60,64", "stays while the sound goes on (%s)", got.c_str()); syn.chord({}); run(6); CHECK(chord() == "60,64", "and in silence (%s)", got.c_str());
    js(@"$('#latch').click();0"); run(.4); CHECK(chord() == "" && p.ctl->getParamNormalized(idOf(mLatch)) == 0, "switching latch off lets go (%s)", got.c_str()); key({0x90, 50, 90}); run(.3); const bool on = chord() == "50"; key({0x80, 50, 0}); run(.4); CHECK(on && chord() == "", "without latch notes end with the keys");
    js(@"$('#latch').click();$('#preset').value='Glass choir';$('#preset').onchange({target:$('#preset')});0"); run(.4); CHECK(js(@"$('#latch').getAttribute('aria-pressed')") == "true" && p.ctl->getParamNormalized(idOf(mLatch)) == 1, "choosing a setup leaves latch alone");
    key({0x90, 50, 90, 0x80, 50, 0}); run(1); syn.chord({45, 52, 57}); run(11); CHECK(chord() != "50" && got.find("57") != std::string::npos, "new sound without notes for a while: listening again (%s)", got.c_str());
    v->removed(); v = nullptr; [w close]; std::printf("%d failed\n", fails); return fails;
}
