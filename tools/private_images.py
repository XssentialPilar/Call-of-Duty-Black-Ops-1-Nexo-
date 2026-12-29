"""Bind the private DLLs to the launcher at link time. No runtime sidecar."""
import hashlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ENGINE = ("BO1-Story.dll", "BO1-Multiplayer.dll")
FILES = ("steam_api.dll", "msvcp140.dll", "vcruntime140.dll", "BO1-Pads/SDL3.dll")
SPATIAL = ("bo1_audio_hook_x86.dll", "bo1_spatial_daemon_x64.exe", "libmysofa.dll")
LOCALE = ("BO1-Languages.dll",)
MAGIC = b"NEXO-LOCAL-IMAGES-02"


def checksum(path):
    return hashlib.sha256(path.read_bytes()).digest()


def write_header(folder):
    pinned = {}
    for entry in (ROOT / "installer/dependencies.sha256").read_text(encoding="utf8").splitlines():
        digest, name = entry.split("  ", 1)
        pinned[name] = bytes.fromhex(digest)
    hashes = [checksum(folder / "bin" / name) for name in ENGINE]
    hashes.append(checksum(folder / "engine/src/steam/redistributable_bin/steam_api.dll"))
    hashes.extend(pinned[name] for name in ("runtime/msvcp140.dll", "runtime/vcruntime140.dll", "SDL/SDL3.dll"))
    hashes.extend(checksum(folder / "bin" / name) for name in SPATIAL + LOCALE)
    blob = MAGIC + b"".join(hashes)
    header = folder / "story/bo1_private_images.h"
    contents = ("#pragma once\ninline constexpr unsigned char imageTable[] = {"
                + ",".join(map(str, blob)) + "};\n").encode("ascii")
    if not header.exists() or header.read_bytes() != contents:
        header.write_bytes(contents)


def verify(host, module):
    expected = MAGIC + b"".join(checksum(module / name) for name in ENGINE + FILES + SPATIAL + LOCALE)
    if expected not in host.read_bytes():
        raise SystemExit("Launcher does not match the ten packaged images. Rebuild the launcher last.")
