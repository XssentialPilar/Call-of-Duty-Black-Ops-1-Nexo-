"""Exercise the offline text compiler. No game files or network required."""
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from compile_text import load


def main():
    with TemporaryDirectory(prefix="nexo-locales-") as tmp:
        p = Path(tmp) / "fixture.json"
        valid = {"MENU_NEXT": "Siguiente partida", "MENU_PREV": "上一位玩家",
                 "#Player %d": "Jugador %d", "MP_RESPAWN": "^3ПКМ^7 Отдалить"}
        p.write_text(json.dumps(valid), encoding="utf-8")
        if load(p) != valid:
            raise RuntimeError("Unexpected round-trip change")
        invalid = ["<unk>", "text <UNK>!", "a <pad> b", "<mask>", "命令\uFFFD",
                   "Café\0", "Cafe\u0301", "articolo successivo", "Siguiente Entrada siguiente",
                   "次ページへ", "上一篇 玩家", "Наступна стаття", "다음 글: ", "Sonraki yazı"]
        cases = [json.dumps({"MENU_NEXT": v}) for v in invalid]
        cases.extend(['{"MENU_OK":"1","MENU_OK":"2"}', '{"#Player %d":"Jugador %s"}'])
        for case in cases:
            p.write_text(case, encoding="utf-8")
            try:
                load(p)
            except ValueError:
                continue
            raise RuntimeError("Accepted malformed catalog " + case)
        print(f"PASS {len(valid)} valid texts, {len(cases)} invalid catalogs rejected")


if __name__ == "__main__":
    main()
