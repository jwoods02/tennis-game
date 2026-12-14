"""Check court steps and continuous captures with Blender Python or Python 3 with NumPy."""
import hashlib
import struct
import unittest

import numpy as np

import court_capture as court
import continuous_capture as continuous


class ContinuousCapture(unittest.TestCase):
    def test_playback(self):
        data = continuous.pack.read_bytes()
        self.assertEqual(struct.unpack_from('<4sIII', data), (b'CTN1', 200, 21, 3))
        offset = 16
        for player, first, stop in continuous.takes:
            with self.subTest(player=player):
                clip, start, frames, pitch = struct.unpack_from('<IIIf', data, offset)
                self.assertEqual((clip, start, frames), (player, first, stop-first))
                self.assertTrue(-20 < pitch < 0)
                offset += 16
                joints = np.frombuffer(data, '<i2', frames*63, offset).reshape(frames, 21, 3)*.1
                offset += frames*126
                pelvis = joints[:, 9:11].mean(axis=1)
                self.assertGreater(np.ptp(pelvis[:, 1]), 300)
                self.assertLess(court.norm(np.diff(joints[:, 3:15], axis=0)).max(), 8)
                for i, j in [(1, 2), (3, 4), (9, 10), (15, 17), (16, 18), (7, 19), (8, 20)]:
                    self.assertGreater(court.norm(joints[:, i]-joints[:, j]).min(), 1)
        self.assertEqual(offset, len(data))

    def test_rebuild(self):
        if not all((court.cache / f'P{p:02}-01.trc').is_file() for p, _, _ in continuous.takes):
            self.skipTest('Source drills have not been cached')
        self.assertEqual(continuous.build(), continuous.pack.read_bytes())


class CourtSteps(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.data = court.pack.read_bytes()
        cls.ids = np.ndarray((728, 4), '<i4', buffer=cls.data, offset=16, strides=(832, 4))
        values = np.ndarray((728, 204), '<f4', buffer=cls.data, offset=32, strides=(832, 4))
        cls.features = values[:, :17]
        cls.path = values[:, 17:].reshape(728, 17, 11)

    def test_integrity(self):
        self.assertEqual(struct.unpack_from('<4s3i', self.data), (b'STP1', 728, 17, 832))
        self.assertEqual(len(self.data), 16+728*832)
        self.assertEqual(hashlib.sha256(self.data).hexdigest(),
                         '999660882141825fdd60c867a5440ce5e81ed06862c4ff4852e59615ba7326b5')
        self.assertTrue(np.isfinite(self.features).all() and np.isfinite(self.path).all())

    def test_coverage(self):
        player, drill, side, frame = self.ids.T
        self.assertEqual(set(player), set(range(1, 16)))
        self.assertEqual(set(side), {0, 1})
        np.testing.assert_array_equal(drill, np.where(player == 2, 2, 1))
        self.assertTrue(np.all((frame >= 1100) & (frame < 4740)))
        self.assertEqual(len(np.unique(self.ids, axis=0)), len(player))
        travel = court.norm(self.features[:, 3:5])
        self.assertGreater(np.count_nonzero(travel < 60), 100)
        self.assertGreater(np.count_nonzero(travel > 180), 90)
        self.assertGreater(np.count_nonzero(self.features[:, 4] < -130), 60)
        self.assertGreater(np.count_nonzero(self.features[:, 4] > 130), 60)

    def test_phase(self):
        phase = self.path[:, :, 0]
        self.assertTrue(np.all(np.diff(phase, axis=1) >= 0))
        self.assertTrue(np.all(phase[:, 0] == 0) and np.all(phase[:, -1] == 1))
        self.assertTrue(np.all((self.features[:, 0] >= .1) & (self.features[:, 0] <= .53)))
        self.assertTrue(np.all((self.path[:, :, 2] >= 0) & (self.path[:, :, 2] <= 31)))
        self.assertTrue(np.all((self.path[:, :, 3] >= 0) & (self.path[:, :, 3] <= 58)))
        self.assertTrue(np.all(np.abs(self.path[:, :, 5]) <= 33))

    def test_rebuild(self):
        sources = [court.cache / f'P{i:02d}-{court.first_trial(i, None):02d}.trc' for i in range(1, 16)]
        if not all(f.is_file() for f in sources):
            self.skipTest('Source drills have not been cached')
        self.assertEqual(court.build(sources), self.data)


if __name__ == '__main__':
    unittest.main()
