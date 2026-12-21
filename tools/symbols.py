"""Match Win32 release images to their linker MAP and MSF 7.0 PDB files."""
import argparse
import hashlib
import json
from pathlib import Path, PureWindowsPath
import re
import struct
import sys
import tempfile
from uuid import UUID

import pefile


MODULES = ("BO1Host.exe", "BO1-Story.dll", "BO1-Multiplayer.dll")
MSF7 = b"Microsoft C/C++ MSF 7.00\r\n\x1aDS\0\0\0"


def require(condition, message):
    if not condition:
        raise ValueError(message)


def image_info(data, name):
    with pefile.PE(data=data, fast_load=True) as pe:
        header, opt = pe.FILE_HEADER, pe.OPTIONAL_HEADER
        require(header.Machine == 0x14C and opt.Magic == 0x10B, "expected Win32 x86 PE")
        require(bool(header.Characteristics & 0x2000) == name.endswith(".dll"),
                "incorrect PE module type")
        pe.parse_data_directories(directories=[pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_DEBUG"]])
        records = []
        for debug in getattr(pe, "DIRECTORY_ENTRY_DEBUG", ()):
            item = debug.struct
            if item.Type != 2:  # IMAGE_DEBUG_TYPE_CODEVIEW
                continue
            start, size = item.PointerToRawData, item.SizeOfData
            require(start > 0 and size >= 25 and start + size <= len(data),
                    "truncated CodeView record")
            raw = data[start:start + size]
            if raw[:4] == b"RSDS":
                records.append(raw)
        require(len(records) == 1, "expected exactly one CodeView RSDS record")
        cv = records[0]
        embedded, nul, _ = cv[24:].partition(b"\0")
        pdb = PureWindowsPath(embedded.decode("utf-8", errors="replace")).name
        require(nul and pdb.lower() == Path(name).with_suffix(".pdb").name.lower(),
                "CodeView points to a different PDB name")
        guid, age = UUID(bytes_le=cv[4:20]), struct.unpack_from("<I", cv, 20)[0]
        require(guid.int and age, "invalid RSDS GUID or age")
        sections = [(s.VirtualAddress, max(s.Misc_VirtualSize, s.SizeOfRawData)) for s in pe.sections]
        return guid, age, header.TimeDateStamp, opt.ImageBase, opt.AddressOfEntryPoint, sections


def pdb_info(data):
    """Read the information stream, whose pages need not be contiguous."""
    require(data.startswith(MSF7) and len(data) >= 56, "expected an MSF 7.0 PDB")
    page_size, _, total, size, _, index = struct.unpack_from("<6I", data, 32)
    require(page_size in (512, 1024, 2048, 4096, 8192, 16384, 32768)
            and total * page_size == len(data), "invalid PDB block layout")

    def pages(length):
        return 0 if length == 0xFFFFFFFF else (length + page_size - 1) // page_size

    def block(number):
        require(0 < number < total, "PDB block out of range")
        return data[number * page_size:(number + 1) * page_size]

    require(12 <= size <= len(data) and size % 4 == 0
            and pages(size) * 4 <= page_size, "invalid PDB directory size")
    numbers = struct.unpack_from(f"<{pages(size)}I", block(index))
    directory = b"".join(block(n) for n in numbers)[:size]
    count = struct.unpack_from("<I", directory)[0]
    require(2 <= count < size // 4, "invalid PDB stream count")
    lengths = struct.unpack_from(f"<{count}I", directory, 4)
    require(28 <= lengths[1] <= len(data), "missing PDB information stream")
    table = (1 + count) * 4
    require(table + sum(map(pages, lengths)) * 4 == size, "invalid PDB stream table")
    # The stream-1 header fits in its first block. Its legacy signature
    # timestamp can predate the image after an incremental link.
    first = struct.unpack_from("<I", directory, table + pages(lengths[0]) * 4)[0]
    info = block(first)
    return UUID(bytes_le=info[12:28]), struct.unpack_from("<I", info, 8)[0]


def check_map(data, name, timestamp, base, entry, sections):
    # Check the LINK header. Neither localized ctime text nor filesystem
    # mtimes are identities; the hexadecimal timestamp is stored in the PE.
    lines = [s.strip() for s in data[:4096].decode("utf-8-sig", errors="replace").splitlines()
             if s.strip()]
    require(len(lines) >= 3, "incomplete MAP header")
    require(PureWindowsPath(lines[0]).name.lower() in (name.lower(), Path(name).stem.lower()),
            "MAP module name mismatch")
    stamp = re.search(r"\b([a-fA-F0-9]{8})\s*(?:\(.*\))?$", lines[1])
    require(stamp and int(stamp[1], 16) == timestamp, "MAP/PE linker timestamp mismatch")
    address = re.search(r"\b([a-fA-F0-9]{8,16})$", lines[2])
    require(address and int(address[1], 16) == base, "MAP/PE preferred image base mismatch")
    # LINK stores the entry as a one-based section index plus an offset.
    marker = re.search(rb"(?im)^[ \t]*entry point at[ \t]+([0-9a-f]{4}):([0-9a-f]{8})[ \t]*\r?$", data)
    require(marker, "missing MAP entry point")
    section, offset = int(marker[1], 16), int(marker[2], 16)
    require(1 <= section <= len(sections), "invalid MAP entry section")
    start, size = sections[section - 1]
    require(offset < size and start + offset == entry, "MAP/PE entry point mismatch")


def verify(folder, name):
    image = folder / name
    pdb, link_map = image.with_suffix(".pdb"), image.with_suffix(".map")
    files = {}
    for path in (image, pdb, link_map):
        require(path.is_file(), f"missing {path.name}")
        files[path.name] = path.read_bytes()
    guid, age, stamp, base, entry, sections = image_info(files[name], name)
    require(pdb_info(files[pdb.name]) == (guid, age), "PE/PDB GUID or age mismatch")
    check_map(files[link_map.name], name, stamp, base, entry, sections)
    # Keep local paths, linker command lines, source names and symbols private.
    return {
        "guid": str(guid), "age": age, "pe_timestamp": f"{stamp:08X}",
        "image_base": f"{base:08X}", "entry_rva": f"{entry:08X}",
        "sha256": {key: hashlib.sha256(raw).hexdigest() for key, raw in files.items()},
    }


def write_report(path, report):
    require(path.suffix.lower() == ".json", "output filename must end in .json")
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as stream:
        temp = Path(stream.name)
    try:
        temp.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
        temp.replace(path)
    finally:
        if temp.exists():
            temp.unlink()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("bin", type=Path, help="Directory containing images, PDBs and MAPs")
    parser.add_argument("--output", type=Path, help="Write a path-free JSON report only on success")
    args = parser.parse_args()
    modules = {}
    for name in MODULES:
        try:
            modules[name] = verify(args.bin, name)
            print(f"OK {name} PE / PDB / MAP")
        except (OSError, ValueError, struct.error, pefile.PEFormatError) as exc:
            print(f"FAIL {name}: {exc}", file=sys.stderr)
    if len(modules) != len(MODULES):
        return 1
    if args.output:
        try:
            write_report(args.output, {"schema": 1, "architecture": "x86", "modules": modules})
        except (OSError, ValueError) as exc:
            print(f"FAIL JSON: {exc}", file=sys.stderr)
            return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
