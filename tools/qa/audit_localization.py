"""Read-only T5 retail text inventory. No screenshots, profile, save or log data.

Parse the XAssetList before comparing parser coverage. Record references separately
from English-looking candidates. A binary string or a script constant is not proof
that text is visible. Never write an original game's contents to a release tree.
"""
from collections import Counter, defaultdict
from pathlib import Path
import argparse
import hashlib
import json
import re
import struct
import sys
import zipfile
import zlib

import check_game_text as game_text

ROOT = game_text.ROOT
ASSET = {21: "menus", 22: "menu", 23: "localized", 36: "raw", 37: "tables"}
HEADER = struct.Struct("<13I")
RAW = re.compile(rb"\xff\xff\xff\xff(.{4})\xff\xff\xff\xff([a-zA-Z0-9_. /\\(),+-]{1,220})\0", re.S)
TABLE = re.compile(rb"\xff\xff\xff\xff(.{8})\xff\xff\xff\xff\xff\xff\xff\xff([a-zA-Z0-9_. /\\(),+-]{1,220}\.csv)\0", re.S | re.I)
ALIAS = re.compile(rb"[\x80-\x8f](.{8})\xff\xff\xff\xff\xff\xff\xff\xff", re.S)
SCRIPT_REF = re.compile(rb'(?<!&)&\s*"@?([a-zA-Z0-9_~-]{2,127})"')
AT_REF = re.compile(rb"(?:\x00|\xff)@([a-zA-Z][a-zA-Z0-9_~-]{1,126})(?=\x00)")
REF = re.compile(rb"[A-Za-z][A-Za-z0-9]{1,23}_[A-Za-z0-9_~-]{1,101}")
DISPLAY = re.compile(
    rb'\b(iprintlnbold|iprintln|sethintstring|settext|setlocalizedstring|objective_add|objective_string|'
    rb'setwaypoint|sayall|sayteam|setplayernamestring|setactionslot|setclientdvar|setdvar|'
    rb'setgametypesetting|setmapcenter|announcement|println|setobjective|objective_current|'
    rb'setlabel|precacheitem|setcursorhint|setspectatorclient|setmenutext|setstatusicon)'
    rb'\s*\(([^;\r\n]{0,640})', re.I)
QUOTED = re.compile(rb'(?<![&\\])"((?:\\.|[^\\\r\n"]){1,256})"')
WORDS = re.compile(rb"[A-Za-z]{2,}")
VISIBLE = re.compile(rb"(?:\x00|\xff)([ -~]{3,255})(?=\x00)")
STR = re.compile(rb"(?i)(?<![a-zA-Z0-9_])(?:text|label|tooltip|localize|locstring|title)\s+[\x22']([^\x00\x22'\r\n]{1,210})[\x22']")
SIMPLE = {"gsc", "csc", "cfg", "csv", "txt", "str", "menu", "script", "atr", "def"}
# All paths are read as bytes. No extraction to disk, execution, DLL loading or
# game startup. Limits cover the largest NEXO PC test zone and cap malformed data.
ZONE_LIMIT = 384 * 1024 * 1024
TEXT_LIMIT = 8 * 1024 * 1024


def inflate(raw, limit):
    stream = zlib.decompressobj()
    data = stream.decompress(raw, limit + 1)
    if not stream.eof or len(data) > limit:
        raise ValueError("invalid size or incomplete zlib stream")
    return data


def index(data):
    h = HEADER.unpack_from(data)
    if h[0] + 36 != len(data) or max(h[9], h[11]) > 200000:
        raise ValueError("invalid zone header")
    pos = HEADER.size + 4 * h[9]
    for ptr, in struct.iter_unpack("<I", data[HEADER.size:pos]):
        if ptr == 0xffffffff:
            pos = data.index(b"\0", pos) + 1
    last = pos + 8 * h[11]
    if last > len(data):
        raise ValueError("asset list truncated")
    counts = Counter(kind for kind, _ in struct.iter_unpack("<II", data[pos:last]))
    if any(kind > 127 for kind in counts):
        raise ValueError("unsupported asset list")
    return Counter({id_: counts[n] for n, id_ in ASSET.items()}), last


