"""Compare equal-duration 4-seat NEXO QA runs from the local MP and story traces."""
import argparse
import json
import math
import re
from pathlib import Path

from validate_zone_run import check, review


def trial(root, mode, level, pid, strict):
    rows = (root / f"puente-{mode}.log").read_text(errors="replace").splitlines()
    log = [r.split(" ", 2)[-1] for r in rows if r.startswith(f"{pid} ")]

    def one(prefix):
        matches = [row for row in log if row.startswith(prefix)]
        check(len(matches) == 1, f"{pid} needs a single {prefix} measurement")
        return matches[0]

    def numbers(prefix):
        return {k: float(v) if "." in v else int(v)
                for k, v in re.findall(r"(\w+)=([\d.]+)", one(prefix))}

    pad = [numbers(f"pad slot={i} ") for i in range(4)]
    check(all(v["len"] > 0 and v["port"] == i for i, v in enumerate(pad)), "incomplete four-seat run")
    display = one("target=")
    frame = numbers(f"frames {level} ")
    present = numbers("present n=")
    uploads = numbers("D3D9 discard ")
    check(present["n"] > 0 and present["fps"] > 0 and abs(frame["n"]-present["n"]) <= 3,
          "frame/presentation mismatch")
    seconds = present["n"]/present["fps"]
    check(18.5 <= seconds <= 19.5, "unexpected time window")
    check(0 < frame["p50"] <= frame["p95"] <= frame["p99"] <= frame["max"], "bad frame percentiles")
    zone, = review(root, pid, mode, [level], "en", require_resident=strict)
    return dict(pid=pid, display=display, frames=frame, present=present, seconds=seconds,
                uploads=uploads, **zone)


def compare(root, mode, level, before, after, strict=True):
    check(before and len(before) == len(after), "equal nonempty series required")
    check(len(set(before + after)) == len(before + after), "duplicate sample")
    result = {}
    displays = set()
    for label, pids in [("before", before), ("after", after)]:
        trials = [trial(root, mode, level, p, strict and label == "after") for p in pids]
        displays.update(t["display"] for t in trials)
        frames = sum(t["present"]["n"] for t in trials)
        seconds = math.fsum(t["seconds"] for t in trials)
        result[label] = dict(trials=trials, fps=frames/seconds, seconds=seconds,
                             over50=sum(t["frames"]["over50"] for t in trials),
                             uploads=sum(t["uploads"]["uploads"] for t in trials))
    check(len(displays) == 1, "different graphics settings")
    result["delta_pct"] = 100 * (result["after"]["fps"]/result["before"]["fps"] - 1)
    return result


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    parser.add_argument("mode", choices=["mp", "sp"])
    parser.add_argument("level")
    for series in ("before", "after"):
        parser.add_argument("--" + series, type=int, nargs="+", required=True)
    print(json.dumps(compare(**vars(parser.parse_args())), indent=2))
