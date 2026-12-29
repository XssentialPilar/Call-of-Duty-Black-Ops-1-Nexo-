"""Compare NEXO dictionaries against a local English T5 installation.

Outputs only counts and optional identifiers, never original game texts.
A structural pass is not a language-quality or in-game visual review.
"""
import argparse
import re
import sys
import struct
import zlib
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import compile_text as packs

LIMIT = 8 * 1024 * 1024
SIGNATURE = b"IWffu100\xd9\x01\0\0"
ENTRY = re.compile(
    rb"(?:\xff{8}([^\x00\xff][^\x00]{0,2047}|)\x00|(.{3}\x80)\xff{4})([A-Z0-9_-]{3,127})\x00",
    re.DOTALL,
)


def caption(name):
    return "_VOX_" in name or name.startswith(("SUBTITLES_", "VIDSUBTITLES_"))


def localized_entries(data):
    """Read only XAssetList runs of type 23, validating back references."""
    if len(data) < 52 or int.from_bytes(data[:4], "little") != len(data)-36:
        raise ValueError("invalid XFile header")
    scripts, string_ptr, count, ptr = struct.unpack_from("<4I", data, 36)
    if count > 50000 or scripts > 65535 or (count and ptr != 0xffffffff):
        raise ValueError("invalid localized asset count")
    pos = 52 + 4*scripts
    if pos > len(data) or (scripts and (string_ptr != 0xffffffff or data[52:pos] != b"\xff"*(4*scripts))):
        raise ValueError("invalid script strings")
    for _ in range(scripts):
        pos = data.index(0, pos) + 1
    end = pos + 8*count
    if end > len(data):
        raise ValueError("truncated asset table")
    found = []
    cursor = end
    expect_here = True
    for asset, marker in struct.iter_unpack("<II", data[pos:end]):
        if asset > 127 or marker != 0xffffffff:
            raise ValueError("invalid asset type or marker")
        if asset != 23:
            expect_here = False
            continue
        match = ENTRY.match(data, cursor) if expect_here else ENTRY.search(data, cursor)
        if not match or b"_" not in match[3]:
            raise ValueError("invalid type 23 entry")
        cursor = match.end()
        found.append(match)
        expect_here = True
    if not found:
        return []
    origin = found[0].start()
    rows = [(m.start()-origin-i*8, m[3].decode("ascii"), m[1],
             int.from_bytes(m[2], "little") - 0x80000001 if m[2] else None)
            for i, m in enumerate(found)]
    base = ((pos-52+3) & ~3) + count*8
    values = {x: (k, v) for x, k, v, _ in rows if v is not None}
    if origin != end:
        # Other assets may consume virtual bytes before the first XString.
        # Intersect candidate bases rather than using file-specific constants.
        candidates = None
        for x, _, _, alias in rows:
            if alias is None:
                continue
            if candidates is None:
                candidates = {alias-v for v in values if v < x and alias >= v}
            else:
                candidates = {c for c in candidates if alias-c < x and alias-c in values}
            if not candidates:
                raise ValueError("invalid alias target")
        if candidates:
            if len(candidates) != 1:
                candidates = {c for c in candidates if c % 4 == 0}
            if len(candidates) != 1:
                raise ValueError("ambiguous virtual stream")
            base, = candidates
    names = {x+len(v)+1: (k, v) for x, (k, v) in values.items()}
    result = []
    for x, key, value, alias in rows:
        shared = alias is not None
        if shared:
            offset = alias-base
            if offset >= x:
                raise ValueError("forward string reference " + key)
            if offset in values:
                source, value = values[offset]
            elif offset in names and key.startswith("MENU_RANK_") and key.endswith("_CAPS"):
                source, value = names[offset]
                value = value.upper()
            else:
                raise ValueError("unresolved alias " + key)
            if caption(source) != caption(key):
                raise ValueError("caption and interface alias mismatch " + key)
        result.append((key, value, shared))
    return result


def extract_one(file, subtitles=None):
    with file.open("rb") as fp:
        raw = fp.read(LIMIT + 1)
    if len(raw) > LIMIT or not raw.startswith(SIGNATURE):
        raise ValueError("unsupported container")
    stream = zlib.decompressobj()
    data = stream.decompress(raw[len(SIGNATURE):], LIMIT + 1)
    if not stream.eof or len(data) > LIMIT:
        raise ValueError("invalid stream")
    tail = stream.unused_data
    if tail and (len(tail) > 31 or len(raw) % 32 or any(tail)):
        raise ValueError("unexpected trailing data")
    rows = {}
    for key, value, _ in localized_entries(data):
        if not value:
            continue
        if caption(key):
            if subtitles is not None:
                subtitles[key][file.name] = value.decode("cp1252")
        else:
            rows[key] = value.decode("cp1252")
    return rows


