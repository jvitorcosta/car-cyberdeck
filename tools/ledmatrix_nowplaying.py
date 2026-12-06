#!/usr/bin/env python3
"""Show the Spotify track now playing on the flexible LED matrix (64x20, iPIXEL over BLE), from the PC.

Layout: 20x20 album cover on the left, a scrolling title and artist line on the right and a 3 px progress bar on the bottom rows (no time).
The artist and the bar use the song's music-mode colour (ledmatrix_songcolour.py, a port of the deck's rules), the title
the same colour lightened.
Spotify credentials come from src/config.h (SPOTIFY_CLIENT_ID / _SECRET / _REFRESH_TOKEN), the same ones the decks use;
nothing is printed or stored. Point --config at it when running from a worktree.

  ledmatrix_nowplaying.py [--config PATH] [--preview out.png] [--seconds N] [--addr ADDR]
Without --seconds it runs until Ctrl+C. --preview only renders, no Bluetooth.
"""
import argparse
import asyncio
import base64
import io
import re
import time
from pathlib import Path

import requests
from PIL import Image, ImageDraw

import ledmatrix_ipixel as L
import ledmatrix_songcolour as C

W, H, ART = L.W, L.H, 20
TEXT_X = ART + 2
TEXT_W = W - TEXT_X
TITLE_PX, TITLE_H, TITLE_DY = 11, 16, 1  # title font size, strip height, vertical nudge


def load_creds(path: Path) -> dict:
    t = path.read_text(errors="replace")
    out = {}
    for k in ("SPOTIFY_CLIENT_ID", "SPOTIFY_CLIENT_SECRET", "SPOTIFY_REFRESH_TOKEN"):
        m = re.search(r'#define\s+%s\s+"([^"]+)"' % k, t)
        if not m:
            raise SystemExit(f"{k} not found in {path}")
        out[k] = m.group(1)
    return out


class Spotify:
    def __init__(self, creds):
        self.c, self.tok, self.exp = creds, None, 0

    def token(self):
        if time.time() > self.exp - 30:
            basic = base64.b64encode(f"{self.c['SPOTIFY_CLIENT_ID']}:{self.c['SPOTIFY_CLIENT_SECRET']}".encode()).decode()
            r = requests.post("https://accounts.spotify.com/api/token", timeout=10,
                              headers={"Authorization": "Basic " + basic},
                              data={"grant_type": "refresh_token", "refresh_token": self.c["SPOTIFY_REFRESH_TOKEN"]})
            r.raise_for_status()
            j = r.json()
            self.tok, self.exp = j["access_token"], time.time() + j.get("expires_in", 3600)
        return self.tok

    def now(self):
        r = requests.get("https://api.spotify.com/v1/me/player/currently-playing", timeout=10,
                         headers={"Authorization": "Bearer " + self.token()})
        if r.status_code == 204 or not r.content:
            return None
        r.raise_for_status()
        j = r.json()
        it = j.get("item")
        if not it:
            return None
        imgs = it.get("album", {}).get("images", [])
        small = min(imgs, key=lambda i: i.get("width") or 9999)["url"] if imgs else None
        return {"title": it["name"], "artist": ", ".join(a["name"] for a in it["artists"]),
                "artists": [a["name"] for a in it["artists"]], "album": it.get("album", {}).get("name", ""),
                # Spotify's snapshot can be a few seconds old: add the age of its own timestamp (when it is sane)
                "progress": j.get("progress_ms", 0) + (min(max(int(time.time() * 1000) - j["timestamp"], 0), 5000)
                                                       if j.get("is_playing") and j.get("timestamp") else 0), "duration": it.get("duration_ms", 1),
                "playing": j.get("is_playing", False), "art_url": small, "id": it.get("id")}