def decode(bs):
    return bs.decode("cp1252", "replace")


class Audit:
    def __init__(self, keys):
        self.keys = {k.upper() for k in keys}
        self.roots = {k.partition("_")[0] for k in self.keys}
        self.captions = set()
        self.counts = Counter()
        self.sources = defaultdict(lambda: defaultdict(set))
        self.literals = defaultdict(lambda: defaultdict(set))
        self.files = {}
        self.warnings = []
        self.read = set()

    def reference(self, group, data, where):
        key = decode(data).upper().lstrip("@")
        self.sources[group][key].add(where)

    def literal(self, group, data, where):
        if not 1 <= len(data) < 300:
            return
        if REF.fullmatch(data.strip(b" @")):
            if decode(data).lstrip("@").upper().partition("_")[0] in self.roots:
                self.reference(group, data, where)
            return
        if not WORDS.search(data) or any(test in data for test in (b"\\", b"//", b".gsc", b".csc")):
            return
        text = decode(data).strip()
        if text:
            self.literals[group][text].add(where)

    def script(self, body, where):
        unique = hashlib.sha256(body).digest()
        if unique in self.read:
            return
        self.read.add(unique)
        self.counts["script_variants"] += 1
        uncomment = re.sub(rb'"(?:[^"\\]|\\.)*"|//[^\r\n]*|/\*.*?\*/', lambda m: m[0] if m[0].startswith(b'"') else b' ', body, flags=re.S)
        for m in SCRIPT_REF.finditer(uncomment):
            self.reference("script-localized", m[1], where)
        for m in DISPLAY.finditer(uncomment):
            method = m[1].lower()
            if method in (b"println", b"setdvar", b"setclientdvar", b"setgametypesetting", b"precacheitem",
                          b"setcursorhint", b"setstatusicon", b"setactionslot", b"setspectatorclient"):
                continue
            for s in QUOTED.finditer(m[2]):
                self.literal("script-output", s[1], where + "/" + decode(method))

    def zone(self, path, english):
        where = path.parent.name + "/" + path.name
        with path.open("rb") as f:
            if f.read(len(game_text.SIGNATURE)) != game_text.SIGNATURE:
                raise ValueError("unsupported signature")
            raw = f.read(ZONE_LIMIT + 1)
        if len(raw) > ZONE_LIMIT:
            raise ValueError("zone too large")
        data = inflate(raw, ZONE_LIMIT)
        del raw
        head, start = index(data)
        self.counts["unpacked_bytes"] += len(data)
        self.counts.update(head)
        row = self.files[where] = dict(head)
        if english or head["localized"]:
            matches = game_text.localized_entries(data)
            row["parsed_entries"] = len(matches)
            self.counts["parsed_entries"] += len(matches)
            for key, value, shared in matches:
                if game_text.caption(key):
                    self.captions.add(key)
                    self.counts["subtitle_entries"] += 1
                    self.counts["subtitle_aliases"] += int(shared)
                elif shared:
                    self.counts["text_aliases"] += 1
                elif not value:
                    self.counts["empty_entries"] += 1
            if head["localized"] != len(matches):
                self.warnings.append(where + " localization count differs")
        if not head["raw"] and not head["tables"] and not head["menus"] and not head["menu"]:
            return
        stats = Counter()
        for m in RAW.finditer(data, start):
            size = int.from_bytes(m[1], "little")
            off = m.end()
            if size > TEXT_LIMIT or off + size >= len(data):
                continue
            name = decode(m[2])
            ext = name.rpartition(".")[-1].lower()
            if ext not in SIMPLE or (ext == "menu" and data[off+size] != 0):
                continue
            payload = data[off:off + size]
            if ext in ("gsc", "csc"):
                if len(payload) >= 8 and payload[8:9] == b"x":
                    original, packed = struct.unpack_from("<II", payload)
                    if packed != size - 8 or original > TEXT_LIMIT:
                        raise ValueError("invalid script length " + name)
                    payload = inflate(payload[8:], original)
                    if len(payload) != original:
                        raise ValueError("incomplete script " + name)
                self.script(payload, where + "/" + name)
            else:
                for r in STR.finditer(payload):
                    self.literal("raw-text", r[1], where + "/" + name)
                for r in SCRIPT_REF.finditer(payload):
                    self.reference("raw-text", r[1], where + "/" + name)
            stats["raw_" + ext] += 1
        def table(pos, cols, rows, tag, alias):
            cells = rows * cols
            if cols == rows == 0 and not alias:
                stats["empty_tables"] += 1
                stats["parsed_tables"] += 1
                return True
            if not cells or cells > 65536 or pos + cells * 10 > len(data):
                return False
            cursor = pos + cells * 8
            items = []
            shared = 0
            for ptr, _ in struct.iter_unpack("<II", data[pos:cursor]):
                if ptr == 0xffffffff:
                    end = data.find(b"\0", cursor, cursor+8192)
                    if end < 0:
                        return False
                    items.append(data[cursor:end])
                    cursor = end + 1
                elif ptr >> 28 == 8:
                    shared += 1
                elif ptr:
                    return False
            if cursor + cells * 2 > len(data):
                return False
            indices = struct.unpack_from("<%dH" % cells, data, cursor)
            if max(indices) >= cells or len(set(indices)) != cells:
                return False
            stats["parsed_tables"] += 1
            stats["aliased_tables"] += int(alias)
            stats["table_cells"] += cells
            stats["table_shared_cells"] += shared
            stats["table_inline_cells"] += len(items)
            for item in items:
                if REF.fullmatch(item.lstrip(b"@")) and (item.startswith(b"@") or item.isupper()):
                    if decode(item).lstrip("@").partition("_")[0] in self.roots or item.startswith(b"@"):
                        self.reference("table-key", item, where + "/" + tag)
                elif b" " in item and len(WORDS.findall(item)) >= 2:
                    self.literal("table-review", item, where + "/" + tag)
            return True

        for m in TABLE.finditer(data, start):
            cols, rows = struct.unpack("<II", m[1])
            if not table(m.end(), cols, rows, decode(m[2]), False):
                self.warnings.append(where + " unverified table " + decode(m[2]))
        # Reused XStrings have a shared-block reference instead of a new name
        # after the header. Require all cell pointer types and a full permutation
        # of row indices. Never chase a file-supplied pointer into process memory.
        if head["tables"] > stats["parsed_tables"]:
            for m in ALIAS.finditer(data, start):
                cols, rows = struct.unpack("<II", m[1])
                if 0 < cols <= 512 and rows:
                    table(m.end(), cols, rows, "shared-name", True)
        if head["tables"] != stats["parsed_tables"]:
            self.warnings.append(where + " table count differs")
        if not english:
            for m in AT_REF.finditer(data, start):
                if b"_" in m[1] and m[1][0:1].isalpha():
                    self.reference("zone-at", m[1], where)
            if head["menus"] or head["menu"] or head["tables"]:
                for m in VISIBLE.finditer(data, start):
                    candidate = m[1]
                    if REF.fullmatch(candidate):
                        if candidate.isupper() and decode(candidate).partition("_")[0] in self.roots:
                            self.reference("binary-key", candidate, where)
                    elif b" " in candidate and len(WORDS.findall(candidate)) >= 2:
                        self.literal("binary-review", candidate, where)
        self.counts.update(stats)
        row.update(stats)

    def archive(self, path):
        with zipfile.ZipFile(path) as archive:
            for e in archive.infolist():
                if e.is_dir():
                    continue
                name = e.filename.lower().replace("\\", "/")
                ext = name.rpartition(".")[2] if "." in name else "other"
                self.counts["iwd_" + ext] += 1
                if ext in ("wav", "iwi", "mp3", "mp4", "bik", "ogg"):
                    continue
                if e.file_size > TEXT_LIMIT:
                    raise ValueError("archive text too large")
                data = archive.read(e)
                where = path.name + "/" + name
                if data.startswith((b"WEAPONFILE\\", b"WEAPONVARIANTFILE\\")):
                    self.counts["weapon_definitions"] += 1
                    fields = data.split(b"\\")[1:]
                    for field, value in zip(fields[::2], fields[1::2]):
                        if field.lower() in (b"displayname", b"modename", b"usehintstring", b"drophintstring",
                                             b"description", b"accuracydescription", b"hintstring", b"altdisplayname"):
                            if not value or value == b"none":
                                continue
                            if REF.fullmatch(value.strip(b" @")):
                                self.reference("weapon-" + decode(field), value, where)
                            else:
                                self.literal("weapon-literal", value, where)
                elif data.startswith(b"FLAMETABLEFILE\\"):
                    self.counts["flame_definitions"] += 1
                elif ext in ("gsc", "csc"):
                    self.script(data, where)
                else:
                    for m in STR.finditer(data):
                        self.literal("archive-text", m[1], where)
                    for m in re.finditer(rb'(?<![A-Za-z0-9])@?([A-Z][A-Z0-9]+_[A-Z_0-9]+)\b', data):
                        if decode(m[1]).partition("_")[0] in self.roots:
                            self.reference("archive-key", m[1], where)

    def code(self, root):
        calls = re.compile(rb"\b(SE_GetString|SEH_StringEd_GetString|UI_SafeTranslateString|"
                           rb"SEH_LocalizeTextMessage|CL_LocalizeString|SEH_StringEd_GetString|SEH_SafeTranslateString|"
                           rb"CG_GameMessage|CG_BoldGameMessage|UI_DrawText|UI_DrawTextWithCursor|"
                           rb"DrawText|drawText|text|caption|label|menu|tr|hint|R_AddCmdDrawText|"
                           rb"cellText|drawLine|translate|setText|Com_Error|Com_PrintMessage|"
                           rb"CG_DrawStringExt|SEH_GetPortString|NexoText::literal|Win_LocalizeRef|"
                           rb"SE_GetString_FastFile|DrawLabel|settingLine|drawRow|cellLabel|drawCaption)"
                           rb"\s*\((?=([^;]{0,900}))")
        for path in sorted(root.rglob("*")):
            if path.suffix.lower() not in (".h", ".inl", ".cpp", ".c", ".hpp"):
                continue
            rel = path.relative_to(root).as_posix()
            if "test" in path.parts or "qa" in path.stem or path.stat().st_size > TEXT_LIMIT:
                continue
            data = path.read_bytes()
            # Keep strings (and URLs) intact when removing disabled calls in comments.
            data = re.sub(rb'"(?:[^"\\]|\\.)*"|//[^\r\n]*|/\*.*?\*/',
                          lambda m: m[0] if m[0].startswith(b'"') else b' ', data, flags=re.S)
            self.counts["sources"] += 1
            for m in calls.finditer(data):
                method = decode(m[1])
                for s in QUOTED.finditer(m[2]):
                    where = rel + "/" + method
                    if REF.fullmatch(s[1].lstrip(b"@")) and (method.startswith(("SE", "UI_Safe")) or s[1].isupper()):
                        self.reference("code-reference", s[1], where)
                    else:
                        self.literal("code-" + ("localized" if method in ("tr", "menu", "caption", "translate") else "review"),
                                     s[1], where)

    def report(self, path, private, tables):
        missing = {}
        for origin, group in self.sources.items():
            missing[origin] = sorted(group.keys() - self.keys - self.captions)
        report = dict(counts=dict(self.counts), files=self.files, warnings=self.warnings,
                      indexed_keys=len(self.keys), subtitle_keys=len(self.captions),
                      references={k: len(v) for k, v in self.sources.items()},
                      unresolved={k: len(v) for k, v in missing.items()},
                      candidates={k: len(v) for k, v in self.literals.items()})
        if tables:
            for tag in game_text.packs.LOCALES.values():
                table = game_text.packs.load(tables / (tag + ".json"))
                report.setdefault("coverage", {})[tag] = {
                    "missing": len(self.keys - table.keys()),
                    "unknown_references": {g: len(set(ids) - table.keys()) for g, ids in missing.items()},
                    "unmatched_literals": {g: sum("#" + t not in table for t in texts) for g, texts in self.literals.items()}}
        save(path, report)
        if private:
            save(private, dict(missing=missing, literals=self.literals, references=self.sources))
        print(json.dumps({k: v for k, v in report.items() if k not in ("files", "coverage")}, indent=2))


