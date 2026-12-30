"""Regression checks for paired menu cells, conditional values and baselines."""
import csv
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from audit_menu_catalog import audit


class Geometry(unittest.TestCase):
    def measure(self, **overrides):
        page = dict(id=0, menu="popup_team_settings", item=-1, type=-1, kind="page")
        caption = dict(page, item=1, type=1, kind="key", key="@LABEL", text="Equipo",
                       x=5, y=10, w=90, h=17, scale=.3, fit=.3, width=65, height=13,
                       padding=3, baseline=15, shared=1)
        value = dict(caption, item=2, type=10, kind="operand", key="@OPTION",
                     text="Todos", x=95, w=110, width=70, padding=16)
        value.update(overrides)
        with TemporaryDirectory() as folder:
            path = Path(folder) / "catalog.tsv"
            with path.open("w", encoding="utf-8", newline="") as fp:
                w = csv.DictWriter(fp, fieldnames=list(caption), delimiter="\t")
                w.writeheader()
                w.writerows([page, caption, value, value])
            return audit([path], catalogs={"es-419": {"LABEL": "Equipo", "OPTION": "Todos"}})

    def test_touching_cells_and_conditional_siblings(self):
        result = self.measure()
        self.assertEqual(result["paired_rows"], 1)
        self.assertFalse(result["collisions"])
        self.assertFalse(result["candidate_overflow"])
        self.assertFalse(self.measure(y=27, x=80)["collisions"])

    def test_detects_overlap_even_if_each_string_fits(self):
        result = self.measure(x=92)
        self.assertTrue(result["collisions"])
        self.assertFalse(result["overflow"])
        self.assertFalse(result["candidate_overflow"])

    def test_misaligned_baseline_even_when_height_fits(self):
        for y in (12, 18):
            with self.subTest(baseline=y):
                self.assertTrue(self.measure(baseline=y)["candidate_overflow"])

    def test_reserves_arrows_and_checks_small_candidates(self):
        self.assertTrue(self.measure(width=82)["candidate_overflow"])
        self.assertTrue(self.measure(fit=.14)["inspect_small"])
        self.assertFalse(self.measure(scale=.14, fit=.14)["inspect_small"])


if __name__ == "__main__":
    unittest.main()
