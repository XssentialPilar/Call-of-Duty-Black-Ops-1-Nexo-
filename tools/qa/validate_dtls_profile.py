"""Compile and run the Win32 in-memory DTLS profile test."""
import argparse
from pathlib import Path
import shutil
import subprocess
import tempfile

from validate_secure_lan import CLIENT, HERE, LIBS, compiler_environment


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", type=Path, help="Path to OUTPUT/dtls/install")
    parser.add_argument("--vcvars", type=Path)
    args = parser.parse_args()
    sdk = args.sdk.resolve()
    with tempfile.TemporaryDirectory(prefix="nexo-dtls-") as folder:
        work = Path(folder)
        env = compiler_environment(work, args.vcvars)
        path = next(v for k, v in env.items() if k.upper() == "PATH")
        compiler = shutil.which("cl.exe", path=path)
        if not compiler:
            raise SystemExit("Win32 C++ compiler not available.")
        for fixture in (HERE / "dtls_profile.cpp", HERE.parent / "tests/dtls.cpp"):
            binary = work / (fixture.stem + ".exe")
            subprocess.run([
                compiler, "/nologo", "/MD", "/O2", "/EHsc", "/std:c++20", "/GS", "/guard:cf",
                f"/I{CLIENT}", f"/I{sdk / 'include'}", fixture, CLIENT / "bo1_dtls.cpp",
                f"/Fe:{binary}", "/link", "/guard:cf", "/DYNAMICBASE", "/NXCOMPAT",
                *(sdk / "lib" / f"{name}.lib" for name in LIBS), "bcrypt.lib", "advapi32.lib", "ws2_32.lib", "crypt32.lib",
            ], cwd=work, env=env, check=True)
            subprocess.run([binary], cwd=work, env=env, check=True, timeout=30)


if __name__ == "__main__":
    main()
