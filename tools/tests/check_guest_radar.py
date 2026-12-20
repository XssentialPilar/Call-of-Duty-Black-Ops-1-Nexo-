"""Validate a single four-seat splitpads trace with NEXO_QA_RADAR and guest keys."""
import argparse
from pathlib import Path
import re
from statistics import median

ROW = re.compile(r"HUD radar seat=(\d+) spy=(\d+) sat=(\d+) progress=([\d.]+) texts=(\d+) entities=(\d+)")


def require(value, message):
    if not value:
        raise ValueError(message)


def check(trace):
    for token in ("guest boards checked", "guest action sequence done", "shutdown"):
        require(token in trace, f"Missing {token}")
    require("FAIL" not in trace, "Engine reported a failure")
    for seat in range(1, 4):
        samples = [((int(spy), int(sat)), float(p), int(texts), int(entities))
                   for k, spy, sat, p, texts, entities in ROW.findall(trace) if int(k) == seat]
        label = f"P{seat + 1}"
        require(samples, f"{label} missing")
        phases = []
        for effect, progress, _, count in samples:
            if not phases or phases[-1] != effect:
                phases.append(effect)
            require(count > 0 and 0 <= progress <= 1, f"{label} invalid snapshot")
            if effect == (0, 0):
                require(progress == 0, f"{label} stale scan")
        require(phases == [(0, 0), (1, 0), (2, 0), (0, 1), (0, 0)],
                f"{label} unexpected radar lifecycle {phases}")

        def rate(effect):
            values = [p for mode, p, _, _ in samples if mode == effect]
            require(len(values) >= 3, f"{label} insufficient samples for {effect}")
            return median((b - a) % 1 for a, b in zip(values, values[1:]))

        normal, fast, satellite = map(rate, phases[1:4])
        require(0 < normal < fast < .5 and 1.6 < fast / normal < 2.4 and satellite > 0,
                f"{label} bad radar rates")
        require(all(n for _, _, n, _ in samples[-3:]), f"{label} lost HUD text")
        print(f"PASS {label} normal={normal:.4f} fast={fast:.4f} satellite={satellite:.4f} reset")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("trace", type=Path)
    check(parser.parse_args().trace.read_text(encoding="utf-8-sig", errors="replace"))
