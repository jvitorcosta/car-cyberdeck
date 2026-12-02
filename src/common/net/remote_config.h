#pragma once
#include "../../config.h"
// Phone-remote and two-deck settings, with the defaults an older config.h leaves out. Shared by
// the black deck (net/remote, net/wifi) and the yellow deck (ledpanel).

#ifndef REMOTE_TOKEN
#define REMOTE_TOKEN ""   // older config.h: remote off
#endif

// The password for firmware updates over WiFi (net/ota), apart from REMOTE_TOKEN: that one travels
// in plain-HTTP URLs, this one never leaves the PC but for espota's challenge (tools/ota_auth.py).
#ifndef OTA_PASSWORD
#define OTA_PASSWORD ""   // older config.h: updates over WiFi off
#endif

// The main (music) deck's name on the local network (http://cardeck.local/, mDNS / Bonjour); the
// yellow deck looks it up off the hotspot. REMOTE_NAME renames it.
#define DECK_MDNS_NAME "cardeck"
#ifndef REMOTE_NAME
#define REMOTE_NAME DECK_MDNS_NAME
#endif

// Fixed last octet on the iPhone hotspot (util/hotspotip): 172.20.10.10 for the main deck, .11 for
// the yellow deck (-D YELLOW_DECK), so Home Screen bookmarks keep working. The yellow deck finds
// the main deck at BLACK_DECK_ADDR (its name from when the black deck was the main one).
#define DECK_HOTSPOT_OCTET 10
#define YELLOW_HOTSPOT_OCTET 11
// The OBD deck (-D OBD_DECK, src/obd): 172.20.10.12 on the hotspot, cardeck-obd.local by mDNS.
#define OBD_HOTSPOT_OCTET 12
#define OBD_MDNS_NAME "cardeck-obd"
// The black deck (the Cockpit): 172.20.10.13 on the hotspot, cardeck-cockpit.local by mDNS. The
// yellow deck sends it the light's colour (GET /link).
#define COCKPIT_HOTSPOT_OCTET 13
#define COCKPIT_MDNS_NAME "cardeck-cockpit"
#define COCKPIT_ADDR "172.20.10.13"
// The Pokédeck (-D POKEDECK, src/pokedeck) is the main deck: 172.20.10.10 and cardeck.local, where
// the yellow deck and the watch reach it.
#define POKEDECK_HOTSPOT_OCTET DECK_HOTSPOT_OCTET
#define POKEDECK_MDNS_NAME REMOTE_NAME
// Its updates listen on their own port, so neither deck's firmware can land on the other.
#ifdef POKEDECK
#define OTA_PORT 3233
#else
#define OTA_PORT 3232
#endif
#ifndef BLACK_DECK_ADDR
#ifdef COMPANION_DECK
#define BLACK_DECK_ADDR COMPANION_DECK   // its name in a config.h from before 2026-10-28
#else
#define BLACK_DECK_ADDR "172.20.10.10"   // the main deck's fixed address on the iPhone hotspot
#endif
#endif
