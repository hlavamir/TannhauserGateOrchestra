#import <CoreMIDI/CoreMIDI.h>
#import <Foundation/Foundation.h>
#include "plugin.h"
#include "xl3.h"

namespace fo {
namespace xl3 {
namespace {
// Factory layout of the custom modes: faders 5-12, encoders 13-36, buttons 37-52.
enum { FADERS = 5, TOP = 13, MIDDLE = 21, LOW = 29, UPPER = 37, BOTTOM = 45, LAST = 52 };
struct Source { MIDIEndpointRef e; bool modes; uint8_t status = 0, data[2] = {}; int have = 0; bool sysex = false; };      // modes: the second port, which tells the chosen mode
struct In { bool modes; uint8_t s, a, b; double t; };
struct Control { int last = -1, sent = -1; double down = -99, sentAt = -99; };
struct Line { Plugin* owner = nullptr; Control ctl[LAST + 1]; bool heard = false; int mode = -1; double lastIn = -99; };      // mode: the one that sends on this channel, once known

std::mutex lock;                           // for the queue; held for moments only, never taken by the audio thread
std::vector<In> queue;
std::vector<Plugin*> plugins; Line lines[17];      // by channel, 1 to 16
std::vector<std::unique_ptr<Source>> sources;
MIDIClientRef client = 0; MIDIPortRef inPort = 0, outPort = 0; MIDIEndpointRef unitIn = 0; bool unitHere = false; int mode = -1; NSTimer* timer = nil;
double now() { return NSProcessInfo.processInfo.systemUptime; }
// Tests talk to the plugin through notifications instead of real or virtual MIDI ports, so nothing reaches other programs.
bool testing() { static const bool t = getenv("FO_TEST") != nullptr; return t; }
bool has(const std::string& s, const char* x) { return s.find(x) != std::string::npos; }
std::string nameOf(MIDIEndpointRef e) { CFStringRef s = nullptr; MIDIObjectGetStringProperty(e, kMIDIPropertyDisplayName, &s); NSString* n = (__bridge_transfer NSString*)s; return n ? n.UTF8String : ""; }
bool online(MIDIEndpointRef e) { SInt32 off = 0; MIDIObjectGetIntegerProperty(e, kMIDIPropertyOffline, &off); return !off; }
bool isUnit(const std::string& n) { return has(n, "LCXL3") || has(n, "Launch Control XL 3"); }
bool used() { for (auto& l : lines) if (l.owner) return true; return false; }

void drain();
void bytes(Source& s, const uint8_t* d, size_t n) {      // MIDI thread
    std::lock_guard<std::mutex> l(lock);
    for (size_t i = 0; i < n; i++) {
        const uint8_t c = d[i]; if (c >= 0xf8) continue;                 // clock and friends may sit anywhere
        if (c & 0x80) { s.sysex = c == 0xf0; s.status = c < 0xf0 ? c : 0; s.have = 0; continue; }
        if (s.sysex || !s.status) continue;
        s.data[s.have++] = c; const int kind = s.status & 0xf0; if (s.have < (kind == 0xc0 || kind == 0xd0 ? 1 : 2)) continue;
        s.have = 0; if (kind != 0xb0) continue;
        const bool first = queue.empty(); if (queue.size() < 2000) queue.push_back({s.modes, s.status, s.data[0], s.data[1], now()});
        if (first) dispatch_async(dispatch_get_main_queue(), ^{ drain(); });
    }
}
void received(const MIDIPacketList* l, void*, void* ref) { const MIDIPacket* p = l->packet; for (UInt32 i = 0; i < l->numPackets; i++, p = MIDIPacketNext(p)) bytes(*(Source*)ref, p->data, p->length); }

void send(int channel, int cc, int v) {
    const Byte m[3] = {(Byte)(0xb0 | (channel - 1)), (Byte)cc, (Byte)v};
    if (testing()) { [NSNotificationCenter.defaultCenter postNotificationName:@"FOTestOut" object:nil userInfo:@{@"bytes": [NSData dataWithBytes:m length:3]}]; return; }
    if (!unitIn) return;
    MIDIPacketList l; MIDIPacket* p = MIDIPacketListInit(&l); if (MIDIPacketListAdd(&l, sizeof l, p, 0, 3, m)) MIDISend(outPort, unitIn, &l);
}

// --- what each control moves: always one of the parameters the host sees, so everything can be recorded ---
int par(int player, int q) { return NM + player * NQ + q; }
int target(int cc) {
    if (cc < TOP) return par(cc - FADERS, qLevel);
    if (cc < MIDDLE) return mUser + cc - TOP;
    if (cc < LOW) return par(cc - MIDDLE, qPlace);
    if (cc < UPPER) return par(cc - LOW, qWidth);
    return cc < BOTTOM ? par(cc - UPPER, qSolo) : par(cc - BOTTOM, qOn);
}
double get(Plugin& p, int cc) { return p.getParamNormalized(idOf(target(cc))); }
void set(Plugin& p, int cc, double v) {
    const int ix = target(cc); const Def& d = def(ix); v = clampd(v, 0, 1); if (cc >= UPPER) v = v > .5;
    if (d.lo < 0 && std::fabs(toPlain(d, v)) < .012) v = toNorm(d, 0);      // the middle of 128 steps is not quite zero
    if (isUser(ix) && p.shown(mUserBoth + ix - mUser) > .5 && std::fabs(v - .5) < .006) v = .5;      // nor is it for a bipolar macro
    if (isPlace(ix) && !Reach(p.shown(ix - qPlace + qHp), p.shown(ix - qPlace + qLp)).any()) return;      // a player that fills the whole range stays where it is
    p.turn(ix, v);
}

void control(Line& line, int cc, int c, double t) {
    Control& k = line.ctl[cc]; Plugin& p = *line.owner; const bool echo = c == k.sent && t - k.sentAt < .06;      // echo: only what we sent, coming back
    if (cc >= UPPER) {
        if (echo) return;
        // Works whether the button sends 127 and 0 per press or changes between them. Holding one longer makes it temporary.
        const bool press = c > 0; if (press || t - k.down > .6) set(p, cc, get(p, cc) > .5 ? 0 : 1);
        k.down = press ? t : -99; k.last = c; k.sent = -1; return;
    }
    // A control that is not where the value is moves it proportionally, so nothing jumps and both meet at the ends.
    int ref = k.last; if (k.sent >= 0 && (ref < 0 || std::abs(c - k.sent) < std::abs(c - ref))) ref = k.sent;
    k.last = c; k.sent = -1; if (ref < 0 || ref == c) return;              // the first message only tells where it stands
    const double cur = get(p, cc), a = ref / 127., b = c / 127.;
    set(p, cc, std::fabs(cur - a) < 1.01 / 127 ? b : b > a ? cur + (1 - cur) * (b - a) / (1 - a) : cur * b / a);
}

// Is the unit in the mode that belongs to this channel? It only tells its mode when that changes. Until then it is the one we heard,
// and which one that was is a guess: custom mode 4 calls itself 9 and sends on channel 4.
bool shows(int channel) { const Line& l = lines[channel]; return l.mode >= 0 ? mode == l.mode : mode < 0 || mode == channel + 5; }

void drain() {
    std::vector<In> q; { std::lock_guard<std::mutex> l(lock); q.swap(queue); }
    for (const In& e : q) {
        if (e.modes) {
            if (e.s != 0xb6 || e.a != 30) continue;
            const bool other = e.b != mode; mode = e.b;
            if (other) for (int c = 1; c <= 16; c++) if (shows(c)) for (int k = FADERS; k <= LAST; k++) { lines[c].ctl[k].sent = -1; if (k < TOP) lines[c].ctl[k].last = -1; }      // back again: tell it everything, and faders may have moved
            continue;
        }
        Line& l = lines[(e.s & 15) + 1]; if (!l.owner || e.a < FADERS || e.a > LAST) continue;
        l.heard = true; l.mode = mode; l.lastIn = e.t; control(l, e.a, e.b, e.t);
    }
}

// 30 times a second: finish gestures, and show the plugin's values on the unit (encoder positions and button lights).
void tick() {
    const double t = now();
    for (int n = 1; n <= 16; n++) {
        Line& l = lines[n]; if (!l.owner) continue;
        l.owner->settle(t); if (!unitHere || !l.heard || !shows(n) || t - l.lastIn < .25) continue;
        for (int c = TOP; c <= LAST; c++) { Control& k = l.ctl[c]; const int v = (int)std::lround(get(*l.owner, c) * 127); if (v != (k.sent >= 0 ? k.sent : k.last)) { send(n, c, v); k.sent = v; k.sentAt = t; } }
    }
}

void connect();
void open() {      // only asks the system for its list of ports; listens to none
    if (client) return;
    if (testing()) {
        [NSNotificationCenter.defaultCenter addObserverForName:@"FOTestIn" object:nil queue:nil usingBlock:^(NSNotification* n) { NSData* d = n.userInfo[@"bytes"]; for (auto& s : sources) if (s->modes == [n.userInfo[@"modes"] boolValue]) bytes(*s, (const uint8_t*)d.bytes, d.length); }];
        client = 1; return;
    }
    MIDIClientCreateWithBlock(CFSTR("Tannhauser Gate Orchestra"), &client, ^(const MIDINotification* n) { if (n->messageID == kMIDIMsgSetupChanged) dispatch_async(dispatch_get_main_queue(), ^{ connect(); }); });
    MIDIInputPortCreate(client, CFSTR("in"), received, nullptr, &inPort); MIDIOutputPortCreate(client, CFSTR("out"), &outPort);
}
std::vector<std::pair<MIDIEndpointRef, std::string>> units() {
    std::vector<std::pair<MIDIEndpointRef, std::string>> v; open();
    if (testing()) { if (std::string(getenv("FO_TEST")) == "xl3") v = {{1, "LCXL3 1 MIDI Out"}, {2, "LCXL3 1 DAW Out"}}; return v; }
    for (ItemCount i = 0; i < MIDIGetNumberOfSources(); i++) { const MIDIEndpointRef e = MIDIGetSource(i); if (!e || !online(e)) continue; const std::string n = nameOf(e); if (isUnit(n)) v.push_back({e, n}); }
    return v;
}

// Listens while an orchestra uses the unit, and lets go of it otherwise.
void connect() {
    if (used() && !timer) { timer = [NSTimer timerWithTimeInterval:1. / 30 repeats:YES block:^(NSTimer*) { tick(); }]; [NSRunLoop.mainRunLoop addTimer:timer forMode:NSRunLoopCommonModes]; }
    if (!used()) { [timer invalidate]; timer = nil; if (sources.empty()) return; }
    std::vector<std::unique_ptr<Source>> old, next; std::vector<Source*> fresh; bool found = false; old.swap(sources);
    if (used()) for (auto& [e, n] : units()) {
        const bool modes = has(n, "DAW"); found |= !modes; std::unique_ptr<Source> s; for (auto& o : old) if (o && o->e == e) { s = std::move(o); break; }
        if (!s) { s = std::make_unique<Source>(); s->e = e; s->modes = modes; fresh.push_back(s.get()); }
        next.push_back(std::move(s));
    }
    if (found != unitHere) { unitHere = found; mode = -1; for (auto& l : lines) { Plugin* p = l.owner; l = Line(); l.owner = p; } }
    sources = std::move(next); if (testing()) return;
    for (Source* s : fresh) MIDIPortConnectSource(inPort, s->e, s);
    static std::vector<std::unique_ptr<Source>> retired;                   // CoreMIDI may still be delivering to these: keep them
    for (auto& o : old) if (o) { MIDIPortDisconnectSource(inPort, o->e); retired.push_back(std::move(o)); }
    unitIn = 0; if (used()) for (ItemCount i = 0; i < MIDIGetNumberOfDestinations(); i++) { const MIDIEndpointRef e = MIDIGetDestination(i); const std::string n = nameOf(e); if (isUnit(n) && has(n, "MIDI In") && online(e)) unitIn = e; }
}
bool active(Plugin* p) { return std::find(plugins.begin(), plugins.end(), p) != plugins.end(); }
void leave(Plugin* p) { for (auto& l : lines) if (l.owner == p) { p->settle(1e18); l = Line(); } }
}  // namespace

bool here() { for (auto& u : units()) if (!has(u.second, "DAW")) return true; return false; }

void update(Plugin* p) {
    if (!active(p)) return;
    const int c = p->panel; if (c && lines[c].owner == p) return;
    leave(p); if (c && lines[c].owner) p->panel = 0; else if (c) lines[c].owner = p;      // a copy of a track: the first one keeps the unit
    connect();
}
void add(Plugin* p) { if (active(p)) return; plugins.push_back(p); update(p); }
void remove(Plugin* p) { const auto i = std::find(plugins.begin(), plugins.end(), p); if (i == plugins.end()) return; leave(p); plugins.erase(i); connect(); }
void use(Plugin* p, int c) { if (c && lines[c].owner && lines[c].owner != p) { Plugin* q = lines[c].owner; leave(q); q->panel = 0; } p->panel = c; update(p); }
}  // namespace xl3
}  // namespace fo
