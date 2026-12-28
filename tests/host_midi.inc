// A pretend Launch Control XL 3 in custom mode 4 turns, slides and presses; the plugin answers.
int midiTest(VST3::Hosting::Module::Ptr m) {
    [NSApplication sharedApplication]; [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
    Inst p(m); p.go(48000); __block std::vector<std::array<int, 3>> out;
    [NSNotificationCenter.defaultCenter addObserverForName:@"FOTestOut" object:nil queue:nil usingBlock:^(NSNotification* n) { const uint8_t* b = (const uint8_t*)[n.userInfo[@"bytes"] bytes]; out.push_back({b[0], b[1], b[2]}); }];
    const auto in = [](NSString* port, std::vector<uint8_t> b) { [NSNotificationCenter.defaultCenter postNotificationName:@"FOTestIn" object:nil userInfo:@{@"port": port, @"bytes": [NSData dataWithBytes:b.data() length:b.size()]}]; };
    const auto cc = [&](int c, int v) { in(@"LCXL3 1 MIDI Out", {0xb3, (uint8_t)c, (uint8_t)v}); spin(.012); };
    const auto val = [&](const char* k, int pl) { const int i = P(k, pl); return toPlain(def(i), p.ctl->getParamNormalized(idOf(i))); };
    const auto near = [](double a, double b, double e = .012) { return std::fabs(a - b) < e; };
    // faders: value 0.74, fader standing at 0.30. It must not jump, and both must meet at the end
    const double l0 = val("level", 0); cc(5, 38); const double l1 = val("level", 0); cc(5, 40); const double l2 = val("level", 0); for (int v = 42; v <= 127; v++) cc(5, v); const double l3 = val("level", 0); for (int v = 126; v >= 0; v -= 2) cc(5, v); cc(5, 0);
    CHECK(l1 == l0 && l2 > l0 && l2 < l0 + .03 && near(l3, 1, 1e-6) && near(val("level", 0), 0, 1e-6), "a fader picks its player's level up without a jump (%.2f, %.2f, %.2f), reaches both ends", l0, l2, l3);
    const int open = p.h.begin - p.h.end; spin(.8); CHECK(p.h.begin == 1 && p.h.end == 1 && open == 1, "one movement is one gesture for the host");
    // everything is shown on the unit, on the channel it uses
    bool chan = true; std::map<int, int> shown; for (auto& o : out) { chan &= o[0] == 0xb3; shown[o[1]] = o[2]; } CHECK(shown.size() == 40 && chan && shown[14] == 64 && shown[19] == 127 && shown[20] == 102 && shown[45] == 127 && shown[37] == 0, "%d encoders and lights set on the unit", (int)shown.size());
    // master knobs, in the order of the window
    cc(13, 74); cc(16, 54); cc(19, 63); cc(20, 90); CHECK(near(val("alien", -1), .165) && near(val("distance", -1), -.15) && near(val("mix", -1), .5) && near(val("volume", -1), .71), "top encoders: Alien %.2f, Distance %.2f, Dry/Wet %.2f, Volume %.2f", val("alien", -1), val("distance", -1), val("mix", -1), val("volume", -1));
    cc(17, 100); CHECK(near(toNorm(def(mRoom), val("room", -1)), 100 / 127.), "Room length %.1f s", val("room", -1)); cc(14, 66); cc(14, 64); CHECK(val("motion", -1) == 0, "Motion finds its centre again");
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
    { spin(.4); out.clear(); p.ctl->setParamNormalized(idOf(P("solo", 5)), 1); for (int i = 0; i < 40; i++) { spin(.01); auto o = out; out.clear(); for (auto& x : o) in(@"LCXL3 1 MIDI Out", {(uint8_t)x[0], (uint8_t)x[1], (uint8_t)x[2]}); } CHECK(val("solo", 5) == 1, "echoes do not start a loop"); }
    // the window or the host moved a value; the unit ignored the update and carries on from its old position
    { spin(.4); const double before = val("swell", -1); cc(15, 70); const int at = 70; p.ctl->setParamNormalized(idOf(mSwell), .9); spin(.6); cc(15, at + 1); const double v = toNorm(def(mSwell), val("swell", -1)); CHECK(before == 0 && v > .895 && v < .93, "an encoder that missed an update does not jump (%.2f)", v); }
    // only custom mode 4
    in(@"LCXL3 1 DAW Out", {0xb6, 30, 7}); spin(.05); const double q0 = val("level", 6); out.clear(); cc(11, 10); cc(11, 90); spin(.4); const bool still = val("level", 6) == q0 && out.empty(); in(@"LCXL3 1 DAW Out", {0xb6, 30, 9}); spin(.05); cc(11, 90); cc(11, 100); CHECK(still && val("level", 6) != q0, "other modes of the unit are left alone");
    // a second instance
    { Inst q(m); q.go(48000); cc(11, 105); q.stop(); CHECK(q.h.edits.empty(), "a second orchestra does not take the unit away"); }
    in(@"LCXL3 1 MIDI Out", {0xf0, 0, 32, 41, 11, 5, 0xf7, 11, 3, 0xb3, 0xfe, 11}); in(@"LCXL3 1 MIDI Out", {106}); spin(.05); CHECK(near(val("level", 6), 1, .3), "other messages in between do no harm");
    p.stop(); spin(.6); CHECK(p.h.begin == p.h.end, "every gesture was finished"); std::printf("%d failed\n", fails); return fails;
}

int devices(VST3::Hosting::Module::Ptr m) {
    [NSApplication sharedApplication]; [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory]; Inst p(m); p.go(48000); IPtr<IPlugView> v = owned(p.ctl->createView(ViewType::kEditor));
    NSWindow* w = [[NSWindow alloc] initWithContentRect:NSMakeRect(60, 60, UI_W, UI_H) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO]; w.releasedWhenClosed = NO; [w orderFrontRegardless]; v->attached((__bridge void*)w.contentView, kPlatformTypeNSView); spin(3);
    WKWebView* web = pageIn(w.contentView);
    __block bool done = false; [web evaluateJavaScript:@"'keyboard: '+$('#kbsel').selectedOptions[0].text+'\\nchoices: '+[...$('#kbsel').options].map(o=>o.text).join(', ')+'\\nLaunch Control: '+['not found','not used','connected','connected, another mode'][xlNow]" completionHandler:^(id x, NSError* e) { std::printf("%s\n", [[NSString stringWithFormat:@"%@", x ?: e] UTF8String]); done = true; }]; for (int i = 0; i < 400 && !done; i++) spin(.005);
    v->removed(); v = nullptr; [w close]; return 0;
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
    const auto save = [&](NSString* n) { NSBitmapImageRep* r = screen(f.w); if (r) [[r representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:[NSString stringWithFormat:@"%@_%@.png", prefix, n] atomically:YES]; };
    const Pic still = small(f.w); if (!still.ok) { std::printf("The screen cannot be read here, nothing checked.\n"); return 3; }
    double c[3]; rgb(screen(f.w), .8, .55, c); CHECK(c[1] < 40 && std::fabs(c[1] - c[0]) < 8, "background is opaque and dark (%.0f %.0f %.0f), the window behind it is green", c[0], c[1], c[2]); save(@"still");
    WKWebView* web = pageIn(f.w.contentView); static std::string got; const auto js = [&](NSString* s) { __block bool d = false; [web evaluateJavaScript:s completionHandler:^(id x, NSError* e) { got = [NSString stringWithFormat:@"%@", x ?: e].UTF8String; d = true; }]; for (int i = 0; i < 400 && !d; i++) spin(.004); return got; };
    // the host drags an edge
    double worst = 0; int seen = 0; bool kept = false; const auto look = [&] { const Pic q = small(f.w); if (!q.ok) return; const double d = differs(still, q); seen++; if (d > worst) worst = d; if (d > 4 && !kept) { kept = true; save(@"bad"); } };
    const auto host = [&](int w) { ViewRect r(0, 0, w, heightFor(w)); f.resizeView(v, &r); };
    for (int i = 0; i <= 70; i++) { host(1040 + (int)(420 * std::sin(i * .13))); spin(.006); look(); } const double moving = worst; worst = 0; host(1300); for (int i = 0; i < 45; i++) { spin(.012); look(); }
    CHECK(moving < 4, "while the size changes the picture fills the window (difference at most %.1f, %d looks)", moving, seen); CHECK(worst < 4, "nothing jumps when it comes to rest (at most %.1f)", worst); spin(.5); CHECK(js(@"innerWidth+'x'+innerHeight") == "1300x1075", "then the page is laid out for the new size (%s)", got.c_str()); save(@"large");
    // the handle in the corner, with a pretend mouse; positions in the page are nonsense on purpose
    method_setImplementation(class_getClassMethod([NSEvent class], @selector(mouseLocation)), (IMP)fakeLocation); fakeMouse = NSMakePoint(2000, 500); worst = 0;
    js(@"window.G=(k,x)=>{const g=document.querySelector('#grip');g.setPointerCapture=()=>{};g.dispatchEvent(new PointerEvent(k,{screenX:x,screenY:-x,pointerId:1,bubbles:true}))};G('pointerdown',5);0"); std::vector<int> ws; double off = 0;
    for (int i = 1; i <= 60; i++) { const double d = 380 * std::sin(i * .08); fakeMouse = NSMakePoint(2000 - d, 500 + d * UI_H / UI_W); js([NSString stringWithFormat:@"G('pointermove',%d);0", (i * 7919) % 900]); spin(.004); ViewRect r; v->getSize(&r); ws.push_back(r.getWidth()); off = std::max(off, std::fabs(r.getWidth() - (1300 - d))); look(); }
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
    const auto key = [](std::vector<uint8_t> b) { [NSNotificationCenter.defaultCenter postNotificationName:@"FOTestIn" object:nil userInfo:@{@"port": @"Launchkey MK4 61 MIDI Out", @"bytes": [NSData dataWithBytes:b.data() length:b.size()]}]; };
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
