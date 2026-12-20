"""Check a splitpads run with NEXO_QA_AUDIO and NEXO_QA_RANGE enabled."""
import math
import re
import sys
from pathlib import Path


def require(condition, message):
    if not condition:
        raise ValueError(message)


def verify(path):
    log = path.read_text(encoding='utf-8-sig', errors='replace')
    require("Player Audio live routing OK" in log and "shutdown" in log, "incomplete run")
    require("FAIL" not in log, "game reported a failure")
    rows = {}
    for match in re.finditer(
        r"Range J([12]) (\w+) d=(\d+) dry=(\S+) wet=(\S+) cutoff=(\S+) bankDry=(\S+) bankWet=(\S+)", log
    ):
        seat, name, d, *values = match.groups()
        rows.setdefault((seat, name), {})[int(d)] = list(map(float, values))
    for name in ("wpn_colt45_fire_npc", "wpn_mp5_fire_npc", "wpn_grenade_explode",
                 "wpn_grenade_explode_dist", "fly_step_run_npc_grass", "fly_step_run_plr_metal",
                 "wpn_assault_reload_npc_raise", "wpn_melee_whoosh_npc", "prj_bullet_impact_large_concrete"):
        for seat in ("1", "2"):
            samples = rows[seat, name]
            require(sorted(samples) == [80, 200, 400, 800, 1600], f"missing distance for {name}")
            previous = float('inf')
            for d, (dry, wet, cutoff, bank_dry, bank_wet) in sorted(samples.items()):
                require(0 <= dry <= bank_dry and 0 <= wet <= bank_wet, f"unexpected gain {name} {d}")
                require(0 < cutoff <= 1 and math.isfinite(dry+wet), f"invalid matrix {name} {d}")
                # The secondary distant layer fades in at short range.
                if not name.endswith('_dist') or d >= 800:
                    require(dry <= previous, f"gain rises {name} {d}")
                previous = dry
            require(samples[80][0] > 0, f"inaudible near field {name}")
            require(samples[1600][0] < samples[400][0] * .4, f"flat far field {name}")
            require(samples[1600][2] < samples[80][2], f"missing distance filter {name}")


    shots = re.findall(r"Audio gun owner=(\d) mask=([0-9a-f]+) variant=(-?\d+) distance=([0-9.]+)", log)
    for seat in (1, 2):
        reports = [(int(mask, 16), int(layer), float(d)) for actor, mask, layer, d in shots if int(actor) == seat]
        own = 1 << (seat - 1)
        require(any(mask & own and layer == seat and d == 0 for mask, layer, d in reports), "missing owner")
        require(any(not mask & own and layer == -seat and d > 0 for mask, layer, d in reports), "missing remote")
    print(path.name, sum(map(len, rows.values())), "distance measurements OK")


if __name__ == "__main__":
    if not sys.argv[1:]:
        raise SystemExit("pass one or more single-run audio logs")
    for arg in sys.argv[1:]:
        verify(Path(arg))
