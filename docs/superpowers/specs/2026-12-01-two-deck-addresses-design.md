# Two deck addresses: the light's colour reaches both screens

2026-12-01. Approved by the owner.

## Intent

The Pokédeck doesn't change colour with the car's light. Both screen decks take the name
`cardeck` and, on the iPhone hotspot, `172.20.10.10`, and the yellow deck sends the light's colour to
that one address. Seen on the boards with all three powered: the yellow deck found `cardeck` at an
address that wasn't the Pokédeck's. Both screens should follow the light.

## Design

| Deck | Name | Hotspot address |
|---|---|---|
| Pokédeck (the main deck) | `cardeck.local` (unchanged) | `172.20.10.10` (unchanged) |
| Black deck | `cardeck-cockpit.local` | `172.20.10.13` |

- The yellow deck keeps asking the main deck for everything it asks today: the link check, music
  mode, karaoke, playlists.
- It also sends the black deck the link check (`GET /link?light=N`), which is what colours the Ride
  and Cockpit screens. The black deck gets nothing else from it.
- Both link checks go at once when the light changes, and otherwise every 5 s.
- A black deck that isn't there costs little: after three misses it is asked every 20 s.
- The GPS tag on the yellow deck shows the black deck's answer, where the GPS still is; the DECK tag
  shows the main deck's link.
- The yellow deck's messages call the music deck "MAIN DECK" instead of "BLACK DECK" (builder's
  call).
- The black deck's updates over WiFi, its phone page and `tools/cameras.py` move to its new name.

The Pokédeck's firmware doesn't change.

## Consequences the owner accepted

- The phone's bookmark of the black deck's page (`/gauges`, cameras) changes address.
- The yellow deck's KARAOKE and MUSIC MODE reach only the main deck; with it off, they do nothing.

## Approaches

- **A. The black deck gets its own name and address (picked):** what the code already planned for
  the Cockpit; uses the signed request there is.
- **B. The yellow deck broadcasts the colour:** no addresses, but a new protocol that the iPhone
  hotspot may drop, and all three decks change.

## Non-goals

- No change to colours, palettes or to what each screen does with the light.
- Speed-camera alerts stay where they are (their own step).

## Checks

- Host tests for the ask's pace and the yellow deck's GPS and link messages.
- On the boards: with all three on, a colour change on the yellow deck shows on the Pokédeck and on
  the black deck's Ride screen within about a second; with the black deck off, music mode still works.
