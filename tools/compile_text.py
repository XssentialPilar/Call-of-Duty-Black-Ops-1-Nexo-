"""Compile NEXO's UTF-8 sources to loose StringEd packs and pin them to the private Win32 provider.

English T5 stock strings always come from the user's installation. No FF files,
speech, original subtitles, archive dumps or runtime-generated data go in the installer.
"""
import argparse
import hashlib
import json
import re
import unicodedata
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "engine/text"
CODES = "lat fr de it pt nl tr pl ru uk ko ja zh".split()
LOCALES = dict(zip(CODES, "es-419 fr de it pt-BR nl tr pl ru uk ko ja zh-CN".split()))
KEY = re.compile(r"[A-Z0-9_~-]{2,127}")
# Replaceable arguments must retain their original types, order and multiplicity.
FMT = re.compile(r"\[\{[^\]\r\n]+\}\]|&&\d+|%(?:\d+\$)?[-+.0-9]*[diuoxXfegcs%]|@[\w_]+@|\^C[0-9]?|\^[0-9L]|[\x01-\x1f]")
MAX_BYTES = 4 * 1024 * 1024
# Navigation boilerplate seen in draft translations of game controls.
WEB_ARTIFACT = re.compile(
    r"(?:上一篇|下一篇|記事一覧|次の投稿|次ページへ|이전\s*글\s*[:：]|다음\s*글\s*[:：]|"
    r"sonraki (?:içerik|yazı)|önceki yazı|(?:предыдущая|следующая) статья|"
    r"(?:попередня|наступна) стаття|następny artykuł|article suivant|"
    r"articolo successivo|siguiente entrada siguiente|nächster beitrag|volgend bericht|próximo post)",
    re.IGNORECASE,
)


def unique(pairs):
    data = {}
    for name, text in pairs:
        if name in data:
            raise ValueError(f"Duplicate string {name}")
        data[name] = text
    return data


def load(path):
    data = json.loads(path.read_text(encoding="utf-8"), object_pairs_hook=unique)
    if not isinstance(data, dict) or not 1 <= len(data) <= 50000:
        raise ValueError(f"{path.name}: no valid table")
    for key, value in data.items():
        custom = key.startswith("#") and key.isascii() and 1 < len(key) <= 1024
        if not (custom or KEY.fullmatch(key)) or "\0" in key:
            raise ValueError(f"{path.name}: invalid id {key!r}")
        if not isinstance(value, str) or not value or "\0" in value or "\ufffd" in value:
            raise ValueError(f"{path.name}: invalid text for {key}")
        if re.search(r"<\s*(?:unk(?:unk)*|pad|mask|/?s)\s*>", value, re.IGNORECASE):
            raise ValueError(f"{path.name}: untranslated token in {key}")
        if WEB_ARTIFACT.search(value):
            raise ValueError(f"{path.name}: non-game navigation text in {key}")
        if any(ord(c) > 0xffff for c in value) or unicodedata.normalize("NFC", value) != value:
            raise ValueError(f"{path.name}: unsupported characters for {key}")
        if len(value.encode("utf-8")) > 4095:
            raise ValueError(f"{path.name}: text too long for {key}")
        if custom and FMT.findall(key) != FMT.findall(value):
            raise ValueError(f"{path.name}: argument mismatch in {key}")
    return data



# The filenames follow the package prefix used by CStringEdPackage::AddEntry.
# The region tag identifies the text variant. Folder names used by T5 for
# *installed audio* have a separate namespace and must never use these tags.
LOCALE_IDS = [
    ("en-US", "english"), ("es-419", "spanish-419"), ("fr-FR", "french"),
    ("de-DE", "german"), ("it-IT", "italian"), ("pt-BR", "pt-BR"),
    ("nl-NL", "nl"), ("tr-TR", "tr"), ("pl-PL", "polish"),
    ("ru-RU", "russian"), ("uk-UA", "uk"), ("ko-KR", "korean"),
    ("ja-JP", "japanese"), ("zh-CN", "zh-CN"),
]
MAGIC = b"NEXO-BO1-STRINGED-01:"
VERSION = 'VERSION "1"\n'
PACKAGE = re.compile(r"[A-Z][A-Z0-9]{0,30}")
SUFFIX = re.compile(r"[A-Z0-9_~-]{1,125}")
MAX_LOCALE = 6 * 1024 * 1024


def save(path, data):
    if not path.exists() or path.read_bytes() != data:
        path.parent.mkdir(exist_ok=True, parents=True)
        path.write_bytes(data)


