#import <CoreMIDI/CoreMIDI.h>
#import <Foundation/Foundation.h>
#include "midi.h"
#include "plugin.h"
#include <map>

namespace fo {
namespace midi {
namespace {
// Launch Control XL 3, factory layout of its custom modes: faders 5-12, encoders 13-36, buttons 37-52.
enum { FADERS = 5, TOP = 13, MIDDLE = 21, LOW = 29, UPPER = 37, BOTTOM = 45, LAST = 52 };
constexpr int MODE4 = 9;                   // what the unit reports on its DAW port when custom mode 4 is chosen
constexpr MacroIx KNOBS[8] = {mAlien, mMotion, mSwell, mDistance, mRoom, mGuard, mMix, mVolume};
enum Kind { kKeys, kPanel, kPanelMode };
struct Source { MIDIEndpointRef e; std::string name; Kind kind; uint8_t status = 0, data[2] = {}; int have = 0; bool sysex = false; };
struct In { Kind kind; uint8_t s, a, b; double t; };
struct Control { int last = -1, sent = -1; double down = -99, sentAt = -99; };

std::mutex lock;                           // held for moments only; never taken by the audio thread
std::vector<Plugin*> plugins; std::map<Plugin*, std::string> connected; Plugin* owner = nullptr;
std::vector<std::unique_ptr<Source>> sources; std::vector<In> queue;
MIDIClientRef client = 0; MIDIPortRef inPort = 0, outPort = 0; MIDIEndpointRef panelIn = 0; bool panelHere = false;
Control ctl[128]; int channel = -1, mode = -1; NSTimer* timer = nil; double lastIn = -99;
double now() { return NSProcessInfo.processInfo.systemUptime; }
// Tests talk to the plugin through notifications instead of real or virtual MIDI ports, so nothing reaches other programs.
bool testing() { static const bool t = getenv("FO_MIDI_TEST") != nullptr; return t; }
bool has(const std::string& s, const char* x) { return s.find(x) != std::string::npos; }
std::string nameOf(MIDIEndpointRef e) { CFStringRef s = nullptr; MIDIObjectGetStringProperty(e, kMIDIPropertyDisplayName, &s); NSString* n = (__bridge_transfer NSString*)s; return n ? n.UTF8String : ""; }
bool online(MIDIEndpointRef e) { SInt32 off = 0; MIDIObjectGetIntegerProperty(e, kMIDIPropertyOffline, &off); return !off; }

void drain();
void event(Source& s, uint8_t st, uint8_t a, uint8_t b) {      // MIDI thread, lock held
    if (s.kind == kKeys) { for (auto& [p, n] : connected) if (n == s.name) p->keyIn(st, a, b); return; }
    if ((st & 0xf0) != 0xb0) return;
    const bool first = queue.empty(); if (queue.size() < 2000) queue.push_back({s.kind, st, a, b, now()});
    if (first) dispatch_async(dispatch_get_main_queue(), ^{ drain(); });
}
void bytes(Source& s, const uint8_t* d, size_t n) {
    std::lock_guard<std::mutex> l(lock);
    for (size_t i = 0; i < n; i++) {
        const uint8_t c = d[i]; if (c >= 0xf8) continue;                 // clock and friends may sit anywhere
        if (c & 0x80) { s.sysex = c == 0xf0; s.status = c < 0xf0 ? c : 0; s.have = 0; continue; }
        if (s.sysex || !s.status) continue;
        s.data[s.have++] = c; const int kind = s.status & 0xf0, need = kind == 0xc0 || kind == 0xd0 ? 1 : 2;
        if (s.have == need) { s.have = 0; event(s, s.status, s.data[0], need > 1 ? s.data[1] : 0); }
    }
}
void received(const MIDIPacketList* l, void*, void* ref) { const MIDIPacket* p = l->packet; for (UInt32 i = 0; i < l->numPackets; i++, p = MIDIPacketNext(p)) bytes(*(Source*)ref, p->data, p->length); }

void send(int cc, int v) {
    const Byte m[3] = {(Byte)(0xb0 | channel), (Byte)cc, (Byte)v};
    if (testing()) { [NSNotificationCenter.defaultCenter postNotificationName:@"FOTestOut" object:nil userInfo:@{@"bytes": [NSData dataWithBytes:m length:3]}]; return; }
    if (!panelIn) return;
    MIDIPacketList l; MIDIPacket* p = MIDIPacketListInit(&l); if (MIDIPacketListAdd(&l, sizeof l, p, 0, 3, m)) MIDISend(outPort, panelIn, &l);
}

// --- what each control means: a value from 0 to 1 ---
int par(int player, int q) { return NM + player * NQ + q; }
struct Range { double hp, lp, lo, hi; };      // how far a player can move down and up without changing its shape
Range range(Plugin& p, int i) { const double hp = p.shown(par(i, qHp)), lp = p.shown(par(i, qLp)); return {hp, lp, std::max(20 / hp, 60 / lp), std::min(8000 / hp, 18000 / lp)}; }
double get(Plugin& p, int cc) {
    if (cc < TOP) return p.shown(par(cc - FADERS, qLevel));
    if (cc < MIDDLE) return toNorm(def(KNOBS[cc - TOP]), p.shown(KNOBS[cc - TOP]));
    if (cc < LOW) { const Range r = range(p, cc - MIDDLE); return r.hi > r.lo * 1.0001 ? clampd(-std::log(r.lo) / std::log(r.hi / r.lo), 0, 1) : .5; }
    if (cc < UPPER) return p.shown(par(cc - LOW, qWidth));
    return cc < BOTTOM ? p.shown(par(cc - UPPER, qSolo)) : p.shown(par(cc - BOTTOM, qOn));
}
void set(Plugin& p, int cc, double v) {
    v = clampd(v, 0, 1);
    if (cc < TOP) p.turn(par(cc - FADERS, qLevel), v);
    else if (cc < MIDDLE) { const Def& d = def(KNOBS[cc - TOP]); double x = toPlain(d, v); if (d.lo < 0 && std::fabs(x) < .012) x = 0; p.turn(KNOBS[cc - TOP], x); }      // the middle of 128 steps is not quite zero
    else if (cc < LOW) { const int i = cc - MIDDLE; const Range r = range(p, i); if (r.hi <= r.lo * 1.0001) return; const double k = r.lo * std::pow(r.hi / r.lo, v); p.turn(par(i, qHp), r.hp * k); p.turn(par(i, qLp), r.lp * k); }
    else if (cc < UPPER) p.turn(par(cc - LOW, qWidth), v);
    else p.turn(cc < BOTTOM ? par(cc - UPPER, qSolo) : par(cc - BOTTOM, qOn), v > .5);
}

void control(int cc, int c, double t) {
    Control& k = ctl[cc]; Plugin& p = *owner;
    const int player = cc < TOP ? cc - FADERS : cc < MIDDLE ? -1 : (cc - MIDDLE) % NP; const bool echo = c == k.sent && t - k.sentAt < .06;      // echo: only what we sent, coming back
    if (!echo) p.handled = true;
    if (cc >= UPPER) {
        if (echo) return;
        // Works whether the button sends 127 and 0 per press or changes between them. Holding one longer makes it temporary.
        const bool press = c > 0; if (press || t - k.down > .6) { set(p, cc, get(p, cc) > .5 ? 0 : 1); p.picked = player; }
        if (press) k.down = t; else k.down = -99;
        k.last = c; k.sent = -1; return;
    }
    if (player >= 0 && !echo) p.picked = player;
    // A control that is not where the value is moves it proportionally, so nothing jumps and both meet at the ends.
    int ref = k.last; if (k.sent >= 0 && (ref < 0 || std::abs(c - k.sent) < std::abs(c - ref))) ref = k.sent;
    k.last = c; k.sent = -1; if (ref < 0 || ref == c) return;              // the first message only tells where it stands
    const double cur = get(p, cc), a = ref / 127., b = c / 127.;
    set(p, cc, std::fabs(cur - a) < 1.01 / 127 ? b : b > a ? cur + (1 - cur) * (b - a) / (1 - a) : cur * b / a);
}

void drain() {
    std::vector<In> q; { std::lock_guard<std::mutex> l(lock); q.swap(queue); }
    for (const In& e : q) {
        if (e.kind == kPanelMode) {
            if (e.s == 0xb6 && e.a == 30) { if (e.b == MODE4 && mode != MODE4) for (int c = FADERS; c <= LAST; c++) { ctl[c].sent = -1; if (c < TOP) ctl[c].last = -1; } mode = e.b; }
            continue;
        }
        if ((mode >= 0 && mode != MODE4) || e.a < FADERS || e.a > LAST) continue;
        channel = e.s & 15; lastIn = e.t; if (owner) control(e.a, e.b, e.t);
    }
}

// 30 times a second: finish gestures, and show the plugin's values on the unit (encoder positions and button lights).
void tick() {
    const double t = now(); for (Plugin* p : plugins) p->settle(t);
    if (!owner || !panelHere || channel < 0 || (mode >= 0 && mode != MODE4) || t - lastIn < .25) return;
    for (int c = TOP; c <= LAST; c++) { const int v = (int)std::lround(get(*owner, c) * 127), is = ctl[c].sent >= 0 ? ctl[c].sent : ctl[c].last; if (v != is) { send(c, v); ctl[c].sent = v; ctl[c].sentAt = t; } }
}

void open() {
    if (timer) return;
    timer = [NSTimer timerWithTimeInterval:1. / 30 repeats:YES block:^(NSTimer*) { tick(); }]; [NSRunLoop.mainRunLoop addTimer:timer forMode:NSRunLoopCommonModes];
    if (client) return;
    if (testing()) {
        [NSNotificationCenter.defaultCenter addObserverForName:@"FOTestIn" object:nil queue:nil usingBlock:^(NSNotification* n) { NSData* d = n.userInfo[@"bytes"]; const std::string to = [n.userInfo[@"port"] UTF8String]; for (auto& s : sources) if (s->name == to) bytes(*s, (const uint8_t*)d.bytes, d.length); }];
        client = 1; return;
    }
    MIDIClientCreateWithBlock(CFSTR("Tannhauser Gate Orchestra"), &client, ^(const MIDINotification* n) { if (n->messageID == kMIDIMsgSetupChanged) dispatch_async(dispatch_get_main_queue(), ^{ refresh(); }); });
    MIDIInputPortCreate(client, CFSTR("in"), received, nullptr, &inPort); MIDIOutputPortCreate(client, CFSTR("out"), &outPort);
}
bool isPanel(const std::string& n) { return has(n, "LCXL3") || has(n, "Launch Control XL 3"); }
std::vector<std::pair<MIDIEndpointRef, std::string>> all() {
    if (testing()) return {{1, "Launchkey MK4 61 MIDI Out"}, {2, "Launchkey MK4 61 DAW Out"}, {3, "KeyStep 37"}, {4, "LCXL3 1 MIDI Out"}, {5, "LCXL3 1 DAW Out"}};
    std::vector<std::pair<MIDIEndpointRef, std::string>> v; for (ItemCount i = 0; i < MIDIGetNumberOfSources(); i++) { const MIDIEndpointRef e = MIDIGetSource(i); if (e && online(e)) v.push_back({e, nameOf(e)}); } return v;
}
void choosePanelOwner() { if (owner) return; for (Plugin* p : plugins) if (p->wantPanel) { owner = p; for (auto& c : ctl) c = Control(); return; } }
}  // namespace

std::vector<std::string> inputs() { std::vector<std::string> v; for (auto& [e, n] : all()) if (!isPanel(n) && !has(n, "DAW")) v.push_back(n); return v; }

void refresh() {
    const auto have = all(); const auto names = inputs(); std::map<Plugin*, std::string> want;
    for (Plugin* p : plugins) {
        const std::string k = p->keyboard(); std::string n;
        if (k == "auto") { for (const char* make : {"Launchkey", "KeyStep", "Keystep"}) { for (auto& x : names) if (n.empty() && has(x, make)) n = x; } }
        else if (std::find(names.begin(), names.end(), k) != names.end()) n = k;
        if (!n.empty()) want[p] = n;
    }
    const auto needed = [&](const std::string& n, Kind& k) { if (plugins.empty()) return false; if (isPanel(n)) { k = has(n, "DAW") ? kPanelMode : kPanel; return true; } k = kKeys; for (auto& w : want) if (w.second == n) return true; return false; };
    std::vector<std::unique_ptr<Source>> old, next; std::vector<Source*> fresh;
    {
        std::lock_guard<std::mutex> l(lock);
        for (Plugin* p : plugins) { const auto was = connected.find(p); if (was != connected.end() && (!want.count(p) || want[p] != was->second)) p->keyIn(0xb0, 123, 0), p->keyIn(0xe0, 0, 64); }      // let go of notes held on the old keyboard
        connected = want; old.swap(sources); bool here = false;
        for (auto& [e, n] : have) {
            Kind k; if (!needed(n, k)) continue;
            here |= k == kPanel; std::unique_ptr<Source> s; for (auto& o : old) if (o && o->e == e && o->kind == k) { s = std::move(o); break; }
            if (!s) { s = std::make_unique<Source>(); s->e = e; s->name = n; s->kind = k; fresh.push_back(s.get()); }
            next.push_back(std::move(s));
        }
        if (here != panelHere) { panelHere = here; channel = mode = -1; for (auto& c : ctl) c = Control(); }
        sources = std::move(next);
    }
    if (testing()) return;
    for (Source* s : fresh) MIDIPortConnectSource(inPort, s->e, s);
    static std::vector<std::unique_ptr<Source>> retired;                   // CoreMIDI may still be delivering to these: keep them
    for (auto& o : old) if (o) { MIDIPortDisconnectSource(inPort, o->e); retired.push_back(std::move(o)); }
    panelIn = 0; for (ItemCount i = 0; i < MIDIGetNumberOfDestinations(); i++) { const MIDIEndpointRef e = MIDIGetDestination(i); const std::string n = nameOf(e); if (isPanel(n) && has(n, "MIDI In") && online(e)) panelIn = e; }
}

void add(Plugin* p) {
    if (std::find(plugins.begin(), plugins.end(), p) != plugins.end()) return;
    open(); { std::lock_guard<std::mutex> l(lock); plugins.push_back(p); }
    if (p->wantPanel && owner && owner != p) p->wantPanel = false;         // one unit, one orchestra: the first keeps it
    choosePanelOwner(); refresh();
}
void remove(Plugin* p) {
    const auto it = std::find(plugins.begin(), plugins.end(), p); if (it == plugins.end()) return;
    p->settle(1e18); { std::lock_guard<std::mutex> l(lock); plugins.erase(it); connected.erase(p); }
    if (owner == p) { owner = nullptr; choosePanelOwner(); }
    if (plugins.empty()) { [timer invalidate]; timer = nil; refresh(); }
}
std::string keyboardOf(Plugin* p) { const auto i = connected.find(p); return i == connected.end() ? "" : i->second; }
int panel(Plugin* p) { return !panelHere ? 0 : owner != p ? 1 : mode >= 0 && mode != MODE4 ? 3 : 2; }
void usePanel(Plugin* p, bool on) {
    p->wantPanel = on;
    if (on && owner != p) { if (owner) { owner->settle(1e18); owner->wantPanel = false; } owner = p; for (auto& c : ctl) c = Control(); }
    else if (!on && owner == p) { p->settle(1e18); owner = nullptr; }
}
}  // namespace midi
}  // namespace fo
