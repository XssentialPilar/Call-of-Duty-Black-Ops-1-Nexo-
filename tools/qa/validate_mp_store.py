"""Build Win32 tests using the matching expanded T5 stats layout, in a temporary directory."""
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
    overlay = HERE.parents[1] / "engine/overlay/src"
    with tempfile.TemporaryDirectory(prefix="nexo-profile-") as tmp:
        work = Path(tmp)
        env = compiler_environment(work, args.vcvars)
        compiler = shutil.which("cl.exe", path=next(v for k, v in env.items() if k.upper() == "PATH"))
        if not compiler:
            raise SystemExit("Win32 C++ compiler not available.")
        for name in ("mp_store", "guest_stats", "protected_profiles", "playercard_store", "match_progress"):
            exe = work / f"{name}.exe"
            source = HERE / "mp_store.cpp" if name == "mp_store" else HERE.parent / f"tests/{name}.cpp"
            subprocess.run([
                compiler, "/nologo", "/MD", "/O2", "/EHsc", "/std:c++20", "/UNDEBUG",
                "/DBO1_LOCAL_MODULES", "/DKISAK_MP", f"/I{overlay}", f"/I{src}", f"/I{src}/live",
                f"/Fe:{exe}", source,
            ], cwd=work, env=env, check=True)
            cases = {"mp_store": [["write"], ["read"]], "protected_profiles": [["profiles"]]}
            for params in cases.get(name, [[]]):
                subprocess.run([exe, *params], cwd=work, env=env, check=True, timeout=30)
        subprocess.run([
            compiler, "/nologo", "/MD", "/O2", "/EHsc", "/std:c++20", "/UNDEBUG", "/DKISAK_SP",
            "/Fe:match_zm.exe", HERE.parent / "tests/match_progress.cpp",
        ], cwd=work, env=env, check=True)
        subprocess.run([work / "match_zm.exe"], cwd=work, env=env, check=True, timeout=30)


if __name__ == "__main__":
    main()
