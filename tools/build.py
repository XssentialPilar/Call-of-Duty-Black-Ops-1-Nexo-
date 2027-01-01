"""Build the Nexo Windows modules in a fresh directory, outside this checkout."""
from pathlib import Path
import argparse
import shutil
import subprocess as sp
import sys

BASE = "f4231e41fcef1cb565462d90a49d83ef75195a62"
ORIGIN = "https://github.com/HDErick/OpenBLOPS-NX.git"
PROJECT = Path(__file__).resolve().parents[1]

def run(*command, cwd=None):
    sp.run(list(map(str, command)), check=True, cwd=cwd)

def prepare(folder):
    src = folder / "engine"
    src.mkdir(parents=True)
    run("git", "init", "-q", src)
    run("git", "config", "core.autocrlf", "false", cwd=src)
    run("git", "fetch", "--depth=1", ORIGIN, BASE, cwd=src)
    run("git", "checkout", "-q", "--detach", BASE, cwd=src)
    for patch in sorted((PROJECT / "engine" / "changes").glob("*.patch")):
        # Some upstream sources have committed CRLF context and our patches use LF.
        run("git", "apply", "--ignore-space-change", "--whitespace=nowarn", patch, cwd=src)
    shutil.copytree(PROJECT / "engine" / "overlay", src, dirs_exist_ok=True)
    return src

def build(folder, generator, *, native_audio_only=False):
    if __package__:
        from . import prepare_dtls, prepare_ice
    else:
        import prepare_dtls, prepare_ice
    prepare_dtls.prepare(folder, generator)
    prepare_ice.prepare(folder, generator)
    for mode, story in [("story", "ON"), ("multiplayer", "OFF")]:
        build_dir = folder / mode
        run("cmake", "-S", folder / "engine", "-B", build_dir, "-G", generator,
            "-A", "Win32", "-DBO1_LOCAL_MODULES=ON", "-DKISAK_SP=" + story,
            "-DKISAK_DIRECT_CONNECT=ON", "-DKISAK_EXPERIMENTAL_SPLITSCREEN=ON",
            "-DOPENBLOPS_OFFLINE_MENUS=ON", "-DOPENBLOPS_PC_OUTPUT_DIR=" + (folder / "bin").as_posix())
        run("cmake", "--build", build_dir, "--config", "Release", "--", "/verbosity:minimal")

    if __package__:
        from . import prepare_sofa
    else:
        import prepare_sofa
    if not native_audio_only:
        prepare_sofa.prepare(folder, generator)
        build_audio_targets(folder, generator)
    build_languages(folder, generator)
    build_host(folder, native_audio_only=native_audio_only)


def build_languages(folder, generator):
    run(sys.executable, "-B", PROJECT / "tools/compile_text.py", folder / "engine/src")
    directory = folder / "languages"
    run("cmake", "-S", PROJECT / "engine/languages", "-B", directory, "-G", generator,
        "-A", "Win32", "-DT5_SOURCE=" + (folder / "engine/src").as_posix())
    run("cmake", "--build", directory, "--config", "Release", "--target", "NexoLanguages",
        "--", "/verbosity:minimal")


def build_audio_targets(folder, generator):
    for arch, target, ext in [("Win32", "bo1_audio_hook_x86", ".dll"),
                              ("x64", "bo1_spatial_daemon_x64", ".exe")]:
        directory = folder / ("renderer-" + arch)
        run("cmake", "-S", folder / "engine/src/spatial24", "-B", directory,
            "-G", generator, "-A", arch)
        run("cmake", "--build", directory, "--config", "Release", "--target",
            target, "--", "/verbosity:minimal")
        filename = target + ext
        shutil.copyfile(directory / "Release" / filename, folder / "bin" / filename)


def build_host(folder, *, native_audio_only=False):
    # Link only after both engine images are final. The binding table lives
    # in the build directory and is never loaded from a writable sidecar.
    if __package__:
        from . import private_images
    else:
        import private_images
    private_images.write_header(folder, native_audio_only=native_audio_only)
    run("cmake", "--build", folder / "story", "--config", "Release", "--target", "BO1Host",
        "--", "/verbosity:minimal")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("output", type=Path)
    p.add_argument("--generator", default="Visual Studio 18 2026")
    p.add_argument("--native-audio-only", action="store_true", help="Omit and disable the optional external spatial renderer")
    p.add_argument("--prepare-only", action="store_true")
    p.add_argument("--verify-symbols", action="store_true",
                   help="Verify matching private Release PDB/MAP files after building (requires pefile)")
    p.add_argument("--resume", action="store_true", help="Use an already prepared source tree")
    args = p.parse_args()
    if args.prepare_only and args.verify_symbols:
        p.error("--verify-symbols requires a build")
    path = args.output.resolve()
    if path.is_relative_to(PROJECT) or str(path).startswith("\\\\"):
        sys.exit("Choose a short, local output path outside the checkout.")
    if not args.resume:
        if path.exists() and any(f.name not in ("dtls", "wolf") or not f.is_dir() for f in path.iterdir()):
            sys.exit("Output directory is not empty. Use a new directory or --resume.")
        prepare(path)
    if not args.prepare_only:
        build(path, args.generator, native_audio_only=args.native_audio_only)
        if args.verify_symbols:
            run(sys.executable, PROJECT / "tools" / "symbols.py", path / "bin",
                "--output", path / "symbols.json")
