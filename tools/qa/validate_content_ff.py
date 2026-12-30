"""Exercise the actual Win32 T5 fastfile verifier with isolated encodings.

Requires LLVM-MinGW i686 and a prepared NEXO build tree. All mutated or
recompressed files are temporary. Original fastfiles are opened read-only.
"""
import argparse
import msvcrt
from pathlib import Path
import subprocess
import tempfile
import zlib

from content_ff_manifest import HEADER, LANG, entries, read_reference


PROBE = r"""
#include "provider.cpp"
#include <cstdio>
int wmain(int argc, wchar_t **argv){
    static_assert(sizeof(void*)==4);
    if(argc!=4)return 2;
    const size_t i=std::stoul(argv[1]);
    Handle file(openRead(argv[2]));
    if(file.value==INVALID_HANDLE_VALUE)return 3;
    DWORD size=GetFileSize(file,nullptr);
    if(!wcscmp(argv[3],L"quit"))quit=true;
    if(!wcscmp(argv[3],L"short-read"))++size;
    auto block=std::make_unique<Byte[]>(256*1024);
    switch(ContentFF::verify(file,i,size,block.get())){
        case State::valid: puts("valid"); break;
        case State::invalid: puts("invalid"); break;
        case State::retry: puts("retry"); break;
        default: return 4;
    }
}
"""


def compile_probe(work, build):
    src = build / "engine/src"
    files = ["adler32", "crc32", "inflate", "inftrees", "inffast", "zutil", "uncompr"]
    cmd = ["i686-w64-mingw32-clang", "-std=c99", "-O2", "-Wno-deprecated-non-prototype", "-c"]
    subprocess.run(cmd + [src / "zlib" / (f + ".c") for f in files], cwd=work, check=True)
    harness = work / "probe.cpp"
    harness.write_text(PROBE, encoding="ascii")
    app = work / "probe.exe"
    subprocess.run(["i686-w64-mingw32-clang++", "-std=c++20", "-O2", "-municode", "-static",
                    "-I", src, "-I", LANG, "-I", build / "languages", harness,
                    *work.glob("*.o"), "-lbcrypt", "-o", app], cwd=work, check=True)
    return app


def pad(data):
    return data + bytes(-len(data) % 32)


def test(work, build, game):
    probe = compile_probe(work, build)
    cases = 0

    def check(index, path, expected="valid", mode="normal"):
        nonlocal cases
        result = subprocess.check_output([probe, str(index), path, mode], text=True,
                                         cwd=work, timeout=30).strip()
        if result != expected:
            raise AssertionError(f"index {index}, {path.name}, {mode}: expected {expected}, got {result}")
        cases += 1

    def fixture(data):
        path = work / "sample.ff"
        path.write_bytes(data)
        return path

    files = list(entries())
    i = next(n for n, f in enumerate(files) if f[0].endswith("/zombie_moon_patch.ff"))
    raw = read_reference(game, *files[i])
    encoded = HEADER + zlib.compress(raw, 6)
    path = fixture(encoded)
    check(i, path)
    check(i, path, "retry", "quit")
    check(i, path, "retry", "short-read")
    check(next(n for n, f in enumerate(files) if f[0].endswith("/zombie_coast_patch.ff")), path, "invalid")
    with path.open("rb", buffering=0) as held:
        held.seek(16)
        msvcrt.locking(held.fileno(), msvcrt.LK_NBLCK, 1)
        try:
            check(i, path, "retry")
        finally:
            held.seek(16)
            msvcrt.locking(held.fileno(), msvcrt.LK_UNLCK, 1)
    check(i, path)
    for label, data in {
        "truncated": encoded[:-1],
        "header": b"\0" + encoded[1:],
        "version": encoded[:8] + b"\0" + encoded[9:],
        "dirty-padding": encoded + b"!",
        "invalid-alignment": encoded + bytes(1 if (len(encoded) + 1) % 32 else 2),
        "excess-padding": pad(encoded) + bytes(32),
        "concatenated": pad(encoded + zlib.compress(b"")),
        "changed-payload": pad(HEADER + zlib.compress(raw[:-1] + bytes([raw[-1] ^ 1]))),
        "short-output": pad(HEADER + zlib.compress(raw[:-1])),
        "excess-output": pad(HEADER + zlib.compress(raw + b"!")),
        "expansion": pad(HEADER + zlib.compress(raw + bytes(4 << 20))),
        "truncated-checksum": encoded[:-4],
        "checksum": encoded[:-1] + bytes([encoded[-1] ^ 1]),
        "header-only": HEADER,
        "oversized": bytes(len(raw) * 2),
        "empty": b"",
    }.items():
        check(i, fixture(data), "invalid", label)
    for n, entry in enumerate(files):
        name = entry[0]
        if not name.endswith(".ff"):
            continue
        check(n, game / name)
        if name.endswith("_patch.ff"):
            raw = read_reference(game, *entry)
            for level in (0, 1, 6, 9):
                encoded = HEADER + zlib.compress(raw, level)
                check(n, fixture(encoded))
                check(n, fixture(pad(encoded)))
        if name.endswith("/zombie_moon.ff"):
            raw = read_reference(game, *entry)
            for level in (0, 6):
                check(n, fixture(pad(HEADER + zlib.compress(raw, level))))
    print(f"PASS {cases} fastfile checks, Win32 provider")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("build", type=Path, help="Root containing engine/src and languages/bo1_text_manifest.h")
    parser.add_argument("--scratch", type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="bo1-ff-", dir=args.scratch) as folder:
        test(Path(folder).resolve(), args.build.resolve(), args.game.resolve())
