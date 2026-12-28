"""Compare local x86 streaming and path maintenance CPU costs. No network or game."""
import argparse
from pathlib import Path
import shutil
import subprocess
import tempfile

from validate_secure_lan import CLIENT, HERE, compiler_environment


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--vcvars", type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="nexo-frame-cost-") as tmp:
        work = Path(tmp)
        env = compiler_environment(work, args.vcvars)
        compiler = shutil.which("cl.exe", path=next(v for k, v in env.items() if k.upper() == "PATH"))
        if not compiler:
            raise SystemExit("Win32 C++ compiler not available.")
        for name in ("frame_cost", "path_policy"):
            exe = work / f"{name}.exe"
            subprocess.run([
                compiler, "/nologo", "/MD", "/O2", "/EHsc", "/std:c++20", "/W4", "/UNDEBUG",
                f"/I{CLIENT}", HERE / f"{name}.cpp", f"/Fe:{exe}",
            ], cwd=work, env=env, check=True)
            subprocess.run([exe], cwd=work, env=env, check=True, timeout=30)


if __name__ == "__main__":
    main()
