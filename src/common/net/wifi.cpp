#include "wifi.h"
#include <WiFi.h>
#include "remote_config.h"
#include "ipaddr.h"
#include "http_config.h"
#include "../core/watchdog.h"
#include "../../util/common/hotspotip.h"
#include "../../util/common/netdiag.h"
#include "../../util/common/netup.h"
#include "../../util/common/roam.h"
#include "ping/ping_sock.h"

namespace net {
static uint32_t s_lastCheck = 0;
static int s_index = -1;          // network in use (config.h order; 0 = preferred), -1 = none
static int s_lastIndex = -1;      // the one before a drop (two tries when it was the preferred)
constexpr uint32_t CONNECT_TRY_MS = 8000;   // per network in connectAny()
constexpr uint32_t CHECK_MS = 5000;         // loop(): reconnect check period
// Failed reconnects wait longer before the next (util/netup Rejoin) on the yellow deck and the OBD
// deck, where the joins take the radio from BLE (the lights, the OBD adapter). The black deck shares
// its radio with the OBD link too (BLE) but still rejoins the hotspot as soon as it can, every
// try (its Health handles a WiFi that never comes back): check the OBD reply rate with the hotspot
// off before changing that.
#if defined(YELLOW_DECK) || defined(OBD_DECK)
constexpr bool BACK_OFF = true;
#else
constexpr bool BACK_OFF = false;
#endif
static netup::Rejoin s_rejoin;
// Fixed address on the iPhone hotspot (util/hotspotip): 172.20.10.10 for the Pokedeck (the main
// deck), .11 for the yellow deck, .12 for the OBD deck and .13 for the black deck, so a Home Screen
// bookmark keeps working and no deck takes another's address.
#ifdef YELLOW_DECK
constexpr uint8_t HOTSPOT_OCTET = YELLOW_HOTSPOT_OCTET;
#elif defined(OBD_DECK)
constexpr uint8_t HOTSPOT_OCTET = OBD_HOTSPOT_OCTET;
#elif defined(POKEDECK)
constexpr uint8_t HOTSPOT_OCTET = POKEDECK_HOTSPOT_OCTET;
#else
constexpr uint8_t HOTSPOT_OCTET = COCKPIT_HOTSPOT_OCTET;   // the black deck
#endif

static void onPingReply(esp_ping_handle_t, void* arg) { *(volatile bool*)arg = true; }

// True when something already answers at `a` (two pings, ~1 s): then we don't take it.
static bool answers(const IPAddress& a) {
    volatile bool replied = false;
    esp_ping_config_t cfg = ESP_PING_DEFAULT_CONFIG();
    IP_ADDR4(&cfg.target_addr, a[0], a[1], a[2], a[3]);
    cfg.count = 2;
    cfg.interval_ms = 300;
    cfg.timeout_ms = 400;
    esp_ping_callbacks_t cbs = {};
    cbs.on_ping_success = onPingReply;
    cbs.cb_args = (void*)&replied;
    esp_ping_handle_t h = nullptr;
    if (esp_ping_new_session(&cfg, &cbs, &h) != ESP_OK) return true;   // can't tell: stay put
    esp_ping_start(h);
    for (int i = 0; i < 12 && !replied; ++i) delay(100);
    esp_ping_stop(h);
    esp_ping_delete_session(h);
    return replied;
}

static void pinHotspotAddress() {
    const uint32_t want = hotspotip::wanted(hostOrder(WiFi.localIP()), hostOrder(WiFi.gatewayIP()),
                                            hostOrder(WiFi.subnetMask()), HOTSPOT_OCTET);
    if (!want) return;
    const IPAddress target(want >> 24, (want >> 16) & 255, (want >> 8) & 255, want & 255);
    if (answers(target)) {
        Serial.printf("[wifi] %s is taken, keeping %s\n", target.toString().c_str(),
                      WiFi.localIP().toString().c_str());
        return;
    }
    if (WiFi.config(target, WiFi.gatewayIP(), WiFi.subnetMask(), WiFi.gatewayIP()))
        Serial.printf("[wifi] fixed hotspot address %s\n", target.toString().c_str());
}

// Joins network i (tries attempts of CONNECT_TRY_MS each); true when online.
static bool join(int i, int tries) {
    for (int t = 0; t < tries; ++t) {
        watchdog::feed();   // each try is bounded (CONNECT_TRY_MS + the pings): common/core/watchdog
        Serial.printf("[wifi] trying %s\n", WIFI_NETWORKS[i].ssid);
        WiFi.config(INADDR_NONE, INADDR_NONE, INADDR_NONE);   // DHCP: undo a fixed hotspot address
        WiFi.begin(WIFI_NETWORKS[i].ssid, WIFI_NETWORKS[i].pass);
        const uint32_t start = millis();
        while (millis() - start < CONNECT_TRY_MS) {
            if (isOnline()) {                       // connected AND an address
                Serial.printf("[wifi] connected to %s ip=%s\n",
                              WIFI_NETWORKS[i].ssid, WiFi.localIP().toString().c_str());
                pinHotspotAddress();
                s_index = s_lastIndex = i;
                return true;
            }
            delay(200);
        }
        Serial.printf("[wifi] %s failed\n", WIFI_NETWORKS[i].ssid);
        WiFi.disconnect();   // keep the driver up: disconnect(true) deinit/re-inits it each try
    }
    return false;
}

bool connectAny() {
    WiFi.mode(WIFI_STA);
    s_index = -1;
    bool ok = false;
    for (int i = 0; i < WIFI_NETWORK_COUNT && !ok; ++i)
        ok = join(i, roam::tries(i, s_lastIndex));   // the hotspot first
    s_rejoin.onResult(ok, millis());
    return ok;
}

// Whether network i is in range (a ~1.6 s scan). A move only goes where this says: in the car
// the home WiFi isn't, and a blind switch dropped the hotspot for 10-20 s each time the black deck
// was late.
static bool inRange(int i) {
    const int n = WiFi.scanNetworks(false, false, false, 120);
    bool seen = false;
    for (int k = 0; k < n && !seen; ++k) seen = WiFi.SSID(k) == WIFI_NETWORKS[i].ssid;
    WiFi.scanDelete();
    return seen;
}

// On a fallback (home WiFi): move to the hotspot once a scan finds it (util/roam).
static void lookForHotspot() {
    static uint32_t lookedAt = 0;
    if (!isOnline() || !roam::lookForPreferred(s_index, millis() - lookedAt)) return;
    lookedAt = millis();
    if (!inRange(0)) return;
    Serial.printf("[wifi] %s is in range, moving to it\n", WIFI_NETWORKS[0].ssid);
    WiFi.disconnect();
    if (join(0, 1)) s_rejoin.onResult(true, millis());
    else connectAny();                       // it went again: back to whatever is there
}

bool switchNetwork() {
    if (WIFI_NETWORK_COUNT < 2) return false;
    const int next = (s_index < 0 ? 0 : s_index + 1) % WIFI_NETWORK_COUNT;
    if (!inRange(next)) {
        Serial.printf("[wifi] %s not in range, staying\n", WIFI_NETWORKS[next].ssid);
        return false;
    }
    Serial.printf("[wifi] switching to %s\n", WIFI_NETWORKS[next].ssid);
    WiFi.disconnect();
    if (join(next, 1)) return true;
    return connectAny();                     // that one isn't there: anything that is
}

// Connected AND holding an address: after an auto-reconnect the driver can report connected at
// 0.0.0.0 with no DNS (40 s of failed lookups on 2026-10-14); then loop() reconnects cleanly.
bool isOnline() { return netcfg::linkUp(); }   // connected AND holding an address (util/netup)
String deviceIp() { return WiFi.localIP().toString(); }

void diagnose(int code, uint32_t sinceOkMs) {
    static uint32_t last = 0;
    if (last && millis() - last < 15000) return;     // at most every 15 s (it pings and resolves)
    last = millis() | 1;
    const bool up = isOnline();
    bool gw = false, dns = false;
    IPAddress addr;
    if (up) {
        gw = answers(WiFi.gatewayIP());               // ~0.3-1.2 s
        dns = WiFi.hostByName("api.spotify.com", addr) == 1 && (uint32_t)addr != 0;
    }
    Serial.printf("[diag] poll failed (code %d, last good %lus ago) | wifi %s %d dBm ip %s | "
                  "gateway %s | dns %s -> %s\n",
                  code, (unsigned long)(sinceOkMs / 1000), up ? WiFi.SSID().c_str() : "-",
                  up ? (int)WiFi.RSSI() : 0, up ? WiFi.localIP().toString().c_str() : "-",
                  !up ? "-" : gw ? "answers" : "silent",
                  !up ? "-" : dns ? addr.toString().c_str() : "FAILED",
                  netdiag::verdict(up, gw, dns, code));
}
String ssid() { return isOnline() ? WiFi.SSID() : String(); }

void savedNetworks(char* out, size_t n) {
    if (n == 0) return;
    out[0] = '\0';
    for (int i = 0; i < WIFI_NETWORK_COUNT; ++i) {
        if (i) strlcat(out, ", ", n);
        strlcat(out, WIFI_NETWORKS[i].ssid, n);
    }
}

void loop() {
    if (millis() - s_lastCheck < CHECK_MS) return;
    s_lastCheck = millis();
    static netup::Watch watch;
    if (!watch.reconnect(WiFi.status() == WL_CONNECTED, (uint32_t)WiFi.localIP())) {
        if (isOnline()) s_rejoin.onResult(true, millis());   // back by itself (the driver's own reconnect)
        lookForHotspot();
        return;
    }
    if (BACK_OFF && !s_rejoin.due(millis())) return;
    Serial.println("[wifi] dropped, reconnecting...");
    if (!connectAny() && BACK_OFF)
        Serial.printf("[wifi] no network, next try in %lus\n", (unsigned long)(s_rejoin.waitMs() / 1000));
}
}
