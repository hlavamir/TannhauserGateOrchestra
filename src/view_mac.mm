// The plugin window: a web view showing ui.html, and the bridge between it and the plugin.
#import <Cocoa/Cocoa.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#import <QuartzCore/QuartzCore.h>
#import <WebKit/WebKit.h>
#include "plugin.h"
#include "xl3.h"
#include "view.h"

namespace fo { class View; }

// Class names are shared by everything loaded into the host, hence the long ones.
@interface ZeysTannhauserGateWeb : WKWebView
@property(nonatomic, copy) void (^dropped)(NSString* path);
@end
@implementation ZeysTannhauserGateWeb
- (BOOL)acceptsFirstMouse:(NSEvent*)e { return YES; }
- (BOOL)performKeyEquivalent:(NSEvent*)e { return NO; }      // Cmd+Z, Cmd+S and friends belong to the host
static BOOL ours(NSEvent* e) { switch (e.keyCode) { case 123: case 124: case 125: case 126: case 116: case 121: case 48: case 36: case 53: case 51: case 117: return YES; } return NO; }      // arrows, page up/down, tab, return, escape. Delete too, always: it frees modulation here, and in Live it would delete the device
- (void)keyDown:(NSEvent*)e { if (ours(e)) [super keyDown:e]; else [self.nextResponder keyDown:e]; }      // space must still start Live
- (void)keyUp:(NSEvent*)e { if (ours(e)) [super keyUp:e]; else [self.nextResponder keyUp:e]; }
// Audio files dropped on the window, from Finder or from Live's browser
static NSString* audioIn(id<NSDraggingInfo> d) {
    for (NSURL* u in [d.draggingPasteboard readObjectsForClasses:@[NSURL.class] options:@{NSPasteboardURLReadingFileURLsOnlyKey: @YES}]) { UTType* t = [UTType typeWithFilenameExtension:u.pathExtension]; if ([t conformsToType:UTTypeAudio]) return u.path; }
    return nil;
}
- (void)mark:(BOOL)on { [self evaluateJavaScript:[NSString stringWithFormat:@"document.body.classList.toggle('drop',%d);0", on] completionHandler:nil]; }
- (NSDragOperation)draggingEntered:(id<NSDraggingInfo>)d { const BOOL ok = audioIn(d) != nil; [self mark:ok]; return ok ? NSDragOperationCopy : NSDragOperationNone; }
- (NSDragOperation)draggingUpdated:(id<NSDraggingInfo>)d { return audioIn(d) ? NSDragOperationCopy : NSDragOperationNone; }
- (void)draggingExited:(id<NSDraggingInfo>)d { [self mark:NO]; }
- (BOOL)prepareForDragOperation:(id<NSDraggingInfo>)d { return audioIn(d) != nil; }
- (BOOL)performDragOperation:(id<NSDraggingInfo>)d { [self mark:NO]; NSString* p = audioIn(d); if (p && self.dropped) self.dropped(p); return p != nil; }
- (void)concludeDragOperation:(id<NSDraggingInfo>)d {}
- (void)draggingEnded:(id<NSDraggingInfo>)d { [self mark:NO]; }
@end

// Everything in the window sits in here. Tells the view when the host changes its size.
@interface ZeysTannhauserGateRoot : NSView
@property(nonatomic, copy) void (^resized)(void);
@end
@implementation ZeysTannhauserGateRoot
- (void)setFrameSize:(NSSize)s { [super setFrameSize:s]; if (self.resized) self.resized(); }
@end

@interface ZeysTannhauserGateBridge : NSObject <WKScriptMessageHandler, WKNavigationDelegate>
@property(nonatomic) fo::View* view;
@end

namespace fo {
using namespace Steinberg;

class View : public Vst::EditorView {
  public:
    explicit View(Plugin* p) : EditorView(p), plug(p) { rect = ViewRect(0, 0, p->uiW, p->uiH); std::fill(known, known + NPAR, NAN); }
    ~View() override { close(); }

