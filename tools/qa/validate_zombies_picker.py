"""Verify isolated four-seat DLC launches from the native Zombies picker.

Read only. Supply the story process IDs from one NexoCheck test directory.
See docs/validacion-dlc-zombis.md for the late-install regression.
"""
import argparse
from pathlib import Path
import re

from validate_zone_run import check, review


def catalog():
    header = Path(__file__).resolve().parents[2] / "engine/overlay/src/win32/bo1_addons.h"
    names = re.findall(r'\{\s*"(zombie_\w+)"\s*,\s*(\d+)\s*\}', header.read_text(encoding="utf8"))
    check(len(dict(names)) == len(names) == 8, "unexpected Zombies DLC catalog")
    return {name: int(pack) for name, pack in names}


def selection(rows, packs, partial_classics=False):
    check(not any(s.startswith("FAIL") for s in rows), "menu or controller failure")
    choices = [(i, m[1], int(m[2])) for i, s in enumerate(rows)
               if (m := re.fullmatch(r"DLC picker (zombie_\w+) packs=(\d+)", s))]
    check(len(choices) == 1, "expected one native DLC selection")
    at, name, mask = choices[0]
    if partial_classics:
        # Bit 4 describes the complete set of four classics. An individual
        # map can be verified and played without advertising the whole set.
        check(packs.get(name) == 4 and not (mask & 4), f"expected a partial classic launch for {name}")
    else:
        check(name in packs and mask & packs[name], f"unavailable pack for {name}")
    check("levels_zombie" in rows[:at], "missing level selector")
    confirm = "SDL assigned host confirms with A"
    check(confirm in rows[at + 1:], "host never confirmed")
    start = rows.index(confirm, at + 1)
    game = next((i for i in range(start + 1, len(rows))
                 if rows[i].startswith(f"playing {name} state=0 ")), None)
    check(game is not None, f"never played {name}")
    seats = [int(m[1]) for s in rows[game:] if (m := re.match(r"binding OK player=(\d+) ", s))]
    check(sorted(seats) == [1, 2, 3, 4], "incomplete four-player bindings")
    return name


def verify(root, pids, prefix, all_dlc, partial_classics=False):
    check(not (partial_classics and all_dlc), "partial classics cannot validate the full DLC catalog")
    packs = catalog()
    trace = (root / "puente-sp.log").read_text(errors="replace").splitlines()
    seen = set()
    for pid in pids:
        rows = [s.split(" ", 2)[-1] for s in trace if s.startswith(f"{pid} ")]
        name = selection(rows, packs, partial_classics)
        for screen in ("picker", "roomzm", "partida"):
            path = root / f"menu-{pid}-{screen}.png"
            check(path.is_file() and path.stat().st_size, f"missing {path.name}")
        report, = review(root, pid, "sp", [name], prefix, require_resident=True)
        seen.add(name)
        count = report["texture_metrics"]["readyHints"]
        warnings = sum(map(len, report["unresolved"].values()))
        print(f"PASS {pid} {name} preload={count}, unresolved references={warnings}")
    if all_dlc:
        check(seen == set(packs), f"missing maps {sorted(packs.keys() - seen)}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    parser.add_argument("pids", type=int, nargs="+")
    parser.add_argument("--prefix", required=True, help="Mounted zone prefix, e.g. en")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--all-dlc", action="store_true")
    mode.add_argument("--partial-classics", action="store_true",
                      help="Require individual classic maps with the complete classic pack bit clear")
    verify(**vars(parser.parse_args()))
