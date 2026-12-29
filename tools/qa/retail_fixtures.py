"""Synthetic type-23 zones. Never copy a user's original game strings into a fixture."""
import hashlib
import struct
import zlib

from check_game_text import caption, localized_entries, SIGNATURE

LANGUAGES = {
    "english": ("en", "Yes", "No", "cp1252", 0),
    "french": ("fr", "OUI", "Non", "cp1252", 1),
    "german": ("ge", "Ja", "Nein", "cp1252", 3),
    "italian": ("it", "Sì", "No", "cp1252", 5),
    "spanish": ("sp", "SÍ", "No", "cp1252", 6),
    "russian": ("ru", "Да", "Нет", "cp1251", 8),
    "polish": ("po", "Tak", "Nie", "cp1250", 9),
    "japanese": ("ja", "はい", "いいえ", "cp932", 11),
}
LEVELS = {"frontend": 165, "cuba": 231, "vorkuta": 301, "pentagon": 62,
          "fullahead": 246, "flashpoint": 370, "khe_sanh": 262, "hue_city": 278,
          "kowloon": 151, "river": 294, "creek_1": 222, "wmd_sr71": 116, "wmd": 132,
          "pow": 282, "rebirth": 178, "int_escape": 137, "underwaterbase": 184, "outro": 165}
CORE = ["code_pre_gfx", "code_post_gfx", "common", "common_zombie", "code_pre_gfx_mp",
        "code_post_gfx_mp", "common_mp", "ui_mp", "mp_kowloon", "mp_stadium"]


def identifiers(cc, english=None):
    captions = cc.subtitle_packs(cc.SOURCE)
    if captions:
        ids = set(next(iter(captions.values())))
    elif english:
        ids = set()
        for file in (english / "zone/english").glob("en_*.ff"):
            data = zlib.decompress(file.read_bytes()[len(SIGNATURE):])
            ids.update(key for key, v, alias in localized_entries(data) if caption(key) and v)
    else:
        raise ValueError("Missing subtitle source or English zone root")
    assert hashlib.sha256(("\n".join(sorted(ids)) + "\n").encode()).hexdigest() == cc.SUB_KEYS
    grouped = {}
    for name, count in [*LEVELS.items(), ("code_post_gfx", 155)]:
        stem = "VIDSUBTITLES_" if name == "code_post_gfx" else (
            ("frontend" if name == "outro" else name).upper() + "_VOX_")
        grouped[name] = sorted(key for key in ids if key.startswith(stem))
        assert len(grouped[name]) == count
    return grouped


def zone_file(name, values, encoding):
    data = bytearray(44) + struct.pack("<II", len(values), 0xffffffff)
    data += struct.pack("<II", 23, 0xffffffff) * len(values)
    for key, value in values.items():
        if value is None:  # Back reference to first value in the virtual stream
            data.extend(struct.pack("<II", 0x80000001 + len(values)*8, 0xffffffff))
        else:
            data.extend(b"\xff"*8 + value.encode(encoding) + b"\0")
        data.extend(key.encode() + b"\0")
    data += b"\xff"*4 + b"localized_" + name.encode() + b"\0\0"
    data[:4] = (len(data) - 36).to_bytes(4, "little")
    return SIGNATURE + zlib.compress(data)


# Short synthetic dialogue for structural tests only. Avoid a single
# repeated word or a locale tag masquerading as an entire translated track.
LINES = {
    "english": "You must help him now. We know what they have and where the door is.",
    "french": "Vous avez fait vite. Nous sommes avec vous dans cette salle pour les voir.",
    "german": "Wir haben die Karte und wissen, wer hier ist. Sie sind noch nicht weg.",
    "italian": "Sono qui per vedere cosa hanno fatto gli altri. Noi siamo nel bunker.",
    "spanish": "Estamos aquí para ver si ellos tienen algo. Vamos por los demás ahora mismo.",
    "russian": "Мы уже на месте. Оставайтесь здесь до темноты.",
    "polish": "Teraz nie mamy czasu. Wiem, kto to jest, ale musimy ich znaleźć tutaj.",
    "japanese": "先に進んでください。私たちはここで待ちます。",
}


def synthesize(root, grouped, lang, partial=False, wrong_id=False, truncated=False, plain=False, missing_menu=False):
    prefix, yes, no, encoding, slot = LANGUAGES[lang]
    def line(i):
        return f"^1QA: ^7{LINES[lang]} {i}"
    if plain:
        yes = "Si"
    zone = root / "zone" / lang
    zone.mkdir(parents=True, exist_ok=True)
    for name in [*CORE, *LEVELS]:
        if partial and name not in grouped:
            continue
        values = {"MENU_SETTINGS": lang, "MENU_YES": yes, "MENU_NO": no, "MENU_BACK": lang}
        if name.startswith("code_post_gfx"):
            if plain:
                values["MENU_BACK"] = "Indietro" if lang == "italian" else "Atrás"
            for label in ("OPTIONS GRAPHICS SOUND CONTROLS PLAYER_NAME MULTIPLAYER CANCEL SAVE QUIT ON OFF").split():
                values["MENU_" + label] = lang
            values["MPUI_CUSTOM_CLASSES"] = lang
            values["MPUI_SCORE"] = lang
            for group, size in dict(MENU=2800, MPUI=1700, WEAPON=600, PLATFORM=410, EXE=240,
                                    MP=740, CH=270, ZOMBIE=310, SCRIPT=160).items():
                values.update({f"{group}_{i}": lang for i in range(size)})
            if missing_menu and name.endswith("_mp"):
                values["MENU_UNRELATED"] = values.pop("MENU_SOUND")
            values["MP_POINTS_TO_WIN"] = "%s " + lang
            values["MPUI_CONTRACT_PROGRESS_SHORT"] = "&&1 / &&2 (&&3 %)"
            values["SCRIPT_COLLECTIBLE_FOUND"] = lang + " %1 / %2"
            values["MP_PLUS_AMOUNT"] = "%s%s"
            values["MP_EMPTY"] = "%n"
            values["MP_PERCENT"] = "&&1%p"
            values["MENU_BOGUS"] = "%s"
        if name == "frontend":
            values["TEST_FRONTEND_ONLY"] = lang
        if name in LEVELS:
            for i, key in enumerate(grouped[name]):
                values[key] = (lang if i == 0 else None) if i < 2 else line(i)
            if wrong_id and name == "pow":
                values["POW_VOX_UNRELATED"] = values.pop(grouped[name][200])
        if name == "code_post_gfx":
            video = "Vidéo" if encoding == "cp1252" else "Video"
            values.update({k: line(i) if i else video + " #$% " + lang
                           for i, k in enumerate(grouped[name])})
        if name == "code_post_gfx_mp":
            values["MENU_MP-ONLY"] = lang
        ff = zone_file(name, values, encoding)
        if truncated and name == "common_mp":
            ff = ff[:-3]
        (zone / f"{prefix}_{name}.ff").write_bytes(ff)
    return slot