# 3x5 pixel font (5 rows of 3 bits each, top row first). Lower case is drawn as upper case; accents are stripped.
_G = {
    "A": "010 101 111 101 101", "B": "110 101 110 101 110", "C": "011 100 100 100 011", "D": "110 101 101 101 110",
    "E": "111 100 110 100 111", "F": "111 100 110 100 100", "G": "011 100 101 101 011", "H": "101 101 111 101 101",
    "I": "111 010 010 010 111", "J": "001 001 001 101 010", "K": "101 101 110 101 101", "L": "100 100 100 100 111",
    "M": "101 111 111 101 101", "N": "110 101 101 101 101", "O": "010 101 101 101 010", "P": "110 101 110 100 100",
    "Q": "010 101 101 111 011", "R": "110 101 110 101 101", "S": "011 100 010 001 110", "T": "111 010 010 010 010",
    "U": "101 101 101 101 111", "V": "101 101 101 101 010", "W": "101 101 111 111 101", "X": "101 101 010 101 101",
    "Y": "101 101 010 010 010", "Z": "111 001 010 100 111",
    "0": "111 101 101 101 111", "1": "010 110 010 010 111", "2": "110 001 010 100 111", "3": "110 001 010 001 110",
    "4": "101 101 111 001 001", "5": "111 100 110 001 110", "6": "011 100 111 101 111", "7": "111 001 010 010 010",
    "8": "111 101 111 101 111", "9": "111 101 111 001 110",
    " ": "000 000 000 000 000", ".": "000 000 000 000 010", ",": "000 000 000 010 100", ":": "000 010 000 010 000",
    "-": "000 000 111 000 000", "'": "010 010 000 000 000", "(": "001 010 010 010 001", ")": "100 010 010 010 100",
    "!": "010 010 010 000 010", "?": "110 001 010 000 010", "&": "010 101 010 101 011", "/": "001 001 010 100 100",
    "+": "000 010 111 010 000", "_": "000 000 000 000 111", "*": "101 010 111 010 101", "#": "101 111 101 111 101",
}
GLYPH = {k: [[c == "1" for c in row] for row in v.split()] for k, v in _G.items()}


def _clean(s: str) -> str:
    import unicodedata
    s = unicodedata.normalize("NFKD", s).encode("ascii", "ignore").decode().upper()
    return "".join(c if c in GLYPH else "?" for c in s)


def _cols(ch: str):
    """Glyph columns with empty edge columns trimmed (a space is 1 empty column), so narrow letters take less room."""
    rows = GLYPH[ch]
    cols = [[rows[y][x] for y in range(5)] for x in range(3)]
    while len(cols) > 1 and not any(cols[0]):
        cols.pop(0)
    while len(cols) > 1 and not any(cols[-1]):
        cols.pop()
    return cols


def text_strip(s: str, color=(255, 255, 255)) -> Image.Image:
    """Text in the 3x5 font on a black strip, as wide as needed (proportional, 1 px between letters)."""
    s = _clean(s)
    glyphs = [_cols(c) for c in s]
    width = sum(len(g) + 1 for g in glyphs) + 1
    im = Image.new("RGB", (max(width, TEXT_W), 5), (0, 0, 0))
    x = 0
    for g in glyphs:
        for col in g:
            for y, on in enumerate(col):
                if on:
                    im.putpixel((x, y), color)
            x += 1
        x += 1
    return im


def title_font():
    """A hinted font with Portuguese accents that stays crisp at ~11 px (Tahoma on Windows); PIL's default lacks accents."""
    from PIL import ImageFont
    for name in ("tahoma.ttf", "segoeui.ttf", "arial.ttf", "DejaVuSans.ttf"):
        for base in ("C:/Windows/Fonts/", ""):
            try:
                return ImageFont.truetype(base + name, TITLE_PX)
            except OSError:
                pass
    return ImageFont.load_default(size=TITLE_PX)


def title_strip(title: str, artist: str = "", title_rgb=(255, 255, 255), artist_rgb=(120, 255, 120)) -> Image.Image:
    """Title and artist on one scrolling line in title_font(), no antialiasing.
    The colours come from the song's music-mode colour."""
    f = title_font()
    probe = ImageDraw.Draw(Image.new("L", (1, 1)))
    sep = "  -  " if artist else ""
    wt = probe.textlength(title, font=f)
    ws = probe.textlength(sep, font=f)
    wa = probe.textlength(artist, font=f)
    im = Image.new("RGB", (max(int(wt + ws + wa) + 2, TEXT_W), TITLE_H), (0, 0, 0))
    d = ImageDraw.Draw(im)
    d.fontmode = "1"
    d.text((0, TITLE_DY), title, font=f, fill=title_rgb)
    d.text((int(wt + ws), TITLE_DY), artist, font=f, fill=artist_rgb)
    return im


def window(strip: Image.Image, t: float) -> Image.Image:
    """A TEXT_W wide view, scrolling about 8 px/s with a pause at both ends; short text stays put."""
    over = strip.width - TEXT_W
    if over <= 0:
        return strip.crop((0, 0, TEXT_W, strip.height))
    cycle = over / 8.0 + 3.0
    p = t % cycle
    off = 0 if p < 1.5 else min(over, int((p - 1.5) * 8))
    return strip.crop((off, 0, off + TEXT_W, strip.height))


