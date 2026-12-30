"""Withdraw real English PC voice banks, using independent temporary copies."""
import argparse
from pathlib import Path
import shutil
import tempfile
import time
import zipfile

from validate_provider_live import client, expect


def check(game, build, root):
    folder = root / "main_shared/english"
    folder.mkdir(parents=True)
    probe = root / "LocaleProbe.exe"
    dll = root / "NexoBO1/BO1-Languages.dll"
    dll.parent.mkdir()
    shutil.copyfile(build.parent / "bin" / dll.name, dll)
    shutil.copyfile(build / "Release" / probe.name, probe)
    banks = {}
    for i in range(15):
        leaf = f"localized_English_iw{i:02}.iwd"
        banks[i] = folder / leaf
        source = next((game / d / leaf for d in ("main", "main/english", "main_shared",
                      "main_shared/english") if (game / d / leaf).is_file()), None)
        if source is None:
            raise FileNotFoundError(f"English retail fixture requires {leaf}")
        shutil.copyfile(source, banks[i])

    def sample(index, prefix):
        with zipfile.ZipFile(banks[index]) as archive:
            return next(n for n in archive.namelist()
                        if prefix in n.lower() and n.lower().endswith(".wav"))

    mp = sample(2, "vox/mpl/nva/")
    theater = sample(5, "zombie_theater/plr2/")
    der_riese = sample(13, "wawzmb/zombie_derriese/plr1/")
    moon_start = sample(9, "zombie_moon/plr0/")
    # Pick cues in a different part of each multi-volume cast when possible.
    affected = {6: sample(6, "zombie_cosmodrome/plr0/"),
                7: sample(7, "zombie_coast/plr1/"),
                8: sample(8, "zombie_temple/plr2/"),
                9: sample(10, "zombie_moon/plr2/"), 10: moon_start, 11: moon_start,
                13: sample(14, "wawzmb/zombie_shino/plr3/"),
                14: sample(13, "wawzmb/zombie_shino/plr0/")}
    with client(probe, dll) as ask:
        def mask(force=0):
            return int(ask(f"speech 0 {force}"))

        def has(path):
            return int(ask(f"clip 0 0 {path}").split()[0])

        expect(mask, 1, "English banks in main_shared/english", 120)
        for path in sorted({mp, theater, der_riese, *affected.values()}):
            expect(lambda: has(path), 1, "retail cue " + path)
        for i in [*range(1, 6), *affected]:
            p = banks[i]
            held = root / p.name
            p.rename(held)
            mask(1)
            if i < 6:
                # A temporary withdrawal during reindexing is insufficient.
                until = time.monotonic() + 1
                while time.monotonic() < until:
                    if mask():
                        raise AssertionError(f"published incomplete set without {p.name}")
                    time.sleep(.05)
                print("PASS rejected missing " + p.name, flush=True)
            else:
                expect(mask, 1, "base available without " + p.name, 30)
                expect(lambda: has(affected[i]), 0, "withhold partial cast " + p.name)
                expect(lambda: has(der_riese if i != 13 else theater), 1, "other cast retained")
            held.rename(p)
            mask(1)
            expect(mask, 1, "restored base after " + p.name, 90)
            if i in affected:
                expect(lambda: has(affected[i]), 1, "restored cast " + p.name, 90)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("build", type=Path, help="Win32 languages CMake build directory")
    parser.add_argument("--scratch", type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="bo1-voices-", dir=args.scratch) as tmp:
        check(args.game.resolve(), args.build.resolve(), Path(tmp).resolve())
