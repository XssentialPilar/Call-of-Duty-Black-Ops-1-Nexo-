"""Check the real Win32 provider in an isolated root, including live DLC changes.

Requires the retail PC Moon files. All writes are to temporary byte copies.
No game process, user profile, registry, network or elevated rights required.
"""
import argparse
from contextlib import contextmanager
from pathlib import Path
import os
import re
import shutil
import subprocess
import tempfile
import time
import zlib


@contextmanager
def client(probe, provider):
    with subprocess.Popen([str(probe), str(provider)], cwd=probe.parent,
                          stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                          text=True, encoding='utf-8') as test:
        def ask(command):
            test.stdin.write(command + '\n')
            test.stdin.flush()
            reply = test.stdout.readline()
            if not reply:
                raise RuntimeError(f"probe stopped during {command} (exit {test.poll()})")
            return reply.rstrip('\r\n')

        try:
            yield ask
        finally:
            test.stdin.close()
            test.wait(timeout=15)
            if test.returncode:
                raise RuntimeError(f'provider exit {test.returncode}')


def expect(fn, expected, label, timeout=0):
    end = time.monotonic() + timeout
    while True:
        got = fn()
        if got == expected:
            print(f'PASS {label}', flush=True)
            return
        if time.monotonic() >= end:
            raise AssertionError(f'{label}: expected {expected}, got {got}')
        time.sleep(.03)


@contextmanager
def alter(path):
    """Invalidate an interior byte away from the old three CRC samples."""
    pos = path.stat().st_size // 3
    stamp = path.stat()
    if path.is_symlink() or stamp.st_nlink != 1:
        raise RuntimeError("Fixture must contain independent copies")
    with path.open('r+b') as f:
        f.seek(pos)
        original = f.read(1)
        f.seek(pos)
        f.write(bytes([original[0] ^ 8]))
    os.utime(path, ns=(stamp.st_atime_ns, stamp.st_mtime_ns))
    try:
        yield
    finally:
        with path.open('r+b') as f:
            f.seek(pos)
            f.write(original)
        os.utime(path, ns=(stamp.st_atime_ns, stamp.st_mtime_ns))


def check_mounted(ask, root, moon):
    """Mirror DB_BuildOSPath with the original and repacked Moon patch."""
    common = root / "zone/common/zombie_moon_patch.ff"
    original = common.read_bytes()
    data = zlib.decompress(original[12:])
    german = root / "zone/german" / common.name
    german.parent.mkdir()
    german.write_bytes(original[:12] + zlib.compress(data, 6))
    if german.read_bytes() == original:
        raise AssertionError("fixture needs a second representation")

    def query(slot, force=0):
        return int(ask(f'mounted {moon} {force} {slot}'))

    common.unlink()
    expect(lambda: query(0, 1), 0, "ignore unrelated language folder")
    expect(lambda: query(3), moon, "recompressed German folder FF", 10)
    expect(lambda: query(4), moon, "Austrian mount reuses German zone")
    expect(lambda: query(19), 0, "text pack is not a zone folder")
    expect(lambda: query(0), 0, "withdraw when mounted folder changes")
    expect(lambda: query(3), moon, "mounted folder restored", 10)
    # An existing, damaged Common patch masks even a valid second copy.
    bad = bytes([data[0] ^ 1]) + data[1:]
    common.write_bytes(original[:12] + zlib.compress(bad, 6))
    expect(lambda: query(3, 1), 0, "Common takes priority over same-name fallback")
    for _ in range(30):
        if query(3):
            raise AssertionError("accepted a changed uncompressed payload")
        time.sleep(.05)
    common.write_bytes(original)
    expect(lambda: query(0, 1), moon, "restored Common at boot locale", 10)