    tresult PLUGIN_API isPlatformTypeSupported(FIDString t) SMTG_OVERRIDE { return FIDStringsEqual(t, kPlatformTypeNSView) ? kResultTrue : kResultFalse; }
    tresult PLUGIN_API canResize() SMTG_OVERRIDE { return kResultTrue; }
    tresult PLUGIN_API checkSizeConstraint(ViewRect* r) SMTG_OVERRIDE {      // always the same shape: follow the side that was dragged, or the corner
        const double a = r->getWidth(), b = r->getHeight();
        const int w = (int)clampd(std::round(b == rect.getHeight() ? a : a == rect.getWidth() ? b * UI_W / UI_H : along(a, b)), UI_MIN_W, UI_MAX_W);
        r->right = r->left + w; r->bottom = r->top + heightFor(w); return kResultTrue;
    }
    tresult PLUGIN_API onSize(ViewRect* r) SMTG_OVERRIDE {
        if (!r) return kInvalidArgument;
        rect = *r; plug->uiW = r->getWidth(); plug->uiH = r->getHeight(); if (root) { if (NSEqualSizes(root.frame.size, NSMakeSize(plug->uiW, plug->uiH))) arrange(); else root.frame = NSMakeRect(0, 0, plug->uiW, plug->uiH); } return kResultTrue;
    }
    tresult PLUGIN_API attached(void* parent, FIDString type) SMTG_OVERRIDE {
        if (isPlatformTypeSupported(type) != kResultTrue || !parent) return kResultFalse;
        @autoreleasepool {
            bridge = [ZeysTannhauserGateBridge new]; bridge.view = this;
            WKWebViewConfiguration* c = [WKWebViewConfiguration new]; c.websiteDataStore = [WKWebsiteDataStore nonPersistentDataStore];
            std::string t = "window.FO={enums:"; t += ENUMS_JSON; t += ",params:[";
            for (int i = 0; i < NPAR; i++) t += (i ? ",[" : "[") + std::to_string(playerOf(i)) + ",\"" + def(i).key + "\"," + (canMod(i) ? "1]" : "0]");
            t += "],version:\"" FO_VERSION; if (*FO_TAG) t += " " FO_TAG; t += "\"};";
            [c.userContentController addUserScript:[[WKUserScript alloc] initWithSource:@(t.c_str()) injectionTime:WKUserScriptInjectionTimeAtDocumentStart forMainFrameOnly:YES]];
            [c.userContentController addScriptMessageHandler:bridge name:@"fo"];
            page = NSMakeSize(rect.getWidth(), rect.getHeight()); const NSRect all = NSMakeRect(0, 0, page.width, page.height); CGColorRef dark = [NSColor colorWithSRGBRed:.047 green:.047 blue:.051 alpha:1].CGColor;
            root = [[ZeysTannhauserGateRoot alloc] initWithFrame:all]; root.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable; root.wantsLayer = YES; root.layer.backgroundColor = dark; root.layer.masksToBounds = YES;
            box = [[NSView alloc] initWithFrame:all]; box.autoresizesSubviews = NO; box.wantsLayer = YES; [root addSubview:box];
            cover = [[NSImageView alloc] initWithFrame:all]; cover.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable; cover.imageScaling = NSImageScaleAxesIndependently; cover.hidden = YES; [root addSubview:cover];
            web = [[ZeysTannhauserGateWeb alloc] initWithFrame:all configuration:c]; web.navigationDelegate = bridge;
            @try { [web setValue:@NO forKey:@"drawsBackground"]; } @catch (NSException*) {}      // no white flash while it loads
            [web registerForDraggedTypes:@[NSPasteboardTypeFileURL]]; __weak ZeysTannhauserGateBridge* b = bridge; web.dropped = ^(NSString* f) { if (b.view) b.view->take(f); };
            [box addSubview:web]; root.resized = ^{ if (b.view) b.view->arrange(); };
            [(__bridge NSView*)parent addSubview:root];
            load();
        }
        return EditorView::attached(parent, type);
    }
    tresult PLUGIN_API removed() SMTG_OVERRIDE { close(); return EditorView::removed(); }

