#!/usr/bin/env python3
"""The car deck's music-mode colour for a song, ported to Python for the LED matrix (src/util/black/songmood.cpp).

Same order as the deck, minus what the PC cannot see (the playlist's tags and mood, and the genre badge):
  1. the owner's picks, read live from src/util/black/songpicks.inc (song, else album, else artist);
  2. a colour word (PT or EN, a whole word) in the title;
  3. a colour word in the album;
  4. the album cover's dominant colour, mapped to the nearest of the 8 swatches (a cover with no usable colour: red).
Returns an RGB tuple, the swatch's on-screen colour. Run it on its own to test:
  ledmatrix_songcolour.py "Artist" "Title" "Album"
"""
import colorsys
import re
import sys
import unicodedata
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
# ledlook.h SWATCHES' screen colours, in its order: RED ORANGE PINK PURPLE BLUE GREEN WHITE YELLOW
NAMES = ["RED", "ORANGE", "PINK", "PURPLE", "BLUE", "GREEN", "WHITE", "YELLOW"]
SCREEN = [0xFF0000, 0xFF6A00, 0xFF0090, 0x8C00FF, 0x0040FF, 0x00FF30, 0xFFFFFF, 0xFFD400]
WHITE_SAT_PCT = 50
# ledlook.h COLOUR_WORDS
WORDS = {
    "red": 0, "vermelho": 0, "vermelha": 0, "orange": 1, "laranja": 1, "pink": 2, "rosa": 2, "magenta": 2,
    "purple": 3, "violet": 3, "violeta": 3, "purpura": 3, "roxo": 3, "roxa": 3, "lilac": 3, "lilas": 3,
    "blue": 4, "azul": 4, "green": 5, "verde": 5, "white": 6, "branco": 6, "branca": 6,
    "yellow": 7, "amarelo": 7, "amarela": 7, "gold": 7, "dourado": 7, "ouro": 7,
}


def fold(s: str) -> str:
    s = unicodedata.normalize("NFKD", s or "").encode("ascii", "ignore").decode().lower()
    return s


def strip_suffix(s: str) -> str:
    """'Song - Remastered' and 'Song (feat. X)' match 'Song'."""
    return re.split(r"\s+-\s+|\s*\(", s, maxsplit=1)[0].strip()


def words(s: str):
    return re.findall(r"[a-z0-9]+", fold(s))


def load_picks(path: Path = REPO / "src" / "util" / "black" / "songpicks.inc"):
    picks = []
    if not path.exists():
        return picks
    q = '"([^"]*)"'
    pat = r"\{\s*" + q + r"\s*,\s*(nullptr|" + q + r")\s*,\s*(nullptr|" + q + r")\s*,\s*([A-Z]+)\s*\}"
    for m in re.finditer(pat, path.read_text(encoding="utf-8", errors="replace")):
        # groups: 1 artist, 2 title or nullptr, 3 its text, 4 album or nullptr, 5 its text, 6 swatch
        if m.group(6) in NAMES:
            picks.append((m.group(1), m.group(3), m.group(5), NAMES.index(m.group(6))))
    return picks


def _eq(a, b):
    return fold(strip_suffix(a)) == fold(strip_suffix(b))


def pick_for(picks, artists, title, album):
    arts = [fold(a) for a in artists]
    mine = [p for p in picks if fold(p[0]) in arts]
    for p in mine:
        if p[1] and _eq(p[1], title):
            return p[3]
    for p in mine:
        if not p[1] and p[2] and _eq(p[2], album):
            return p[3]
    for p in mine:
        if not p[1] and not p[2]:
            return p[3]
    return None


def word_swatch(text: str):
    for w in words(strip_suffix(text)):
        if w in WORDS:
            return WORDS[w]
    return None


def hue_sat(r, g, b):
    h, s, v = colorsys.rgb_to_hsv(r / 255, g / 255, b / 255)
    return int(h * 360), int(s * 100), int(v * 100)


def hdist(a, b):
    d = abs(a - b) % 360
    return min(d, 360 - d)


def nearest_swatch(r, g, b) -> int:
    hue, sat, _ = hue_sat(r, g, b)
    white = sat < WHITE_SAT_PCT
    best, bestd = 0, None
    for i, s in enumerate(SCREEN[:8]):
        h, st, _ = hue_sat(s >> 16, (s >> 8) & 255, s & 255)
        if (st < WHITE_SAT_PCT) != white:
            continue
        d = st if white else hdist(hue, h)
        if bestd is None or d < bestd:
            best, bestd = i, d
    return best


def cover_colours(img):
    """Up to 3 dominant colours, as songpalette::fromCover: skip pixels with S < 25 % or V < 15 % (and washed-out
    highlights), 15 degree hue buckets that need 3 % of the pixels, picks >= 30 degrees apart, at full S and V."""
    img = img.convert("RGB")
    px = list(img.getdata())
    buckets = [0] * 24
    for r, g, b in px:
        h, s, v = hue_sat(r, g, b)
        if s < 25 or v < 15 or (v > 95 and s < 50):
            continue
        buckets[(h // 15) % 24] += 1
    need = max(1, len(px) * 3 // 100)
    order = sorted((i for i in range(24) if buckets[i] >= need), key=lambda i: -buckets[i])
    out = []
    for i in order:
        h = i * 15 + 7
        if all(hdist(h, o) >= 30 for o in [x[1] for x in out]):
            r, g, b = colorsys.hsv_to_rgb(h / 360, 1, 1)
            out.append(((int(r * 255), int(g * 255), int(b * 255)), h))
        if len(out) == 3:
            break
    return [c for c, _ in out]


def choose(artists, title, album, cover_img=None, picks=None):
    """-> (swatch index 0..7, rule name)"""
    p = pick_for(load_picks() if picks is None else picks, artists, title or "", album or "")
    if p is not None:
        return p, "pick"
    w = word_swatch(title or "")
    if w is not None:
        return w, "word"
    w = word_swatch(album or "")
    if w is not None:
        return w, "album word"
    if cover_img is not None:
        cols = cover_colours(cover_img)
        if cols:
            return nearest_swatch(*cols[0]), "cover"
    return 0, "any"


def rgb(swatch: int):
    s = SCREEN[swatch]
    return (s >> 16, (s >> 8) & 255, s & 255)


if __name__ == "__main__":
    a, t, al = (sys.argv + ["", "", ""])[1:4]
    sw, rule = choose([a], t, al)
    print(NAMES[sw], rule)
