"""Check the MP bridge trace from NEXO_QA_PLAYERCARD + NEXO_QA_HISTORY + NEXO_QA_HISTORY_RECTS."""
from argparse import ArgumentParser
from pathlib import Path
import re

PAGES = ("menu_cr_career_personal_bests", "menu_cr_weapons_accuracy", "menu_cr_killstreaks_called")


def check(path, pid):
    rows = {menu: [] for menu in PAGES}
    page = None
    completed = False
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        if not line.startswith(f"{pid} "):
            continue
        if "PASS Playercard and Combat Record layouts captured" in line:
            completed = True
        if " History menu_" in line:
            page = line.split(" History ")[1].split()[0]
        elif page in rows and " History " in line:
            found = re.search(r"History \d+ t=(\d+) a=2,2 xywh=([0-9.,-]+) exp=\d+,\d+ (\S+) ", line)
            if found:
                x, y, w, h = map(float, found[2].split(","))
                if h > 0:
                    rows[page].append((int(found[1]), found[3], x, y, abs(w), h))
    if not completed:
        raise ValueError("Incomplete or missing QA run")
    for page, entries in rows.items():
        frames = [(x, x + w) for kind, _, x, _, w, _ in entries if kind == 0 and x < 0 < x + w]
        if not frames:
            raise ValueError(f"{page} missing menu frame")
        left, right = min(frames)
        limit = min([right] + [x for _, name, x, *_ in entries if name == "scroll_bar_up_arrow"])
        parts = [e for e in entries if e[1].startswith("info_bar")]
        for _, name, x, _, w, _ in parts:
            if x < left or x + w > limit:
                raise ValueError(f"{page} {name} [{x:.2f}, {x+w:.2f}] outside [{left:.2f}, {limit:.2f}]")
        # T5 also has two offstage rows for scrolling. Check the five visible
        # tags and both numeric cells (including the comparison slot).
        tags = [e for e in parts if e[0] == 3 and e[4] > 120]
        values = [e for e in parts if e[0] == 3 and e[4] == 100]
        if len(tags) < 5 or len(values) < 10 or max(e[2] + e[4] for e in tags) >= min(e[2] for e in values):
            raise ValueError(f"{page} missing or overlapping tags and values")
        print(f"PASS {page} {len(parts)} parts, {len(tags)} labels, {len(values)} values, "
              f"right clearance {limit - max(e[2]+e[4] for e in parts):.2f} units")


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("path", type=Path, help="puente-mp.log")
    cli.add_argument("pid", type=int, help="Multiplayer process ID")
    args = cli.parse_args()
    check(args.path, args.pid)
