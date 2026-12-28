"""Verify the private release bindings without starting the game or opening sockets."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import pefile

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import private_images


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("payload", type=Path)
    a = p.parse_args()
    host = a.payload / "BlackOps.exe"
    source = a.payload / "NexoBO1"
    private_images.verify(host, source)
    with pefile.PE(str(host), fast_load=True) as pe:
        flags = pe.OPTIONAL_HEADER.DllCharacteristics
        if flags & 0x4140 != 0x4140:
            raise SystemExit("Expected CFG, NX and dynamic base")
    print("PASS launcher CFG, NX, ASLR and embedded nine-image binding")
    # A previous release accidentally mixed into a user's folder must stop
    # before loading the engine. Only disposable files are used here.
    with tempfile.TemporaryDirectory(prefix="nexo-image-check-") as td:
        folder = Path(td)
        exe = folder / "NexoCheck.exe"
        shutil.copyfile(host, exe)
        paths = private_images.ENGINE + private_images.FILES
        module = folder / "NexoBO1"
        for name in paths + private_images.SPATIAL:
            path = module / name
            path.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(source / name, path)
        for name in paths:
            path = module / name
            for state in ("missing", "incomplete"):
                if state == "missing":
                    path.unlink()
                else:
                    path.write_bytes(b"incomplete installation")
                for args in ([], ["--local-peer", "qa"]):
                    rc = subprocess.run([exe, *args], cwd=folder, env={**os.environ, "BO1_N4_QA": "1"},
                                        timeout=15, creationflags=subprocess.CREATE_NO_WINDOW).returncode
                    if rc != 5:
                        raise SystemExit(f"Expected verification failure for {name} ({state}), got {rc}")
            shutil.copyfile(source / name, path)
        def check_audio(expected):
            rc = subprocess.run([exe, "--verify-audio"], cwd=folder, env={**os.environ, "BO1_N4_QA": "1"},
                                timeout=15, creationflags=subprocess.CREATE_NO_WINDOW).returncode
            if rc != expected:
                raise SystemExit(f"Audio integrity state {rc}, expected {expected}")
        for name in private_images.SPATIAL:
            path = module / name
            path.unlink()
            check_audio(6)
            path.write_bytes(b"incomplete")
            check_audio(6)
            shutil.copyfile(source / name, path)
        check_audio(0)
        print("PASS 6 isolated audio fallback checks and verified audio recovery")
        private_images.verify(exe, module)
        print("PASS 24 isolated incomplete-installation checks and restored binding")


if __name__ == "__main__":
    main()