def extract(directory, subtitles=None):
    refs = defaultdict(dict)
    skipped = []
    for file in sorted(directory.glob("*.ff")):
        try:
            pairs = extract_one(file, subtitles)
        except (OSError, zlib.error, ValueError) as exc:
            skipped.append((file.name, str(exc)))
            continue
        for name, value in pairs.items():
            refs[name][file.name] = value
    # Patch data takes precedence at runtime. The SP rank labels can be
    # aliases to mixed-case MP text with dynamic name and level arguments.
    selected = {k: next((v for f, v in variants.items() if "patch" in f),
                        next(iter(variants.values()))) for k, variants in refs.items()}
    for key, value in selected.items():
        if key.startswith("MENU_RANK_") and value in selected:
            selected[key] = selected[value].upper()
    return selected, skipped


def verify_captions(source, originals, strict):
    """Verify IDs, tag pairs, censor variants and authored hard breaks."""
    available = packs.subtitle_packs(source)
    absent = sorted(packs.SUB_TAGS - available.keys())
    print("Dialogue keys", len(originals), "packs", len(available), "absent", absent)
    failed = strict and bool(absent)

    def censor_marks(text):
        return [run for run in re.findall(r"[$#@&*%^?!]{3,}", text)
                if re.search(r"[$#@&*%]", run)]

    for tag, table in available.items():
        bad = set(originals.keys() ^ table.keys())
        for key in table.keys() & originals.keys():
            text = packs.CUE.fullmatch(table[key])[2]
            if not any(value.count("\n") == text.count("\n") and
                       censor_marks(value) == censor_marks(text)
                       for value in originals[key].values()):
                bad.add(key)
        print(tag, "verified dialogue", len(table.keys() - bad), "invalid", len(bad))
        if bad:
            print("Check dialogue", sorted(bad)[:12])
            failed = True
    return not failed


def verify_ui():
    src = ROOT / "engine/overlay/src"
    for name, columns in (("win32/bo1_menu_words.inc", 1), ("win32/bo1_track_text.inc", 1),
                          ("win32/bo1_language_labels.inc", 1), ("ui/bo1_profile_translations.inc", 14)):
        s = (src / name).read_text(encoding="ascii").split("};\nstatic constexpr struct MenuTerm")[0]
        rows = 0
        for line in s.splitlines():
            if not line.strip().startswith('{"'):
                continue
            cells = re.findall(r'"((?:[^"\\]|\\.)*)"', line)
            if len(cells) != columns or not all(cells):
                raise ValueError(f"{name}: incomplete row {rows}")
            if len({tuple(packs.FMT.findall(cell)) for cell in cells}) != 1:
                raise ValueError(f"{name}: arguments differ in row {rows}")
            rows += 1
        if not rows:
            raise ValueError(f"{name}: no UI labels")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("zone", type=Path, help="Local zone/English folder")
    parser.add_argument("--caption-keys", type=Path,
                        help="Create nexo-qa-subtitles.keys for in-engine dialogue wrapping tests")
    parser.add_argument("--missing", type=Path, help="Write private list of missing identifiers")
    parser.add_argument("--source", type=Path, default=packs.SOURCE)
    parser.add_argument("--strict", action="store_true", help="Reject unreadable files or uncovered keys")
    args = parser.parse_args()
    if not args.zone.is_dir():
        parser.error("Expected an English language zone folder")
    verify_ui()
    subtitles = defaultdict(dict)
    refs, skipped = extract(args.zone, subtitles)
    if not refs:
        parser.error("No usable English text found")
    print("Zone files", len(list(args.zone.glob("*.ff"))), "identifiers", len(refs), "skipped", len(skipped))
    for file, message in skipped[:10]:
        print(file, message)
    all_missing = set()
    keys = None
    failed = not verify_captions(args.source, subtitles, args.strict)
    for lang, locale in packs.LOCALES.items():
        table = packs.load(args.source / (locale + ".json"))
        if keys is None:
            keys = table.keys()
        if keys != table.keys() or any(caption(key) for key in table if not key.startswith("#")):
            raise ValueError(f"{locale}: mismatched keys or mixed subtitles")
        missing = refs.keys() - table.keys()
        wrong = {k for k in refs.keys() & table.keys()
                 if packs.FMT.findall(refs[k]) != packs.FMT.findall(table[k])}
        unchanged = sum(refs[k] == table[k] for k in refs.keys() & table.keys())
        print(locale, "covered", len(refs) - len(missing), "missing", len(missing),
              "bad arguments", len(wrong), "same spelling (including names and symbols)", unchanged)
        if wrong:
            print("Mismatches", sorted(wrong)[:12])
            failed = True
        all_missing.update(missing | wrong)
    if args.caption_keys:
        dialogue = sorted(k for k in subtitles if not k.startswith("VIDSUBTITLES_"))
        if len(dialogue) != 3611 or skipped:
            parser.error("Incomplete dialogue fixture")
        with args.caption_keys.open("x", encoding="ascii", newline="\n") as output:
            for key in dialogue:
                print(key, file=output)
    if args.missing:
        with args.missing.open("x", encoding="ascii") as output:
            for key in sorted(all_missing):
                print(key, file=output)
    if failed or (args.strict and (skipped or all_missing)):
        raise SystemExit(1)


if __name__ == "__main__":
    main()
