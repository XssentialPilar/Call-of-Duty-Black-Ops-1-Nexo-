"""Check the real MP renderer's Radiation poses in an isolated QA build.

After preparing the release sources apply tools/qa/mp_radiation_probe.patch
ONLY in a disposable source tree, build MP and rebind the host. Use a private
LOCALAPPDATA, BO1_N4_QA=1, BO1_MENU_TRACE=splitpads, BO1_QA_NAV_MP=1,
BO1_QA_PAD_MATCH=mp, NEXO_QA_BOTS=coop, NEXO_QA_MP_END=1, without ROTATE.
Pass the test folder and MP process ID after shutdown. Never ship the probe.
"""
import argparse
import csv
import math
from collections import defaultdict
from pathlib import Path


def require(value, message):
    if not value:
        raise ValueError(message)


def verify(lines):
    samples = defaultdict(dict)
    for line in lines:
        if not line.startswith("RADTRACE "):
            continue
        row = line.split()
        time, ent = int(row[1]), int(row[2])
        part = row[3].removeprefix("mp_radiation_exca_")
        pos = tuple(map(float, row[7:10]))
        require(len(pos) == 3 and all(map(math.isfinite, pos)), f"invalid pose at {time}")
        samples[time][ent] = (part, pos, int(row[5]), tuple(map(float, row[21:24])))
    require(samples, "no excavator measurements")
    pitch, z, links, radii, arm_lengths = [], [], [], [], []
    times = sorted(samples)
    for t in times:
        parts = samples[t]
        body, = (data for data in parts.values() if data[0] == "back")
        arm, = (data for data in parts.values() if data[0] == "arm")
        blades = [(i, d) for i, d in parts.items() if d[0] == "bucket_pie"]
        require(len(blades) == 15, f"missing blade at {t}")
        # Map-space pivot, rest distances and pitch range from the local map.
        # Allow integer network coordinates, rounded angles and a rotating
        # eccentricity of 111 units between the wheel hub and the blade model.
        require(math.dist(body[1], (1642.88, -5644.12, 742.279)) < 2, f"pivot moved at {t}")
        r = math.dist(body[1], arm[1])
        require(abs(r - 596.7) < 3, f"arm drift at {t}: {r}")
        radii.append(r)
        if not links or links[-1] != bool(arm[2]):
            links.append(bool(arm[2]))
        first = min(blades)[1]
        require(first[2] != 0, f"wheel detached at {t}")
        for i, blade in blades:
            require(blade[2] == first[2] and math.dist(blade[1], first[1]) < 2, f"split wheel {i} at {t}")
            length = math.dist(arm[1], blade[1])
            require(abs(length - 3241.16) < 116, f"blade drift at {t}: {length}")
            arm_lengths.append(length)
        z.append(first[1][2])
        if first[3]:
            pitch.append(first[3][0])
    require(times[-1] - times[0] >= 145000, "less than 145 s")
    require(max(b-a for a, b in zip(times, times[1:])) < 2500, "incomplete trace")
    require(len(links) >= 3 and max(z) - min(z) > 2000, "missing unlink, return or relink")
    require(len(set(pitch)) > 100, "wheel did not turn")
    return (f"{len(times)} samples over {(times[-1]-times[0])/1000:.2f} s, "
            f"{len(arm_lengths)} blades, arm radius {min(radii):.2f}..{max(radii):.2f}, "
            f"blade distance {min(arm_lengths):.2f}..{max(arm_lengths):.2f}, "
            f"{len(links)-1} link transitions")


def validate(root, pid):
    result = verify((root / 'BO1 Local/main' / f'console_mp_{pid}.log').read_text(errors='replace').splitlines())
    log = (root / 'puente-mp.log').read_text(errors='replace').splitlines()
    run = [line for line in log if line.startswith(f"{pid} ")]
    require(run and run[-1].endswith(" shutdown"), "abnormal shutdown")
    require(not (root / "qa-error.log").exists() and not (root / f"assert_{pid}.log").exists(), "QA failure")
    with (root / f"bots-{pid}.csv").open(newline="") as file:
        ids = defaultdict(set)
        for row in csv.DictReader(file):
            if row["mode"] == "tdm" and row["team"] in ("1", "2"):
                ids[row["bot"]].add(int(row["entity"]))
    require(len(ids["0"]) == 4 and ids["1"], "incomplete local roster")
    print(f"PASS {pid} with four local players and bots: {result}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    parser.add_argument("pid", type=int)
    args = parser.parse_args()
    validate(args.root, args.pid)
