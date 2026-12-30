"""Make a private review sheet from BO1 menu measurements and local language packs.

Run after validate_menu_sweep.py. One SP/MP pair is enough for semantic review.
Only authored text is included. Player data and evaluated dvars are not read.
The output includes the user's local English strings. Keep it outside the repo.
"""
import argparse
import csv
from pathlib import Path
import re

from check_game_text import extract, packs
from validate_menu_sweep import LOCALES


def cell(text):
    # Keep text cells inert if opened in a spreadsheet.
    clean = re.sub(r"[\x00-\x1f]", " ", text)
    return "'" + clean if clean.lstrip().startswith(("=", "+", "-", "@")) else clean


def collect(zones, root, sp, mp, output, port_terms=None):
    english, skipped = extract(zones)
    if skipped or not english:
        raise ValueError("Incomplete English source")
    english.update(packs.load(packs.SOURCE / "extra.en-US.json"))
    if port_terms:
        # The directory adapter has additional, compiled-in English labels.
        # The first column is the fallback, encoded as C octal escapes.
        source = port_terms.read_text(encoding="ascii")
        entries = re.findall(r'\{"(OPENBLOPS_[A-Z0-9_]+)",\s*\{\s*"((?:\\.|[^"\\])*)"', source)
        if not entries:
            raise ValueError("No directory labels found")
        import ast
        for key, raw in entries:
            english.setdefault(key, ast.literal_eval('b"' + raw + '"').decode("cp1252"))
    seen = set()
    with output.open("w", encoding="utf-8-sig", newline="") as stream:
        write = csv.writer(stream).writerow
        write(["Idioma", "Motor", "Menú", "Ítem", "Origen", "Clave", "Inglés", "Traducción",
               "Ancho de celda", "Ancho del texto", "Escala", "Fila compartida", "Margen libre"])
        for index, locale in LOCALES.items():
            table = packs.load(packs.SOURCE / (locale + ".json"))
            for mode, pid in (("SP/ZM", sp), ("MP", mp)):
                source = root / f"language-{pid}-{index:02d}.tsv"
                with source.open(encoding="utf-8") as handle:
                    for r in csv.DictReader(handle, delimiter="\t", quoting=csv.QUOTE_NONE):
                        raw = r["key"]
                        if not raw or r["kind"] not in ("key", "choice", "literal", "operand"):
                            continue
                        key = raw[1:].upper() if raw.startswith("@") else "#" + raw
                        if key not in table:
                            continue
                        original = raw if key.startswith("#") else english.get(key, "")
                        value = table[key]
                        if re.sub(r"[\x00-\x1f]", " ", value) != r["text"]:
                            raise ValueError(f"Stale menu capture {source.name} {key}")
                        context = (locale, mode, r["menu"], r["item"], r["kind"], key)
                        if context in seen:
                            continue
                        seen.add(context)
                        # An anchor with no width or a paragraph is not a fitted line.
                        space = ""
                        if float(r["fit"]) and float(r["width"]) > 0:
                            space = round(float(r["w"]) - float(r["width"]) - 2*float(r["padding"]), 2)
                        write([*context, cell(original), cell(value), r["w"], r["width"],
                               r["fit"], r["shared"], space])
    return len(seen)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("zones", type=Path, help="Local zone/English directory")
    cli.add_argument("root", type=Path, help="Isolated test directory")
    cli.add_argument("sp", type=int)
    cli.add_argument("mp", type=int)
    cli.add_argument("output", type=Path, help="Private review CSV")
    cli.add_argument("--port-terms", type=Path, help="Engine src/stringed/port_ui_translations.inc")
    print(collect(**vars(cli.parse_args())), "context rows")
