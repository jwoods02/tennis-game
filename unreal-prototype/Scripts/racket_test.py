"""Offline checks for the racket track and the capture viewer's binary layout."""
import struct
import unittest

import numpy as np

import racket
from continuous_capture import points, rate
from stitch import BASELINE, pack


class RacketTests(unittest.TestCase):
    def test_crossing_follows_the_shaft(self):
        axes = np.zeros((5, 2, 3))
        axes[:, 0, 0] = [-.5, -.4, -.2, .1, .3]
        axes[:, 0, 1] = 1
        strings = axes[:, 0]*racket.PALM_TO_CENTER
        self.assertEqual(racket.crossing(axes, strings, peak=1, side=1), 3)

    def test_both_wings(self):
        pose = np.zeros((3*rate, points, 3))
        pose[:, 8, 0] = 27
        pose[:, 20, 0] = 36
        strokes = [(rate, -1), (2*rate, 1)]
        axes = racket.track(pose, strokes)
        original = axes.copy()
        normal = np.array([.96, .28, 0.])
        for hit, side in strokes:
            racket.fit(axes, hit, side, side*12, normal)
            self.assertGreater(side*axes[hit, 0, 1], 0)
            np.testing.assert_allclose(axes[hit, 1], normal, atol=1e-7)
            centre = racket.string_centres(pose, axes, [hit])[0]
            self.assertAlmostEqual(centre[2], side*12)
        np.testing.assert_array_equal(axes[::3*rate//2], original[::3*rate//2])
        np.testing.assert_allclose(racket.norm(axes), 1)
        np.testing.assert_allclose(np.sum(axes[:, 0]*axes[:, 1], axis=1), 0, atol=1e-7)

    def test_capture_blocks(self):
        joints = np.full((2, points, 3), [BASELINE, 0., 0.])
        ball = np.array([[BASELINE, 1, 2], [BASELINE, 3, 4]])
        axes = np.array([[[0, -1, 0], [1, 0, 0]], [[0, 1, 0], [1, 0, 0]]])
        plain = pack([joints])
        self.assertEqual(plain[:4], b"CTN1")
        self.assertEqual(len(plain), 32+2*points*6)
        tracked = pack([joints], ball)
        self.assertEqual(tracked, b"CTN2"+plain[4:]+struct.pack("<6h", 0, 10, 20, 0, 30, 40))
        directions = struct.pack("<12h", 0, -30000, 0, 30000, 0, 0, 0, 30000, 0, 30000, 0, 0)
        self.assertEqual(pack([joints], ball, axes), b"CTN3"+tracked[4:]+directions)
        with self.assertRaises(ValueError):
            pack([joints], ball, axes[:1])


if __name__ == "__main__":
    unittest.main()
