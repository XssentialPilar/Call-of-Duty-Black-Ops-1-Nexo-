"""Exercise Moon IWD packaging variants through the actual x86 maps service.

Requires an installed retail Moon pack and the language provider build. All
repacking happens inside a disposable directory. No game or installer runs.
"""
import argparse
from pathlib import Path
import shutil
import tempfile
import time
from zipfile import ZIP_DEFLATED, ZIP_STORED, ZipFile, ZipInfo

from validate_provider_live import client, expect


MOON = 1 << 19
IMAGES = 'main/iw_36.iwd'
AUDIO = 'main/iw_37.iwd'
COMMENT = b'BO1 QA alternative packaging'


def repack(source, target, variant):
    """Keep assets unchanged except for the named negative control."""
    with ZipFile(source) as original, ZipFile(target, 'x') as result:
        items = [entry for entry in original.infolist() if not entry.is_dir()]
        result.comment = COMMENT
        if variant == 'images':
            result.writestr('images/', b'')
            items.reverse()
        if variant == 'missing':
            items.pop()
        if variant == 'extra':
            # Extra regular file, unchanged sum of uncompressed byte counts.
            result.writestr('images/qa_extra.iwi', b'')
        for index, item in enumerate(items):
            data = original.read(item)
            if variant == 'changed' and index == 0:
                # Keep path and length identical. ZipFile recomputes both CRCs.
                data = bytes([data[0] ^ 1]) + data[1:]
            info = ZipInfo(item.filename, date_time=(2024, 3, 4, 11, 12, 14))
            info.comment = b'QA'
            compress = variant == 'images' or (variant == 'compressed_audio' and index == 0)
            result.writestr(info, data, compress_type=ZIP_DEFLATED if compress else ZIP_STORED,
                            compresslevel=1 if compress else None)
    if variant == 'damaged':
        # Truncated end-of-central-directory record.
        with target.open('r+b') as stream:
            stream.truncate(target.stat().st_size - len(COMMENT) - 8)
    else:
        with ZipFile(target) as result:
            if result.testzip() is not None:
                raise AssertionError(f'{variant} fixture failed ZIP CRC validation')


def check(root, game, build):
    dll = root / 'NexoBO1/BO1-Languages.dll'
    dll.parent.mkdir()
    probe = root / 'LocaleProbe.exe'
    shutil.copyfile(build.parent / 'bin' / dll.name, dll)
    shutil.copyfile(build / 'Release' / probe.name, probe)
    for name in (IMAGES, AUDIO, 'zone/common/zombie_moon.ff', 'zone/common/zombie_moon_patch.ff'):
        (root / name).parent.mkdir(exist_ok=True, parents=True)
        shutil.copyfile(game / name, root / name)
    with client(probe, dll) as ask:
        def maps(force=0):
            return int(ask(f'maps {MOON} {force}'))

        expect(maps, MOON, 'retail Moon', 30)
        shared = root / 'main_shared'
        shared.mkdir()
        # The real search path mounts both directories, with main first.
        # No force flag here: main_shared is allowed to appear after startup.
        primary = root / IMAGES
        held = root / 'held.iwd'
        primary.rename(held)
        expect(maps, 0, 'withdraw after removing primary images', 6)
        held.rename(shared / primary.name)
        (root / AUDIO).rename(shared / Path(AUDIO).name)
        expect(maps, MOON, 'recover both files in main_shared', 30)
        primary.write_bytes(b'bad retail archive')
        expect(lambda: maps(1), 0, 'damaged main takes precedence over main_shared')
        primary.unlink()
        expect(lambda: maps(1), MOON, 'recovered secondary archive', 30)
        (shared / primary.name).rename(primary)
        expect(lambda: maps(1), MOON, 'main images and main_shared audio', 30)
        audio = root / AUDIO
        (shared / audio.name).rename(audio)
        expect(lambda: maps(1), MOON, 'returned to main', 30)
        for name, variant in [(IMAGES, 'images'), (AUDIO, 'audio')]:
            path = root / name
            original = path.with_suffix('.reference')
            path.rename(original)
            expect(lambda: maps(1), 0, f'{name} removed')
            repack(original, path, variant)
            expect(lambda: maps(1), MOON, f'live {variant} repack with ZIP comments', 30)

        # The negative image controls below use this same stored layout.
        # Confirm it independently before testing individual file changes.
        path = root / IMAGES
        stored = path.with_suffix('.stored')
        repack(path.with_suffix('.reference'), stored, 'stored_images')
        stored.replace(path)
        expect(lambda: maps(1), MOON, 'stored images with original order', 30)

        # Each rejection starts from a live, valid map. Wait beyond a normal
        # provider polling interval to exclude a transient pending-hash zero.
        for name, variant in [(IMAGES, 'changed'), (IMAGES, 'missing'), (IMAGES, 'extra'),
                              (IMAGES, 'damaged'), (AUDIO, 'compressed_audio')]:
            path = root / name
            candidate = path.with_suffix('.candidate')
            repack(path.with_suffix('.reference'), candidate, variant)
            if variant == 'changed' and candidate.stat().st_size != path.stat().st_size:
                raise AssertionError('altered payload fixture changed the archive length')
            good = path.with_suffix('.good')
            path.rename(good)
            candidate.rename(path)
            end = time.monotonic() + 3
            if maps(1):
                raise AssertionError(f'{variant} retained a stale result')
            while time.monotonic() < end:
                if maps():
                    raise AssertionError(f'{variant} accepted')
                time.sleep(.05)
            print(f'PASS rejected {variant}', flush=True)
            good.replace(path)
            expect(lambda: maps(1), MOON, f'recovered after {variant}', 30)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('game', type=Path)
    parser.add_argument('build', type=Path, help='CMake build directory for engine/languages')
    parser.add_argument('--scratch', type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix='bo1-iwd-', dir=args.scratch) as stage:
        check(Path(stage).resolve(), args.game.resolve(), args.build.resolve())
