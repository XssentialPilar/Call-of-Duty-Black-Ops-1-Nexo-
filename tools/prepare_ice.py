"""Build the pinned UDP ICE client for the Windows game DLLs."""
from pathlib import Path
import subprocess

REV = "9924b454794e00237192c799b7d07d9c7b00af2e"
URL = "https://github.com/paullouisageneau/libjuice.git"


def prepare(folder, generator):
    root = Path(folder).resolve() / "ice"
    source, build = root / "source", root / "build"
    if not source.exists():
        subprocess.run(["git", "clone", "--depth=1", "--branch=v1.7.6", URL, source], check=True)
    def git(*args):
        return subprocess.check_output(["git", "-C", source, *args], text=True).strip()
    if git("rev-parse", "HEAD") != REV or git("status", "--porcelain"):
        raise RuntimeError("Expected an unmodified libjuice v1.7.6 checkout")
    subprocess.run(["cmake", "-S", source, "-B", build, "-G", generator, "-A", "Win32",
                    "-DCMAKE_C_FLAGS=/GS /guard:cf", "-DBUILD_SHARED_LIBS=OFF", "-DNO_TESTS=ON", "-DNO_SERVER=ON",
                    "-DDISABLE_CONSENT_FRESHNESS=OFF", "-DUSE_NETTLE=OFF",
                    "-DCMAKE_INSTALL_PREFIX=" + str(root / "install")], check=True)
    subprocess.run(["cmake", "--build", build, "--config", "Release", "--target", "install"], check=True)
