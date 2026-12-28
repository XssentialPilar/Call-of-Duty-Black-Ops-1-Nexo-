"""Validate the solo campaign journal in two Win32 processes with temporary fixture data."""
import argparse
from pathlib import Path
import shutil
import subprocess
import tempfile

from validate_secure_lan import HERE, compiler_environment


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("src", type=Path, help="Expanded engine src directory")
    parser.add_argument("--vcvars", type=Path)
    args = parser.parse_args()
    src = args.src.resolve()
    with tempfile.TemporaryDirectory(prefix="nexo-campaign-") as tmp:
        work = Path(tmp)
        env = compiler_environment(work, args.vcvars)
        compiler = shutil.which("cl.exe", path=next(v for k, v in env.items() if k.upper() == "PATH"))
        if not compiler:
            raise SystemExit("Win32 C++ compiler not available.")
        exe = work / "campaign-disk.exe"
        subprocess.run([
            compiler, "/nologo", "/MD", "/O2", "/EHsc", "/std:c++20", "/UNDEBUG",
            f"/I{src}", f"/Fe:{exe}", HERE.parent / "tests/campaign_disk.cpp",
            src / "game_mp/checkpoint_archive.cpp",
        ], cwd=work, env=env, check=True)
        for phase in ("write", "read"):
            subprocess.run([exe, phase], cwd=work, env=env, check=True, timeout=20)
        print("Win32 campaign disk fixture passed (write, reopen, validate, fallback, new game).")


if __name__ == "__main__":
    main()
