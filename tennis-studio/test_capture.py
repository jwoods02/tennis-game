import json
import os
import subprocess
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

import server
import capture
from scenarios import DRILL, INPUTS, film_flags, footwork_study, game_strokes, play_flags


class RecordingTests(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        root = Path(folder.name)
        paths = patch.multiple(capture, GAME=root, STUDIO=root, FILMS=root, INDEX=root / "animations.json",
                               RECORDINGS=root / "recordings.json")
        paths.start()
        self.addCleanup(paths.stop)
        self.path = DRILL + "v005"
        package = capture.package(self.path)
        package.parent.mkdir(parents=True)
        package.write_bytes(b"first")
        self.asset = dict(path=self.path, revision=capture.revision(package), duration=1.34,
                          stamp=f"{package.stat().st_mtime_ns}:5", sequence="/Game/LS_Take", compatible=True,
                          labels={"Wing": "Forehand"}, contact=.77, changed=False)
        capture.INDEX.write_text(json.dumps(dict(assets=[self.asset])))
        self.plan = capture.plans([self.asset])["input:Close:" + self.path]

    def test_native_uses_same_feed_without_scripted_controls(self):
        live = play_flags("input", "Close", self.path)
        self.assertEqual(live, ["-Close", "-ForehandDrill", "-Forehand=" + self.path, "-Backhand=None"])
        self.assertEqual(self.plan["flags"], [*live, "-FilmSettle=0", "-StrokeTrace", "-Stick=" + INPUTS["input"]])
        self.assertIn("-NoFeed", film_flags("movement", "Match"))

    def test_mixed_feeds_follow_game_config_and_check_the_wing_that_swung(self):
        strokes = game_strokes()
        rows = [dict(self.asset, path=path, labels={"Wing": wing}) for wing, path in strokes.items()]
        plan = capture.plans(rows)["swings:Close:"]
        self.assertEqual(set(plan["assets"]), set(strokes.values()))
        self.assertFalse(any(f.startswith(("-Forehand=", "-Backhand=")) for f in plan["flags"]))
        lines = [(0, "pawn SandboxCharacter_CMC_C"), (1, f"Forehand {strokes['Forehand']}, contact at 0.77 s"),
                 (1, f"Backhand {strokes['Backhand']}, contact at 0.80 s"), (206, "feed 1"),
                 (245, "Backhand swing, rate 1"), (292, "hit, live ball 5.0 cm from centre"),
                 (458, "feed 2"), (499, "Forehand swing, rate 1"), (545, "hit, live ball 4.0 cm from centre")]
        log = capture.FILMS / "mixed.log"
        text = "".join(f"[{n:3}]LogTemp: Display: Rally: {line}\n" for n, line in lines)
        log.write_text(text)
        views = capture.inspect_log("mixed", plan, rows)
        self.assertEqual([v["animation"] for v in views], list(strokes.values()))
        self.assertEqual([v["contact"] for v in views], [424, 171])
        log.write_text(text.replace("Backhand swing,", "Forehand swing,"))
        with self.assertRaisesRegex(ValueError, "Expected a backhand"):
            capture.inspect_log("mixed", plan, rows)

    def test_drill_uses_game_forehand_without_local_bakes(self):
        self.assertEqual(capture.playback()["drill"], self.path)
        capture.INDEX.write_text(json.dumps(dict(assets=[])))
        self.assertEqual(capture.playback()["drill"], game_strokes()["Forehand"])

    def test_footwork_tests_the_same_feeds_and_tracks_the_study_clips_separately(self):
        strokes, steps = game_strokes(), footwork_study()
        rows = [dict(self.asset, path=path) for path in [*strokes.values(), *steps.values()]]
        plans = capture.plans(rows)
        study = plans["footwork:Close:"]
        regular = plans["swings:Close:"]
        self.assertEqual(play_flags("footwork", "Close"), ["-Close", "-Footwork"])
        self.assertEqual([f for f in study["flags"] if f != "-Footwork"], regular["flags"])
        self.assertEqual(set(study["assets"]) - set(regular["assets"]), set(steps.values()))
        self.assertEqual([v["id"] for v in study["views"]], list(steps.values()))
        rows[-1]["changed"] = True
        plans = capture.plans(rows)
        self.assertTrue(plans["footwork:Close:"]["blocked"])
        self.assertFalse(plans["swings:Close:"]["blocked"])
        log = capture.FILMS / "steps.log"
        log.write_text("Rally: pawn SandboxCharacter_CMC_C\n")
        with self.assertRaisesRegex(ValueError, "did not play"):
            capture.inspect_log("steps", study, rows)

    def test_log_uses_actual_frames_per_attempt_and_accepts_a_miss(self):
        lines = [(0, "pawn SandboxCharacter_CMC_C"), (1, f"Forehand {self.path}, contact at 0.77 s of 1.34"),
                 (49, "feed 0 to depth 680"), (94, "Forehand swing, rate 1"), (110, "bounce at -680"),
                 (141, "hit, live ball 1.7 cm from centre"), (304, "feed 0 to depth 680"),
                 (366, "bounce at -680"), (367, "Forehand swing, rate 1.5"), (396, "miss, live ball 55.2 cm from centre")]
        log = capture.FILMS / "test.log"
        log.write_text("".join(f"[{n:3}]LogTemp: Display: Rally: {line}\n" for n, line in lines))
        move, late = capture.inspect_log("test", self.plan, [self.asset])
        self.assertEqual((move["contact"], move["gap"]), (140, 1.7))
        self.assertEqual((late["contact"], late["outcome"]), (395, "miss"))
        log.write_text(log.read_text().replace("v005", "v004"))
        with self.assertRaisesRegex(ValueError, "did not load"):
            capture.inspect_log("test", self.plan, [self.asset])

    def test_isolated_recordings_must_reproduce_the_root_track_on_every_frame(self):
        start = "PreviewPose: 0,0.0000,0.0000,root\n"
        capture.check_preview(start + "PreviewPose: 1,0.0100,0.1000,root", 2)
        for distance, angle in [(51, 0), (0, 6)]:
            with self.assertRaisesRegex(ValueError, "at F1"):
                capture.check_preview(start + f"PreviewPose: 1,{distance},{angle},root", 2)
        with self.assertRaisesRegex(ValueError, "Missing"):
            capture.check_preview(start, 2)

    def test_freshness_and_changed_asset_guard(self):
        movie = capture.FILMS / "test.mp4"
        movie.touch()
        slot = self.plan["slot"]
        record = dict(film="test", version=str(movie.stat().st_mtime_ns), build=capture.build(),
                      scenarioRevision=self.plan["scenarioRevision"], assets=self.plan["assets"])

        def preview():
            return next(p for p in capture.playback()["previews"] if p["slot"] == slot)

        capture.publish({slot: record})
        self.assertFalse(preview()["record"]["stale"])
        for key, value, reason in (("scenarioRevision", "old", "Scenario changed"),
                                   ("assets", {self.path: "old"}, "Animation file changed")):
            capture.publish({slot: {**record, key: value}})
            check = preview()["record"]
            self.assertTrue(check["stale"], key)
            self.assertIn(reason, check["changes"])
        capture.publish({slot: record})
        package = capture.package(self.path)
        now = package.stat().st_mtime_ns
        os.utime(package, ns=(now, now + 1_000_000_000))
        self.assertFalse(preview()["blocked"])
        self.assertFalse(preview()["record"]["stale"])
        package.write_bytes(b"changed")
        self.assertTrue(preview()["blocked"])
        self.assertTrue(preview()["record"]["stale"])
        self.assertIn("Animation file changed", preview()["record"]["changes"])
        with self.assertRaises(ValueError):
            capture.verify(self.plan)
        movie.unlink()
        self.assertIsNone(preview()["record"])

    def test_game_changes_are_advisory_and_list_the_changed_files(self):
        movie = capture.FILMS / "test.mp4"
        movie.touch()
        slot = self.plan["slot"]
        capture.publish({slot: dict(film="test", version=str(movie.stat().st_mtime_ns), build=capture.build(),
                                    scenarioRevision=self.plan["scenarioRevision"], assets=self.plan["assets"])})
        (capture.GAME / "launch.command").write_text("edit")
        record = next(p["record"] for p in capture.playback()["previews"] if p["slot"] == slot)
        self.assertFalse(record["stale"])
        self.assertEqual(record["changes"], {})
        self.assertIn("launch.command", record["gameNote"])

    def test_replacing_one_take_only_flags_runs_that_use_it(self):
        other = DRILL + "v006"
        capture.package(other).write_bytes(b"second")
        rows = [self.asset, {**self.asset, "path": other, "revision": capture.revision(capture.package(other))}]
        capture.INDEX.write_text(json.dumps(dict(assets=rows)))
        movie = capture.FILMS / "test.mp4"
        movie.touch()
        capture.publish({slot: dict(film="test", version=str(movie.stat().st_mtime_ns), build=capture.build(),
                                    scenarioRevision=plan["scenarioRevision"], assets=plan["assets"])
                         for slot, plan in capture.plans(rows).items() if plan["path"]})
        capture.package(other).write_bytes(b"new motion")
        affected = [p["path"] for p in capture.playback()["previews"] if p["record"] and p["record"]["stale"]]
        self.assertEqual(affected, [other] * 5)

    def test_missing_evidence_and_timestamp_or_text_edits_do_not_require_a_new_capture(self):
        current = capture.build()
        for fields, reason in [({}, "Unverified recording"),
                               (dict(version="before"), "Film timestamp changed"),
                               (dict(scenarioRevision="old", flags=self.plan["flags"]), "View details changed")]:
            record = dict(build=current, version="now", assets=self.plan["assets"],
                          scenarioRevision=self.plan["scenarioRevision"]) if fields else {}
            record.update(fields)
            capture.check_recording(record, self.plan, "now", current, {}, {})
            self.assertFalse(record["stale"])
            self.assertEqual(list(record["changes"]), [reason])

    def test_only_known_jobs_can_launch_and_capture_is_exclusive(self):
        with patch.object(capture, "launch") as launch:
            for data in ({"action": "exec"}, {"action": "record", "slot": "-Stick=evil"},
                         {"action": "play", "slot": self.plan["slot"], "camera": "-ExecCmds=quit"}):
                with self.assertRaises(ValueError):
                    server.start(data)
            launch.assert_not_called()
        with capture.exclusive(), self.assertRaises(RuntimeError), capture.exclusive():
            self.fail("Two recorders acquired the same lock")

    def test_studio_detects_the_launchers_film_lock_and_allows_retry_after_release(self):
        lock = capture.FILMS / "film.lock"
        lock.touch()
        script = 'zmodload zsh/system\nzsystem flock -t 0 -f film_fd "$1" || exit 1\nprint held\nread reply'
        with subprocess.Popen(["zsh", "-c", script, "test", lock], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                              text=True) as proc:
            try:
                self.assertEqual(proc.stdout.readline().strip(), "held")
                self.assertEqual(server.status()["action"], "external")
                self.assertIsNone(server.start(dict(action="missing", slot=self.plan["slot"])))
                self.assertFalse((capture.STUDIO / "launch.log").exists())
            finally:
                proc.communicate("\n", timeout=5)
        self.assertFalse(server.status()["running"])
        with capture.exclusive():
            self.assertEqual(server.status()["action"], "external")
        self.assertFalse(server.status()["running"])

    def test_losing_the_film_lock_after_start_reports_a_busy_recorder(self):
        with patch.object(subprocess, "run", return_value=subprocess.CompletedProcess([], 75)):
            with self.assertRaisesRegex(RuntimeError, "Another film is recording"):
                capture.launch("film", "other")


if __name__ == "__main__":
    unittest.main()