def check_moon_lock(maps, patch, moon):
    """Exercise a worker read failure without denying the menu's metadata probe."""
    import msvcrt

    def identity():
        s = patch.stat()
        if patch.is_symlink() or s.st_nlink != 1:
            raise RuntimeError('Moon fixture must be an independent copy')
        return s.st_dev, s.st_ino, s.st_size, s.st_mtime_ns

    def unavailable(seconds, label):
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            if maps():
                raise AssertionError(label)
            time.sleep(.05)

    def transient_failure():
        # All other Moon files have already been verified. Drop the previous
        # result before scheduling just this patch with one locked byte.
        identity()
        hidden = patch.with_suffix('.disabled')
        patch.rename(hidden)
        try:
            expect(lambda: maps(force=1), 0, 'patch removed')
        finally:
            hidden.rename(patch)
        stamp = identity()
        offset = stamp[2] // 2
        # A writable handle would conflict with the provider's FILE_SHARE_READ
        # and exercise a failed open instead of a failed ReadFile.
        with patch.open('rb', buffering=0) as guard:
            guard.seek(offset)
            msvcrt.locking(guard.fileno(), msvcrt.LK_NBLCK, 1)
            try:
                with patch.open('rb', buffering=0) as reader:
                    reader.seek(offset)
                    try:
                        reader.read(1)
                    except PermissionError:
                        pass
                    else:
                        raise AssertionError('byte-range lock did not prevent reading')
                expect(lambda: maps(force=1), 0, 'Moon withheld during range lock')
                unavailable(1.5, 'Moon published during range lock')
            finally:
                guard.seek(offset)
                msvcrt.locking(guard.fileno(), msvcrt.LK_UNLCK, 1)
        if identity() != stamp:
            raise AssertionError('lock changed the identity or timestamp of the patch')
        return stamp

    stamp = transient_failure()
    expect(maps, moon, 'Moon recovered after unlock without a write or forced scan', 15)
    if identity() != stamp:
        raise AssertionError('Moon recovered only after the file changed')
    with alter(patch):
        transient_failure()
        # Cover multiple normal inventory polls after releasing the lock.
        unavailable(6, 'Moon published despite a bad digest after unlock')
        print('PASS damaged Moon patch rejected after unlock', flush=True)
    expect(maps, moon, 'Moon restored after repairing the damaged copy', 15)


