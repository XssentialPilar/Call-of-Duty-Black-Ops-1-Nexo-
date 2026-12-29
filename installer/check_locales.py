"""Verify all the embedded translations before producing either executable."""
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parent
CODES = ("de", "en", "es-419", "fr", "it", "nl", "pl", "pt-BR", "tr", "ru", "uk", "ja", "ko", "zh-CN")

def read_catalog(path):
    result = {}
    for line_no, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        key, sep, value = line.partition("=")
        if (not sep or not re.fullmatch("[A-Za-z0-9]+", key) or not value.strip()
                or key in result or "\ufffd" in value or value.strip() != value):
            raise ValueError(f"{path.name}:{line_no}: invalid or duplicate entry")
        if re.search("[{}]", re.sub(r"\{[0-9]+\}", "", value)):
            raise ValueError(f"{path.name}:{line_no}: invalid placeholder")
        result[key] = value
    return result

def validate():
    folder = ROOT / "locales"
    if {f.stem for f in folder.glob("*.txt")} != set(CODES):
        raise ValueError("Unexpected or missing installer language")
    source = (ROOT / "Localization.cs").read_text(encoding="utf-8")
    order = re.search(r"Codes\s*=\s*\{([^}]+)", source).group(1)
    if tuple(re.findall(r'"([^"]+)"', order)) != CODES:
        raise ValueError("Language selector and packaged resources differ")
    reference = read_catalog(folder / "en.txt")
    names = set()
    for code in CODES:
        entries = read_catalog(folder / (code + ".txt"))
        if entries.keys() != reference.keys():
            raise ValueError(f"{code}: unexpected or missing keys: {entries.keys() ^ reference.keys()}")
        names.add(entries["Native"])
        for key, text in entries.items():
            if sorted(re.findall(r"\{\d+\}", text)) != sorted(re.findall(r"\{\d+\}", reference[key])):
                raise ValueError(f"{code}: incorrect parameters for {key}")
    if len(names) != len(CODES):
        raise ValueError("Duplicate language names")
    code_text = "\n".join(f.read_text(encoding="utf-8") for f in ROOT.glob("*.cs") if f.name != "Ensayar.cs")
    for key in reference:
        if f'"{key}"' not in code_text:
            raise ValueError(f"Unused translation: {key}")
    for key in re.findall(r'(?:new Msg|Msg\.(?:IO|Invalid|Unsupported)|Languages\.T|\bT)\("(\w+)"', code_text):
        if key not in reference:
            raise ValueError(f"Unknown translation: {key}")
    print(f"Validated {len(CODES)} catalogs with {len(reference)} entries each.")

if __name__ == "__main__":
    validate()