def save(path, data):
    with path.open("x", encoding="utf8", newline="\n") as out:
        json.dump(data, out, default=sorted, ensure_ascii=False, sort_keys=True, indent=1)
        out.write("\n")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("game", type=Path)
    p.add_argument("--report", type=Path, required=True)
    p.add_argument("--local-candidates", type=Path, help="Private review only, never ship. Must be outside the repo.")
    p.add_argument("--engine", type=Path, default=ROOT / "engine/overlay/src")
    p.add_argument("--dictionaries", type=Path)
    p.add_argument("--strict", action="store_true")
    a = p.parse_args()
    if a.local_candidates and a.local_candidates.resolve().is_relative_to(ROOT.resolve()):
        p.error("Do not save review data in the repository.")
    zone = a.game / "zone"
    english = zone / "English"
    refs, skipped = game_text.extract(english)
    if not refs:
        p.error("Expected a local PC installation with zone/English")
    audit = Audit(refs)
    audit.warnings.extend(f for f, _ in skipped)
    for directory in (english, zone / "common"):
        files = sorted(directory.glob("*.ff"))
        if not files:
            audit.warnings.append("no files in " + directory.name)
        for i, f in enumerate(files):
            try:
                audit.zone(f, directory == english)
            except (ValueError, OSError, zlib.error, struct.error) as exc:
                audit.warnings.append(f.name + " " + str(exc))
            if i % 10 == 9:
                print(directory.name, i + 1, "/", len(files), flush=True)
    for file in sorted((a.game / "main").glob("*.iwd")):
        try:
            audit.archive(file)
            audit.counts["archives"] += 1
        except (zipfile.BadZipFile, OSError, ValueError) as exc:
            audit.warnings.append(file.name + " " + str(exc))
    if not audit.counts["archives"]:
        audit.warnings.append("no usable IWD archives")
    # These strings are read before T5 opens the frontend zone. Inventory
    # only symbolic names, never user preferences or machine paths.
    try:
        with (a.game / "localization.txt").open("rb") as f:
            startup = f.read(8193)
        names = set(re.findall(rb'(?m)^[ \t]*(WIN_[A-Z_0-9]{2,90})[ \t]*\r?$', startup))
        if len(startup) >= 8192 or not names:
            audit.warnings.append("invalid or missing localization.txt strings")
        for key in sorted(names):
            audit.reference("windows", key, "localization.txt")
        audit.counts["startup_strings"] = len(names)
    except OSError:
        audit.warnings.append("no localization.txt")
    audit.code(a.engine)
    audit.report(a.report, a.local_candidates, a.dictionaries)
    if a.strict and a.dictionaries:
        required = (set(audit.sources["code-reference"]) | set(audit.sources["windows"]) | audit.keys |
                    {"#" + key for key in audit.literals["weapon-literal"]}) - audit.captions
        for tag in game_text.packs.LOCALES.values():
            delta = required - game_text.packs.load(a.dictionaries / (tag + ".json")).keys()
            if delta:
                raise SystemExit(f"{tag}: {len(delta)} required keys missing, first {min(delta)}")
    if a.strict and audit.warnings:
        raise SystemExit(1)


if __name__ == "__main__":
    main()
