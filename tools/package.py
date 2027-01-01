"""Make the offline Windows installer in a clean package directory."""
import argparse
import hashlib
from pathlib import Path
import shutil
import subprocess
import sys
if __package__:
    from . import prepare_dtls, private_images, compile_text, verify_pe
else:
    import prepare_dtls, private_images, compile_text, verify_pe

PROJECT = Path(__file__).resolve().parents[1]

def copy(src, dest):
    dest.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(src, dest)

def license_text(sdk):
    if not prepare_dtls.sdk_ready(sdk):
        sys.exit(f"Missing or incomplete wolfSSL and Mbed TLS {prepare_dtls.VERSION} SDK and notices at {sdk}")
    sections = [
        (PROJECT / "LICENSE").read_bytes(),
        f"wolfSSL {prepare_dtls.prepare_wolfssl.VERSION} (GPLv3)\n"
        f"Copyright wolfSSL Inc.\n{prepare_dtls.prepare_wolfssl.URL}".encode("utf-8"),
        (sdk / "wolfSSL.COPYING").read_bytes(),
        f"Mbed TLS {prepare_dtls.VERSION}\nCopyright The Mbed TLS Contributors\n"
        f"{prepare_dtls.URL}{prepare_dtls.ARCHIVE}\n"
        "Nexo uses Mbed TLS and its bundled third-party code under Apache-2.0.\n"
        "The following upstream license file includes both upstream license options.".encode("utf-8"),
        (sdk / "LICENSE").read_bytes(),
        f"TF-PSA-Crypto {prepare_dtls.PSA}\nCopyright The Mbed TLS Contributors\nApache-2.0".encode("utf-8"),
        (sdk / "TF-PSA-Crypto.LICENSE").read_bytes(),
        b"Project Everest\nCopyright 2016-2018 INRIA and Microsoft Corporation\n"
        b"Copyright (c) INRIA and Microsoft Corporation. All rights reserved.",
        (sdk / "everest.md").read_bytes(),
        b"p256-m\nCopyright The Mbed TLS Contributors",
        (sdk / "p256-m.md").read_bytes(),
    ]
    return b"\n\n".join(sections)

