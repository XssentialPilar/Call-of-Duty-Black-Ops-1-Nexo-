"""Exercise the production row batcher with a Win32 D3D9 HAL and randomized register writes."""
from pathlib import Path
import argparse
import shutil
import subprocess
import tempfile

from validate_secure_lan import compiler_environment


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("src", type=Path)
    parser.add_argument("--vcvars", type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as temp:
        wd = Path(temp)
        env = compiler_environment(wd, args.vcvars)
        cc = shutil.which("cl.exe", path=next(v for k, v in env.items() if k.upper() == "PATH"))
        source = Path(__file__).resolve().with_name("dx9_rows.cpp")
        subprocess.run([cc, "/nologo", "/O2", "/std:c++20", "/EHsc", "/UNDEBUG", f"/I{args.src.resolve()}",
                        source, "d3d9.lib", "user32.lib"], cwd=wd, env=env, check=True)
        subprocess.run([wd / "dx9_rows.exe"], cwd=wd, timeout=60, check=True)


if __name__ == "__main__":
    main()
