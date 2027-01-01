"""Prepare wolfSSL for DTLS 1.3 and TF-PSA for PAKE and HKDF (Win32 /MD)."""
if __package__:
    from . import prepare_wolfssl
else:
    import prepare_wolfssl
import argparse
import hashlib
import re
import shutil
import subprocess
import tarfile
import urllib.request
from pathlib import Path

PROJECT = Path(__file__).resolve().parents[1]
VERSION = "4.1.2"
PSA = "1.1.2"
THREADING = b"""#pragma once
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
typedef SRWLOCK mbedtls_platform_mutex_t;
typedef CONDITION_VARIABLE mbedtls_platform_condition_variable_t;
"""
NAME = f"mbedtls-{VERSION}"
ARCHIVE = NAME + ".tar.bz2"
DIGEST = "392215e5e4846df04e2f4c4516079303bd73edde837d8f3e68fb4d4d7ddf0126"
SUM_DIGEST = "8267cab9cd81f670a37ca44739fc7cd3f8ffc6e71233d0ad1b7728c38208066d"
URL = f"https://github.com/Mbed-TLS/mbedtls/releases/download/{NAME}/"
GENERATOR = "Visual Studio 18 2026"
LIBS = ("mbedtls", "mbedx509", "tfpsacrypto")
NOTICES = {
    "TF-PSA-Crypto.LICENSE": "da8c58f05f135a9d15e9ffad4ecf854cfcc1f014c8abfd75ba05f62630ccc118",
    "LICENSE": "9b405ef4c89342f5eae1dd828882f931747f71001cfba7d114801039b52ad09b",
    "everest.md": "96a16739f1453480c84b1c787f0d48ea15c1d307af0a2e9baea4d98b0f1d83f2",
    "p256-m.md": "9708f7be7a7775254eacf8d7b3b2961e0905d203bda67c8be95e61c471664e39",
}
OPTIONS = [
    "-DCMAKE_POLICY_DEFAULT_CMP0091=NEW", "-DCMAKE_C_FLAGS=/GS /guard:cf",
    "-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreadedDLL",
    "-DMSVC_STATIC_RUNTIME=OFF", "-DGEN_FILES=OFF",
    "-DUSE_STATIC_MBEDTLS_LIBRARY=ON", "-DUSE_SHARED_MBEDTLS_LIBRARY=OFF",
    "-DENABLE_TESTING=OFF", "-DENABLE_PROGRAMS=OFF", "-DMBEDTLS_FATAL_WARNINGS=OFF",
]


def sdk_ready(prefix):
    return prepare_wolfssl.sdk_ready(prefix) and psa_ready(prefix)


def psa_ready(prefix):
    header = prefix / "include/mbedtls/build_info.h"
    if not header.is_file() or not re.search(rf'^#define MBEDTLS_VERSION_STRING\s+"{re.escape(VERSION)}"$',
                                            header.read_text(encoding="utf-8"), re.MULTILINE):
        return False
    psa = prefix / "include/tf-psa-crypto/build_info.h"
    config = prefix / "include/psa/crypto_config.h"
    threading = prefix / "include/mbedtls/threading_alt.h"
    if not psa.is_file() or not re.search(rf'^#define TF_PSA_CRYPTO_VERSION_STRING\s+"{re.escape(PSA)}"$',
                                          psa.read_text(encoding="utf-8"), re.MULTILINE):
        return False
    if not threading.is_file() or threading.read_bytes() != THREADING or not config.is_file():
        return False
    if not all("#define MBEDTLS_THREADING_" + option in config.read_text().splitlines()
               for option in ("C", "ALT")):
        return False
    for name in ("ssl", "ssl_cookie", "threading", "platform_util"):
        if not (prefix / "include/mbedtls" / f"{name}.h").is_file():
            return False
    for lib in LIBS:
        path = prefix / "lib" / f"{lib}.lib"
        if not path.is_file() or not path.stat().st_size:
            return False
    for name, digest in NOTICES.items():
        path = prefix / name
        if not path.is_file() or hashlib.sha256(path.read_bytes()).hexdigest() != digest:
            return False
    return True


def fetch(base, filename, expected):
    path = base / filename
    if path.is_file():
        content = path.read_bytes()
    else:
        with urllib.request.urlopen(URL + filename, timeout=90) as response:
            content = response.read()
    if hashlib.sha256(content).hexdigest() != expected:
        raise SystemExit(f"SHA256 mismatch in {filename}")
    if not path.is_file():
        path.write_bytes(content)
    print(f"{filename} SHA256 OK {expected}", flush=True)
    return path


def prepare(folder, generator=GENERATOR):
    base = folder / "dtls"
    source, build, prefix = base / NAME, base / "build", base / "install"
    prepare_wolfssl.prepare(folder, generator)
    if psa_ready(prefix) and (prefix / "cfg-gs-v1").is_file():
        print(f"Using Mbed TLS {VERSION} at {prefix}", flush=True)
        return
    base.mkdir(parents=True, exist_ok=True)
    sums = fetch(base, NAME + "-sha256sum.txt", SUM_DIGEST)
    if sums.read_text(encoding="ascii").split() != [DIGEST, ARCHIVE]:
        raise SystemExit("Unexpected release checksums")
    with tarfile.open(fetch(base, ARCHIVE, DIGEST), "r:bz2") as release:
        release.extractall(base, filter="data")

    # Use identical configuration headers in the static libraries and in consumers.
    psa = source / "tf-psa-crypto"
    config = psa / "include/psa/crypto_config.h"
    text = config.read_text(encoding="utf-8")
    for flag in ("MBEDTLS_THREADING_C", "MBEDTLS_THREADING_ALT"):
        if text.count("//#define " + flag + "\n") != 1:
            raise SystemExit("Unexpected TF-PSA threading configuration")
        text = text.replace("//#define " + flag + "\n", "#define " + flag + "\n")
    config.write_text(text, encoding="utf-8")
    (psa / "include/mbedtls/threading_alt.h").write_bytes(THREADING)

    def cmake(*args):
        subprocess.run(["cmake", *args], cwd=base, check=True)

    toolset = ("-T", "v145") if generator == GENERATOR else ()
    cmake("-S", source, "-B", build, "-G", generator, "-A", "Win32", *toolset,
          *OPTIONS, f"-DCMAKE_INSTALL_PREFIX={prefix}")
    cmake("--build", build, "--config", "Release", "--parallel", "6")
    cmake("--install", build, "--config", "Release")
    (prefix / "cfg-gs-v1").write_text("MSVC /GS /guard:cf\n", encoding="ascii")
    shutil.copyfile(source / "LICENSE", prefix / "LICENSE")
    shutil.copyfile(psa / "LICENSE", prefix / "TF-PSA-Crypto.LICENSE")
    (prefix / "include/mbedtls/threading_alt.h").write_bytes(THREADING)
    for package in ("everest", "p256-m"):
        shutil.copyfile(psa / "drivers" / package / "README.md", prefix / (package + ".md"))
    if not sdk_ready(prefix):
        raise SystemExit(f"Incomplete Mbed TLS {VERSION} installation at {prefix}")
    for lib in LIBS:
        path = prefix / "lib" / (lib + ".lib")
        print(path, hashlib.sha256(path.read_bytes()).hexdigest(), flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, help="Same output folder as tools/build.py")
    parser.add_argument("--generator", default=GENERATOR)
    args = parser.parse_args()
    folder = args.output.absolute()
    if folder.resolve().is_relative_to(PROJECT) or str(folder).startswith("\\\\"):
        parser.error("Choose a short, local output path outside the checkout.")
    prepare(folder, args.generator)
