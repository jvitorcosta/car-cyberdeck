#include "remote.h"
#include <Arduino.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include "../../common/net/remote_config.h"
#include "../../common/net/reqauth.h"
#include "../../common/net/wifi.h"
#include "../audio/greeting.h"
#include "../audio/musicsvc.h"
#include "../core/karaoke.h"
#include "../../util/common/remotegate.h"
#include "../../util/black/qrfit.h"
#include "../../util/black/netplan.h"
#include "../core/mem.h"
#include "../core/shared.h"
#include "../../util/wire/musicwire.h"
#include "../../util/wire/statejson.h"
#include "../../util/common/version.h"
#include "../../util/lights/tripclock.h"
#include "../../util/black/interp.h"
#include "../../util/black/playlists.h"
#include "../spotify/client.h"
#include "../car/camsvc.h"
#include "../car/camsound.h"
#include "../car/gauges.h"
#ifdef OBD_LINK
#include <esp_heap_caps.h>
#include "../../obd/obdlink.h"
#include "../../util/car/obdlog.h"
#endif
#include "../../util/car/camwire.h"
#include "../../util/car/tripbook.h"
#include "../../util/common/decklink.h"
#include <atomic>
#include <cmath>
#include <WiFi.h>


namespace remote {
static WebServer* s_server = nullptr;   // created only when the remote is on
static bool (*s_hold)() = nullptr;      // none on the black deck now: serves once WiFi is up
static remotegate::Gate s_gate(REMOTE_TOKEN);

// The phone page. Add it to the Home Screen from Safari (Share -> Add to Home Screen) with the
// ?k= link: it opens full-screen with the icon, and the key stays in the icon's link (Home
// Screen apps get their own storage, so remembering it in the page would be unreliable). It
// reads GET /state every 5 s (now playing, the deck's status, network, time on) and builds a
// button per sound the deck offers.
static const char PAGE[] = R"HTML(<!doctype html><html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="apple-mobile-web-app-capable" content="yes"><meta name="mobile-web-app-capable" content="yes">
<meta name="apple-mobile-web-app-status-bar-style" content="black-translucent">
<meta name="apple-mobile-web-app-title" content="CarDeck"><meta name="theme-color" content="#101820">
<link rel="apple-touch-icon" href="/icon.png"><title>CarDeck</title>
<style>*{box-sizing:border-box}body{margin:0;min-height:100vh;display:flex;flex-direction:column;
gap:18px;padding:max(24px,env(safe-area-inset-top)) 20px max(24px,env(safe-area-inset-bottom));
background:#101820;color:#f8f8d8;font:17px system-ui,sans-serif}
.now{background:#1c2834;border-radius:18px;padding:18px}.now small{opacity:.6;letter-spacing:.08em}
#t{font-size:22px;font-weight:700;margin-top:6px;overflow-wrap:anywhere}#a{opacity:.8;margin-top:2px}
.st{background:#3a2a10;color:#f8d890;border-radius:14px;padding:12px 16px}
#btns{display:grid;gap:14px}button{font:700 26px system-ui,sans-serif;padding:24px;border:0;
border-radius:18px;background:#e8a020;color:#101820}button:active{transform:scale(.97)}
.g{background:#1c2834;color:#5ab0e0;border:2px solid #5ab0e0}.g.on{background:#5ab0e0;color:#101820}
#sc,#fu{display:flex;gap:10px}#sc[hidden],#fu[hidden]{display:none}#sc{flex-wrap:wrap}#sc button{flex:1 1 30%;font-size:18px;padding:14px 6px}
#fu input{flex:1;min-width:0;font:700 22px system-ui,sans-serif;padding:12px 14px;border-radius:14px;
border:2px solid #5ab0e0;background:#101820;color:#f8f8d8}#fu button{font-size:18px;padding:14px 12px}
#s{min-height:1.4em;text-align:center;margin:0}footer{margin-top:auto;opacity:.5;font-size:14px;text-align:center}
</style></head><body>
<div class="now"><small>NOW PLAYING</small><div id="t">...</div><div id="a"></div></div>
<div class="st" id="st" hidden></div><button id="g" class="g">GAUGES</button><div id="sc" hidden><button class="g" data-s="suki">SUKI</button><button class="g" data-s="drive">DRIVE</button><button class="g" data-s="trip">TRIP</button><button class="g" data-s="ride">RIDE</button><button class="g" data-s="cockpit">COCKPIT</button><button class="g" data-s="wheel">WHEEL</button></div><div id="fu" hidden><input id="pr" inputmode="decimal" maxlength="5" placeholder="R$/L" aria-label="Price per litre"><button class="g" id="fb">FULL TANK</button></div><div id="btns"></div><p id="s"></p><footer id="f"></footer>
<script>
const k=new URLSearchParams(location.search).get('k')||'',$=i=>document.getElementById(i);
const NAMES={howl:'\u{1F43A} Howl'};
const say={202:'Playing!',403:'Wrong key',409:'Busy: a sound is playing',429:'Wait a moment',503:'Deck is low on memory, try again'};
let shown='';
async function play(c){$('s').textContent='...';try{
const r=await fetch('/play?clip='+c+'&k='+encodeURIComponent(k),{method:'POST'});
$('s').textContent=say[r.status]||('Error '+r.status)}catch(e){$('s').textContent='Deck not reachable'}}
function dur(s){const h=Math.floor(s/3600),m=Math.floor(s%3600/60);return h?h+'h '+String(m).padStart(2,'0')+'m':m+' min'}
async function poll(){try{const r=await fetch('/state?k='+encodeURIComponent(k),{cache:'no-store'});
if(r.status==403){$('st').hidden=false;$('st').textContent='Wrong key: open the link that has ?k=';return}
const d=await r.json();$('t').textContent=d.track||'Nothing playing';$('a').textContent=d.artist||'';
$('st').hidden=!d.status;$('st').textContent=d.status+(d.detail?' — '+d.detail:'');
$('f').textContent=d.wifi+' · '+d.rssi+' dBm · on for '+dur(d.uptime);
const c=d.clips.join();if(c!==shown){shown=c;$('btns').innerHTML='';for(const n of d.clips){
const b=document.createElement('button');b.textContent=NAMES[n]||n;b.onclick=()=>play(n);$('btns').appendChild(b)}}
}catch(e){$('st').hidden=false;$('st').textContent='Deck not reachable'}}
async function gauges(q){try{const r=await fetch('/gauges?'+(q||'')+'k='+encodeURIComponent(k),{cache:'no-store'});
if(r.status==409)$('s').textContent='Park first: screens switch only when stopped';
if(r.ok||r.status==409){const d=await r.json();$('g').classList.toggle('on',!!d.on);$('g').textContent=d.on?'GAUGES ON':'GAUGES';
$('sc').hidden=$('fu').hidden=!d.on;for(const b of $('sc').children)b.classList.toggle('on',b.dataset.s==d.screen);
$('pr').placeholder='R$/L'+(d.price!=null?' '+d.price.toFixed(2):'')}}catch(e){}}
async function fill(){const p=$('pr').value.trim();if(!confirm('Full tank now'+(p?' at R$ '+p+'/L':'')+'?'))return;
$('s').textContent='...';try{const r=await fetch('/fill?'+(p?'p='+encodeURIComponent(p)+'&':'')+'k='+encodeURIComponent(k),{cache:'no-store'});
if(r.status==400){$('s').textContent='Price: R$ 3.00 to 15.00 a litre, like 6.49';return}
if(!r.ok){$('s').textContent='Error '+r.status;return}
const d=await r.json();$('pr').value='';$('pr').placeholder='R$/L'+(d.price!=null?' '+d.price.toFixed(2):'');
$('s').textContent='Full tank noted'+(d.price!=null?', R$ '+d.price.toFixed(2)+' a litre':'')}catch(e){$('s').textContent='Deck not reachable'}}
$('fb').onclick=fill;
$('g').onclick=()=>gauges('on='+($('g').classList.contains('on')?0:1)+'&');
for(const b of $('sc').children)b.onclick=()=>gauges('screen='+b.dataset.s+'&');
gauges();poll();setInterval(poll,5000);
</script></body></html>)HTML";

#include "icon.inc"   // ICON_PNG: tools/gen_icon.py

// Status screen text, set by the UI loop (main.cpp), read by this task for /state.
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
static tripclock::Clock s_trip(0);   // power-on = the car started; reset by POST /trip/reset (this task only)
static char s_title[24] = "", s_detail[48] = "";
static const char* const CLIPS[] = {"howl"};

void setStatus(const char* title, const char* detail) {
    portENTER_CRITICAL(&s_mux);
    strlcpy(s_title, title ? title : "", sizeof s_title);
    strlcpy(s_detail, detail ? detail : "", sizeof s_detail);
    portEXIT_CRITICAL(&s_mux);
}

bool link(char* out, size_t n) {
    if (!s_gate.enabled() || !net::isOnline()) { if (n) out[0] = '\0'; return false; }
    return qrfit::link(net::deviceIp().c_str(), REMOTE_TOKEN, out, n);
}

// The phone page sends the key; the yellow deck signs (common/net/reqauth): either will do.
static void handleState() {
    if (!reqauth::pass(*s_server, s_gate, "/state", "wrong key")) return;
    static AppState st;        // static: ~1 KB, off this task's 4 KB stack (one request at a time)
    // 768 B overflowed with a long title and lyric lines. In PSRAM: only the CPU touches it
    static char* out = (char*)mem::bigAlloc(statejson::MAX_JSON);
    if (!out) { s_server->send(500, "text/plain", "no memory"); return; }
    static shared::LyricPair lp;   // static: two 160-byte lines, off this task's stack
    shared::snapshot(st);
    char title[sizeof s_title], detail[sizeof s_detail];
    portENTER_CRITICAL(&s_mux);
    memcpy(title, s_title, sizeof title);
    memcpy(detail, s_detail, sizeof detail);
    portEXIT_CRITICAL(&s_mux);
    const String ssid = net::ssid();
    const uint32_t now = millis();
    const uint32_t pos = interp::currentProgressMs(st.progressMs, st.durationMs, st.isPlaying,
                                                   now - st.lastPollMs);
    shared::lyricPair(st.trackGen, pos, lp);
    statejson::State s{};
    s.track = st.trackName; s.artist = st.artist; s.title = title; s.detail = detail;
    s.ssid = ssid.c_str(); s.rssi = (int)WiFi.RSSI(); s.uptimeS = now / 1000;
    s.clips = CLIPS; s.clipCount = (int)(sizeof CLIPS / sizeof CLIPS[0]);
    s.trackGen = st.trackGen; s.progressMs = pos; s.durationMs = st.durationMs;
    s.playing = st.isPlaying; s.tripS = s_trip.seconds(now);
    s.lyricKind = statejson::lyricKindName(lp.status);
    s.line = lp.line; s.next = lp.next; s.lineStartMs = lp.lineStartMs; s.nextStartMs = lp.nextStartMs;
    s.fw = FW_VERSION;
    if (!statejson::write(s, out, statejson::MAX_JSON)) { s_server->send(500, "text/plain", "state too big"); return; }
    s_server->sendHeader("Cache-Control", "no-store");
    s_server->send(200, "application/json", out);
}

static void handlePlay() {
    const String key = s_server->arg("k");
    // The key first (remotegate.h): without it, no answer tells clip names or the deck's memory.
    if (!s_gate.keyOk(key.c_str())) { s_server->send(403, "text/plain", "wrong key"); return; }
    if (s_server->arg("clip") != "howl") { s_server->send(404, "text/plain", "unknown clip"); return; }
    // A howl starts the audio driver and a 3 KB task: never at the cost of Spotify's TLS.
    if (mem::byteLargest() < netplan::TLS_NEED + 12000) {
        s_server->send(503, "text/plain", "low memory");
        return;
    }
    switch (s_gate.request(key.c_str(), greeting::playing(), millis())) {
    case remotegate::Result::Play:
        greeting::playHowl();
        Serial.println("[remote] howl");
        s_server->send(202, "text/plain", "playing");
        break;
    case remotegate::Result::BadKey:  s_server->send(403, "text/plain", "wrong key"); break;
    case remotegate::Result::Busy:    s_server->send(409, "text/plain", "busy"); break;
    case remotegate::Result::TooSoon: s_server->send(429, "text/plain", "too soon"); break;
    }
}

// When the yellow deck last asked (millis() | 1, 0: never): /link, /music and /karaoke are its asks;
// /playlists/play isn't (the watch sends it too). decklink::linked turns it into the link icon.
static std::atomic<uint32_t> s_yellowAt{0};
static void noteYellow() { s_yellowAt.store(millis() | 1); }
uint32_t yellowHeardAt() { return s_yellowAt.load(); }

// The yellow deck's link check (util/common/decklink): GET /link every 5 s, signed; the answer says
// whether the GPS (the iPhone's, car/camsvc) has a fix: "gps=1" / "gps=0". light=N, its INSIDE
// light's swatch, is the colour the Ride gauges follow (karaoke::themeLight); an older yellow deck
// sends none.
static void handleLink() {
    if (!reqauth::pass(*s_server, s_gate, "/link", "wrong key")) return;
    noteYellow();
    if (s_server->hasArg("light")) karaoke::noteLight(karaokemode::parseLight(s_server->arg("light").c_str()));
    cameras::Status st;
    static camlist::Point pt;   // static: off this task's 4 KB stack (one request at a time)
    bool mute = false;
    camsvc::snapshot(&st, &pt, &mute);
    char body[8];
    decklink::body(st.stage != cameras::Stage::NoFix, body, sizeof body);
    s_server->sendHeader("Cache-Control", "no-store");
    s_server->send(200, "text/plain", body);
}

// Music mode (audio/musicsvc): the yellow deck sends on=1 every 10 s while it wants the song's
// palette over UDP, on=0 to stop at once. Signed by the yellow deck; the key also does (a test by hand).
static void handleMusic() {
    if (!reqauth::pass(*s_server, s_gate, "/music", "wrong key")) return;
    noteYellow();
    const String on = s_server->arg("on");
    if (on == "0") {
        musicsvc::stop();
        s_server->send(200, "application/json", "{\"on\":0}");
        return;
    }
    if (on != "1") { s_server->send(400, "text/plain", "on=1 or on=0"); return; }
    switch (musicsvc::keepAlive(s_server->client().remoteIP())) {
    case musicsvc::Start::On: {
        // The boot id the packets carry, proven for this request's nonce (util/wire/musicwire): the
        // yellow deck takes packets only from it. A request with the key (no nonce) gets no proof.
        char proof[musicwire::PROOF_HEX + 1];
        char body[80];
        const uint32_t boot = musicsvc::bootId();
        if (musicwire::bootProof(REMOTE_TOKEN, boot, s_server->arg("n").c_str(), proof))
            snprintf(body, sizeof body, "{\"on\":1,\"boot\":%lu,\"proof\":\"%s\"}", (unsigned long)boot, proof);
        else
            snprintf(body, sizeof body, "{\"on\":1}");
        s_server->send(200, "application/json", body);
        break;
    }
    case musicsvc::Start::LowMemory: s_server->send(503, "text/plain", "low memory"); break;
    case musicsvc::Start::Stopping:  s_server->send(409, "text/plain", "stopping, ask again"); break;
    case musicsvc::Start::NoTask:    s_server->send(503, "text/plain", "no memory for the task"); break;
    }
}

// The karaoke view (core/karaoke): the yellow deck sends on=1 every 10 s while its KARAOKE switch is
// on (with light=N, its INSIDE light's swatch, for the view's colour), on=0 to stop at once. Signed by the yellow deck; the key also does (a test by hand).
static void handleKaraoke() {
    if (!reqauth::pass(*s_server, s_gate, "/karaoke", "wrong key")) return;
    noteYellow();
    const String on = s_server->arg("on");
    if (on == "1") karaoke::keepAlive(karaokemode::parseLight(s_server->arg("light").c_str()));
    else if (on == "0") karaoke::stop();
    else { s_server->send(400, "text/plain", "on=1 or on=0"); return; }
    s_server->send(200, "application/json", on == "1" ? "{\"on\":1}" : "{\"on\":0}");
}

// The live gauges (car/gauges): GET /obd, the values as util/car/obdwire's line, for another deck
// (the yellow one, the 3rd); GET /gauges?on=1|0 sets the GAUGES switch and ?screen=suki|drive|trip|ride|cockpit|wheel its screen
// (409 while the car moves); without either it says them. Signed or the key, like /link.
static void handleObd() {
    if (!reqauth::pass(*s_server, s_gate, "/obd", "wrong key")) return;
    static char body[obdwire::MAX_JSON];   // static: off this task's 4 KB stack (only this task serves)
    if (!obdwire::encode(gauges::live(), body, sizeof body)) { s_server->send(500, "text/plain", "too big"); return; }
    s_server->sendHeader("Cache-Control", "no-store");
    s_server->send(200, "application/json", body);
}

#ifdef OBD_LINK
// The OBD link's own log lines (obdlink::logDump, util/car/obdlog): GET /obdlog, plain text, so
// the car can be checked over WiFi in the garage with no USB cable. Read-only: it shows what the
// link already printed and asks the car nothing. Signed or the key, like /obd.
static void handleObdLog() {
    if (!reqauth::pass(*s_server, s_gate, "/obdlog", "wrong key")) return;
    // PSRAM only (no internal fallback: ~20 KB there would eat the TLS block), tried again while null.
    static char* buf = nullptr;
    if (!buf) buf = static_cast<char*>(heap_caps_malloc(obdlog::DUMP, MALLOC_CAP_SPIRAM));
    if (!buf) { s_server->send(503, "text/plain", "no memory"); return; }
    const size_t len = obdlink::logDump(buf, obdlog::DUMP);
    if (!len) { s_server->send(503, "text/plain", "no log kept"); return; }
    s_server->sendHeader("Cache-Control", "no-store");
    s_server->setContentLength(len);
    s_server->send(200, "text/plain; charset=utf-8", "");
    s_server->sendContent(buf, len);
}
#endif

static void priceJson(float p, char* out, size_t n) {   // "6.49", or null without a price
    if (std::isfinite(p)) snprintf(out, n, "%.2f", (double)p);
    else strlcpy(out, "null", n);
}

static void handleGauges() {
    if (!reqauth::pass(*s_server, s_gate, "/gauges", "wrong key")) return;
    const String on = s_server->arg("on"), screen = s_server->arg("screen");
    drivedash::Screen want = drivedash::Screen::Suki;
    if (on.length() && on != "1" && on != "0") { s_server->send(400, "text/plain", "on=1 or on=0"); return; }
    if (screen.length() && !drivedash::parse(screen.c_str(), &want)) {
        s_server->send(400, "text/plain", "screen=suki, drive, trip, ride, cockpit or wheel");
        return;
    }
    // the screen first: refused while moving, and then nothing changes (on= included)
    const bool refused = screen.length() && !gauges::setScreen(want);
    if (!refused && on.length()) gauges::set(on == "1");
    s_server->sendHeader("Cache-Control", "no-store");
    char body[64], price[12];   // the state either way, so the page shows what the deck has
    priceJson(gauges::price(), price, sizeof price);
    snprintf(body, sizeof body, "{\"on\":%d,\"screen\":\"%s\",\"price\":%s}", gauges::on() ? 1 : 0,
             drivedash::name(gauges::screen()), price);
    s_server->send(refused ? 409 : 200, "application/json", body);
}

// A full tank (car/gauges' fuel book), from the phone page's FULL TANK button: GET /fill, with
// p=6.49 (or 6,49) the price per litre; without p the last price stays. A p that isn't a price
// (util/car/tripbook::parsePrice: R$ 3 to 15) changes nothing: 400. Signed or the key.
static void handleFill() {
    if (!reqauth::pass(*s_server, s_gate, "/fill", "wrong key")) return;
    const String p = s_server->arg("p");
    float pricePerL = NAN;
    if (p.length() && !tripbook::parsePrice(p.c_str(), &pricePerL)) {
        s_server->send(400, "text/plain", "p: R$ 3.00 to 15.00 a litre, like 6.49");
        return;
    }
    gauges::fill(pricePerL);   // taken by the UI loop within 250 ms
    s_server->sendHeader("Cache-Control", "no-store");
    char body[40], price[12];
    priceJson(std::isnan(pricePerL) ? gauges::price() : pricePerL, price, sizeof price);
    snprintf(body, sizeof body, "{\"full\":1,\"price\":%s}", price);
    s_server->send(200, "application/json", body);
}

// The watch's playlist picker (util/black/playlists): signed, or the key. Spotify is asked on the
// network task (spotify/client), so these wait for it: a page of the owner's playlists, or one played.
static void handlePlaylists() {
    if (!reqauth::pass(*s_server, s_gate, "/playlists", "wrong key")) return;
    int offset = 0;
    if (s_server->hasArg("offset") && !playlists::parseOffset(s_server->arg("offset").c_str(), &offset)) {
        s_server->send(400, "text/plain", "bad offset");
        return;
    }
    static char out[playlists::REPLY_MAX];   // static: off this task's 4 KB stack
    const int code = spclient::watchPlaylists(offset, out, sizeof out);
    s_server->sendHeader("Cache-Control", "no-store");
    s_server->send(code, "text/plain; charset=utf-8", out);
}

static void handlePlaylistPlay() {
    if (!reqauth::pass(*s_server, s_gate, "/playlists/play", "wrong key")) return;
    const String id = s_server->arg("id");
    if (!playlists::validId(id.c_str())) { s_server->send(400, "text/plain", "bad id"); return; }
    char out[48];
    const int code = spclient::watchPlay(id.c_str(), s_server->arg("shuffle") == "1", out, sizeof out);
    s_server->send(code, "text/plain", out);
}

// &on=1 also counts as a keep-alive, so one URL in a loop is the owner's whole capture; without it, read-only.
// It leaves the stream's peer (set by /music?on=1) alone: it streams here only when nobody else asked.
static void handleMusicDebug() {
    if (!s_gate.keyOk(s_server->arg("k").c_str())) { s_server->send(403, "text/plain", "wrong key"); return; }
    if (s_server->arg("on") == "1") musicsvc::keepAlive(s_server->client().remoteIP(), false);
    static char out[320];   // static: off this task's 4 KB stack (one request at a time); ~215 B at most
    if (!musicsvc::debugJson(out, sizeof out)) { s_server->send(500, "text/plain", "debug too big"); return; }
    s_server->sendHeader("Cache-Control", "no-store");
    s_server->send(200, "application/json", out);
}

// Speed cameras (car/camsvc). GET /cam is what the yellow deck draws its band from (signed, like
// /state); mute and mark come from the yellow deck (voice, touch) and the watch, signed as well.
static void handleCam() {
    if (!reqauth::pass(*s_server, s_gate, "/cam", "wrong key")) return;
    cameras::Status st;
    static camlist::Point pt;   // static: off this task's 4 KB stack (one request at a time)
    bool mute = false;
    camsvc::snapshot(&st, &pt, &mute);
    char out[camwire::MAX_JSON];
    if (!camwire::write(st, st.index >= 0 ? &pt : nullptr, mute, out, sizeof out)) {
        s_server->send(500, "text/plain", "cam too big");
        return;
    }
    s_server->sendHeader("Cache-Control", "no-store");
    s_server->send(200, "application/json", out);
}

static void handleCamMute() {
    if (!reqauth::pass(*s_server, s_gate, "/cam/mute", "wrong key")) return;
    const String on = s_server->arg("on");
    if (on != "1" && on != "0") { s_server->send(400, "text/plain", "on=1 or on=0"); return; }
    camsvc::setMute(on == "1");
    s_server->send(204);
}

static void handleCamMark() {
    if (!reqauth::pass(*s_server, s_gate, "/cam/mark", "wrong key")) return;
    const camsvc::MarkResult r = camsvc::mark();
    camsound::onMark(r == camsvc::MarkResult::Ok);   // heard in the car: no screen to look at
    switch (r) {
    case camsvc::MarkResult::Ok: s_server->send(204); return;
    case camsvc::MarkResult::NoFix: s_server->send(409, "text/plain", "no fix"); return;
    case camsvc::MarkResult::Storage: break;
    }
    s_server->send(507, "text/plain", "not stored");   // NVS: the marks so far are kept
}

// The PC tool (tools/cameras.py push, which sends an open-radars-manaus release's radars.csv) with the bearer key, like /trip/reset. The body must be sent
// as text/plain: WebServer turns a form-encoded body (curl's default) into params instead.
static void handleCamList() {
    if (!s_gate.keyOk(s_server->arg("k").c_str())) { s_server->send(403, "text/plain", "wrong key"); return; }
    if (!s_server->hasArg("plain")) { s_server->send(400, "text/plain", "send the CSV as text/plain"); return; }
    const String& csv = s_server->arg("plain");
    if (csv.length() > camlist::MAX_CSV) { s_server->send(413, "text/plain", "list too big"); return; }
    int bad = 0;
    if (camsvc::setList(csv.c_str(), csv.length(), &bad)) { s_server->send(204); return; }
    if (bad > 0) {
        char msg[24];
        snprintf(msg, sizeof msg, "line %d", bad);
        s_server->send(400, "text/plain", msg);
        return;
    }
    s_server->send(507, "text/plain", "not stored");   // the old list stays, in RAM and NVS
}

static void handleCamMarks() {
    if (!s_gate.keyOk(s_server->arg("k").c_str())) { s_server->send(403, "text/plain", "wrong key"); return; }
    // A row is 45 B at most. In PSRAM, kept after the first call: only the CPU touches it.
    constexpr size_t N = camsvc::MAX_MARKS * 48;
    static char* out = (char*)mem::bigAlloc(N);
    if (!out) { s_server->send(500, "text/plain", "no memory"); return; }
    camsvc::marksCsv(out, N);
    s_server->sendHeader("Cache-Control", "no-store");
    s_server->send(200, "text/csv", out);
}

// Own task at idle priority on the UI core: WebServer reads a request with blocking reads (a
// slow or half-sent request holds it for seconds), so it must never run on the UI loop. At
// priority 0 it only gets the CPU the display leaves free.
static void task(void*) {
    while ((s_hold && s_hold()) || !net::isOnline()) vTaskDelay(pdMS_TO_TICKS(200));
    s_server->begin();
    // mDNS follows the WiFi events itself, so the name keeps working after a reconnect or a
    // new hotspot address.
    const bool named = MDNS.begin(COCKPIT_MDNS_NAME);
    if (named) MDNS.addService("http", "tcp", 80);
    Serial.printf("[remote] on: http://%s.local/?k=<REMOTE_TOKEN> (or http://%s/)\n",
                  named ? COCKPIT_MDNS_NAME : "(mDNS failed)", net::deviceIp().c_str());
    for (;;) {
        s_server->handleClient();
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

void begin(bool (*hold)()) {
    if (!s_gate.enabled()) { Serial.println("[remote] off (REMOTE_TOKEN empty)"); return; }
    reqauth::begin();
    s_hold = hold;
    s_server = new WebServer(80);
    s_server->on("/", HTTP_GET, [] {
        Serial.printf("[remote] page for %s\n", s_server->client().remoteIP().toString().c_str());
        s_server->send_P(200, "text/html", PAGE);
    });
    s_server->on("/play", HTTP_POST, handlePlay);
    s_server->on("/state", HTTP_GET, handleState);
    s_server->on("/music", HTTP_GET, handleMusic);
    s_server->on("/music/debug", HTTP_GET, handleMusicDebug);
    s_server->on("/karaoke", HTTP_GET, handleKaraoke);
    s_server->on("/link", HTTP_GET, handleLink);
    s_server->on("/obd", HTTP_GET, handleObd);
#ifdef OBD_LINK
    s_server->on("/obdlog", HTTP_GET, handleObdLog);
#endif
    s_server->on("/gauges", HTTP_GET, handleGauges);
    s_server->on("/fill", HTTP_GET, handleFill);
    s_server->on("/playlists", HTTP_GET, handlePlaylists);
    s_server->on("/playlists/play", HTTP_GET, handlePlaylistPlay);
    s_server->on("/trip/reset", HTTP_POST, [] {
        if (!s_gate.keyOk(s_server->arg("k").c_str())) { s_server->send(403, "text/plain", "wrong key"); return; }
        s_trip.reset(millis());
        Serial.println("[remote] trip reset");
        s_server->send(204);
    });
    s_server->on("/cam", HTTP_GET, handleCam);
    s_server->on("/cam/mute", HTTP_GET, handleCamMute);
    s_server->on("/cam/mark", HTTP_GET, handleCamMark);
    s_server->on("/cam/list", HTTP_POST, handleCamList);
    s_server->on("/cam/marks", HTTP_GET, handleCamMarks);
    s_server->on("/cam/marks/clear", HTTP_POST, [] {
        if (!s_gate.keyOk(s_server->arg("k").c_str())) { s_server->send(403, "text/plain", "wrong key"); return; }
        camsvc::clearMarks();
        s_server->send(204);
    });
    s_server->on("/icon.png", HTTP_GET, [] {   // Home Screen icon: public, like any favicon
        s_server->sendHeader("Cache-Control", "max-age=86400");
        s_server->send_P(200, "image/png", (const char*)ICON_PNG, sizeof ICON_PNG);
    });
    s_server->onNotFound([] { s_server->send(404, "text/plain", "not found"); });
    xTaskCreatePinnedToCore(task, "remote", 4096, nullptr, 0, nullptr, 1);
}
}
