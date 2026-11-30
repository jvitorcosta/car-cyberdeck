"""Host tests for tools/gen_montage.py (no ffmpeg needed). Run: python tools/test_gen_montage.py"""
import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gen_montage as gm  # noqa: E402


class Length(unittest.TestCase):
    def test_photos_take_about_five_seconds(self):
        s = gm.photo_frames() / gm.FPS
        self.assertGreaterEqual(s, 4.5)
        self.assertLessEqual(s, 5.5)

    def test_end_card_about_two_and_a_half_seconds(self):
        s = (gm.END_IN + gm.END_HOLD + gm.END_OUT) / gm.FPS
        self.assertGreaterEqual(s, 2.0)
        self.assertLessEqual(s, 3.0)


class Clips(unittest.TestCase):
    def setUp(self):
        import tempfile
        self.dir = tempfile.mkdtemp()
        open(os.path.join(self.dir, "02-front-close.jpg"), "wb").close()

    def test_a_still_without_a_clip(self):
        inp, n, rate, moving = gm.source(self.dir, "02-front-close.jpg", 11, 0.005)
        self.assertEqual((inp[-1], n, rate, moving), (os.path.join(self.dir, "02-front-close.jpg"), 11, 0.005, False))

    # The clip replaces the still from its start, for its frames, with the same total push-in.
    def test_a_clip_replaces_its_still(self):
        os.makedirs(os.path.join(self.dir, "clips"))
        open(os.path.join(self.dir, "clips", "02-front-close.mp4"), "wb").close()
        inp, n, rate, moving = gm.source(self.dir, "02-front-close.jpg", 11, 0.005)
        start, frames = gm.CLIPS["02-front-close"][:2]
        self.assertTrue(moving)
        self.assertEqual(inp[:2], ["-ss", "%.2f" % start])
        self.assertEqual(n, frames)
        self.assertAlmostEqual(rate * n, 0.005 * 11)

    def test_a_clip_shot_runs_one_input_frame_per_output_frame(self):
        f = gm.shot_filter(282, 655, 556, 0.87, 20, 0.003, -1, False, clip=True)
        self.assertTrue(f.startswith("fps=%d," % gm.FPS))
        self.assertIn(":d=1:", f)

    def test_moving_shots_stay_short(self):
        s = (sum(c[1] for c in gm.CLIPS.values()) - gm.XFADE * (len(gm.CLIPS) - 1)) / gm.FPS
        self.assertLessEqual(s, 8.5)


class Wink(unittest.TestCase):
    # The clip's open-eye frames, its last one held, the wink frame (-1), then held open again.
    def test_wink_sequence(self):
        self.assertEqual(gm.wink_sequence(10, 3, 2, 2), [0, 1, 2, 2, 2, -1, -1, 2, 2, 2])

    def test_wink_shot_keeps_the_clip_length(self):
        for stem, (opened, hold, wink) in gm.WINK.items():
            n = gm.CLIPS[stem][1]
            seq = gm.wink_sequence(n, opened, hold, wink)
            self.assertEqual(len(seq), n)
            self.assertEqual(seq.count(-1), wink)

    def test_a_wink_frame_makes_the_clip_a_sequence(self):
        import tempfile
        d = tempfile.mkdtemp()
        os.makedirs(os.path.join(d, "clips"))
        for f in ("06-headlight-detail.mp4", "06-headlight-detail-wink.png"):
            open(os.path.join(d, "clips", f), "wb").close()
        self.assertEqual(gm.wink_frame(d, "06-headlight-detail"),
                         os.path.join(d, "clips", "06-headlight-detail-wink.png"))
        self.assertIsNone(gm.wink_frame(d, "02-front-close"))


