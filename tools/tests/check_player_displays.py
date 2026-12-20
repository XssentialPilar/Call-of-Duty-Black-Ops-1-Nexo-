"""Validate one NEXO_QA_DISPLAYS playback and its unmodified D3D9 captures."""
import argparse
from collections import defaultdict
from pathlib import Path
import re
import struct


def require(value, message):
    if not value:
        raise ValueError(message)


def verify(folder, pid, mode, live):
    seats = 2 if mode == "zm" else 4
    path = folder / ("puente-sp.log" if mode == "zm" else "puente-mp.log")
    trace = "\n".join(row for row in path.read_text("utf-8", errors="replace").splitlines()
                      if row.startswith(f"{pid} "))
    for item in ("DOF missing-target fallback OK", "Player Display live routing OK", "shutdown",
                 "Choose display J2", "Choose display J1"):
        require(item in trace, f"Missing {item}")
    for item in ("FAIL", "Host window move failed", "Display unavailable", "device lost on present"):
        require(item not in trace, item)
    frames = []
    for row in re.findall(r"Routing J(\d+) display=(\d+) group=(\d+) rank=(\d+) total=(\d+) "
                          r"rect=(\d+),(\d+),(\d+),(\d+)", trace):
        entry = tuple(map(int, row))
        if entry[0] == 1:
            frames.append([])
        frames[-1].append(entry)
    require(len(frames) >= 4, "Too few changes")
    signatures = []
    for frame in frames:
        require([r[0] for r in frame] == list(range(1, seats+1)), "Seat dropped or repeated")
        groups = defaultdict(list)
        for seat, display, group, rank, total, x, y, w, h in frame:
            require(w*h > 0 and rank == len(groups[display]), "Bad geometry or rank")
            for _, _, l, t, r, b in groups[display]:
                require(l >= x+w or t >= y+h or r <= x or b <= y, "Overlapping views")
            groups[display].append((group, total, x, y, x+w, y+h))
        for idx, rects in enumerate(groups.values()):
            require(all(g == idx and total == len(rects) for g, total, *_ in rects), "Wrong group")
            area = sum((r-l)*(b-t) for _, _, l, t, r, b in rects)
            require(area == max(a[4] for a in rects)*max(a[5] for a in rects), "Gap in output")
        signatures.append(tuple(len(rects) for rects in groups.values()))
    require(frames[0] == frames[-1] and signatures[0] == (seats,), "Initial layout not restored")
    require((seats-1, 1) in signatures, "Guest did not move")
    if seats == 4:
        require((1, 3) in signatures and ((2, 2) if live else (2, 1, 1)) in signatures, "MP regrouping failed")
    photos = {}
    for file in folder.glob(f"output-{pid}-*-*.png"):
        with file.open("rb") as stream:
            header = stream.read(24)
        require(header[:8] == b"\x89PNG\r\n\x1a\n", f"Invalid {file}")
        key = tuple(map(int, file.stem.split("-")[-2:]))
        photos[key] = struct.unpack(">II", header[16:])
    require(all((idx, 0) in photos for idx in range(1, 10)), "Missing main photos")
    require(all((idx, 1) in photos for idx in (4, 5, 6, 7)), "Missing guest photos")
    presents = re.findall(r"Output (\d+) photo=(\d+) Present=(\w+)", trace)
    require(presents and all(int(result, 16) == 0 for _, _, result in presents), "Present failed")
    if live:
        dst = next(frame[1][1] for frame in frames if frame[0][1] != frame[1][1])
        require(f"Output visible=1 monitor={dst} " in trace, "No visible guest output")
        require(f"Host window display={dst} visible=1" in trace, "Host never moved")
        require(f"Host window display={frames[0][0][1]} visible=0" in trace, "Host never returned")
        info = re.search(rf"Display {dst} .* (\d+)x(\d+)", trace)
        require(info and photos[5, 1] == tuple(map(int, info.groups())), "Guest output size")
        require(photos[8, 0] == photos[5, 1] or photos[8, 0] == photos[1, 0], "Host output size")
        require(any(r[0][1] == dst and r[1][1] == frames[0][0][1] for r in frames), "Reverse routing")
        require(photos[10, 0] == photos[8, 0] and (10, 1) in photos, "Reverse output size")
    print(mode, pid, signatures, len(photos), "captures,", len(presents), "Present checks OK")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("folder", type=Path)
    parser.add_argument("pid", type=int)
    parser.add_argument("mode", choices=("zm", "mp"))
    parser.add_argument("--live", action="store_true")
    args = parser.parse_args()
    verify(args.folder, args.pid, args.mode, args.live)
