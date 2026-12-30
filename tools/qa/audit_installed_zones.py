"""Read-only check of installed T5 PC zones. A name hit is NOT a linked asset."""
import argparse
import json
from pathlib import Path
import struct
import zlib


def inspect(path, names):
    inflate = zlib.decompressobj()
    head, tail, found = bytearray(), b'', set()
    overlap = max((len(x) for x in names), default=0)
    size = 0
    with path.open('rb') as stream:
        if stream.read(12) != b'IWffu100\xd9\x01\0\0':
            raise ValueError('unrecognized PC fastfile header/version')
        while not inflate.eof:
            chunk = inflate.unconsumed_tail or stream.read(256 * 1024)
            if not chunk:
                raise ValueError('incomplete zlib stream')
            data = inflate.decompress(chunk, 2 * 1024 * 1024)
            size += len(data)
            if len(head) < 52:
                head.extend(data[:52-len(head)])
            if names:
                window = tail + data
                for key in names:
                    if key not in found and key in window:
                        found.add(key)
                tail = window[-overlap:]
        padding = len(inflate.unused_data) + path.stat().st_size - stream.tell()
    if len(head) < 52:
        raise ValueError('incomplete asset list')
    length, _, *blocks = struct.unpack_from('<9I', head)
    strings, sp, assets, ap = struct.unpack_from('<4I', head, 36)
    if size != 36 + length or 16 + 4 * strings + 8 * assets > length:
        raise ValueError(f'implausible payload or table size ({size}, {length}, {strings}, {assets})')
    if (strings and not sp) or (assets and not ap):
        raise ValueError('missing list reference')
    return dict(bytes=size, padding=padding, assets=assets, strings=strings,
                mentions=sorted(x[:-1].decode('ascii') for x in found))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('game', type=Path)
    parser.add_argument('report', type=Path)
    parser.add_argument('--mention', action='append', default=[], help='NUL-terminated suffix, case-sensitive')
    args = parser.parse_args()
    root = args.game / 'zone'
    names = [s.encode('ascii') + b'\0' for s in args.mention]
    result = {}
    for path in sorted(root.glob('*/*.ff')):
        try:
            info = inspect(path, names)
        except (ValueError, zlib.error, OSError) as exc:
            info = {'error': str(exc)}
        result[path.relative_to(root).as_posix()] = info
    if not result:
        parser.error('no PC zones found')
    failures = [k for k, v in result.items() if 'error' in v]
    args.report.write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
    print(len(result), 'files,', len(failures), 'failures', failures[:5])
    return int(bool(failures))


if __name__ == '__main__':
    raise SystemExit(main())
