import runpy
import sys
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import Mock, patch


scripts = Path(__file__).resolve().parents[1] / "unreal-game/Scripts"
with patch.dict(sys.modules, unreal=Mock()):
    peak_hip_change = runpy.run_path(str(scripts / "tennis_index.py"))["peak_hip_change"]
    join_capture = runpy.run_path(str(scripts / "stroke_studio.py"))["join_capture"]


class MotionTests(unittest.TestCase):
    def test_locates_a_stationary_to_moving_join_at_film_rate(self):
        def pelvis(t):
            step = max(0, t * 60 - 17)
            return SimpleNamespace(x=3 * step, y=4 * step, z=t * t * 1000)

        self.assertEqual(peak_hip_change(pelvis, .77), {"frame": 17, "delta": 3.0})
        self.assertEqual(peak_hip_change(pelvis, .25)["delta"], 0)
        self.assertIsNone(peak_hip_change(pelvis, .02))

    def test_reversal_at_constant_speed_is_a_velocity_change(self):
        def pelvis(t):
            return SimpleNamespace(x=abs(t * 60 - 8), y=0)

        self.assertEqual(peak_hip_change(pelvis, .5), {"frame": 8, "delta": 1.2})

    def test_join_matches_the_next_sample_in_sequencer_ticks(self):
        channel = Mock()
        old, end, after = channel.get_keys.return_value = [Mock(), Mock(), Mock()]
        for frame, key in enumerate([old, end, after]):
            key.get_time.return_value.frame_number.value = frame
            key.get_value.return_value = frame * 1.5

        join_capture(channel, -10, 0, 1, 240)
        channel.remove_key.assert_called_once_with(old)
        channel.add_key.return_value.set_leave_tangent.assert_called_once_with(0.)
        end.set_arrive_tangent.assert_called_once_with(1.5 / 240)
        end.set_leave_tangent.assert_called_once_with(1.5 / 240)
        end.set_value.assert_not_called()
