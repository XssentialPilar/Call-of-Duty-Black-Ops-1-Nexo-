"""Build a pinned x64 libmysofa with embedded zlib for the NEXO spatial daemon.

Only the C sources and notices listed below are downloaded. No subject HRIR
dataset or third-party binary is incorporated. The cache is OUTPUT/sofa.
"""
import argparse
import hashlib
from pathlib import Path
import re
import subprocess
import urllib.request

import pefile

GENERATOR = "Visual Studio 18 2026"
SOFA = "hoene/libmysofa/v1.3.5"
ZLIB = "madler/zlib/v1.3.1"
# Git trees 6cc5b15a73e9bd97810d03767082edda7f315881 and
# 51b7f2abdade71cd9bb0e7a373ef2610ec6f9daf respectively.
SOURCES = dict(line.split()[::-1] for line in """
9c8713ccc5d6d93d20c7a1cfcb876e64baf551bfbe67faa4e60d39cda9ffd023 LICENSE
36e78e053d1e878108fc60d504623011dd0f017b7ce200802bea23ebc8745659 src/hdf/btree.c
d3a1a87949d017484a18fa808f8baa14e7cd0cdc217109a6f081116dbda4e291 src/hdf/dataobject.c
040623348d84c6e8a01eaf1dd5e3cfd8dbf0152dde33f313bf0ac3c4438ee6c5 src/hdf/fractalhead.c
eee6901aeb66f18338a08ee8d19e1f0fad50c7a3161f604055c63dda1af56389 src/hdf/gcol.c
c40914a880b7ca3fb2fcff5b4be5eb639ba41c995a73fb634e0a786f66c9cad7 src/hdf/gunzip.c
ec6a3a98dacea6b0bbfb56a80ee1f5845b5c5868359346c0b0b457d244bf9ef3 src/hdf/reader.h
a7a7a47e8af3e79fa8732eb90ab8626ba5094fd3997f468410abf68e6329551d src/hdf/superblock.c
bbbd09b282b343b05b1ab52a9f11ef0d480f80f36e431a383bc2d9ffda2c46eb src/hrtf/cache.c
60824ccc8ee432a66523f0bf78fa21095fa865541b37cda875ec95a5c12bb042 src/hrtf/check.c
22124f34994fcb43e3fc38a11dd9876b1aa83b4bdd9719eca1c20b09ea178297 src/hrtf/easy.c
a554ad7b3c25f9d2a685b60e1fe9887b6167f9e81e4e114c570c5a51fbce7e44 src/hrtf/interpolate.c
85c37d31b681e5c672691068703eaaa96268f83cc6dfc7be8d39324784e108c7 src/hrtf/kdtree.c
76375b37d4f28cae42ed05cd11a7a6e92635ea0c2387518d5479ed8d9d761d64 src/hrtf/kdtree.h
2b2bcdb4f1d2c3c0004239a45693c9e9a061cdd85438f7c0027dbdad706e65e1 src/hrtf/lookup.c
3aa186feb3f1da3df1a7c23a33388bf4a5395c4525f58ce7d671ed1a9caa157b src/hrtf/loudness.c
46f839d071f585f395890041def7e1599ee95e30367998637f935e06fe04f7a2 src/hrtf/minphase.c
fe24a1a424dae943624b942723af48b0f345d8d13911be88b0202096e546f834 src/hrtf/mysofa.h
1e0228bf33a72c83666514a075c44d4048b41f50594485645c39fee219c2ce71 src/hrtf/neighbors.c
da61f6c288c67953f0dc7c869495213cc5b5d231de047fe0d40a5589ed4b2411 src/hrtf/portable_endian.h
7c1cc180b4c051b068dabe38553219f0bd60c271c7c925a042992de4d9e59e8f src/hrtf/reader.c
26cd810bd00848b18c0a7dfac92eddaaacec2d7452ed49e82cd9125cfdcf9729 src/hrtf/resample.c
f670e0b200f9781d1378b01c7d9940f2ac985bc7096d0ee8c252f549c16e0846 src/hrtf/spherical.c
55238724d257d3221c6c16bfcf62d6990c176b248ad81786e0f100e172f4fa22 src/hrtf/tools.c
2fb4fa5f73609ab963fbd5c94f24fd2411d45ebec138b4af48d82ba75b3fb59e src/hrtf/tools.h
5e0e48b294e8a25884c39e6290199cd0df2e9ff5962347b8b738a0c7b0dc155e src/resampler/arch.h
1952bea036eff35fbd757a9c273ce0d26ebb3481b9bde3209811ed3d3ea8255a src/resampler/speex_resampler.c
ced479f7a027e2601c2c0ec129ba280d56e0021b0aa65f2e6f51e767efb3c622 src/resampler/speex_resampler.h
ff8acaf32db44c102238278f7d394899e4701e4a1a822938a6f134253eaf2707 src/resampler/stack_alloc.h
9cd1443a24ff2a3053961695bd432035c58347386a420d3388232376ebabe211 zlib/adler32.c
8fd16f0a7714d51c89c2eb37eb98ec15e8a4dc57ba343e7b7398b19144039fda zlib/crc32.c
9a2223575183ac2ee8a247f20bf3ac066e8bd0140369556bdbdffc777435749e zlib/crc32.h
48baf016326d8d5e3e32ac8153cc7e22f854b8e6834830b167b998a7fb1e7989 zlib/deflate.h
716fa648aca1bb06c219d7b97ad4846d8479206143bc39557bfd8283f5783e04 zlib/gzguts.h
e6ef64ce5dc0a4cd5c7ad08ceeb2b2a698b8447f6bd156057caeb2edab68c0cb zlib/inffast.c
05cc5dc9ff1da7b8b52a4bd8bda0d8a5c236a2f39efe84b941516ea13857e6c5 zlib/inffast.h
237ba710f090e432b62ebf963bee8b302867e9691406b2d3f8ee89ee7bfef9b0 zlib/inffixed.h
34c998ce0037c0537c04b03b276f680b945f9b2c9d1e01b287605bd6879f7fd2 zlib/inflate.c
e8d4a51b07694bf48cb91979c19974cf6a5ab0b8a09d26ec0d14df349230673e zlib/inflate.h
5d4f335221d2dc76f17abd2577d92c2d7baf68fa6d7f23373b360830493d1563 zlib/inftrees.c
0a0fcaf2ae2fae57426bdc06637270e9bba974f35202cadbdba479d946e6409d zlib/inftrees.h
845efc77857d485d91fb3e0b884aaa929368c717ae8186b66fe1ed2495753243 zlib/LICENSE
bb0a9d3ca88ee00c81adb7c636e73b97085f6ef1b52d6d58edbe2b6dc3adeb4d zlib/trees.h
f5134250a67d57459234b63858f0d9d3ef8dcc48e9e1028d3f4fdcf6eae677ae zlib/zconf.h
8a5579af72ea4f427ff00a4150f0ccb3fc5c1e4379f726e101133b1ab9fc600c zlib/zlib.h
8ced40d8c88588811edd2bdb35b7439983d5e1f8e9e32b8a3b244731f3c317b7 zlib/zutil.c
dddb2dc7a1dc339ecf2c8e089b366f08bb731c0839c7110240d17ce731bb4fea zlib/zutil.h
""".strip().splitlines())

