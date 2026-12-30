"""Check embedded NEXO glyphs and extend page 5 using the original variable TTFs.

Run without arguments to check all catalog and uppercase text (standard library).
To regenerate the supplemental cells, use Python 3.12, Pillow 13.0.0 and
    python tools/art/catalog_glyphs.py --fonts PATH_TO_FONTS --write
The four source TTFs remain build inputs. No loose font is needed at runtime.
"""
import argparse
import base64
import json
from pathlib import Path
import re
import zlib

ROOT = Path(__file__).resolve().parents[2]
SRC = ROOT / "engine/overlay/src/gfx_d3d"
METRICS = SRC / "bo1_type_metrics.inc"
PAGES = SRC / "bo1_type_pages.inc"
SIDE = 1024
PAGE = 5
# Maintain the original page numbers, positions and padding. The previous
# last row ends at y=460. Reserve 40x44 cells for this additional row.
ADDITIONS = ("Ế", "\u3000傾捷条枢蔵覗誤諾／", "嫌弊撇晕涂眩遮／", "뜰윤")
FACES = ("robotocondensed", "notosansjp", "notosanssc", "notosanskr")
REGIONS = {"ja": 1, "zh": 2, "ko": 3}


def decode(table, source):
    metrics = {}
    for line in table.splitlines():
        key, *row = map(int, re.fullmatch(r"\s*\{([0-9,-]+)\},", line)[1].split(","))
        if key in metrics or (metrics and key < next(reversed(metrics))) or len(row) != 8:
            raise ValueError(f"Unsorted or malformed glyph {key:#x}")
        metrics[key] = tuple(row)
    pages = []
    for index, data in re.findall(r"bo1type(\d+)\[\]=\{\n(.*?)\};", source, re.S):
        packed = base64.b64decode("".join(re.findall(r'"([^"]+)"', data)), validate=True)
        raw = zlib.decompress(packed)
        size = f"sizeof(*bo1type{index}),{len(packed)},{len(raw)}" + "}"
        if int(index) != len(pages) or size not in source or len(raw) != SIDE**2:
            raise ValueError(f"Invalid embedded page {index}")
        pages.append(bytearray(raw))
    return metrics, pages


def bitmap(pages, row):
    p, x, y, _, _, w, h, _ = row
    return b"".join(pages[p][r*SIDE+x:r*SIDE+x+w] for r in range(y, y+h))


def check(metrics, pages):
    for key, row in metrics.items():
        page, x, y, _, _, width, height, advance = row
        if (not all(0 < a <= 255 for a in (width, height, advance))
                or not (0 <= page < len(pages) and 0 < x < SIDE-width and 0 < y < SIDE-height)):
            raise ValueError(f"Invalid metrics for {key:#x}")
        if any(bitmap(pages, row)) == chr(key & 65535).isspace():
            raise ValueError(f"Incorrect visible ink for {key:#x}")
    missing = []
    rows = files = 0
    for path in sorted((ROOT / "engine/text").rglob("*.json")):
        locale = path.stem.split("-")[0]
        region = REGIONS.get(locale, 2)  # NexoType::find
        values = json.loads(path.read_text(encoding="utf8")).values()
        text = "".join(values)
        uppercase = text.replace("i", "İ").upper() if locale == "tr" else text.upper()
        for cp in sorted(map(ord, set(text + uppercase))):
            if cp < 0x7f:
                continue
            key = cp if cp < 0x3000 else (region << 16) + cp
            if cp > 0xffff or key not in metrics:
                missing.append(f"{path.name} U+{cp:04X}")
        files += 1
        rows += len(values)
    if not files or missing:
        raise ValueError("Missing catalog coverage " + ", ".join(missing))
    print(f"PASS {files} catalogs, {rows} strings and uppercase forms, "
          f"{len(metrics)} glyphs, {len(pages)} pages")


def extend(metrics, pages, source, fonts):
    from PIL import Image, ImageDraw, ImageFont

    def raster(c):
        left, top, right, bottom = face.getbbox(c, anchor="ls")
        advance = round(face.getlength(c))
        # Emit one transparent texel for the full-width Japanese space.
        image = Image.new("L", (max(1, right-left), max(1, bottom-top)))
        ImageDraw.Draw(image).text((-left, -top), c, font=face, fill=255, anchor="ls")
        return (left, top, *image.size, advance), image.tobytes()

    cell = 0
    for region, (family, chars) in enumerate(zip(FACES, ADDITIONS, strict=True)):
        face = ImageFont.truetype(str(fonts / (family + ".ttf")), 31 if region else 38)
        face.set_variation_by_axes([550 if region else 555])
        # Require the same shapes and metrics as the surrounding font.
        examples = [k for k in metrics if k >> 16 == region and chr(k & 65535) not in chars]
        for key in (examples[10], examples[len(examples)//2], examples[-1] if region else 0x1ebf):
            row = metrics[key]
            if raster(chr(key & 65535)) != (row[3:], bitmap(pages, row)):
                raise ValueError(f"Rasterizer or font differs for {family}, {key:#x}")
        for c in chars:
            key = (region << 16) + ord(c)
            info, ink = raster(c)
            if (info, ink) == raster("\uffff"):
                raise ValueError(f"Missing source glyph for {key:#x}")
            x, y = 1 + 40*cell, 464
            cell += 1
            row = PAGE, x, y, *info
            _, _, w, h, _ = info
            if w > 37 or h > 41 or x + w >= SIDE or (key in metrics and metrics[key] != row):
                raise ValueError(f"Invalid supplemental cell {key:#x}")
            for other, (p, ox, oy, _, _, ow, oh, _) in metrics.items():
                if p == PAGE and other != key and x < ox+ow+2 and ox < x+w+2 and y < oy+oh+2 and oy < y+h+2:
                    raise ValueError(f"Overlapping glyphs {other:#x} and {key:#x}")
            for j in range(h):
                pos = SIDE*(y+j) + x
                pages[PAGE][pos:pos+w] = ink[j*w:(j+1)*w]
            metrics[key] = row
    packed = zlib.compress(pages[PAGE], 9)
    data = base64.b64encode(packed).decode("ascii")
    segments = "".join(f'"{data[i:i+1000]}",\n' for i in range(0, len(data), 1000))
    prefix = f"bo1type{PAGE}[]=" + "{\n"
    start = source.index(prefix) + len(prefix)
    source = source[:start] + segments + source[source.index("};", start):]
    source = re.sub(r"(?<=sizeof\(\*bo1type5\),)\d+", str(len(packed)), source)
    table = "".join("    {" + ",".join(map(str, (k, *metrics[k]))) + "},\n" for k in sorted(metrics))
    return table, source


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fonts", type=Path)
    parser.add_argument("--write", action="store_true")
    args = parser.parse_args()
    if args.write and not args.fonts:
        parser.error("--write requires --fonts")
    original = METRICS.read_text(encoding="ascii"), PAGES.read_text(encoding="ascii")
    metrics, pages = decode(*original)
    if args.fonts:
        generated = extend(metrics, pages, original[1], args.fonts)
        check(*decode(*generated))
        if args.write:
            for path, contents in zip((METRICS, PAGES), generated):
                path.write_bytes(contents.encode("ascii"))
        elif generated != original:
            raise ValueError("Run again with --write to update the atlas")
    else:
        check(metrics, pages)


if __name__ == "__main__":
    main()
