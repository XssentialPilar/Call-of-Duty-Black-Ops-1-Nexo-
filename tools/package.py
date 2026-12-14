"""Make the offline Windows installer in a clean package directory."""
import argparse
import hashlib
from pathlib import Path
import shutil
import subprocess
import sys

PROJECT = Path(__file__).resolve().parents[1]

def copy(src, dest):
    dest.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(src, dest)

def build(out, deps):
    package = out / "package"
    if package.exists():
        sys.exit("Use an output folder without a previous package directory.")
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
    for filename in ("Compilar.py", "Disco.cs", "Ensayar.cs", "Motor.cs",
                     "Nexo.ico", "Nexo.manifest", "Ventana.cs", "Localization.cs", "Dialogs.cs", "check_locales.py"):
        copy(PROJECT / "installer" / filename, package / "installer" / filename)
    for f in (PROJECT / "installer/locales").glob("*.txt"):
        copy(f, package / "installer/locales" / f.name)
    for f in checked:
        location = {"SDL": module / "BO1-Pads", "runtime": module,
                    "DirectX": package / "DirectX", "UCRT": package / "UCRT"}
        copy(deps / f, location[f.parts[0]] / f.name)
    for name in ("BO1-Story.dll", "BO1-Multiplayer.dll", "BO1Host.exe"):
        f = out / "bin" / name
        raw = f.read_bytes().lower().replace(b"\x00", b"").replace(b"\\", b"/")
        if b":/users/" in raw:
            sys.exit("Rebuild in a neutral directory to avoid embedding a Windows profile path.")
        copy(f, payload / "BlackOps.exe" if name.endswith(".exe") else module / name)
    copy(out / "engine/src/steam/redistributable_bin/steam_api.dll", module / "steam_api.dll")
    copy(PROJECT / "LICENSE", module / "LICENSE.txt")
    for f in (PROJECT / "assets").rglob("*"):
        if f.suffix in (".png", ".txt", ".bgra") and f.is_file():
            copy(f, module / f.relative_to(PROJECT / "assets"))
    subprocess.run([sys.executable, package / "installer/Compilar.py"], check=True)
    exe = package / "Entrega/Nexo-BO1-1.0.3.exe"
    (exe.parent / "SHA256SUMS.txt").write_bytes(
        (hashlib.sha256(exe.read_bytes()).hexdigest() + "  " + exe.name + "\n").encode("ascii"))

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, help="Build directory used with build.py")
    parser.add_argument("dependencies", type=Path, help="Root of the verified x86 dependencies")
    opts = parser.parse_args()
    if not __debug__:
        sys.exit("Run without Python optimization so packaging checks are enabled.")
    build(opts.output.resolve(), opts.dependencies.resolve())