def escape(text):
    # StringEd's newline convention plus lossless escapes for control glyphs.
    esc = {'\\': r'\\', '\n': r'\n', '\r': r'\r', '\t': r'\t', '"': r'\"'}
    return "".join(esc.get(c, c if ord(c) >= 32 else r"\x%02X" % ord(c)) for c in text)


def identity(files):
    h = hashlib.sha256()
    for name, digest in sorted(files.items()):
        h.update(name.encode("ascii") + b"\0" + digest)
    return MAGIC + h.hexdigest().encode("ascii")


def verify(root, dll):
    actual = {p.relative_to(root).as_posix(): hashlib.sha256(p.read_bytes()).digest()
              for p in root.rglob("*") if p.is_file()}
    if not actual or identity(actual) not in dll.read_bytes():
        raise ValueError("Language assets do not match BO1-Languages.dll. Rebuild the provider.")
    return len(actual)


# BO1 uses partida for a match and grupo for a party. Keep the check
# Spanish-only and lexical, so "compartido", "partidos" in other languages,
# identifiers, English source keys and argument contents do not collide.
MATCH_ES = re.compile(
    r"\b(?:partidos?|(?:el|un|al|del|este|ese|aquel|otro|ning[uú]n)\s+partida|"
    r"(?:los|unos|estos|esos|aquellos|otros)\s+partidas)\b", re.IGNORECASE
)


def validate_spanish(code, table):
    for key, value in table.items():
        if MATCH_ES.search(FMT.sub(" ", value)):
            raise ValueError(f"{LOCALES[code]}: check partida / grupo in {key}")
    # The label is concatenated with a live counter. A complete sentence
    # here or a copy of the loading status produces a broken HUD.
    if table.get("MP_MATCH_STARTING_IN") not in {
        "LA PARTIDA COMIENZA EN", "LA PARTIDA EMPIEZA EN"
    }:
        raise ValueError(f"{LOCALES[code]}: invalid MP_MATCH_STARTING_IN countdown")


# SP dialogue and Bink cards belong to a different selector. Only the set
# of identifiers is pinned here, never the player's subtitle contents.
SUB_KEYS = "66f090499aebddb8b9bfc813c196899ce199e661eba45934e1f7cbd5ef9ef592"
SUB_TAGS = frozenset(tag for tag, _ in LOCALE_IDS if tag not in ("en-US", "es-ES"))
CUE = re.compile(r"\^1([^\n:^]+): \^7(.+)", re.DOTALL)


def caption(key):
    return "_VOX_" in key or key.startswith(("SUBTITLES_", "VIDSUBTITLES_"))


def subtitle_packs(source):
    folder = source / "subtitles"
    files = {p.stem: p for p in folder.glob("*.json")}
    if files.keys() - SUB_TAGS:
        raise ValueError("Unexpected subtitle locale. English and Castilian require installed zones.")
    result = {}
    for tag, path in sorted(files.items()):
        table = load(path)
        identity_keys = ("\n".join(sorted(table)) + "\n").encode("ascii")
        if hashlib.sha256(identity_keys).hexdigest() != SUB_KEYS:
            raise ValueError(f"{tag}: missing or foreign subtitle identifiers")
        for key, value in table.items():
            m = CUE.fullmatch(value)
            if (not caption(key) or not m or not m[1].strip() or not m[2].strip()
                    or m[1] != m[1].strip() or m[2] != m[2].strip()
                    or any(not line.strip() for line in m[2].splitlines())
                    or any(ord(c) < 32 and c != "\n" for c in value)
                    or re.findall(r"\^[0-9L]|&&\d+|\[\{[^}]+\}\]", value) != ["^1", "^7"]
                    or len(value.encode("utf-8")) > 1023):
                raise ValueError(f"{tag}: invalid subtitle, speaker or formatting in {key}")
        result[tag] = table
    return result


