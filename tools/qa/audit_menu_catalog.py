"""Audit BO1 background menu catalogs. No menu script is executed by this tool."""
import argparse
from collections import defaultdict
import csv
import json
import math
from pathlib import Path
import re
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import compile_text as source


def audit(paths, locale="es-419", catalogs=None):
    if catalogs is None:
        catalogs = {tag: source.load(source.SOURCE / (tag + ".json"))
                    for tag in source.LOCALES.values()}
    active = catalogs[locale]
    pages, keys, operands, names = set(), set(), set(), set()
    missing, overflow, untranslated, tiny = set(), set(), set(), set()
    measured = expressions = dynamic = candidate_count = shared = baselines = 0
    candidate_overflow = set()
    split_rows = defaultdict(lambda: (set(), set()))
    collisions = set()
    paired_rows = 0
    by_menu = defaultdict(lambda: {"files": set(), "keys": set(), "expressions": 0,
                                   "dynamic": 0, "measurements": 0, "overflows": 0,
                                   "candidates": 0, "candidate_overflows": 0})
    for path in paths:
        with path.open(encoding="utf-8", errors="replace") as handle:
            rows = csv.DictReader(handle, delimiter="\t", quoting=csv.QUOTE_NONE)
            ids = set()
            for row in rows:
                kind, label = row["kind"], row["key"]
                menu, item = row["menu"], int(row["item"])
                idx = int(row["id"])
                if kind == "page":
                    if idx in ids or not menu:
                        raise ValueError(f"{path} invalid page {idx}")
                    ids.add(idx)
                    names.add(menu)
                    pages.add((path.name, idx, menu))
                    by_menu[menu]["files"].add(path.name)
                    continue
                if (path.name, idx, menu) not in pages:
                    raise ValueError(f"{path} row without page {idx}")
                if row.get("shared") == "1":
                    # Pair only native caption/selector rectangles in the same
                    # image and page. Repeated alternatives are not siblings.
                    group = (path.name, idx, menu, row["y"], row["h"])
                    left = float(row["x"])
                    right = left + float(row["w"])
                    if not math.isfinite(left) or not math.isfinite(right) or right <= left:
                        raise ValueError(f"{path} invalid shared cell {menu} {item}")
                    split_rows[group][row["type"] != "1"].add((left, right))
                expressions += kind == "expression"
                dynamic += kind == "dynamic"
                page = by_menu[menu]
                if kind in ("expression", "dynamic"):
                    page["expressions" if kind == "expression" else "dynamic"] += 1
                if label.startswith("@"):
                    key = label[1:].upper()
                    # RPN contains non-localized identifiers too, e.g. dvar names.
                    if kind == "operand" and key not in active:
                        operands.add(key)
                        continue
                    keys.add(key)
                    page["keys"].add(key)
                    if not row["text"]:
                        missing.add((menu, key, "runtime"))
                elif kind in ("choice", "literal") and re.search("[a-zA-Z]{3}", label):
                    if label not in ("cinematicsubtitle", "NOT USING CINEMATIC_SUBTITLES"):
                        if label == row["text"] and "#" + label not in active:
                            untranslated.add((menu, label))
                fit = float(row["fit"])
                if not fit:
                    continue
                w, h, tw, th, pad = (float(row[k]) for k in ("w", "h", "width", "height", "padding"))
                if not all(math.isfinite(x) for x in (w, h, tw, th, pad, fit)) or fit < 0:
                    raise ValueError(f"{path} invalid metrics {menu} {item}")
                if tw <= 0 or th <= 0:
                    continue
                outside = tw + 2 * pad > w + .11 or th > h + .01
                shared += row.get("shared") == "1"
                if row.get("baseline"):
                    baselines += 1
                    y = float(row["baseline"])
                    outside |= not th - .01 <= y <= h + .01
                if fit < .16 and fit < .75 * float(row["scale"]):
                    tiny.add((menu, label))
                # A constant is only a possible value of the expression.
                # Measure it separately without assuming the branch is taken.
                if kind == "operand":
                    candidate_count += 1
                    page["candidates"] += 1
                    if outside:
                        candidate_overflow.add((menu, item, label))
                        page["candidate_overflows"] += 1
                    continue
                measured += 1
                page["measurements"] += 1
                if outside:
                    overflow.add((menu, item, label))
                    page["overflows"] += 1
            if not ids or ids != set(range(max(ids)+1)):
                raise ValueError(f"{path} missing pages")
    for group, (captions, selectors) in split_rows.items():
        if len(captions) != 1 or len(selectors) != 1:
            continue
        paired_rows += 1
        if next(iter(captions))[1] > next(iter(selectors))[0] + .01:
            collisions.add(group)
    # Some RPN constants are halves of a key. Check the authored combinations
    # in every pack and report them separately from observed runtime lookups.
    composed, fragments = set(), {}
    for token in sorted(operands):
        if token.startswith(("MENU_LEVEL_", "MENU_ZOMBIE", "WAW_MENU_ZOMBIE_")):
            variants = [token + ending for ending in ("_CAPS", "_DESC")]
        elif token == "MPUI_CONTRACT_CATEGORY":
            variants = [token + str(n) + "_CAPS" for n in range(1, 4)]
        elif token == "MPUI_CONTRACT_CATEGORY_DESC":
            variants = [token + str(n) for n in range(1, 4)]
        elif token.startswith("_") or token.endswith("_"):
            matches = sum(k.endswith(token) if token.startswith("_") else k.startswith(token)
                          for k in active)
            if matches:
                fragments[token] = matches
                operands.remove(token)
            continue
        else:
            continue
        composed.update(variants)
        operands.remove(token)
    # A populated graphics selector can already contain its localized value.
    # Match the actual source string, not just a guess about the language.
    translated_choices = {v for k, v in active.items() if k.startswith("#") and k[1:] != v}
    localized = {(m, value) for m, value in untranslated if value in translated_choices}
    for key in keys | composed:
        for tag, table in catalogs.items():
            if not table.get(key):
                missing.add(("catalog", key, tag))
    details = {name: dict(row, files=sorted(row["files"]), keys=sorted(row["keys"]))
               for name, row in sorted(by_menu.items())}
    return dict(locale=locale, files=len(paths), pages=len(pages), names=len(names), unique_keys=len(keys),
                catalog_count=len(catalogs), shared_cells=shared, baselines=baselines,
                paired_rows=paired_rows, collisions=sorted(collisions),
                measurements=measured, dynamic_fields=dynamic,
                expressions=expressions, missing=sorted(missing), overflow=sorted(overflow),
                inspect_small=sorted(tiny), inspect_literals=sorted(untranslated - localized),
                localized_literals=sorted(localized), composed_keys=sorted(composed),
                fragments=fragments, candidate_measurements=candidate_count,
                candidate_overflow=sorted(candidate_overflow),
                inspect_operands=sorted(operands), menus=sorted(names), detail=details)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("catalogs", type=Path, nargs="+", help="TSV files from a single game language")
    cli.add_argument("--locale", choices=sorted(source.LOCALES.values()), default="es-419")
    cli.add_argument("--json", type=Path)
    cli.add_argument("--strict", action="store_true",
                     help="Fail on unusually small labels and unresolved literals or expression tokens")
    args = cli.parse_args()
    if len({p.name for p in args.catalogs}) != len(args.catalogs):
        cli.error("Input catalog names must be distinct")
    report = audit(args.catalogs, args.locale)
    if args.json:
        args.json.write_text(json.dumps(report, ensure_ascii=False, indent=2)+"\n", encoding="utf-8")
    print({k: len(v) if isinstance(v, (list, dict)) else v for k, v in report.items()})
    if (not report["measurements"] or not report["unique_keys"] or report["missing"] or
            report["overflow"] or report["candidate_overflow"] or report["collisions"]):
        raise SystemExit(1)
    if args.strict and any(report[k] for k in ("inspect_small", "inspect_literals", "inspect_operands")):
        raise SystemExit(1)