def build(out, deps, *, native_audio_only=False):
    package = out / "package"
    if package.exists():
        sys.exit("Use an output folder without a previous package directory.")
    notices = license_text(out / "dtls/install")
    manifest = PROJECT / "installer" / "dependencies.sha256"
    checked = []
    for line in manifest.read_text(encoding="utf-8").splitlines():
        digest, name = line.split("  ", 1)
        f = deps / name
        if not f.is_file() or hashlib.sha256(f.read_bytes()).hexdigest() != digest:
            sys.exit("Dependency missing or changed: " + name)
        checked.append(Path(name))
    payload = package / "Payload"
    module = payload / "NexoBO1"
    (package / "Entrega").mkdir(parents=True)
    for filename in ("Compilar.py", "Disco.cs", "Ensayar.cs", "AudioTests.cs", "Motor.cs",
                     "Nexo.ico", "Nexo.manifest", "Ventana.cs", "Localization.cs", "Dialogs.cs", "TurnSettings.cs", "Packs.cs",
                     "check_locales.py", "mp-host-root.png"):
        copy(PROJECT / "installer" / filename, package / "installer" / filename)
    for f in (PROJECT / "installer/locales").glob("*.txt"):
        copy(f, package / "installer/locales" / f.name)
    for f in checked:
        location = {"SDL": module / "BO1-Pads", "runtime": module,
                    "DirectX": package / "DirectX", "UCRT": package / "UCRT"}
        copy(deps / f, location[f.parts[0]] / f.name)
    audio = () if native_audio_only else private_images.SPATIAL
    for name in ("BO1-Story.dll", "BO1-Multiplayer.dll", "BO1Host.exe") + audio + private_images.LOCALE:
        f = out / "bin" / name
        raw = f.read_bytes().lower().replace(b"\x00", b"").replace(b"\\", b"/")
        if b":/users/" in raw:
            sys.exit("Rebuild in a neutral directory to avoid embedding a Windows profile path.")
        copy(f, payload / "BlackOps.exe" if name=="BO1Host.exe" else module / name)
    copy(out / "engine/src/steam/redistributable_bin/steam_api.dll", module / "steam_api.dll")
    spatial = PROJECT / "engine/overlay/src/spatial24"
    config = module / "config"
    copy(spatial / "config/bo1_spatial_master.ini", config / "bo1_spatial_master.example.ini")
    for guide in ("PRESETS.md", "AUDIO.md"):
        copy(spatial / guide, config / guide)
    for layout in ("22_2", "24_1_10", "atmos_cinema_64", "wfs_128"):
        name = "custom_layouts/" + layout + ".json"
        copy(spatial / "config" / name, config / name)
    if not native_audio_only:
        notices += b"\n\n" + (out / "bin/SOFA-LICENSE.txt").read_bytes()
    notices += b"\n\n" + (PROJECT / "docs/json-MIT.txt").read_bytes()
    for name in ("bo1_motion.example.ini", "MOTION.md"):
        copy(PROJECT / "engine/overlay/src/gfx_d3d/filmic" / name, config / name)
    copy(PROJECT / "docs/windows-audio.md", config / "windows-audio.md")
    language_files = out / "bin/Languages"
    compile_text.verify(language_files, module / private_images.LOCALE[0])
    for file in sorted(language_files.rglob("*.str")):
        copy(file, module / "Languages" / file.relative_to(language_files))
    compile_text.verify(module / "Languages", module / private_images.LOCALE[0])
    private_images.verify(payload / "BlackOps.exe", module, native_audio_only=native_audio_only)
    verify_pe.verify(payload / "BlackOps.exe", module, native_audio_only=native_audio_only)
    notices += b"\n\n" + (PROJECT / "docs/controller-notices.txt").read_bytes()
    notices += b"\n\nlibjuice v1.7.6 (MPL 2.0), unmodified source available at\nhttps://github.com/paullouisageneau/libjuice/tree/9924b454794e00237192c799b7d07d9c7b00af2e\n"
    notices += (PROJECT / "docs/libjuice-MPL-2.0.txt").read_bytes()
    notices += b"\n\nSMAA (MIT) https://github.com/iryoku/smaa/tree/71c806a838bdd7d517df19192a20f0c61b3ca29d\n"
    notices += (PROJECT / "engine/overlay/src/gfx_d3d/smaa/LICENSE.txt").read_bytes()
    notices += b"\n\nSupplemental glyphs rasterized from Noto Sans JP/SC/KR and Roboto Condensed\n"
    for filename in ("noto-cjk-OFL.txt", "roboto-condensed-OFL.txt"):
        notices += (PROJECT / "docs" / filename).read_bytes() + b"\n"
    (module / "LICENSE.txt").write_bytes(notices)
    for f in (PROJECT / "assets").rglob("*"):
        if f.suffix in (".png", ".txt", ".bgra") and f.is_file():
            copy(f, module / f.relative_to(PROJECT / "assets"))
    flags = ["--native-audio-only"] if native_audio_only else []
    subprocess.run([sys.executable, package / "installer/Compilar.py", *flags], check=True)
    # Compilar names the installer after the manifest and verifies both PE versions.
    exe, = (package / "Entrega").glob("Nexo-BO1-*.exe")
    (exe.parent / "SHA256SUMS.txt").write_bytes(
        (hashlib.sha256(exe.read_bytes()).hexdigest() + "  " + exe.name + "\n").encode("ascii"))

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, help="Build directory used with build.py")
    parser.add_argument("dependencies", type=Path, help="Root of the verified x86 dependencies")
    parser.add_argument("--native-audio-only", action="store_true", help="Require a native-only launcher and omit the external renderer")
    opts = parser.parse_args()
    if not __debug__:
        sys.exit("Run without Python optimization so packaging checks are enabled.")
    build(opts.output.resolve(), opts.dependencies.resolve(), native_audio_only=opts.native_audio_only)