def generate(directory, source=SOURCE):
    root = directory / "bin/Languages"
    manifest = directory / "languages/bo1_text_manifest.h"
    index = []
    files = {}
    if (source / "es.json").exists() or (source / "es-ES.json").exists():
        raise ValueError("Castilian is native-only. Do not ship a substitute catalog.")
    tables = [load(source / (LOCALES[c] + ".json")) for c in CODES]
    for code, table in zip(CODES, tables):
        if code == "lat":
            validate_spanish(code, table)
    reference = {key: FMT.findall(value) for key, value in tables[0].items()}
    if len(reference) < 10000:
        raise ValueError("Incomplete game dictionary")
    literals = sorted(k for k in reference if k.startswith("#"))
    if not literals or "#SETTINGS" not in literals:
        raise ValueError("Missing private UI dictionary")
    literal_ids = {key: "NEXO_TXT_%05d" % i for i, key in enumerate(literals)}
    # Hand-authored fallback strings for identifiers referenced by PC code,
    # menus or scripts but absent from the retail localization assets.
    english = load(source / "extra.en-US.json")
    if any(k.startswith("#") or k not in reference for k in english):
        raise ValueError("Invalid English supplemental catalog")
    english.update((key, key[1:]) for key in literals)
    captions = subtitle_packs(source)
    # Only the first two tiers overlap a retail installation. New menu
    # labels and genuinely missing references must also work on a PC
    # which never installs a translated game dictionary.
    for tier, stream in enumerate(("localizedstrings", "subtitles", "extensions")):
        is_cue = stream == "subtitles"
        for column, (tag, ident) in enumerate(LOCALE_IDS):
            if is_cue and tag not in captions:
                continue
            table = captions[tag] if is_cue else tables[column - 1] if column else english
            if not is_cue and column and table.keys() != reference.keys():
                raise ValueError(f"{tag}: inconsistent identifiers")
            packages = {}
            for key, value in sorted(table.items()):
                if not is_cue and FMT.findall(value) != reference[key]:
                    raise ValueError(f"{tag}: inconsistent arguments in {key}")
                if is_cue != caption(key) or key.startswith("NEXO_TXT_"):
                    raise ValueError(f"{tag}: reserved identifier: {key}")
                if not is_cue:
                    extension = key in english or key.startswith("OPENBLOPS_")
                    if extension != (tier == 2):
                        continue
                full = literal_ids.get(key, key)
                package, _, local = full.partition("_")
                if not PACKAGE.fullmatch(package) or not SUFFIX.fullmatch(local):
                    raise ValueError(f"{tag}: invalid StringEd reference {key}")
                package_rows = packages.setdefault(package, {})
                if local in package_rows:
                    raise ValueError(f"{tag}: duplicate reference {full}")
                package_rows[local] = value
            size = 0
            for package, entries in sorted(packages.items()):
                filename = f"{tag}/{stream}/{package.lower()}.str"
                parts = [VERSION, f'FILENOTES "NEXO BO1 | {tag} | {ident}"\n']
                for ref, value in sorted(entries.items()):
                    parts.append(f'REFERENCE "{ref}"\nLANG_{ident.upper()} "{escape(value)}"\n')
                parts.append("ENDMARKER\n")
                data = "".join(parts).encode("utf-8")
                size += len(data)
                if size > MAX_LOCALE or len(data) > MAX_BYTES:
                    raise ValueError(f"pack {tag} too large")
                files[filename] = digest = hashlib.sha256(data).digest()
                save(root / filename, data)
                hash_array = ",".join(map(str, digest))
                index.append(f'    {{{column},{tier},L"{filename}","{package}",{len(entries)},{len(data)},{{{hash_array}}}}},')
    extra = {f.relative_to(root).as_posix() for f in root.rglob("*") if f.is_file()} - files.keys()
    if extra:
        raise ValueError("Unknown files in staging directory. Use a clean build folder.")
    header = ["// Generated manifest. Do not include user game data.",
              "static constexpr LocaleMeta locales[]={"]
    header.extend(f'    {{"{tag}","{ident}","LANG_{ident.upper()}"}},' for tag, ident in LOCALE_IDS)
    digest = ",".join(map(str, bytes.fromhex(SUB_KEYS)))
    header.extend(["};", "static constexpr unsigned char cueDigest[]={" + digest + "};",
                   "static constexpr Source files[]={", *index, "};",
                   "static constexpr const char *literals[]={"])
    header.extend("    " + json.dumps(key) + "," for key in literals)
    header.extend(["};", 'static constexpr char packId[]="' + identity(files).decode("ascii") + '";', ""])
    save(manifest, "\n".join(header).encode("ascii"))
    return len(reference), len(files)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("src", type=Path, help="Expanded engine/src")
    parser.add_argument("--source", type=Path, default=SOURCE)
    args = parser.parse_args()
    keys, count = generate(args.src.resolve().parent.parent, args.source)
    print("UI keys per language:", keys, "StringEd files:", count)
