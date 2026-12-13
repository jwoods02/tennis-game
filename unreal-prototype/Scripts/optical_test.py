"""Validate the runtime pack offline. Rebuild it when source archives are cached."""

import io
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

import numpy as np

from optical_capture import CLIP, CREDIT, CURATED, HEADER, ROOT, repair, sample, strike_frame

PACK = ROOT.parents[1] / "Content" / "Player" / "Groundstrokes.opt"


class OpticalTests(unittest.TestCase):
    def test_pack(self):
        stream = io.BytesIO(PACK.read_bytes())
        self.assertEqual(HEADER.unpack(stream.read(HEADER.size)), (b"OPT1", len(CURATED), 25))
        seen = set()
        for _ in CURATED:
            player, wing, shot, count, rate, strike = CLIP.unpack(stream.read(CLIP.size))
            key = f"{player}{'F' if wing == 1 else 'B'}{shot}"
            seen.add(key)
            with self.subTest(clip=key):
                self.assertEqual(rate, 100)
                self.assertTrue(18 <= strike <= count - 19)
                frames = np.frombuffer(stream.read(count * 300), "<f4").reshape(count, 25, 3)
                self.assertTrue(np.isfinite(frames).all())
                shaft = frames[:, 23] - frames[:, 22]
                face = frames[:, 24]
                np.testing.assert_allclose(np.linalg.norm(shaft, axis=1), 68.5, atol=.0001)
                np.testing.assert_allclose(np.linalg.norm(face, axis=1), 1, atol=.00001)
                np.testing.assert_allclose((shaft * face).sum(axis=1), 0, atol=.001)
                self.assertTrue(((face[1:] * face[:-1]).sum(axis=1) > .6).all())
                hit = sample(frames, strike)
                forward = frames[:, 3]
                np.testing.assert_allclose(np.linalg.norm(forward, axis=1), 1, atol=.00001)
                self.assertTrue(((forward[1:]*forward[:-1]).sum(axis=1) > .97).all())
                self.assertGreater(hit[3, 0], 0)
                self.assertGreater(hit[3, 1]*wing, 0)
                np.testing.assert_allclose(hit[0, :2], 0, atol=.0001)
                self.assertGreater(hit[24, 0], .7)
                self.assertGreater((hit[23, 1] - hit[22, 1]) * wing, 30)
                self.assertAlmostEqual(float(hit[23, 0]), float(hit[22, 0]), places=3)
                if wing < 0:
                    self.assertLess(np.linalg.norm(hit[11] - hit[22]), 23)
        self.assertEqual(seen, CURATED)
        self.assertEqual(stream.read(), b"")

    def test_strike(self):
        axes = np.array([[-.1, 1], [.1, 1], [-.3, 1], [.1, 1]])
        centers = np.array([[0.], [3.], [0.], [17.]])
        self.assertAlmostEqual(strike_frame(axes, centers), 2.75)
        with self.assertRaises(ValueError):
            strike_frame(axes, -centers)

    def test_dropout(self):
        track = np.arange(18, dtype=float).reshape(6, 3)
        expected = track.copy()
        track[1:4] = np.nan
        self.assertEqual(repair(track), 3)
        np.testing.assert_allclose(track, expected)
        track[1:5] = np.nan
        with self.assertRaises(ValueError):
            repair(track)

    @unittest.skipUnless((ROOT / "raw").is_dir(), "cache source ZIPs with --curated --download")
    def test_curated_rebuild(self):
        with tempfile.TemporaryDirectory() as folder:
            output = Path(folder) / "rebuilt.bin"
            subprocess.run([sys.executable, str(Path(__file__).with_name("optical_capture.py")),
                            "--curated", "--output", str(output)], check=True)
            manifest = json.loads(output.with_suffix(".json").read_text())
            self.assertEqual(manifest["credit"], CREDIT)
            self.assertEqual(manifest["rejected"], {})
            self.assertEqual([clip["id"] for clip in manifest["clips"] if clip["head_reversed"]], ["3B8"])
            self.assertEqual(output.read_bytes(), PACK.read_bytes())


if __name__ == "__main__":
    unittest.main()
