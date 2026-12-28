"""Check the isolated NEXO D3D9 SMAA probes, allowing concatenated logs."""
import argparse
import re
from pathlib import Path

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("log", type=Path)
parser.add_argument("--pid", type=int, required=True)
parser.add_argument("--slots", type=int, choices=range(1, 5), default=1)
mode = parser.add_mutually_exclusive_group()
mode.add_argument("--menu", action="store_true")
mode.add_argument("--msaa", type=int, choices=(2, 4, 8, 16),
                  help="Verify actual multisample scene descriptors in the hardware AA run")
mode.add_argument("--cameras", action="store_true",
                  help="Also verify the NEXO_QA_ALL_CAMERAS motion and still-frame probes")
args = parser.parse_args()


def camera_probes(lines, slots):
    """Pair a pan with its own readback, never a later periodic GPU sample."""
    phase = scene = -1
    render = pending = start = still = None
    depth = r"-?\d+(?:\.\d+)?(?:e[+-]?\d+)?"
    pans = {}
    for index, line in enumerate(lines):
        parts = line.split(maxsplit=2)
        if len(parts) != 3:
            continue
        msg = parts[2]
        if msg.startswith("SMAA scene stage"):
            match = re.fullmatch(r"SMAA scene stage=(\d+) frames=(\d+) ms=(\d+)", msg)
            if not match or int(match[1]) != scene + 1 or min(map(int, match.group(2, 3))) <= 0:
                raise SystemExit(f"Invalid SMAA scene sequence at {line}")
            scene += 1
            if scene == 0:
                # Zombies can run the previous profile's AA during the full-screen intro.
                start = index + 1
        elif msg.startswith("Motion QA stage"):
            match = re.fullmatch(r"Motion QA stage=(\d+) enabled=([01]) quality=\d+ objects=[01]", msg)
            phase += 1
            if not match or int(match[1]) != phase or int(match[2]) != int(phase != 3):
                raise SystemExit(f"Invalid motion sequence or Off state at {line}")
        elif msg.startswith("Motion rendered"):
            match = re.match(r"Motion rendered slot=(\d+) n=\d+ (\d+)x(\d+) ", msg)
            if not match or int(match[1]) >= slots or phase == 3 or pending is not None:
                raise SystemExit(f"Unexpected render or missing pan readback at {line}")
            render = tuple(map(int, match.groups()))
        elif msg.startswith("QA camera pan"):
            match = re.fullmatch(r"QA camera pan slot=(\d+) dot=(-?\d+\.\d+)", msg)
            if not match or not -1 <= float(match[2]) < 0.999995:
                raise SystemExit(f"Invalid camera rotation at {line}")
            slot = int(match[1])
            if not render or render[0] != slot or slot in pans or pending is not None or still is not None:
                raise SystemExit(f"Unmatched or duplicate camera at {line}")
            # The benchmark pans the seats after re-enabling motion in stage 4.
            # A camera cut in a menu or intro cannot certify a split viewport.
            if phase >= 4:
                pending = slot
        elif msg.startswith("Motion GPU"):
            match = re.fullmatch(r"Motion GPU slot=(\d+) vectors=(\d+) changed=(\d+) alpha=0 invalid=0"
                                 rf" floatz={depth}\.\.{depth}", msg)
            if not match or not render or phase == 3:
                raise SystemExit(f"Invalid motion readback or changed alpha at {line}")
            slot, vectors, changed = map(int, match.groups())
            if render[0] != slot or max(vectors, changed) > render[1] * render[2]:
                raise SystemExit(f"Motion readback does not match viewport at {line}")
            if pending is not None:
                if slot != pending or min(vectors, changed) <= 0:
                    raise SystemExit(f"Missing vectors or changed pixels for camera {pending} at {line}")
                pans[slot] = render[1:]
                pending = None
            render = None
        elif msg.startswith("QA still frame"):
            if (still is not None or pending is not None or phase != 6 or scene != 5
                    or msg != f"QA still frame seats={slots} AA=4 MSAA=1"):
                raise SystemExit(f"Unexpected still frame or incomplete scene at {line}")
            still = index
    if start is None or still is None or phase != 6 or scene != 5 or not lines[-1].endswith(" shutdown"):
        raise SystemExit("Missing still frame, complete QA cycle or final shutdown")
    missing = set(range(slots)) - pans.keys()
    if missing:
        raise SystemExit(f"Missing camera pans with GPU readback after motion re-enable {sorted(missing)}")
    return lines[start:still], pans


