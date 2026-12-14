"""Exercise near-player timing with synthetic Unreal events."""
from contextlib import redirect_stdout
from io import StringIO
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

import rally_timing as timing


def event(kind, ms, left=0, wing="forehand", hits=0, actor="human", **fields):
    return dict(event=kind, ms=ms, releaseInMs=left, wing=wing, point=1, hits=hits, actor=actor, **fields)


class RallyTiming(unittest.TestCase):
    def test_modes_use_flag_even_with_same_near_actor(self):
        for automatic, label in ((True, "automatic"), (False, "manual")):
            feed = event("feed", 0, 600, automated=automatic, mode="rally")
            self.assertEqual(timing.session_mode([feed]), label)
        with self.assertRaises(ValueError):
            timing.session_mode([event("feed", 0, 600, automated=True, mode="drill")])

    def test_per_shot_assistance_and_explicit_override(self):
        release = event("release", 500, -83, timingMs=83, greenMs=94, inGreen=True, barMs=83,
                        contactInMs=72, barLocked=True)
        self.assertTrue(timing.analyze([release])[1][0]["green"])
        self.assertFalse(timing.analyze([release], 78)[1][0]["green"])
        self.assertTrue(timing.locked(release, 83))

    def test_frozen_tail_cannot_drift_or_switch(self):
        events = [event("feed", 0, 1000), event("load", 450, 550), event("sample", 1195, -195),
                  event("sample", 1210, -205, "backhand"), event("sample", 1310, -205),
                  event("release", 1370, -205, timingMs=205), event("miss", 1580, -205, miss="Late release")]
        counts, (release,) = timing.analyze(events)
        self.assertEqual(counts, {"Late release": 1})
        self.assertTrue(release["expired"])
        self.assertEqual(release["offset"], 370)
        self.assertEqual(release["held"], 0)
        self.assertEqual(release["held_switches"], [])

    def test_bar_and_switch_at_load(self):
        events = [event("feed", 0, 1000), event("sample", 300, 500),
                  event("load", 600, 240, "backhand", gapCm=132.5), event("sample", 700, 140),
                  event("release", 820, 20, timingMs=-20, gapCm=73), event("miss", 995, miss="Move forward"),
                  event("end", 995)]
        counts, (release,) = timing.analyze(events)
        self.assertEqual(counts, {"Move forward": 1})
        self.assertEqual((release["before"], release["visible"], release["held"]), (200, 40, 0))
        self.assertEqual(release["pre_switches"], [240])
        self.assertEqual(release["held_switches"], [140])
        output = StringIO()
        with redirect_stdout(output):
            timing.summary(counts, [release], 78)
        self.assertIn("1 spacing (1 in green)", output.getvalue())
        self.assertIn("spacing miss 132.5/73.0 (1)", output.getvalue())

    def test_automatic_uses_release_error_and_post_hit_count(self):
        events = [event("decision", 200, 400), event("release", 526, 74, timingMs=-78),
                  event("shot", 755, -155, hits=1, rescued=True),
                  event("release", 1600, actor="cpu", timingMs=5, hits=1),
                  event("shot", 1750, actor="cpu", hits=2), event("sample", 1800, 500, hits=2)]
        counts, (release,) = timing.analyze(events)
        self.assertEqual(counts, {"rescued": 1, "unfinished": 1})
        self.assertEqual(release["offset"], -78)
        self.assertFalse(release["green"])
        self.assertEqual(release["held"], 0)

    def test_hit_schedule_for_both_players_and_release_lock(self):
        mark = dict(barMs=30, barLocked=True, inGreen=True)
        events = [event("release", 300, -30, timingMs=30, contactInMs=125, **mark),
                  event("sample", 350, -80, contactInMs=75, **mark),
                  event("shot", 425, -155, hits=1, contactInMs=0, **mark),
                  event("release", 1200, 20, "backhand", 1, "cpu", timingMs=-24),
                  event("shot", 1375, -155, "backhand", 2, "cpu"),
                  event("shot", 2200, -155, hits=3)]
        errors, locks = timing.check_targets(events)
        self.assertEqual(errors, {("human", "forehand"): [0], ("cpu", "backhand"): [-4]})
        self.assertEqual(locks, [True])
        events[1]["barMs"] = 80
        self.assertEqual(timing.check_targets(events)[1], [False])

    def test_passing_ball_keeps_original_error_and_meets_next_tick(self):
        mark = dict(barMs=188, barLocked=True, inGreen=False)
        events = [event("release", 500, -188, timingMs=188, committed=True, contactInMs=4, **mark),
                  event("shot", 505, -155, hits=1, contactInMs=0, **mark)]
        self.assertEqual(timing.check_targets(events), ({("human", "forehand"): [1]}, [True]))
        self.assertEqual(timing.analyze(events)[1][0]["offset"], 188)
        events[0]["contactInMs"] = 12
        self.assertEqual(timing.check_targets(events)[1], [False])

    def test_new_release_clock_is_authoritative_at_old_limit(self):
        events = [event("release", 500, -205, timingMs=205, contactInMs=-50, barMs=205, barLocked=True),
                  event("miss", 800, -505, miss="Late release")]
        _, (release,) = timing.analyze(events)
        self.assertFalse(release["expired"])
        self.assertEqual(release["offset"], 205)
        self.assertEqual(timing.check_targets(events), ({}, [True]))

    def test_no_swing_and_out_are_separate(self):
        events = [event("miss", 3000, -205, miss="No swing"), event("end", 3000),
                  event("bounce", 4800, 110, hits=2), event("end", 4800, hits=2),
                  event("miss", 6000, -530, hits=4, miss="Release to swing")]
        counts, releases = timing.analyze(events)
        self.assertEqual(counts, {"No swing": 1, "fault": 1, "Release to swing": 1})
        self.assertEqual(releases, [])
        output = StringIO()
        with redirect_stdout(output):
            timing.summary(counts, releases, None)
        self.assertIn("1 held too long   1 no swing   0 other", output.getvalue())

    def test_unreal_relative_path_and_partial_record(self):
        with TemporaryDirectory() as folder:
            log = Path(folder) / "Paced" / "match.log"
            data = Path(folder) / "Playtests" / "auto-take.jsonl"
            log.parent.mkdir()
            data.parent.mkdir()
            log.write_text("LogTemp: Display: Playtest: ../../Saved/Playtests/auto-take.jsonl\n")
            data.write_text('{"ms":42}\n{"ms":')
            self.assertEqual(list(timing.read(timing.playtest(log))), [{"ms": 42}])


if __name__ == "__main__":
    unittest.main()