def check_speech(ask, main):
    """Synthetic T5 index fixtures only. No samples enter the audio renderer."""
    import struct
    import zipfile

    def mask(force=0):
        return int(ask(f'speech 0 {force}'))

    def archive(filename, family, lang='french', corrupt=False, count=32):
        # The loader validates the same stream header that Snd_StreamLoadHeader
        # consumes. This test checks layout and routing, not codec playback.
        with zipfile.ZipFile(filename, 'w', compression=zipfile.ZIP_STORED) as bank:
            for group in family:
                for index in range(count):
                    leaf = 'test' if not index else str(index)
                    bank.writestr(f'{lang}/sound/{group}/{leaf}.wav', b'RIFF' if corrupt else packet)
            bank.writestr(f'{lang}/sound/mus/ambient.wav', packet)
            bank.writestr(f'{lang}/sound/evt/demo.wav', packet)

    def cast(scene, players=4):
        return tuple(f'vox/scripted/{scene}/plr{i}' for i in range(players))

    factions = tuple('vox/mpl/' + name for name in ('cub', 'ops', 'nva', 'op4', 'rus', 'sog'))
    families = ('dds', 'vox/mp') + factions + tuple(
        'vox/scripted/' + scene for scene in (
            'cuba', 'vorkuta', 'pentagon', 'fullahead', 'flashpoint', 'khe_sanh',
            'hue_city', 'kowloon', 'river', 'creek_1', 'wmd_sr71', 'wmd', 'pow',
            'rebirth', 'int_escape', 'underwaterbase'))
    families += cast('zombie_pentagon') + cast('zombie_theater')
    packet = bytearray(2096) + bytes(range(256)) * 32
    struct.pack_into('<13I', packet, 0, 1, 2048, 48000, 1, 2096, 67072, 536576, 6, 1, 2, 0, 0, len(packet) - 2096)
    main.mkdir(exist_ok=True)
    bank1 = main / 'localized_French_iw01.iwd'
    bank2 = main / 'localized_French_iw02.iwd'
    other = main / 'localized_German_iw01.iwd'
    path = 'french/sound/vox/scripted/cuba/test.wav'
    expect(mask, 0, 'no voice archive')
    archive(other, families)  # wrong inner language
    archive(bank1, families[:-1])
    archive(bank2, families[-1:], corrupt=True)
    expect(lambda: mask(1), 0, 'incomplete voice files')
    for _ in range(10):
        if mask():
            raise AssertionError('accepted false archive')
        time.sleep(.04)
    bank2.unlink()
    expect(lambda: mask(1), 0, 'MP and campaign without base Zombies')
    archive(bank2, families[-1:])
    expect(mask, 2, 'independent French voice bank recognized live', 10)
    for off in (0, 60, 2090, 5000, len(packet) - 1):
        got = list(map(int, ask(f'clip 1 {off} {path}').split()))
        if got != [1, len(packet), *packet[off:off + 32]]:
            raise AssertionError(f'voice read at {off}')
    for loc, name in ((0, path), (1, 'french/sound/evt/demo.wav'),
                      (1, 'french/sound/mus/ambient.wav'), (1, 'french/sound/vox/no.wav'),
                      (1, 'french/sound/vox/../test.wav'), (31, path)):
        expect(lambda: ask(f'clip {loc} 0 {name}'), '0 0', f'exclude {loc} {name}')
    key = f'revision 1 0 {path}'
    revision = int(ask(key))
    if revision <= 0:
        raise AssertionError('no bank revision')
    with alter(bank1):
        expect(lambda: mask(1), 0, 'invalidated voice data with original timestamp')
        expect(lambda: ask(f'clip 1 0 {path}'), '0 0', 'stale voice range not exposed')
        for _ in range(10):
            if mask():
                raise AssertionError('invalid payload republished')
            time.sleep(.04)
    expect(lambda: mask(1), 2, 'restored voice data', 10)
    replacement = int(ask(key))
    if replacement <= 0 or replacement == revision:
        raise AssertionError('reused stale voice cache key')
    print('PASS new revision for replacement at identical clip path')
    # The same archive can be in different T5 roots. Never use the lower
    # priority copy to silently validate an unfinished replacement.
    shared = main.parent / 'main_shared/french'
    shared.mkdir(parents=True)
    lower = shared / bank2.name
    shutil.copyfile(bank2, lower)
    bank2.write_bytes(b'PK')
    expect(lambda: mask(1), 0, 'incomplete primary masks shared bank')
    bank2.unlink()
    expect(lambda: mask(1), 2, 'localized subdirectory of main_shared', 10)
    bank2 = lower
    indexed = main / 'localized_French_iwd_08.iwd'
    indexed.write_bytes(b'PK')
    expect(lambda: mask(1), 2, 'pending optional download preserves base', 10)
    archive(indexed, cast('zombie_temple'), corrupt=True)
    expect(lambda: mask(1), 2, 'invalid optional archive preserves base', 10)
    moon_audio = 'french/sound/vox/scripted/zombie_moon/plr0/test.wav'
    moon_cast = cast('zombie_moon', 5)
    archive(indexed, moon_cast)
    mask(1)
    time.sleep(.35)
    expect(lambda: ask(f'clip 1 0 {moon_audio}'), '0 0', 'withhold incomplete Moon dub')
    tail = main / 'localized_French_iw11.iwd'
    archive(tail, ('vox/scripted/zombie_moon/radios', 'vox/scripted/zombie_moon/xcomp'))
    mask(1)
    expect(lambda: ask(f'clip 1 0 {moon_audio}').split()[0], '1', 'Moon dub completes live', 10)
    tail.unlink()
    expect(lambda: mask(1), 2, 'withdrawing Moon preserves base', 10)
    expect(lambda: ask(f'clip 1 0 {moon_audio}'), '0 0', 'no stale Moon cue')
    expect(lambda: int(ask(key)), replacement, 'unaffected speech cache stays warm')
    # Content from a patch or duplicate must not stand in for a missing cast.
    archive(indexed, families[-1:], count=9)
    hidden = bank2.with_suffix('.pending')
    bank2.rename(hidden)
    mask(1)
    time.sleep(.4)
    expect(mask, 0, 'Theater patch alone is not a base cast')
    import msvcrt
    hidden.rename(bank2)
    with bank2.open('rb', buffering=0) as lock:
        lock.seek(1000)
        msvcrt.locking(lock.fileno(), msvcrt.LK_NBLCK, 1)
        try:
            mask(1)
            time.sleep(.6)
            expect(mask, 0, 'locked voice data not exposed')
        finally:
            lock.seek(1000)
            msvcrt.locking(lock.fileno(), msvcrt.LK_UNLCK, 1)
    expect(mask, 2, 'speech recovered after unlock without changing file', 12)
    archive(other, families, 'german')
    expect(lambda: mask(1), 10, 'two independently installed voice sets', 10)
    bank1.unlink()
    expect(lambda: mask(1), 8, 'removal preserves other dub', 10)
    other.unlink()
    expect(lambda: mask(1), 0, 'last complete voice set removed', 10)