    void load() {
        NSString* f = [[NSBundle bundleForClass:[ZeysTannhauserGateBridge class]] pathForResource:@"ui" ofType:@"html"];
        NSString* h = f ? [NSString stringWithContentsOfFile:f encoding:NSUTF8StringEncoding error:nil] : nil;
        [web loadHTMLString:h ?: @"<body style='background:#111;color:#ddd;font:14px sans-serif;padding:40px'>The interface file is missing. Install Tannhäuser Gate Orchestra again.</body>" baseURL:nil];
    }
    void loaded() {
        std::fill(known, known + NPAR, NAN); knownRec = 0; knownMod = 0; [timer invalidate]; __weak ZeysTannhauserGateBridge* b = bridge;
        timer = [NSTimer timerWithTimeInterval:1. / 30 repeats:YES block:^(NSTimer*) { if (b && b.view) b.view->tick(); }];
        [[NSRunLoop mainRunLoop] addTimer:timer forMode:NSRunLoopCommonModes]; tick();
    }
    void tick() {
        if (!web.window || !(web.window.occlusionState & NSWindowOcclusionStateVisible)) return;
        @autoreleasepool {
            NSMutableArray *p = [NSMutableArray new], *r = [NSMutableArray new];
            for (int i = 0; i < NPAR; i++) { const double v = plug->shown(i); if (!isPlace(i) && !(std::fabs(v - known[i]) < 1e-9)) { known[i] = v; [p addObject:@(i)]; [p addObject:@(v)]; } }
            for (int i = 0; i < NP * TELE; i++) { const float v = plug->tele(i); [r addObject:@(std::isfinite(v) ? v : 0.f)]; }
            const auto list = [](const std::vector<int>& v) { NSMutableArray* a = [NSMutableArray new]; for (int k : v) [a addObject:@(k)]; return a; };
            NSMutableDictionary* d = [@{@"p": p, @"r": r, @"n": list(plug->notesNow()), @"h": list(plug->heldKeys()), @"m": @(plug->midiHere()), @"q": @(plug->inputLevel()), @"l": @(plug->lingering()), @"name": @(plug->setupName().c_str()) ?: @"", @"k": @(plug->storedName().c_str()) ?: @"Setup"} mutableCopy];
            if (const int k = plug->recordingVersion(); k != knownRec) { knownRec = k; const auto q = plug->recording(); NSMutableArray* a = [NSMutableArray new]; for (float x : q.peaks) [a addObject:@(std::round(x * 1000) / 1000)]; d[@"rec"] = @{@"name": @(q.name.c_str()) ?: @"?", @"path": @(q.path.c_str()) ?: @"?", @"seconds": @(q.seconds), @"missing": @(q.missing), @"peaks": a}; }
            { NSMutableArray *a = [NSMutableArray new], *b = [NSMutableArray new]; for (int k = 0; k < NSRC; k++) [a addObject:@(plug->sourceNow(k))]; for (int k = 0; k < NLFO; k++) [b addObject:@(plug->turns(k))]; d[@"v"] = a; d[@"y"] = b; }
            if (const uint32_t k = plug->assignments(); k != knownMod) { knownMod = k; NSMutableArray* a = [NSMutableArray new]; for (auto& x : plug->assigned()) [a addObjectsFromArray:@[@(x.ix), @(x.place), @(x.s.src), @(x.s.amt)]]; d[@"mod"] = a; }
            if (ticks++ % 30 == 0) unit = xl3::here(); d[@"x"] = @[@(unit), @(plug->panel.load())];
            if (news) { d[@"say"] = news; news = nil; }
            NSData* j = [NSJSONSerialization dataWithJSONObject:d options:0 error:nil]; if (!j) return;
            NSString* s = [[NSString alloc] initWithData:j encoding:NSUTF8StringEncoding];
            [web evaluateJavaScript:[NSString stringWithFormat:@"window.FO&&FO.tick&&FO.tick(%@);0", s] completionHandler:nil];
        }
    }
    void message(NSDictionary* m) {
        if (![m isKindOfClass:[NSDictionary class]]) return;
        const auto nums = [](id a) { std::vector<double> v; if ([a isKindOfClass:[NSArray class]]) for (id x in a) if ([x isKindOfClass:[NSNumber class]]) v.push_back([x doubleValue]); return v; };
        if (m[@"set"]) {
            const auto v = nums(m[@"set"]); std::vector<std::pair<int, double>> c; for (size_t i = 0; i + 1 < v.size(); i += 2) c.push_back({(int)v[i], v[i + 1]});
            NSString* n = [m[@"name"] isKindOfClass:[NSString class]] ? m[@"name"] : @""; plug->edit(c, [m[@"bulk"] boolValue], n.UTF8String);
            for (auto& x : c) if (x.first >= 0 && x.first < NPAR) known[x.first] = plug->shown(x.first);      // the page already shows these
        }
        if (m[@"mod"]) {
            const auto v = nums(m[@"mod"]); std::vector<Plugin::Assigned> c; for (size_t i = 0; i + 3 < v.size(); i += 4) c.push_back({(int)v[i], (int)v[i + 1], {(int32_t)v[i + 2], (float)v[i + 3]}});
            const bool same = knownMod == plug->assignments(); plug->assign(c, [m[@"all"] boolValue]); if (same) knownMod = plug->assignments();      // the page already shows these
        }
        if (m[@"load"]) choose();
        if (m[@"touch"]) plug->touch([m[@"touch"] boolValue]);
        if (m[@"store"]) plug->store();
        if (m[@"restore"]) { const std::string s = plug->restore(); news = @(s.c_str()); }
        if (m[@"release"]) plug->letGoOfAll();
        if ([m[@"xl"] isKindOfClass:[NSNumber class]]) plug->setPanel(std::min(16, std::max(0, [m[@"xl"] intValue])));
        if (m[@"held"]) { std::vector<int> k; for (double x : nums(m[@"held"])) k.push_back((int)x); plug->hold(k); }
        if ([m[@"grip"] isKindOfClass:[NSNumber class]]) grip([m[@"grip"] intValue]);
        const auto s = nums(m[@"size"]); if (s.size() == 1) ask(s[0]);
    }