lines = [s for s in args.log.read_text(errors="replace").splitlines() if s.startswith(f"{args.pid} ")]
if not lines or not any(s.endswith(" shutdown") for s in lines):
    raise SystemExit("Missing trace or incomplete shutdown")
if any("SMAA disabled" in s for s in lines):
    raise SystemExit("Renderer fell back to Off")
if args.msaa:
    # Read the D3D9 scene surface description, independently of the requested dvar.
    surfaces = {}
    for line in lines:
        if "Hardware AA slot=" in line:
            sample = re.search(r"Hardware AA slot=(\d+) samples=(\d+) view=(\d+)x(\d+)$", line)
            if not sample:
                raise SystemExit(f"Malformed surface descriptor at {line}")
            slot, count, w, h = map(int, sample.groups())
            if slot in surfaces or min(w, h) <= 0 or count != args.msaa:
                raise SystemExit(f"Wrong surface or sample count at {line}")
            surfaces[slot] = (w, h)
        if "SMAA GPU test" in line or re.search(r"SMAA \d+ active:", line):
            raise SystemExit(f"SMAA also active during MSAA at {line}")
    still = [s for s in lines if "QA still frame" in s]
    if (set(surfaces) != set(range(args.slots)) or len(still) != 1
            or not still[0].endswith(f"QA still frame seats={args.slots} AA=0 MSAA={args.msaa}")
            or not lines[-1].endswith(" shutdown")):
        raise SystemExit("Incomplete MSAA coverage, incorrect still frame or missing shutdown")
    print("PASS hardware MSAA", args.msaa, "surfaces", sorted(surfaces.items()))
elif args.menu:
    choices = [tuple(map(int, m.groups())) for line in lines
               if (m := re.search(r"SMAA QA mode=(\d) cap=(\d) slider=(\d)", line))]
    if choices != [(i, 4, int(i in (2, 4))) for i in range(5)] or not any("SMAA settings PASS" in s for s in lines):
        raise SystemExit(f"Invalid selector or sharpness visibility {choices}")
    stock = [int(m[1]) for line in lines if (m := re.search(r"AA stock PASS count=(\d+)", line))]
    samples = [int(m[1]) for line in lines if (m := re.search(r"AA roundtrip mode=0 samples=(\d+)", line))]
    accepted = any(re.search(r"AA commit mode=4 sharp=\d+\.\d+ samples=1$", line) for line in lines)
    if stock not in ([4], [5]) or samples != [2, 1] or not accepted or not any(
        s.endswith("AA dialog cancel PASS") for s in lines
    ):
        raise SystemExit("Missing stock choices, cancel, Ultra commit or return through MSAA 2x to Off")
    print("PASS graphics menu", choices, "stock", stock[0], "Ultra -> MSAA 2x -> Off")
else:
    if args.cameras:
        lines, pans = camera_probes(lines, args.slots)
    seen = set()
    frames = {}
    for line in lines:
        if "SMAA GPU test" not in line:
            continue
        probe = re.search(r"SMAA GPU test slot=(\d+) q=(\d+) size=(\d+)x(\d+) frame=(\d+) edges=(\d+)"
                          r" weights=(\d+) history=(\d+) pair=(\d+) output=(\d+)$", line)
        if not probe:
            raise SystemExit(f"Malformed SMAA readback at {line}")
        slot, q, w, h, frame, edges, weights, history, pair, output = map(int, probe.groups())
        if min(w, h, edges, weights, output) <= 0 or (q >= 3 and pair <= 0):
            raise SystemExit(f"Empty mask, spatial pair or output at {line}")
        if not (0 <= slot < args.slots and 1 <= q <= 4):
            raise SystemExit(f"Unexpected view or quality at {line}")
        if args.cameras and (pans[slot] != (w, h) or (slot, q) in seen):
            raise SystemExit(f"Camera viewport mismatch or duplicate sample at {line}")
        if history != int(q in (2, 4)):
            raise SystemExit(f"Incorrect history at {line}")
        # QA samples each preset once per local player, on its first eligible
        # frame. A per-view read of the setting used to split a frame in MP.
        if frames.setdefault(q, frame) != frame:
            raise SystemExit(f"Views disagree on first sampled frame at {line}")
        seen.add((slot, q))
    required = {(i, q) for i in range(args.slots) for q in range(1, 5)}
    if required - seen:
        raise SystemExit(f"Missing slot and quality pairs {sorted(required - seen)}")
    if args.cameras:
        print("PASS camera pans", sorted(pans.items()), "motion Off/On, still AA=4 MSAA=1")
    print("PASS SMAA GPU", sorted(required), "frames", sorted(frames.items()))
