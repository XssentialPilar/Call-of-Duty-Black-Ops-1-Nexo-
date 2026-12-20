"""Check the local MP handoff using a single run, including the guests' class profiles."""
import argparse
from pathlib import Path
import re

from check_split_bots import verify, frames


def check(folder, mode, seats, expected_mask, editor):
    path = folder / f"bots-{mode}.csv"
    trace = (folder / f"{mode}.log").read_text(encoding="utf-8")
    before, split, after = trace.partition("MP intermission")
    if not split or "playing mp_nuked state=0" not in before or "playing mp_array state=0" not in after:
        raise ValueError("Missing first game, intermission or second spawn")
    if editor and ("CAC loadouts independent and reloaded" not in before or
                   "CAC guest closed" not in before):
        raise ValueError("Missing independent guest edit or return to lobby")
    masks = [int(n) for n in re.findall(r"MP native sound marker mask=(\d+)", before)]
    if expected_mask and (not masks or masks[-1] & expected_mask != expected_mask):
        raise ValueError(f"Expected enemy fire icons for mask {expected_mask}, observed {masks}")

    def classes(log):
        return {int(k): (p, h) for k, p, h in re.findall(
            r"CAC slot=(\d+) profile=(\d+) hash=([0-9a-f]+)", log)}

    original = classes(before)
    if not set(range(2, seats + 1)).issubset(original) or original != classes(after):
        raise ValueError("Missing or changed guest profile or loadout across maps")
    roster = frames(folder / f"roster-{mode}.csv")
    last = roster[max(roster)]
    if len(last) != seats or any(row["entity"] != row["subject"] or int(row["snap"]) <= 0 or
                                row["server_state"] != "5" for row in last):
        raise ValueError("A local connection does not have its own player after rotation")
    shake = (folder / f"melee-{mode}.log").read_text(encoding="utf-8")
    for player in range(2, seats + 1):
        impulses = {int(t) for t in re.findall(rf"J{player} \[\d+:(\d+)\] Guest melee impulse", shake)}
        motion = [int(t) for t in re.findall(rf"J{player} \[\d+:(\d+)\] Guest camera angle changed by shake", shake)]
        if not any(0 <= change - hit < 150 for change in motion for hit in impulses):
            raise ValueError(f"Missing camera movement after P{player} melee")
    verify(path, mode, seats)
    print(f"PASS {seats} seats, stable guest classes {original}, shot masks {masks}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("scenario", choices=("coop", "dom"))
    parser.add_argument("--shot-mask", type=int, default=0, help="Required bits, e.g. 2 for P2 or 14 for P2–P4")
    parser.add_argument("--editor", action="store_true")
    args = parser.parse_args()
    check(args.folder, args.scenario, 2 if args.scenario == "coop" else 4,
          args.shot_mask, args.editor)