    // ---- recordings ----
    void take(NSString* path) { const std::string s = plug->loadSample(path.fileSystemRepresentation, true); news = @(s.c_str()); }
    void choose() {
        NSOpenPanel* o = [NSOpenPanel openPanel]; o.allowedContentTypes = @[UTTypeAudio]; o.message = @"Choose a recording for the sampler"; o.prompt = @"Load"; __weak ZeysTannhauserGateBridge* b = bridge;
        const std::string old = plug->recording().path; if (!old.empty()) if (NSString* f = @(old.c_str())) o.directoryURL = [NSURL fileURLWithPath:f.stringByDeletingLastPathComponent];
        [o beginWithCompletionHandler:^(NSModalResponse r) { if (r == NSModalResponseOK && o.URL && b.view) b.view->take(o.URL.path); }];
    }

    // ---- size ----
    // The page draws in another process, always some frames behind the window. So while the size changes, the
    // finished picture is stretched with the window (box), and the page is only laid out anew once the size
    // rests. A still picture (cover) hides the moment in which it does so.
    static double along(double w, double h) { return UI_W * (w * UI_W + h * UI_H) / (UI_W * (double)UI_W + UI_H * (double)UI_H); }      // nearest width on the line of fixed shape
    void ask(double width) { const int w = (int)clampd(std::round(width), UI_MIN_W, UI_MAX_W); ViewRect r(0, 0, w, heightFor(w)); if (plugFrame && (w != rect.getWidth() || r.getHeight() != rect.getHeight())) plugFrame->resizeView(this, &r); }
    void grip(int k) {
        const NSPoint m = NSEvent.mouseLocation;
        if (k == 1) { from = m; fromW = rect.getWidth(); gripping = true; }
        else if (gripping) { ask(fromW + along(m.x - from.x, from.y - m.y)); if (!k) { gripping = false; rest(.02); } }
    }
    void arrange() {
        if (!root) return;
        [CATransaction begin]; [CATransaction setDisableActions:YES]; box.frame = root.bounds; [box setBoundsSize:page]; [CATransaction commit];
        if (!NSEqualSizes(page, root.frame.size)) rest(.25);
    }
    void rest(double after) {
        [quiet invalidate]; __weak ZeysTannhauserGateBridge* b = bridge;
        quiet = [NSTimer timerWithTimeInterval:after repeats:NO block:^(NSTimer*) { if (b.view) b.view->settle(); }]; [[NSRunLoop mainRunLoop] addTimer:quiet forMode:NSRunLoopCommonModes];
    }
    void settle() {
        if (gripping || !web || NSEqualSizes(page, root.frame.size)) return;
        const int me = ++turn; __weak ZeysTannhauserGateBridge* b = bridge; WKSnapshotConfiguration* c = [WKSnapshotConfiguration new]; c.afterScreenUpdates = NO;
        [web takeSnapshotWithConfiguration:c completionHandler:^(NSImage* i, NSError*) { if (b.view) b.view->relay(me, i); }];
        later(.5, ^{ if (b.view) b.view->relay(me, nil); });      // no picture came: go on without it
    }
    void relay(int me, NSImage* i) {
        if (me != turn || me == laid) return;
        laid = me; if (i) { cover.image = i; cover.hidden = NO; [root layoutSubtreeIfNeeded]; [cover display]; }
        __weak ZeysTannhauserGateBridge* b = bridge; const NSSize s = root.frame.size;
        [CATransaction flush]; page = s; [CATransaction begin]; [CATransaction setDisableActions:YES]; web.frame = NSMakeRect(0, 0, s.width, s.height); box.frame = root.bounds; [box setBoundsSize:page]; [CATransaction commit];
        [web callAsyncJavaScript:@"const f=()=>new Promise(r=>requestAnimationFrame(r));for(let i=0;i<60&&Math.abs(innerWidth-w)>1;i++)await f();await f();await f();return 1" arguments:@{@"w": @(s.width)} inFrame:nil inContentWorld:WKContentWorld.pageWorld completionHandler:^(id, NSError*) { if (b.view) later(.08, ^{ if (b.view) b.view->uncover(me); }); }];
        later(1.5, ^{ if (b.view) b.view->uncover(me); });
    }
    void uncover(int me) { if (me == laid && me == turn) { cover.hidden = YES; cover.image = nil; } }
    static void later(double s, dispatch_block_t f) { dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(s * NSEC_PER_SEC)), dispatch_get_main_queue(), f); }
  private:
    void close() {
        if (!web) return;
        plug->touch(false); [timer invalidate]; timer = nil; bridge.view = nullptr; web.navigationDelegate = nil; web.dropped = nil; [web stopLoading];
        [web.configuration.userContentController removeScriptMessageHandlerForName:@"fo"]; [quiet invalidate]; quiet = nil; root.resized = nil; [root removeFromSuperview]; web = nil; root = nil; box = nil; cover = nil; bridge = nil; gripping = false;
    }
    Plugin* plug;      // kept alive by EditorView
    ZeysTannhauserGateWeb* web = nil; ZeysTannhauserGateBridge* bridge = nil; NSTimer* timer = nil; ZeysTannhauserGateRoot* root = nil; NSView* box = nil; NSImageView* cover = nil; NSTimer* quiet = nil;
    NSSize page = {}; NSPoint from = {}; double fromW = 0; bool gripping = false; int turn = 0, laid = 0;      // page: the size the page is laid out for
    NSString* news = nil; int knownRec = 0, ticks = 0; uint32_t knownMod = 0; bool unit = false; double known[NPAR];
};

