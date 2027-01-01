"""Compile and run the in-memory ingress checks for both Win32 game modules."""
import argparse
from pathlib import Path
import shutil
import subprocess
import tempfile

from validate_secure_lan import CLIENT, HERE, LIBS, compiler_environment


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", type=Path, help="wolfSSL and TF-PSA Win32 installation with include/ and lib/")
    parser.add_argument("--vcvars", type=Path)
    args = parser.parse_args()
    sdk = args.sdk.resolve()
    ice = sdk.parents[1] / "ice/install"
    with tempfile.TemporaryDirectory(prefix="nexo-ingress-") as tmp:
        work = Path(tmp)
        env = compiler_environment(work, args.vcvars)
        compiler = shutil.which("cl.exe", path=next(v for k, v in env.items() if k.upper() == "PATH"))
        if not compiler:
            raise SystemExit("Win32 C++ compiler not available.")
        flags = [compiler, "/nologo", "/MD", "/O2", "/EHsc", "/std:c++20", "/UNDEBUG", "/GS", "/guard:cf"]

        def check(name, sources):
            exe = work / f"{name}.exe"
            subprocess.run([*flags, f"/Fe:{exe}", *sources], cwd=work, env=env, check=True)
            subprocess.run([exe], cwd=work, env=env, check=True, timeout=15)

        check("ingress", [HERE.parent / "tests/ingress.cpp"])
        check("pacing", [f"/I{CLIENT}", HERE.parent / "tests/host_pacing.cpp"])
        check("fair_play", [HERE.parent / "tests/fair_play.cpp"])
        check("game_wire", [HERE.parent / "tests/game_wire.cpp"])
        for mode in ("MP", "SP"):
            check(f"ingress-{mode}", [
                "/D_CRT_SECURE_NO_WARNINGS", "/DBO1_LOCAL_MODULES", "/DNEXO_TEST_KEY", f"/DKISAK_{mode}",
                f"/I{CLIENT}", f"/I{sdk / 'include'}", f"/I{ice / 'include'}",
                HERE / "p2p_ingress.cpp", CLIENT / "bo1_lan.cpp", CLIENT / "bo1_dtls.cpp",
                "/link", "/guard:cf", "/DYNAMICBASE", "/NXCOMPAT",
                *(sdk / "lib" / f"{name}.lib" for name in LIBS), ice / "lib/juice.lib",
                "user32.lib", "bcrypt.lib", "iphlpapi.lib", "ws2_32.lib", "advapi32.lib", "crypt32.lib",
            ])


if __name__ == "__main__":
    main()
