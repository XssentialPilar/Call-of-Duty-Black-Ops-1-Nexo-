"""Check omission, repair and rollback using a dedicated synthetic BO1 test tree."""
import argparse
import shutil
import subprocess
import sys
from pathlib import Path

from retail_fixtures import LANGUAGES, identifiers, synthesize

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import compile_text


def run(package, english=None):
    exe = package / "Build/Ensayar.exe"
    fixture = package / "Control Final"
    if not exe.is_file() or not (fixture / "entorno.test").is_file():
        raise ValueError("Expected a test-only package and isolated engine fixtures")
    if (fixture / "NexoBO1").exists():
        raise ValueError("Use a fresh pre-install Control Final fixture for the retail baseline")
    root = package / "Retail Test"
    root.mkdir(exist_ok=False)
    for asset in ("main", "zone/common"):
        shutil.copytree(fixture / asset, root / asset)
    for name in ("Mi Black Ops.exe", "binkw32.dll", "localization.txt"):
        shutil.copyfile(fixture / name, root / name)
    (root / "entorno.test").write_bytes(b"synthetic-v1")
    grouped = identifiers(compile_text, english)
    for lang in LANGUAGES:
        synthesize(root, grouped, lang, partial=lang == "french", wrong_id=lang == "german")
    # Confirm that the actual installer probe distinguishes a single
    # foreign chapter even with matching key sets and valid FF headers.
    shutil.copyfile(root / "zone/english/en_pentagon.ff", root / "mixed-episode.ff")
    result = subprocess.run([exe, "--verify-retail"], cwd=exe.parent, timeout=600,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                            creationflags=subprocess.CREATE_NO_WINDOW)
    sys.stdout.buffer.write(result.stdout)
    sys.stdout.buffer.flush()
    result.check_returncode()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("package", type=Path)
    parser.add_argument("--english-root", type=Path)
    args = parser.parse_args()
    run(args.package.resolve(), args.english_root)