CONFIG = """#define CMAKE_INSTALL_PREFIX "."
#define CPACK_PACKAGE_VERSION_MAJOR 1
#define CPACK_PACKAGE_VERSION_MINOR 3
#define CPACK_PACKAGE_VERSION_PATCH 5
"""
EXPORT = "#define MYSOFA_EXPORT __declspec(dllexport)\n"
PROJECT = """cmake_minimum_required(VERSION 3.24)
project(NexoSofa LANGUAGES C)
if(NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "libmysofa requires MSVC x64")
endif()
add_library(libmysofa SHARED
%s
)
target_include_directories(libmysofa PRIVATE generated sources/src sources/src/hrtf sources/zlib)
target_compile_definitions(libmysofa PRIVATE _USE_MATH_DEFINES _CRT_SECURE_NO_WARNINGS)
set_target_properties(libmysofa PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON
  MSVC_RUNTIME_LIBRARY MultiThreaded)
target_compile_options(libmysofa PRIVATE /GS /guard:cf /Brepro)
target_link_options(libmysofa PRIVATE /guard:cf /DYNAMICBASE /NXCOMPAT /Brepro /INCREMENTAL:NO)
"""


def update(path, data):
    if not path.exists() or path.read_bytes() != data:
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)


def sources(folder):
    for name, digest in SOURCES.items():
        path = folder / name
        if path.is_file():
            data = path.read_bytes()
        else:
            project = ZLIB if name.startswith("zlib/") else SOFA
            url = f"https://raw.githubusercontent.com/{project}/{name.removeprefix('zlib/')}"
            with urllib.request.urlopen(url, timeout=90) as response:
                data = response.read(4 * 1024 * 1024)
        if hashlib.sha256(data).hexdigest() != digest:
            raise SystemExit(f"Unexpected SHA256 in {name}, expected {digest}")
        update(path, data)
    # No unverified headers alongside the C sources.
    for path in folder.rglob("*"):
        if path.is_file() and path.relative_to(folder).as_posix() not in SOURCES:
            raise SystemExit(f"Unknown file in the libmysofa cache: {path}")


