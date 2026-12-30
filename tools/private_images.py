"""Bind the private DLLs to the launcher at link time. No runtime sidecar."""
import hashlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ENGINE = ("BO1-Story.dll", "BO1-Multiplayer.dll")
FILES = ("steam_api.dll", "msvcp140.dll", "vcruntime140.dll", "BO1-Pads/SDL3.dll")
SPATIAL = ("bo1_audio_hook_x86.dll", "bo1_spatial_daemon_x64.exe", "libmysofa.dll")
LOCALE = ("BO1-Languages.dll",)
MAGIC = b"NEXO-LOCAL-IMAGES-02"


NATIVE_MAGIC = b"NEXO-LOCAL-NATIVE-01"
# Block the exact previously quarantined release component in future builds.
QUARANTINED = bytes.fromhex("EE61D16FB1A005EFAD1C41A29AA96A3A43A4C551C92F4DF883B80903A910E49B")


def checksum(path):
    digest = hashlib.sha256(path.read_bytes()).digest()
    if digest == QUARANTINED:
        raise SystemExit("Quarantined component cannot be linked or packaged")
    return digest


def write_header(folder, *, native_audio_only=False):
    pinned = {}
    for entry in (ROOT / "installer/dependencies.sha256").read_text(encoding="utf8").splitlines():
        digest, name = entry.split("  ", 1)
        pinned[name] = bytes.fromhex(digest)
    hashes = [checksum(folder / "bin" / name) for name in ENGINE]
    hashes.append(checksum(folder / "engine/src/steam/redistributable_bin/steam_api.dll"))
    hashes.extend(pinned[name] for name in ("runtime/msvcp140.dll", "runtime/vcruntime140.dll", "SDL/SDL3.dll"))
    optional = () if native_audio_only else SPATIAL
    hashes.extend(checksum(folder / "bin" / name) for name in optional + LOCALE)
    blob = (NATIVE_MAGIC if native_audio_only else MAGIC) + b"".join(hashes)
    header = folder / "story/bo1_private_images.h"
    contents = ("#pragma once\n" + ("#define NEXO_NATIVE_AUDIO_ONLY 1\n" if native_audio_only else "")
                + "inline constexpr unsigned char imageTable[] = {"
                + ",".join(map(str, blob)) + "};\n").encode("ascii")
    if not header.exists() or header.read_bytes() != contents:
        header.write_bytes(contents)


def verify(host, module, *, native_audio_only=False):
    if native_audio_only and any((module / name).exists() for name in SPATIAL):
        raise SystemExit("Native audio packages must not contain external renderer files")
    images = ENGINE + FILES + (() if native_audio_only else SPATIAL) + LOCALE
    expected = (NATIVE_MAGIC if native_audio_only else MAGIC) + b"".join(checksum(module / name) for name in images)
    if expected not in host.read_bytes():
        raise SystemExit("Launcher does not match the packaged images. Rebuild the launcher last.")
