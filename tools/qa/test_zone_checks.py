"""Negative tests for the first-view and four-seat QA gates. No game files needed."""
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from compare_split_frames import compare
from validate_zone_run import review
from validate_zombies_picker import catalog, selection, verify


class TestZoneChecks(unittest.TestCase):
    def setUp(self):
        tmp = TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        logs = self.root / "BO1 Local/main"
        logs.mkdir(parents=True)
        self.file = self.root / "puente-mp.log"
        rows = []
        for pid in (10, 20):
            (logs / f"console_mp_{pid}.log").write_text(
                "Loaded fastfile 'en_mp_test' in 5 ms\nLoaded fastfile 'mp_test' in 50 ms\n"
                "CL_InitCGame:  2.00 seconds\nCould not load fx \"ref\"\nUnloaded fastfile 'mp_test'\n")
            events = [
                "preload waitMs=30 pending=0 committed=101", "playing mp_test state=0",
                "frames mp_test n=950 p50=18 p95=22 p99=24 max=46 over50=0",
                "present n=950 fps=50.00 avgMs=3.000 synced=950", "target=180 Hz size=1280x720 aa=1 vsync=1",
                *(f"pad slot={i} port={i} len=8 first=1 last=2" for i in range(4)),
                "D3D9 discard locks=5 uploads=3",
                "zone abcd restored=105 preloadHints=101 hintBytes=1100 firstView=1 readyHints=101 budgetBytes=1300",
                "shutdown",
            ]
            rows.extend(f"{pid} 100.00 {event}" for event in events)
        self.trace = "\n".join(rows)
        self.file.write_text(self.trace)

    def test_count_eligible_and_selected_separately(self):
        row = compare(self.root, "mp", "mp_test", [10], [20])["after"]["trials"][0]
        self.assertEqual(row["unresolved"]["fx"], ["ref"])
        self.assertEqual(row["texture_metrics"]["restored"], 105)
        self.assertEqual(row["texture_metrics"]["readyHints"], 101)

    def test_negative(self):
        for key, bad in [
            ("firstView=1", "firstView=0"), ("readyHints=101", "readyHints=100"),
            ("pending=0 committed=101", "pending=1 committed=100"),
            ("budgetBytes=1300", "budgetBytes=1099"), ("restored=105", "restored=100"),
            ("pad slot=3 port=3", "pad slot=3 port=0"), ("present n=950", "present n=500"),
            ("shutdown", "unloading"),
        ]:
            with self.subTest(key=key):
                self.file.write_text(self.trace.replace(key, bad))
                with self.assertRaises(ValueError):
                    compare(self.root, "mp", "mp_test", [10], [20])

    def test_legacy(self):
        self.file.write_text(self.trace.replace(" budgetBytes=1300", "").replace("Hints=101", "Hints=12")
                             .replace("preload waitMs=30 pending=0 committed=101", "connecting"))
        self.assertEqual(review(self.root, 20, "mp", ["mp_test"], "en")[0]["texture_metrics"]["readyHints"], 12)
        with self.assertRaises(ValueError):
            review(self.root, 20, "mp", ["mp_test"], "en", require_resident=True)

    def test_zombies_picker(self):
        packs = catalog()
        for name, mask in packs.items():
            with self.subTest(name=name):
                rows = [
                    "levels_zombie", f"DLC picker {name} packs={mask | 2}",
                    "SDL assigned host confirms with A", f"playing {name} state=0 subject=0",
                    *(f"binding OK player={i} model=pad" for i in range(1, 5))
                ]
                self.assertEqual(selection(rows, packs), name)
                for bad in (rows[1:], rows[:-1], rows + ["FAIL change map"],
                            rows[:1] + [f"DLC picker {name} packs=2"] + rows[2:],
                            rows[:2] + rows[3:], rows[:3] + ["playing zombie_theater state=0 "] + rows[4:]):
                    with self.assertRaises(ValueError):
                        selection(bad, packs)

    def test_partial_classics(self):
        packs = catalog()
        with self.assertRaisesRegex(ValueError, "full DLC catalog"):
            verify(self.root, [10], "en", all_dlc=True, partial_classics=True)
        for name in [*packs, "zombie_cod5_unknown"]:
            with self.subTest(name=name):
                rows = [
                    "levels_zombie", f"DLC picker {name} packs=122",
                    "SDL assigned host confirms with A", f"playing {name} state=0 subject=0",
                    *(f"binding OK player={i} model=pad" for i in range(1, 5))
                ]
                if packs.get(name) != 4:
                    with self.assertRaises(ValueError):
                        selection(rows, packs, partial_classics=True)
                    continue
                with self.assertRaises(ValueError):
                    selection(rows, packs)
                self.assertEqual(selection(rows, packs, partial_classics=True), name)
                for bad in (rows[:1] + [f"DLC picker {name} packs=126"] + rows[2:],
                            rows[1:], rows[:2] + rows[3:], rows[:-1], rows + ["FAIL change map"],
                            rows[:3] + ["playing zombie_moon state=0 "] + rows[4:]):
                    with self.assertRaises(ValueError):
                        selection(bad, packs, partial_classics=True)


if __name__ == "__main__":
    unittest.main()