def check(root, source, bin_dir, probe):
    local = root / 'NexoBO1'
    local.mkdir()
    dll = local / 'BO1-Languages.dll'
    shutil.copyfile(bin_dir / dll.name, dll)
    app = root / 'LocaleProbe.exe'
    shutil.copyfile(probe, app)
    langs = local / 'Languages'
    regions = (1 << 14) - 1
    moon = 1 << 19
    files = ['main/iw_36.iwd', 'main/iw_37.iwd', 'zone/common/zombie_moon.ff',
             'zone/common/zombie_moon_patch.ff']
    with client(app, dll) as ask:
        def packages():
            return int(ask('languages 0 0'))

        def maps(mask=(1 << 20) - 1, force=0):
            return int(ask(f'maps {mask} {force}'))

        expect(packages, 0, 'no language directory')
        shutil.copytree(bin_dir / 'Languages', langs)
        expect(packages, regions, 'fourteen regions added live', 10)
        lang = langs / 'es-419/localizedstrings/menu.str'
        key = 'text 1 0 MENU_BACK'
        before = ask(key)
        if before in ('-', ''):
            raise AssertionError('MENU_BACK missing before test')
        with alter(lang):
            expect(packages, regions & ~(1 << 1), 'same-size invalid es-419', 10)
            expect(lambda: ask(key), '-', 'no stale lookup')
        expect(packages, regions, 'restored es-419', 10)
        expect(lambda: ask(key), before, 'restored text')
        def tracks():
            return int(ask('subtitles 0 0'))

        wanted = ('es-419', 'fr-FR', 'de-DE', 'it-IT', 'pt-BR', 'nl-NL',
                  'tr-TR', 'pl-PL', 'ru-RU', 'uk-UA', 'ko-KR', 'ja-JP', 'zh-CN')
        mask = sum(1 << i for i, tag in enumerate(wanted, 1) if (langs / tag / 'subtitles/cuba.str').exists())
        expect(tracks, mask, 'caption languages independent of speech', 12)
        if mask & 2:
            cue = 'cue 1 0 CUBA_VOX_CUB1_S01_001A_CARL_M'
            original = ask(cue)
            if not original.startswith('^1CARLOS: ^7'):
                raise AssertionError('Carlos caption not available')
            with alter(langs / 'es-419/subtitles/cuba.str'):
                expect(tracks, mask ^ 2, 'invalidate only corrupted subtitle track', 12)
                expect(lambda: ask(cue), '-', 'damaged dialogue is unavailable')
                expect(packages, regions, 'menu tracks unaffected')
                expect(lambda: ask(key), before, 'menu lookup unaffected')
            expect(tracks, mask, 'restored dialogue without restarting', 12)
            expect(lambda: ask(cue), original, 'restored caption text')
        check_speech(ask,root/'main')
        expect(maps, 0, 'no DLC')
        for i, name in enumerate(files):
            (root / name).parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(source / name, root / name)
            if i != len(files) - 1:
                expect(lambda: maps(force=1), 0, f'incomplete pack after {name}')
        expect(maps, moon, 'complete pack detected without forced refresh', 15)
        expect(lambda: maps(0), 0, 'missing localized zone')
        for name in files:
            with alter(root / name):
                expect(maps, 0, 'withdraw damaged ' + name, 10)
                # A one-tick withdrawal while the hash runs is insufficient.
                for _ in range(15):
                    if maps(force=1):
                        raise AssertionError('damaged map reappeared ' + name)
                    time.sleep(.07)
            expect(maps, moon, 'restored ' + name, 15)
        patch = root / files[-1]
        hidden = patch.with_suffix('.disabled')
        patch.rename(hidden)
        expect(lambda: maps(force=1), 0, 'patch removed')
        hidden.rename(patch)
        expect(lambda: maps(force=1), moon, 'patch reinstalled', 15)
        check_moon_lock(maps, patch, moon)
        check_mounted(ask, root, moon)


