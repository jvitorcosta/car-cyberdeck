#pragma once
// The colour the screen follows: the car's INSIDE light, which the yellow deck sends with its link
// check (/link?light=N, net/remote). A light that is off keeps the last colour, and the last one is
// kept across boots (NVS); -1 until one was ever heard (the screen is then green).
namespace lightfollow {
void begin();            // in setup(), before the web server
void note(int light);    // from the web server's task: a ledlook swatch 0..8, or -1 (ignored)
int swatch();            // any task
}
