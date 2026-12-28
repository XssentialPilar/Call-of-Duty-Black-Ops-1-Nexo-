"""Check one isolated Win32 MP run. Pass the game PID, not the launcher's.

For the two-map smoke test use production binaries and --smoke. For the
five-map run apply tools/qa/mp_vehicle_rotation.patch with 'git apply'
in a disposable, fully prepared engine tree before building MP and
rebinding the host. Never package the instrumented build.

Run with an isolated LOCALAPPDATA and working directory, BO1_N4_QA=1,
BO1_MENU_TRACE=splitpads, BO1_QA_PAD_MATCH=mp, BO1_QA_NAV_MP=1,
NEXO_QA_MP_END=1, NEXO_QA_BOTS=coop, NEXO_QA_ROTATE=1 and
NEXO_QA_RADIATION=1. After exit, pass that directory and the MP PID.
"""
import argparse
import csv
from itertools import groupby
from pathlib import Path
import re

ROUTE = ["mp_nuked", "mp_radiation", "mp_mountain", "mp_villa", "mp_russianbase"]


def require(ok, message):
    if not ok:
        raise SystemExit("FAIL " + message)


def validate(root, pid, smoke):
    expected = ROUTE[:2] if smoke else ROUTE
    trace = (root / "puente-mp.log").read_text(errors="replace").splitlines()
    run = [line for line in trace if line.startswith(f"{pid} ")]
    require(run and run[-1].endswith(" shutdown"), "missing normal shutdown")
    require(not (root / "qa-error.log").exists(), "test failure in qa-error.log")
    console = (root / "BO1 Local/main" / f"console_mp_{pid}.log").read_text(errors="replace")
    require("Invalid vehicle physics state" not in console, "unexpected physics drop")
    require("MP vehicle lifetime QA FAIL" not in console, "vehicle ownership regression")
    probes = console.count("MP vehicle lifetime QA PASS")
    require(probes == (0 if smoke else len(expected)), f"unexpected test count {probes}")
    retires = re.findall(r"MP map physics retired bodies=\d+ brushes=\d+ vehicles=(\d+) detached=(\d+)", console)
    require(len(retires) == len(expected), "missing map teardown")
    require(all(int(d) == 0 for _, d in retires), "unexpected orphan outside test")
    samples = [(m[1], float(line.split()[1])) for line in run
               if (m := re.search(r" playing (\w+) state=0 ", line))]
    maps = [name for name, _ in groupby(name for name, _ in samples)]
    require(maps == expected, f"active maps {maps}")
    last = [t for name, t in samples if name == expected[-1]]
    require(last[-1] - last[0] >= 15000, "last map never reached sustained gameplay")
    with (root / f"bots-{pid}.csv").open(newline="") as file:
        seats, bots = set(), set()
        for row in csv.DictReader(file):
            if row["mode"] == "tdm" and row["team"] in ("1", "2"):
                (bots if row["bot"] == "1" else seats).add(int(row["entity"]))
    require(len(seats) == 4 and bots, "expected four local players and bots")
    print(f"PASS {pid}: {maps}, {len(seats)} seats, {len(bots)} bot slots, "
          f"{probes} lifetime checks, {len(retires)} clean teardowns")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    parser.add_argument("pid", type=int)
    parser.add_argument("--smoke", action="store_true")
    args = parser.parse_args()
    validate(args.root, args.pid, args.smoke)
