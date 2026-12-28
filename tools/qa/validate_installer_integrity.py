"""Compile the x86 .NET 4 installer tests in isolation. No game or DirectX setup runs."""
import argparse
import gzip
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile


SETUP = Path(__file__).resolve().parents[2] / "installer"


def sample(work):
    """Tiny inert samples exercise the same preflight as a full release."""
    source = ["namespace Nexo { internal static class Contents {",
              "public static readonly string[] Bink=new string[0];"]
    for name, target in (("Game", r"NexoBO1\example.dll"), ("Dx", "example.cab"),
                         ("Ucrt", r"NexoBO1\example-runtime.dll")):
        raw = name.encode("ascii") * 70001
        (work / (name + "0.gz")).write_bytes(gzip.compress(raw, mtime=0))
        digest = hashlib.sha256(raw).hexdigest().upper()
        source.append(f'public static readonly Pieza[] {name}={{new Pieza('
                      f'{json.dumps(target)},"{name}0","{digest}",{len(raw)}L)}};')
    source.append("} }")
    (work / "Contenido.cs").write_text("\n".join(source), encoding="utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", type=Path, help="Use your own package/Build assets instead of inert samples")
    opts = parser.parse_args()
    csc = Path(os.environ["WINDIR"]) / "Microsoft.NET/Framework/v4.0.30319/csc.exe"
    ref = Path(os.environ.get("ProgramFiles(x86)", os.environ["ProgramFiles"])) / (
        "Reference Assemblies/Microsoft/Framework/.NETFramework/v4.0/Profile/Client")
    with tempfile.TemporaryDirectory(prefix="nexo-setup-check-") as tmp:
        work = Path(tmp)
        if not opts.build:
            sample(work)
        build = opts.build.resolve() if opts.build else work
        exe = work / "check.exe"
        args = [csc, "/nologo", "/noconfig", "/nostdlib+", "/platform:x86", "/codepage:65001",
                "/target:exe", "/define:TEST_NEXO", "/main:Nexo.Ensayar", "/out:" + str(exe)]
        args.extend("/reference:" + str(ref / (n + ".dll")) for n in
                    ("mscorlib", "System", "System.Core", "System.Windows.Forms", "System.Drawing"))
        args.extend(f"/resource:{p},locale.{p.stem}" for p in sorted((SETUP / "locales").glob("*.txt")))
        args.append(f"/resource:{SETUP / 'mp-host-root.png'},setup.mp")
        args.extend(f"/resource:{p},{p.stem}" for p in sorted(build.glob("*.gz"))
                    if re.fullmatch(r"(Game|Ucrt|Dx)\d+", p.stem))
        args.extend(sorted(SETUP.glob("*.cs")))
        args.append(build / "Contenido.cs")
        subprocess.run(args, cwd=work, check=True, timeout=90)
        subprocess.run([exe, "--verify-package"], cwd=work, check=True, timeout=90)


if __name__ == "__main__":
    main()
