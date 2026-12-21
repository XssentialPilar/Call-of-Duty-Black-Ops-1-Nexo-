"""Verify a BO1_N4_QA + NEXO_QA_ADS split-host run from puente-{mp,sp}.log."""
import argparse
import math
from pathlib import Path
from statistics import median


def records(lines):
    for line in lines:
        _, found, raw = line.partition("ADS t=")
        if not found:
            continue
        pairs = dict(token.split("=", 1) for token in ("t=" + raw).split())
        start, end = pairs.pop("vm").split(",")
        row = {key: float(value) for key, value in pairs.items()}
        row.update(start=float(start), end=float(end))
        if not all(map(math.isfinite, row.values())):
            raise ValueError("Non-finite ADS data")
        yield row


def weapon_targets(lines, seats):
    """Derive the expected FOV independently from the selected weapon variant."""
    targets = {}
    for line in lines:
        _, found, raw = line.partition("ADS weapon ")
        if not found:
            continue
        data = dict(token.split("=", 1) for token in raw.split())
        player = int(data["slot"]) + 1
        variants = tuple(map(float, data["variants"].split(",")))
        base, target, scale, floor = (float(data[key]) for key in ("base", "target", "scale", "minimum"))
        if not (1 <= player <= seats and int(data["id"]) > 0 and data["name"]
                and len(variants) == 3 and all(math.isfinite(v) for v in variants)
                and 0 < base < 180 and 0 < target < 180 and 0 < scale <= 2 and 0 < floor < 180):
            raise ValueError(f"J{player} invalid weapon data")
        # The QA scenario keeps one loadout. Select the native optical setting,
        # cap it at the hip FOV, then apply cg_fovScale and cg_fovMin.
        sequence = (2, 1, 0) if int(data["style"]) else (2, 1, 0, 1)
        selected = variants[sequence[int(data["select"]) % len(sequence)]]
        if not 0 < selected < 180 or abs(min(base, selected) - target) > .001:
            raise ValueError(f"J{player} incorrect weapon zoom selection")
        if selected < base - 0.1 and max(target * scale, floor) >= max(base * scale, floor) - .1:
            raise ValueError(f"J{player} configured limits hide weapon zoom")
        expected = (data["name"], max(base * scale, floor), max(target * scale, floor))
        if targets.setdefault(player, expected) != expected:
            raise ValueError(f"J{player} multiple weapon settings in a single-loadout run")
    return targets


def check(lines, seats, dof=True):
    gameplay = []
    for line in lines:
        if "LAN returning to lobby" in line:
            break
        gameplay.append(line)
    targets = weapon_targets(gameplay, seats)
    rows = list(records(gameplay))
    if {r["slot"] for r in rows} != set(range(1, seats)):
        raise ValueError("Missing or unexpected local players in ADS trace")
    for r in rows:
        if not (0 < r["fov"] < 180 and 0 < r["tx"] and 0 < r["ty"]
                and min(r["w"], r["h"]) > 0 and 1 <= r["view"] < seats):
            raise ValueError(f"Invalid projection at {r['t']} ms")
        if abs(r["ty"] - 0.75 * math.tan(math.radians(r["fov"]) / 2)) > 0.0001:
            raise ValueError(f"FOV mismatch at {r['t']} ms")
        for ps, z in (("ps", "z"), ("hostPs", "hostZ")):
            if not (0 <= r[ps] <= 1 and 0 < r[z] <= 1):
                raise ValueError(f"Invalid {ps}/{z} at {r['t']} ms")
            if r[ps] == 0 and r[z] != 1:
                raise ValueError(f"Stale shader constant {z} at {r['t']} ms")
    pixels = [r["tx"] / r["ty"] * r["h"] / r["w"] for r in rows]
    if max(pixels) - min(pixels) > 0.001:
        raise ValueError("Pixel aspect changed with zoom or viewport")
    yaw = [r["yaw"] for r in rows if r["slot"] == 1]
    if max(abs(math.remainder(v - yaw[0], 360)) for v in yaw) < 90:
        raise ValueError("Primary camera did not rotate at least 90 degrees")
    results = []
    for slot in range(1, seats):
        samples = [r for r in rows if r["slot"] == slot]
        idle = [r for r in samples if r["ps"] == r["hostPs"] == 0]
        own = [r for r in samples if r["ps"] == 1 and r["hostPs"] == 0]
        other = [r for r in samples if r["ps"] == 0 and r["hostPs"] == 1]
        if min(len(idle), len(own), len(other)) < 2:
            raise ValueError(f"J{slot+1} missing hip/guest/host samples "
                             f"({len(idle)}/{len(own)}/{len(other)})")
        for aimed, untouched, fov, z, near, player in (
                (own, other, "fov", "z", "near", slot + 1),
                (other, own, "hostFov", "hostZ", "hostNear", 1)):
            baseline = median(r[fov] for r in idle)
            zoomed = median(r[fov] for r in aimed)
            depth = median(r[near] for r in aimed)
            weapon = ""
            if player in targets:
                name, expected_hip, expected_ads = targets[player]
                if (abs(baseline - expected_hip) > 0.1
                        or any(abs(r[fov] - expected_ads) > 0.1 for r in aimed)):
                    raise ValueError(f"J{player} {name} expected FOV {expected_hip} -> {expected_ads}")
                weapon = f" {name}"
            elif not zoomed < baseline - 0.1:
                raise ValueError(f"J{player} unchanged FOV without matching weapon data")
            if any(r[z] >= 1 for r in aimed):
                raise ValueError(f"J{player} missing independent Z scale")
            if any(abs(r[fov] - baseline) > 0.1 for r in untouched):
                raise ValueError(f"J{player} FOV changed with another player")
            if dof:
                # RB_UsingDepthOfFieldFX needs a focus interval wider than one
                # unit. A scripted nearEnd of 1 can be present at rest. Require
                # that baseline before *any* zoom, plus an active viewmodel
                # interval while aiming if scene focus alone cannot prove ADS.
                resting = median(r[near] for r in idle)
                if not 0 <= resting <= 1 or any(abs(r[near] - resting) > .001 for r in untouched):
                    raise ValueError(f"J{player} near focus changed with another player")
                if player != 1:
                    if any(r["end"] > r["start"] + 1 for r in untouched):
                        raise ValueError(f"J{player} viewmodel focus inherited")
                    vm_active = all(r["end"] > r["start"] + 1 for r in aimed)
                else:
                    vm_active = False
                if depth <= 1 and not (player in targets and vm_active):
                    raise ValueError(f"J{player} inactive scene and weapon focus")
            if player != 1 or slot == 1:
                vm = (f", VM {median(r['start'] for r in aimed):.2f}/{median(r['end'] for r in aimed):.2f}"
                      if player != 1 else "")
                results.append(f"J{player}{weapon} FOV {baseline:.2f} -> {zoomed:.2f}, "
                               f"Z {median(r[z] for r in aimed):.3f}, near {depth:.2f}{vm}")
    return sorted(results)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("trace", type=Path)
    parser.add_argument("--seats", type=int, required=True, choices=(2, 3, 4))
    parser.add_argument("--dof-off", action="store_true",
                        help="Skip the near-focus assertion for r_dof_enable=0 runs")
    args = parser.parse_args()
    with args.trace.open(encoding="utf-8", errors="replace") as log:
        for summary in check(log, args.seats, not args.dof_off):
            print(summary)
    print("OK ADS" if not args.dof_off else "OK ADS (DOF excluded)")
