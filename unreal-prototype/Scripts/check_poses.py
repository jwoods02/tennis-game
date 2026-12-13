"""Fail if a scripted rally or drill run draws a foot, arm, racket or joint outside its limits."""
import argparse
from pathlib import Path

import check_athlete
import check_steps
import player_check

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("log", type=Path)
log = parser.parse_args().log
check_steps.audit(log, None, True, None)
check_athlete.audit(log, True, None)
player_check.check(log.with_name("motion.bin"), log)
print("Pose checks passed")