IPlugView* makeView(Plugin* p) { return new View(p); }
}  // namespace fo

@implementation ZeysTannhauserGateBridge
- (void)userContentController:(WKUserContentController*)c didReceiveScriptMessage:(WKScriptMessage*)m { if (self.view) self.view->message(m.body); }
- (void)webView:(WKWebView*)w didFinishNavigation:(WKNavigation*)n { if (self.view) self.view->loaded(); }
- (void)webViewWebContentProcessDidTerminate:(WKWebView*)w { if (self.view) self.view->load(); }      // the system ended the page: show it again
// The page never leaves. A clicked link opens in the user's browser; tests only get to know about it.
static void openOutside(NSURL* u) {
    if (![u.scheme isEqualToString:@"https"]) return;
    if (std::getenv("FO_TEST")) [NSNotificationCenter.defaultCenter postNotificationName:@"FOTestLink" object:u.absoluteString]; else [NSWorkspace.sharedWorkspace openURL:u];
}
- (void)webView:(WKWebView*)w decidePolicyForNavigationAction:(WKNavigationAction*)a decisionHandler:(void (^)(WKNavigationActionPolicy))h { if (a.navigationType == WKNavigationTypeLinkActivated) openOutside(a.request.URL); h([a.request.URL.scheme isEqualToString:@"about"] ? WKNavigationActionPolicyAllow : WKNavigationActionPolicyCancel); }
@end