def render(n, art: Image.Image | None, strips, t: float, bar_rgb=(30, 215, 96)) -> bytes:
    """Cover on the left, a large scrolling title on the right, a 3 px progress bar on the bottom rows."""
    im = Image.new("RGB", (W, H), (0, 0, 0))
    if n is None:
        im.paste(text_strip("NOTHING PLAYING"), (1, 7))
    else:
        if art is not None:
            im.paste(art, (0, 0))
        im.paste(window(strips[0], t), (TEXT_X, 0))
        frac = min(1.0, n["progress"] / max(1, n["duration"]))
        d = ImageDraw.Draw(im)
        d.rectangle([TEXT_X, H - 3, W - 1, H - 1], fill=(40, 40, 40))
        col = bar_rgb if n["playing"] else tuple(c // 2 for c in bar_rgb)
        exact = frac * TEXT_W                      # in pixels; the leading pixel is partly lit, so the bar creeps smoothly
        full = int(exact)
        if full > 0:
            d.rectangle([TEXT_X, H - 3, TEXT_X + full - 1, H - 1], fill=col)
        if full < TEXT_W:
            part = exact - full
            d.rectangle([TEXT_X + full, H - 3, TEXT_X + full, H - 1],
                        fill=tuple(int(40 + (c - 40) * part) for c in col))
    out = io.BytesIO()
    im.save(out, format="PNG")
    return out.getvalue()


def fetch_art(url):
    """-> (the cover at 20x20 for the panel, the cover as downloaded for the colour rule), or (None, None)."""
    if not url:
        return None, None
    r = requests.get(url, timeout=10)
    r.raise_for_status()
    raw = Image.open(io.BytesIO(r.content)).convert("RGB")
    return raw.resize((ART, ART), Image.Resampling.LANCZOS), raw


def mix(rgb, amount):
    """rgb moved toward white by amount (0..1)."""
    return tuple(int(c + (255 - c) * amount) for c in rgb)


async def run(args):
    sp = Spotify(load_creds(Path(args.config)))
    cur = {"id": None}
    art = strips = n = None
    colour = (30, 215, 96)
    last_poll = polled_at = 0.0
    shown_progress = None
    start = time.time()
    client = None
    if not args.preview:
        from bleak import BleakClient

        async def connect():
            nonlocal client
            if client is not None:
                try:
                    await client.disconnect()
                except Exception:
                    pass
            client = BleakClient(args.addr, timeout=15)
            await client.connect()
            print(time.strftime("%H:%M:%S"), "connected")

        await connect()
    try:
        while True:
            now = time.time()
            if now - last_poll > 2:
                last_poll = now
                try:
                    n = sp.now()
                except Exception as e:  # network or rate limit: keep showing the last track
                    print(time.strftime("%H:%M:%S"), "spotify:", e)
                if n and n["id"] == cur["id"] and shown_progress is not None:
                    drift = n["progress"] - shown_progress
                    if abs(drift) > 1500:   # the bar was off by more than 1.5 s: log it so a lag is visible
                        print(time.strftime("%H:%M:%S"), f"bar drift {drift / 1000:+.1f}s (paused/seek/stale snapshot)")
                if n and n["id"] != cur["id"]:
                    cur["id"] = n["id"]
                    art, raw = fetch_art(n["art_url"])
                    sw, rule = C.choose(n["artists"], n["title"], n["album"], raw)
                    colour = C.rgb(sw)
                    print(f"{n['title'].encode('ascii', 'replace').decode()}: {C.NAMES[sw]} ({rule})")
                    strips = (title_strip(n["title"], n["artist"], mix(colour, 0.55), colour),)
                    start = now
                polled_at = now
            shown = dict(n) if n else None
            if shown and shown["playing"]:
                shown["progress"] = min(shown["duration"], shown["progress"] + int((now - polled_at) * 1000))
            shown_progress = shown["progress"] if shown else None
            png = render(shown, art, strips, now - start, colour)
            if args.preview:
                Path(args.preview).write_bytes(png)
                print("wrote", args.preview, len(png), "bytes")
                return
            try:
                if not client.is_connected:
                    raise ConnectionError("link dropped")
                for f in L.png_frames(png):
                    await client.write_gatt_char(L.WRITE, f, response=False)
            except Exception as e:  # the panel dropped the link or a write failed: reconnect and carry on
                print(time.strftime("%H:%M:%S"), "bluetooth:", e, "- reconnecting")
                try:
                    await connect()
                except Exception as e2:
                    print(time.strftime("%H:%M:%S"), "reconnect failed:", e2)
                    await asyncio.sleep(3)
            if args.seconds and now - start0 > args.seconds:
                return
            await asyncio.sleep(0.5)
    finally:
        if client:
            await client.disconnect()


if __name__ == "__main__":
    p = argparse.ArgumentParser()
    p.add_argument("--config", default=str(Path(__file__).resolve().parent.parent / "src" / "config.h"))
    p.add_argument("--addr", default="82:08:82:BD:8F:E1")
    p.add_argument("--preview")
    p.add_argument("--seconds", type=int, default=0)
    a = p.parse_args()
    start0 = time.time()
    asyncio.run(run(a))