class Cartoon(unittest.TestCase):
    # Same length as the clip montage it replaces: about 8 s before the end card.
    def test_cartoon_part_runs_eight_seconds(self):
        self.assertEqual(gm.cartoon_frames(), 81)

    def test_plan_has_every_shot_frame(self):
        plan = gm.cartoon_plan()
        self.assertEqual([len(p) for p in plan], [s[1] for s in gm.CARTOON_SHOTS])

    # One wink, only on the close-up, for its frames; the sparkle spans it, a frame either side.
    def test_one_wink_on_the_close_up(self):
        stem, first, n = gm.CARTOON_WINK
        for (s, *_), shot in zip(gm.CARTOON_SHOTS, gm.cartoon_plan()):
            winks = [k for k, f in enumerate(shot) if f[2]]
            sparks = [k for k, f in enumerate(shot) if f[3]]
            if s == stem:
                self.assertEqual(winks, list(range(first, first + n)))
                self.assertEqual(sparks, list(range(first - 1, first + n + 1)))
            else:
                self.assertEqual((winks, sparks), ([], []))

    def test_push_in_eases_from_start_to_end(self):
        for (_, _, _, z0, z1, _), shot in zip(gm.CARTOON_SHOTS, gm.cartoon_plan()):
            self.assertAlmostEqual(shot[0][0], z0)
            self.assertAlmostEqual(shot[-1][0], z1)

    # The crop is always a 4:3 window inside the still, whatever the drift or centre asks.
    def test_crop_stays_inside_the_still(self):
        for w, h in ((483, 866), (572, 1024)):
            for cy in (0.0, 0.5, 1.0):
                for zoom in (1.0, 1.1):
                    for drift in (-0.5, 0.0, 0.5):
                        x0, y0, x1, y1 = gm.cartoon_box(w, h, cy, zoom, drift)
                        self.assertGreaterEqual(x0, 0)
                        self.assertGreaterEqual(y0, 0)
                        self.assertLessEqual(x1, w + 1e-9)
                        self.assertLessEqual(y1, h + 1e-9)
                        self.assertAlmostEqual((x1 - x0) / (y1 - y0), 320 / 240)

    def test_a_missing_still_stops_the_build(self):
        import tempfile
        with self.assertRaises(SystemExit):
            gm.cartoon_still(tempfile.mkdtemp(), "02-front-close")


class Wide(unittest.TestCase):
    # The Pokedeck's 480x272: every window cut from a still keeps that shape and stays inside it.
    def test_cartoon_box_keeps_the_panels_shape(self):
        for w, h in ((483, 866), (572, 1024), (1600, 900)):
            x0, y0, x1, y1 = gm.cartoon_box(w, h, 0.5, 1.0, 0.0, size=gm.WIDE_SIZE)
            self.assertAlmostEqual((x1 - x0) / (y1 - y0), 480 / 272)
            self.assertTrue(0 <= x0 < x1 <= w + 1e-9 and 0 <= y0 < y1 <= h + 1e-9)

    def test_wide_output_beside_the_black_decks(self):
        self.assertEqual(os.path.basename(gm.out_path(True)), "montage_wide.bin")
        self.assertEqual(os.path.basename(gm.out_path(False)), "montage.bin")

    def test_photo_shot_filter_makes_the_asked_size(self):
        self.assertIn(":s=480x272:", gm.shot_filter(282, 655, 556, 0.87, 11, 0.005, -1, False, size=gm.WIDE_SIZE))
        self.assertIn(":s=320x240:", gm.shot_filter(282, 655, 556, 0.87, 11, 0.005, -1, False))

    # The logo card scales with the frame's height, so it fits the shorter-for-its-width panel.
    def test_end_card_fits_the_wide_frame(self):
        f = gm.end_filter(100, 40, 0, 0, size=gm.WIDE_SIZE)
        self.assertIn("drawbox=x=0:y=0:w=480:h=272", f)
        self.assertIn("scale=%d:-1" % round(gm.END_LOGO_W * 272 / 240), f)


class EndCard(unittest.TestCase):
    def test_caption_in_red_under_a_raised_logo(self):
        f = gm.end_filter(100, 40, 0, 0, text="POWERED BY HONDA")
        self.assertIn("drawtext", f)
        self.assertIn("POWERED BY HONDA", f)
        self.assertEqual(f.count(gm.END_RED), 2)   # the frame and the text
        self.assertIn("(H-h)/2-16", f)

    # The owner's logo art already reads "POWERED by HONDA": by default no caption repeats it.
    def test_no_caption_by_default(self):
        f = gm.end_filter(100, 40, 0, 0)
        self.assertNotIn("drawtext", f)
        self.assertIn("(H-h)/2-6", f)


class DarkCard(unittest.TestCase):
    # The art becomes a mask (so opaque dark-on-white art works too), drawn in red on black; both
    # fades are to and from black.
    def test_end_card_is_red_on_black(self):
        f = gm.end_filter(100, 40, 0, 0)
        self.assertIn("negate", f)
        self.assertIn("colorchannelmixer", f)
        self.assertTrue(gm.ground((320, 240)).startswith("color=black:s=320x240:"))
        self.assertNotIn(":color=white", f)
        self.assertIn("color=%s" % gm.END_RED, f)   # the frame

    def test_the_montage_fades_into_black(self):
        self.assertEqual(gm.END_BG, "black")

    def test_logo_only_output(self):
        self.assertEqual(os.path.basename(gm.logo_path()), "logo_wide.bin")

    def test_logo_only_needs_the_art(self):
        import tempfile
        with self.assertRaises(SystemExit):
            gm.build_logo(tempfile.mkdtemp())


if __name__ == "__main__":
    unittest.main()
