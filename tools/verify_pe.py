"""Check release image mitigations without loading code or running the game."""
import argparse
from pathlib import Path

import pefile

if __package__:
    from . import private_images
else:
    import private_images


CF_INSTRUMENTED = 0x100
CF_FUNCTION_TABLE_PRESENT = 0x400
CFG_REQUIRED = CF_INSTRUMENTED | CF_FUNCTION_TABLE_PRESENT
I386 = pefile.MACHINE_TYPE["IMAGE_FILE_MACHINE_I386"]
AMD64 = pefile.MACHINE_TYPE["IMAGE_FILE_MACHINE_AMD64"]


def verify_image(path, machine=I386):
    with pefile.PE(str(path), fast_load=True) as pe:
        if pe.FILE_HEADER.Machine != machine or pe.is_dll() != (path.suffix.lower() == ".dll"):
            raise ValueError("unexpected image architecture or type")
        header = pe.OPTIONAL_HEADER
        for flag in ("DYNAMIC_BASE", "NX_COMPAT", "GUARD_CF"):
            if not header.DllCharacteristics & pefile.DLL_CHARACTERISTICS["IMAGE_DLLCHARACTERISTICS_" + flag]:
                raise ValueError(f"missing {flag}")
        reloc = header.DATA_DIRECTORY[pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_BASERELOC"]]
        if (pe.FILE_HEADER.IMAGE_FILE_RELOCS_STRIPPED or not reloc.VirtualAddress or
                reloc.Size < 8 or len(pe.get_data(reloc.VirtualAddress, reloc.Size)) != reloc.Size):
            raise ValueError("missing base relocation directory")
        pe.parse_data_directories(directories=[pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_LOAD_CONFIG"]])
        config = getattr(getattr(pe, "DIRECTORY_ENTRY_LOAD_CONFIG", None), "struct", None)
        flags = getattr(config, "GuardFlags", 0)
        if flags & CFG_REQUIRED != CFG_REQUIRED or not config.GuardCFCheckFunctionPointer:
            raise ValueError("missing CFG instrumentation or function table flag")
        # The high nibble specifies extra bytes per four-byte function RVA.
        entry_size = 4 + (flags >> 28)
        size = config.GuardCFFunctionCount * entry_size
        start = config.GuardCFFunctionTable - header.ImageBase
        if (not size or start < 0 or start + size > header.SizeOfImage or
                len(pe.get_data(start, size)) != size):
            raise ValueError("missing or incomplete CFG function table")
        # Evidence of stack-cookie support. The build must also pass /GS to
        # the compiler, which this image-level check cannot prove per object.
        if not getattr(config, "SecurityCookie", 0):
            raise ValueError("missing stack security cookie")
        return config.GuardCFFunctionCount


def verify(host, modules, *, native_audio_only=False):
    images = [(host, I386)] + [(modules / name, I386) for name in private_images.ENGINE + private_images.LOCALE]
    if not native_audio_only:
        # libmysofa is compiled locally from pinned sources too.
        hook, daemon, sofa = private_images.SPATIAL
        images.extend([(modules / hook, I386), (modules / daemon, AMD64), (modules / sofa, AMD64)])
    errors = []
    for path, machine in images:
        try:
            count = verify_image(path, machine)
        except (OSError, ValueError, IndexError, pefile.PEFormatError) as exc:
            errors.append(f"{path.name}: {exc}")
        else:
            print(f"PASS {path.name} ASLR, DEP, stack cookie and CFG ({count} functions)")
    if errors:
        raise SystemExit("Native release image verification failed\n" + "\n".join(errors))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("bin", type=Path, help="Build output bin directory")
    parser.add_argument("--native-audio-only", action="store_true")
    opts = parser.parse_args()
    verify(opts.bin / "BO1Host.exe", opts.bin, native_audio_only=opts.native_audio_only)