def notices(folder):
    parts = ["libmysofa 1.3.5\nhttps://github.com/hoene/libmysofa/tree/v1.3.5",
             (folder / "LICENSE").read_text(encoding="utf8"),
             "zlib 1.3.1 (inflate subset)\nhttps://github.com/madler/zlib/tree/v1.3.1",
             (folder / "zlib/LICENSE").read_text(encoding="utf8")]
    # Preserve the notices of the bundled Speex resampler and k-d tree.
    for name in ("src/hrtf/kdtree.c", "src/resampler/speex_resampler.c",
                 "src/resampler/speex_resampler.h", "src/resampler/arch.h",
                 "src/resampler/stack_alloc.h"):
        text = (folder / name).read_text(encoding="utf8")
        header = re.match(r"(?:/\*.*?\*/\s*)+", text, re.DOTALL)
        if not header or "Redistribution" not in header.group():
            raise SystemExit(f"Missing license for {name}")
        parts.append(name + "\n" + header.group().rstrip())
    return ("\n\n".join(part.rstrip() for part in parts) + "\n").encode("utf8")


def verify(path):
    with pefile.PE(str(path)) as pe:
        if pe.FILE_HEADER.Machine != 0x8664 or not pe.is_dll():
            raise SystemExit("Expected an x64 libmysofa DLL")
        imports = {item.dll.lower() for item in pe.DIRECTORY_ENTRY_IMPORT}
        if imports - {b"kernel32.dll"}:
            raise SystemExit(f"Unexpected libmysofa imports: {imports}")
        required = {b"mysofa_open_data", b"mysofa_getfilter_float", b"mysofa_close"}
        if required - {s.name for s in pe.DIRECTORY_ENTRY_EXPORT.symbols}:
            raise SystemExit("libmysofa does not export all required functions")


def prepare(folder, generator=GENERATOR):
    base = folder.resolve() / "sofa"
    src, build = base / "sources", base / "build"
    sources(src)
    notice = notices(src)
    update(base / "generated/config.h", CONFIG.encode("ascii"))
    update(base / "generated/mysofa_export.h", EXPORT.encode("ascii"))
    c_files = "\n".join("  sources/" + n for n in SOURCES if n.endswith(".c"))
    update(base / "CMakeLists.txt", (PROJECT % c_files).encode("ascii"))
    subprocess.run(["cmake", "-S", base, "-B", build, "-G", generator, "-A", "x64"], check=True)
    subprocess.run(["cmake", "--build", build, "--config", "Release",
                    "--target", "libmysofa", "--parallel", "2"], check=True)
    dll = build / "Release/libmysofa.dll"
    verify(dll)
    update(folder / "bin/SOFA-LICENSE.txt", notice)
    update(folder / "bin/libmysofa.dll", dll.read_bytes())
    print(f"libmysofa x64 SHA256 {hashlib.sha256(dll.read_bytes()).hexdigest()}", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--generator", default=GENERATOR)
    opts = parser.parse_args()
    prepare(opts.output, opts.generator)
