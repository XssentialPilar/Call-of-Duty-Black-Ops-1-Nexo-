"""Read-only audit of PC BO1 image containers, without extracting assets."""
import argparse
import json
from pathlib import Path
import struct
import zipfile
import zlib


def examine(path):
    report = dict(images=0, bytes=0, issues=[])
    with zipfile.ZipFile(path) as archive:
        for member in archive.infolist():
            name = member.filename.replace("\\", "/")
            if not name.lower().endswith(".iwi"):
                continue
            try:
                with archive.open(member) as source:
                    header = source.read(48)
                    if len(header) != 48 or header[:4] != b"IWi\x0d":
                        raise ValueError("unsupported or truncated IWI header")
                    w, h, d = struct.unpack_from("<HHH", header, 6)
                    length, = struct.unpack_from("<I", header, 16)
                    if not w or not h or not d or length != member.file_size or length <= 48:
                        raise ValueError("invalid dimensions or payload size")
                    # Reading through EOF makes ZipExtFile verify the member CRC.
                    count = len(header)
                    while chunk := source.read(256 * 1024):
                        count += len(chunk)
                    if count != length:
                        raise ValueError("short IWI read")
                report["bytes"] += count
                report["images"] += 1
            except (ValueError, EOFError, OSError, RuntimeError, zipfile.BadZipFile, zlib.error) as exc:
                report["issues"].append(dict(image=name, reason=str(exc)))
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    result = {}
    for path in sorted((args.game / "main").glob("*.iwd")):
        try:
            result[path.name] = examine(path)
        except (OSError, zipfile.BadZipFile, EOFError, zlib.error) as exc:
            result[path.name] = dict(images=0, bytes=0, issues=[dict(reason=str(exc))])
    images = sum(v["images"] for v in result.values())
    issues = sum(len(v["issues"]) for v in result.values())
    print(len(result), "containers,", images, "valid images,", issues, "issues")
    args.output.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    return int(not images or bool(issues))


if __name__ == "__main__":
    raise SystemExit(main())
