"""Validate one local shared-link UI run. No endpoints, link data or network."""
import argparse
from pathlib import Path
import re


def check(log, pid, offline=False, classic=False):
    lines = [s for s in log.read_text(errors="replace").splitlines() if s.startswith(f"{pid} ")]
    def event(pattern):
        for line_no, line in enumerate(lines):
            match = re.search(pattern, line)
            if match:
                return line_no, match
        raise ValueError(f"Missing {pattern} in process {pid}")

    pasted, _ = event("Single room link PASS")
    if classic:
        menu, _ = event("Native flyout and return PASS")
        if menu >= pasted or any("T5 directory valid=" in line for line in lines[:pasted]):
            raise ValueError("The native link entry opened the directory or skipped Back")
        for screen in ("play_menu", "play_join", "ice_pair", "join_route"):
            shot = log.with_name(f"menu-{pid}-{screen}.png")
            if not shot.is_file() or not shot.stat().st_size:
                raise ValueError(f"Missing capture for {screen}")
    closed, _ = event(" shutdown$")
    stages = [(i, *map(int, m.groups())) for i, line in enumerate(lines)
              if (m := re.search(r"Join progress stage=(\d+) attempt=(\d+) remaining=(\d+)", line))]
    if not stages or stages[0][2] != 1 or stages[0][1] > 2:
        raise ValueError("Missing route presentation")
    last = {}
    for i, stage, attempt, seconds in stages:
        if attempt not in (1, 2) or not pasted < i < closed or not 0 <= stage <= 6:
            raise ValueError("Invalid snapshot")
        if not 0 <= seconds <= last.get(attempt, 30 if attempt == 1 else 90) or attempt < max(last, default=1):
            raise ValueError("Presentation and countdown disagree")
        last[attempt] = seconds
    if offline:
        if any(s > 2 for _, s, _, _ in stages) or any(
            key in line for key in ("Shared room verified", "LAN guest ready", "LAN active snapshot")
            for line in lines
        ):
            raise ValueError("An unconfirmed route advanced to admission")
        retry, one = event(r"Automatic retry PASS first_ms=(\d+)")
        ended, two = event(r"Unavailable room PASS elapsed_ms=(\d+)")
        first, total = int(one[1]), int(two[1])
        if not (pasted < retry < ended < closed and 30000 <= first <= 31000
                and 90000 <= total-first <= 92000 and 2 in last):
            raise ValueError("Retry, display or deadline mismatch")
        return f"PASS revoked link, first {first} ms, second {total-first} ms, no lobby"
    route, _ = event("Shared route ready")
    ready, timing = event(r"Shared room verified network_ms=(\d+) total_ms=(\d+)")
    lobby, _ = event("LAN guest ready")
    joined, _ = event("LAN guest confirmed join")
    active, _ = event("LAN active snapshot")
    if not pasted < route < ready < lobby < joined < active < closed:
        raise ValueError("Unexpected admission sequence")
    if not any(3 <= s <= 5 for _, s, _, _ in stages) or any(
        i >= ready or (s >= 3 and i <= route) for i, s, _, _ in stages
    ):
        raise ValueError("UI and transport events disagree")
    return f"PASS route, verification, lobby, game and shutdown, verified after {timing[2]} ms"


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    parser.add_argument("--pid", type=int, required=True)
    parser.add_argument("--offline", action="store_true")
    parser.add_argument("--classic", action="store_true", help="Require native Play/Online and the return path")
    args = parser.parse_args()
    print(check(args.log, args.pid, args.offline, args.classic))
