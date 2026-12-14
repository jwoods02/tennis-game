"""Compare the simulation checks with the numbers saved in check_baseline.txt.

Suites pass or fail in C++. A changed number is only reported, so a tuning change shows its side effects.
"""
import argparse
from difflib import unified_diff
from pathlib import Path
import re
import sys

BASELINE = Path(__file__).with_name("check_baseline.txt")
SUITES = ("Assists", "Stroke", "Rally", "Movement", "Stress")

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("log", type=Path)
parser.add_argument("--accept", action="store_true", help="Save these numbers as the new baseline")
args = parser.parse_args()

lines = re.findall(r"LogTemp: Display: (.*)", args.log.read_text())
results = [line for line in lines if "simulation:" in line]
report = [line for line in lines if line not in results]
failed = [suite for suite in SUITES if f"{suite} simulation: passed" not in results]
print("\n".join(results))

saved = BASELINE.read_text().splitlines() if BASELINE.exists() else []
changes = list(unified_diff(saved, report, "baseline", "this run", lineterm="", n=0))
if failed:
    sys.exit(f"Failed or missing: {', '.join(failed)}")
if args.accept:
    BASELINE.write_text("\n".join(report)+"\n")
    print(f"Saved {len(report)} results as the baseline")
elif changes:
    print("\n".join(changes))
    print("The numbers changed. Run `launch.command check accept` if you meant them to.")
else:
    print(f"All {len(report)} results match the baseline")
