#pragma once
// The yellow deck's links to the screen decks and the GPS state they carry, by the same rules on all:
// the yellow deck asks GET /link of the main deck (the music one) and of the black deck every
// CHECK_MS, and each deck counts a link as up while it has had a valid exchange within LINK_MS (three
// checks: one missed poll, the black deck's background scan drops about one a minute, doesn't flicker
// it). /link's body says whether that deck's GPS (the iPhone's, over GPS 2 IP) has a fix; today only
// the black deck has one, so without a link to it the GPS is Unknown. Tracker turns what the yellow
// deck's header shows into its terminal messages. PURE, host-tested.
#include <cstddef>
#include <cstdint>

namespace decklink {

constexpr uint32_t LINK_MS = 15000, CHECK_MS = 5000;
// The second deck, once it has missed AWAY_MISSES checks in a row, is asked this rarely: a deck that
// isn't there costs a name lookup and a timeout each time.
constexpr uint32_t SECOND_AWAY_MS = 20000;
constexpr int AWAY_MISSES = 3;
// How long until the next link check, after missesInRow misses (second: not the main deck's).
uint32_t nextCheckMs(int missesInRow, bool second);
// A stamp up to AHEAD_MS after now still counts as recent (see linked).
constexpr uint32_t AHEAD_MS = 1000;

enum class Gps : uint8_t { Unknown, Fix, NoFix };

// heardAt: millis() of the last valid exchange, 0 = never (callers store millis() | 1, so a real
// time is never 0). millis() wrap-safe. A heardAt up to AHEAD_MS after now is linked too: the | 1
// can put it 1 ms ahead, and on the black deck the web task can stamp it after loop() read now.
bool linked(uint32_t heardAt, uint32_t now);
// /link's body: "gps=1" with a fix, "gps=0" without one. Cut to n bytes.
void body(bool fix, char* out, size_t n);
// "gps=1" Fix, "gps=0" NoFix (a trailing newline or space is fine), anything else Unknown.
Gps parse(const char* body);
// What the yellow deck shows: Unknown without a link, else the last answer's.
Gps shown(bool isLinked, Gps last);

extern const char* const LINKED_MSG;  // ">DECK: LINKED"
extern const char* const NOLINK_MSG;  // ">DECK: NO LINK"
extern const char* const FIX_MSG;     // ">GPS: FIX"
extern const char* const NOFIX_MSG;   // ">GPS: NO FIX"
// A message that reports a problem (drawn in ALERT): NOLINK_MSG and NOFIX_MSG.
bool isAlert(const char* msg);

// The yellow deck's link and GPS messages: one update() per loop pass with what the header shows;
// it returns the message to show now, or nullptr. The first known state of each is silent (a deck
// that boots linked says nothing). A link drop is silent while ">MAIN DECK NOT ANSWERING" showed
// under LINK_MS ago (notAnsweringAt: its millis() | 1, 0 = never): that already said it. isLinked is
// the main deck's link; the GPS comes from the black deck, so its messages don't wait for isLinked
// (Unknown, which is what a lost black deck reads as, is no change). When the link and the GPS change in one pass,
// the link's message comes now and the GPS's on the next pass.
class Tracker {
public:
    const char* update(bool isLinked, Gps g, uint32_t now, uint32_t notAnsweringAt);

private:
    int8_t link_ = -1, gps_ = -1;  // -1: not known yet; else 0/1 (gps_: 1 = fix)
};

}  // namespace decklink
