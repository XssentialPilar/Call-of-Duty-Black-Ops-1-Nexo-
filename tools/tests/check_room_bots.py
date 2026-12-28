"""Check the native MP host log from one NEXO_QA_ROOM_BOTS run."""
import argparse
import re
from pathlib import Path


SAMPLE = re.compile(
    r"LAN room bots mode=(\w+) humans=(\d+) active=(\d+) friendly=(\d+) "
    r"enemy=(\d+) plan=(\d+) skill=(\w+) managed=(\d+)"
)


def verify(log, case, humans):
    mode = {"ffa": "dm", "dom": "dom"}.get(case, "tdm")
    skill = "normal" if case == "off" else "hard"
    bots = min({"off": 0, "ffa": 4}.get(case, 3), 18 - humans)
    enemy = 0 if case == "ffa" else bots
    rows = SAMPLE.findall(log)
    if len(rows) < 3:
        raise ValueError("Need at least three host roster samples")
    for row in rows:
        if int(row[1]) + int(row[2]) > 18:
            raise ValueError(f"Host capacity exceeded: {row}")
    expected = tuple(map(str, (mode, humans, bots, 0, enemy, bots, skill, int(bool(bots)))))
    # In the two-process test the guest quits first. Require the expected
    # roster right up to the explicit disconnect, then verify the host
    # retained its bots. A silent drop or a partial join still fails.
    if humans > 1 and int(rows[-1][1]) < humans:
        before, marker, after = log.partition("EXE_DISCONNECTED")
        if not marker:
            raise ValueError("Lost a player without a recorded disconnect")
        rows = SAMPLE.findall(before)
        if len(rows) < 3:
            raise ValueError("Not enough samples before the player left")
        for row in SAMPLE.findall(after):
            if row[:1] + row[2:] != expected[:1] + expected[2:]:
                raise ValueError(f"Bot roster changed after disconnect: {row}")
    for row in rows[-3:]:
        if row != expected:
            raise ValueError(f"Expected {expected}, observed {row}")
    return f"PASS {mode} humans={humans} bots={bots} enemy={enemy} skill={skill}"


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    parser.add_argument("case", choices=("tdm", "dom", "ffa", "off"))
    parser.add_argument("humans", type=int, choices=range(1, 19))
    args = parser.parse_args()
    print(verify(args.log.read_text(encoding="utf-8", errors="replace"), args.case, args.humans))
