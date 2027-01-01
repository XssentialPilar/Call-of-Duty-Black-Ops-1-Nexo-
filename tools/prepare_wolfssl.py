"""Build the pinned RFC 9147 provider alongside TF-PSA, outside the checkout."""
import hashlib
import shutil
import subprocess
import tarfile
import urllib.request

VERSION = "5.9.6"
NAME = f"wolfssl-{VERSION}-stable"
URL = f"https://codeload.github.com/wolfSSL/wolfssl/tar.gz/refs/tags/v{VERSION}-stable"
DIGEST = "e22c032dd03c637f27907b56284d5f17cd3d811ec149fe25cefc6909179a56a2"
LICENSE_DIGEST = "8ceb4b9ee5adedde47b31e975c1d90c73ad27b6b165a1dcd80c7c545eb65b903"
OPTIONS = (
    # The original engine statically links LibTomMath's distinct mp_rand ABI.
    # Keep the wolfCrypt definition and all of its callers in their own namespace.
    "-DCMAKE_C_FLAGS=/GS /guard:cf /Dmp_rand=nexo_wolf_mp_rand",
    "-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreadedDLL",
    "-DBUILD_SHARED_LIBS=OFF",
    "-DWOLFSSL_EXAMPLES=no",
    "-DWOLFSSL_CRYPT_TESTS=no",
    "-DWOLFSSL_DTLS=yes",
    "-DWOLFSSL_TLS13=yes",
    "-DWOLFSSL_DTLS13=yes",
    "-DWOLFSSL_DTLS_CID=yes",
    "-DWOLFSSL_HRR_COOKIE=yes",
    "-DWOLFSSL_DTLS_MTU=yes",
    "-DWOLFSSL_CURVE25519=small",
    "-DWOLFSSL_PSK=yes",
    "-DWOLFSSL_OLD_TLS=no",
    "-DWOLFSSL_MLKEM=no",
    "-DWOLFSSL_CHACHA=yes",
    "-DWOLFSSL_POLY1305=yes",
    "-DWOLFSSL_SESSION_TICKET=no",
    "-DWOLFSSL_EARLYDATA=no",
    "-DWOLFSSL_DH=no",
    "-DWOLFSSL_RSA=no",
    "-DWOLFSSL_TLSV12=no",
)


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def binding(prefix):
    items = [prefix / "lib/wolfssl.lib", prefix / "include/wolfssl/options.h",
             prefix / "include/wolfssl/version.h", prefix / "include/wolfssl/ssl.h"]
    return hashlib.sha256("\n".join([DIGEST, *OPTIONS, *map(sha, items)]).encode()).hexdigest()


def sdk_ready(prefix):
    try:
        return (sha(prefix / "wolfSSL.COPYING") == LICENSE_DIGEST and
                (prefix / "wolfssl.sdk").read_text("ascii") == binding(prefix))
    except (OSError, UnicodeError):
        return False


def prepare(folder, generator):
    base = folder / "wolf"
    prefix = folder / "dtls/install"
    if sdk_ready(prefix):
        return
    base.mkdir(parents=True, exist_ok=True)
    archive = base / (NAME + ".tar.gz")
    if not archive.is_file():
        with urllib.request.urlopen(URL, timeout=120) as response:
            data = response.read()
        if hashlib.sha256(data).hexdigest() != DIGEST:
            raise SystemExit("Unexpected wolfSSL release digest")
        archive.write_bytes(data)
    if sha(archive) != DIGEST:
        raise SystemExit("Unexpected cached wolfSSL release digest")
    with tarfile.open(archive, "r:gz") as release:
        release.extractall(base, filter="data")
    source = base / NAME
    if sha(source / "COPYING") != LICENSE_DIGEST:
        raise SystemExit("Unexpected wolfSSL license")
    build = base / "build"
    toolset = ("-T", "v145") if generator == "Visual Studio 18 2026" else ()
    subprocess.run(["cmake", "-S", source, "-B", build, "-G", generator, "-A", "Win32",
                    *toolset, *OPTIONS, f"-DCMAKE_INSTALL_PREFIX={prefix.as_posix()}"], check=True)
    subprocess.run(["cmake", "--build", build, "--config", "Release", "--parallel", "6"], check=True)
    subprocess.run(["cmake", "--install", build, "--config", "Release"], check=True)
    shutil.copyfile(source / "COPYING", prefix / "wolfSSL.COPYING")
    (prefix / "wolfssl.sdk").write_text(binding(prefix), encoding="ascii")
    if not sdk_ready(prefix):
        raise SystemExit("Incomplete wolfSSL installation")