def check_catalog(root, game, build):
    """Exercise all physical dependencies with the engine's localized bits supplied."""
    header = Path(__file__).resolve().parents[2] / 'engine/overlay/src/win32/bo1_addons.h'
    data = header.read_text(encoding='utf-8')
    maps = re.findall(r'^\s*\{"((?:zombie|mp)_\w+)",\d+\},', data, re.M)
    files = re.findall(r'^\s*\{"((?:zone/common|main)/[^"]+)"', data, re.M)
    if len(set(maps)) != 20 or len(set(files)) != 44:
        raise ValueError('unexpected DLC inventory')
    tool = root / 'LocaleProbe.exe'
    dll = root / 'NexoBO1/BO1-Languages.dll'
    dll.parent.mkdir()
    shutil.copyfile(build.parent / 'bin' / dll.name, dll)
    shutil.copyfile(build / 'Release' / tool.name, tool)
    for name in files:
        src = game / name
        ff = src.suffix == '.ff'
        destination = root / ('zone/english' if ff else 'main_shared') / src.name
        if not src.exists():
            src = game / destination.relative_to(root)
        destination.parent.mkdir(exist_ok=True, parents=True)
        shutil.copyfile(src, destination)

    mp = sum(1 << i for i, name in enumerate(maps) if name.startswith('mp_'))
    zm = sum(1 << i for i, name in enumerate(maps) if name.startswith('zombie_'))
    both = mp | zm
    with client(tool, dll) as ask:
        def scan(mask=both, folder=0):
            return int(ask(f'mounted {mask} 0 {folder}'))

        expect(scan, both, '12 MP and 8 Zombies in mounted zone and main_shared', 90)
        expect(lambda: scan(mp), mp, 'MP only', 60)
        expect(lambda: scan(zm), zm, 'Zombies only', 60)
        expect(lambda: scan(folder=3), 0, 'no maps for unrelated mount')
        expect(scan, both, '20 restored on return to original mount', 90)
        (root / 'zone/common').mkdir()
        (root / 'main').mkdir()
        for relative in ('zone/english/mp_stadium.ff', 'zone/english/zombie_moon_patch.ff',
                         'main_shared/iw_36.iwd'):
            src = root / relative
            src.rename(root / ('zone/common' if src.suffix == '.ff' else 'main') / src.name)
        expect(lambda: int(ask(f'mounted {both} 1 0')), both, '20 with mixed locations', 90)

        # Independent expected pack membership. A lost shared archive must
        # withdraw its consumers in both modes and leave every other map.
        groups = (('iw_38', 0, 4), ('iw_26', 4, 9), ('iw_29', 9, 14),
                  ('iw_33', 14, 19), ('iw_37', 19, 20))
        for stem, begin, end in groups:
            source = root / 'main_shared' / (stem + '.iwd')
            hold = source.with_suffix('.pending')
            source.rename(hold)
            expected = both ^ sum(1 << n for n in range(begin, end))
            try:
                expect(lambda: int(ask(f'mounted {both} 2 0')), expected, f'launch check without {stem}')
            finally:
                hold.rename(source)
            expect(lambda: int(ask(f'mounted {both} 1 0')), both, f'restored {stem}', 40)
        for idx, name in enumerate(maps):
            source = root / ('zone/common' if name == 'mp_stadium' else 'zone/english') / (name + '.ff')
            hold = source.with_suffix('.pending')
            source.rename(hold)
            try:
                expect(lambda: int(ask(f'mounted {both} 2 0')), both ^ (1 << idx), f'withdraw only {name}')
            finally:
                hold.rename(source)
            expect(lambda: int(ask(f'mounted {both} 1 0')), both, f'restore {name}', 40)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('game', type=Path)
    parser.add_argument('build', type=Path, help='CMake build directory for engine/languages')
    parser.add_argument('--scratch', type=Path)
    parser.add_argument('--all-maps', action='store_true',
                        help='Run the separate 20-map layout test, requires all 44 dependencies')
    args = parser.parse_args()
    build = args.build.resolve()
    with tempfile.TemporaryDirectory(prefix='bo1-live-', dir=args.scratch) as stage:
        if args.all_maps:
            return check_catalog(Path(stage).resolve(), args.game.resolve(), build)
        check(Path(stage).resolve(), args.game.resolve(), build.parent / 'bin',
              build / 'Release/LocaleProbe.exe')


if __name__ == '__main__':
    main()
