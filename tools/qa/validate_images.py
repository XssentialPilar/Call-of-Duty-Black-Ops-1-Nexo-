"""Verify the private release bindings without starting the game or opening sockets."""
import argparse
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import private_images
import verify_pe


def verify_recovery(host):
    # The language DLL itself may be missing. These two messages must be
    # present as UTF-16 in the executable for all supported recovery locales.
    path = private_images.ROOT / "engine/overlay/src/win32/bo1_startup.h"
    strings = re.findall(r'^\s+L"([^"]+)"', path.read_text(encoding="utf-8-sig"), re.MULTILINE)
    image = host.read_bytes()
    if len(set(strings)) != 28 or any(s.encode("utf-16-le") + b"\0\0" not in image for s in strings):
        raise SystemExit("Missing or incorrectly encoded recovery messages")
    print("PASS 28 embedded recovery texts for 14 locales")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("payload", type=Path)
    p.add_argument("--native-audio-only", action="store_true")
    p.add_argument("--game-directory", type=Path,
                   help="Use the installed binkw32.dll in the temporary module load test")
    a = p.parse_args()
    audio = () if a.native_audio_only else private_images.SPATIAL
    host = a.payload / "BlackOps.exe"
    source = a.payload / "NexoBO1"
    private_images.verify(host, source, native_audio_only=a.native_audio_only)
    verify_recovery(host)
    verify_pe.verify(host, source, native_audio_only=a.native_audio_only)
    print("PASS embedded image binding")
    # A previous release accidentally mixed into a user's folder must stop
    # before loading the engine. Only disposable files are used here.
    with tempfile.TemporaryDirectory(prefix="nexo-image-check-") as td:
        folder = Path(td)
        exe = folder / "NexoCheck.exe"
        shutil.copyfile(host, exe)
        paths = private_images.ENGINE + private_images.FILES
        module = folder / "NexoBO1"
        for name in paths + audio + private_images.LOCALE:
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
        if a.native_audio_only:
            check_audio(6)
            # A stale installation must never re-enable the external renderer.
            for name in private_images.SPATIAL:
                (module / name).write_bytes(b"old installation")
            check_audio(6)
            for name in private_images.SPATIAL:
                (module / name).unlink()
            print("PASS external audio disabled on clean and upgraded installations")
        else:
            for name in private_images.SPATIAL:
                path = module / name
                path.unlink()
                check_audio(6)
                path.write_bytes(b"incomplete")
                check_audio(6)
                shutil.copyfile(source / name, path)
            check_audio(0)
            print("PASS 6 isolated audio fallback checks and verified audio recovery")
        # The target bytes are genuine. A junction to either private folder
        # must still fail before loading code. Everything stays under td.
        import _winapi
        for original in (module / "BO1-Pads", module):
            target = folder / (original.name + "-fixture")
            original.rename(target)
            try:
                _winapi.CreateJunction(str(target), str(original))
                try:
                    check_audio(5)
                finally:
                    original.rmdir()  # Only the empty junction, never the target
            finally:
                target.rename(original)
            check_audio(6 if a.native_audio_only else 0)
        print("PASS both private directory junctions rejected and ordinary folders restored")
        def language_status(expected):
            result = subprocess.run([exe, "--verify-languages"], cwd=folder,
                                    env={**os.environ, "BO1_N4_QA": "1"}, timeout=45,
                                    creationflags=subprocess.CREATE_NO_WINDOW)
            if result.returncode != expected:
                raise SystemExit(f"Language status {result.returncode}, expected {expected}")
        name, = private_images.LOCALE
        language_status(8)  # no packs
        provider = module / name
        provider.unlink()
        language_status(7)
        provider.write_bytes(b"wrong version")
        language_status(7)
        shutil.copyfile(source / name, provider)
        shutil.copytree(source / "Languages", module / "Languages")
        language_status(0)
        sample = module / "Languages/es-419/localizedstrings/menu.str"
        reference = sample.read_bytes()
        sample.write_bytes(reference[:-1] + b"!")
        language_status(8)  # same size, wrong content
        sample.write_bytes(reference)
        language_status(0)
        print("PASS optional provider identity and pack integrity")
        private_images.verify(exe, module, native_audio_only=a.native_audio_only)
        print("PASS 24 isolated incomplete-installation checks and restored binding")
        if a.game_directory:
            shutil.copyfile(a.game_directory / "binkw32.dll", folder / "binkw32.dll")
            for mode in ("story", "mp"):
                rc = subprocess.run([exe, "--verify-engine-" + mode], cwd=folder,
                                    env={**os.environ, "BO1_N4_QA": "1"}, timeout=30,
                                    creationflags=subprocess.CREATE_NO_WINDOW).returncode
                if rc != 0:
                    raise SystemExit(f"{mode} module load/ABI verification failed ({rc})")
                print(f"PASS {mode} engine imports and ABI with retail video DLL")


if __name__ == "__main__":
    main()
