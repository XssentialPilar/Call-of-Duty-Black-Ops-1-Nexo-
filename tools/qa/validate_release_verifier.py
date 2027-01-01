"""Exercise the offline verifier against the archived 1.4.2-s2 release package on Windows."""
import argparse
from pathlib import Path
import shutil
import subprocess
import tempfile

SCRIPT = Path(__file__).resolve().parents[1] / "Verify-NexoBO1.ps1"
DLLS = ("BO1-Languages.dll", "BO1-Story.dll", "BO1-Multiplayer.dll", "BO1-Pads/SDL3.dll",
        "steam_api.dll", "msvcp140.dll", "vcruntime140.dll")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("package", type=Path, help="Archived folder containing Entrega and Payload")
    parser.add_argument("--earlier", type=Path, help="First 1.4.2 installer, if available")
    args = parser.parse_args()
    package = args.package.resolve()
    shell = shutil.which("pwsh.exe") or shutil.which("powershell.exe")
    if not shell:
        raise SystemExit("PowerShell required")
    with tempfile.TemporaryDirectory(prefix="Nexo [verify] ") as tmp:
        root = Path(tmp)

        def check(code, message, *options):
            result = subprocess.run([shell, "-NoProfile", "-NonInteractive", "-File", SCRIPT, *options],
                                    cwd=root, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=30)
            output = result.stdout.decode("utf-8", errors="replace").strip()
            if result.returncode != code or not output.startswith(message):
                raise SystemExit(f"Expected {code} {message}, got {result.returncode} {output}")

        setup = package / "Entrega/Nexo-BO1-1.4.2.exe"
        check(0, "MATCH", "-Installer", setup)
        if args.earlier:
            check(3, "OLD", "-Installer", args.earlier.resolve())
        fake = root / setup.name
        fake.write_bytes(b"test data")
        (root / "SHA256SUMS.txt").write_text("ignored", encoding="ascii")
        check(1, "MISMATCH", "-Installer", fake)
        check(2, "INCOMPLETE", "-Installer", root / "absent.exe")
        check(2, "Specify", "-Installer", setup, "-Launcher", fake)
        check(2, "Specify")
        check(2, "INCOMPLETE", "-Launcher", fake.name + ":stream")

        launcher = root / "NexoBO1.exe"
        original = package / "Payload"
        shutil.copyfile(original / "BlackOps.exe", launcher)
        for dll in DLLS:
            dest = root / "NexoBO1" / dll
            dest.parent.mkdir(exist_ok=True, parents=True)
            shutil.copyfile(original / "NexoBO1" / dll, dest)
        check(0, "MATCH", "-Launcher", launcher)
        launcher = launcher.rename(root / "Mi Black Ops.exe")
        check(0, "MATCH", "-Launcher", launcher.name)
        # Only disposable copies are modified. No installer, game or DLL is executed.
        for file in [launcher, *(root / "NexoBO1" / name for name in DLLS)]:
            with file.open("r+b") as stream:
                first = stream.read(1)
                stream.seek(0)
                stream.write(bytes([first[0] ^ 1]))
            check(1, "MISMATCH", "-Launcher", launcher)
            with file.open("r+b") as stream:
                stream.write(first)
        check(0, "MATCH", "-Launcher", launcher)
        (root / "NexoBO1" / DLLS[0]).unlink()
        check(2, "INCOMPLETE", "-Launcher", launcher)
        print("PASS installer, path handling, both layouts, eight individual mismatches and missing DLL")


if __name__ == "__main__":
    main()
