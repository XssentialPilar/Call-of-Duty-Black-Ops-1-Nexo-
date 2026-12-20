"""Check final bot/team membership against the local connections from the same run."""
import argparse
import csv
from pathlib import Path


def frames(path):
    result = {}
    with path.open(encoding="ascii", newline="") as f:
        for row in csv.DictReader(f):
            result.setdefault(int(row["ms"]), []).append(row)
    return result


def verify(path, scenario, seats):
    bots = frames(path)
    humans = frames(path.with_name(path.name.replace("bots-", "roster-", 1)))
    mode = {"ffa": "dm", "dom": "dom"}.get(scenario, "tdm")
    friendly, enemy = {"coop": (0, 4), "off": (0, 0), "full": (9 - seats, 9)}.get(scenario, (1, 4))
    count = 5 if mode == "dm" else friendly + enemy
    skill = "normal" if scenario in ("off", "full") else "hard"
    samples = 0
    end = max(bots)
    for ms, rows in bots.items():
        if ms < end - 2000:
            continue
        players = {int(r["slot"]): int(r["entity"]) for r in humans[ms] if r["bot"] == "0"}
        locals_by_id = {int(r["entity"]): int(r["team"]) for r in rows if r["bot"] == "0"}
        ai = [int(r["team"]) for r in rows if r["bot"] == "1"]
        ok = (set(players) == set(range(1, seats + 1)) and len(locals_by_id) == seats
              and set(locals_by_id) == set(players.values()) and len(ai) == count
              and len({r["entity"] for r in rows}) == len(rows) == seats + count
              and all(r["mode"] == mode and r["state"] == "5" and r["skill"] == skill
                      and int(r["managed"]) == bool(count) for r in rows))
        if ok and mode == "dm":
            ok = all(t == 0 for t in [*locals_by_id.values(), *ai])
        elif ok:
            team = locals_by_id[players[1]]
            ok = (team in (1, 2) and all(t in (1, 2) for t in locals_by_id.values())
                  and ai.count(team) == friendly and ai.count(3 - team) == enemy)
            if scenario not in ("manual", "off"):
                ok &= all(t == team for t in locals_by_id.values())
        if not ok:
            raise SystemExit(f"Unexpected {scenario} roster at {ms} ms. Seats {players}, teams {locals_by_id}, bots {ai}")
        samples += 1
    if samples < 5 or end < 15000:
        raise SystemExit("Too few active samples")
    print(f"PASS {scenario} {mode} at {end} ms, {samples} samples, humans {locals_by_id}, bots {ai}, {skill}")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("csv", type=Path)
    p.add_argument("scenario", choices=("coop", "manual", "dom", "ffa", "full", "off"))
    p.add_argument("seats", type=int, choices=(2, 3, 4))
    args = p.parse_args()
    verify(args.csv, args.scenario, args.seats)
