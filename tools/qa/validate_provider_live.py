"""Check the real Win32 provider in an isolated root, including live DLC changes.

Requires the retail PC Moon files. All writes are to temporary byte copies.
No game process, user profile, registry, network or elevated rights required.
"""
import argparse
from contextlib import contextmanager
from pathlib import Path
import os
import shutil
import subprocess
import tempfile
import time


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


def check_speech(ask, main):
    """Synthetic T5 index fixtures only. No samples enter the audio renderer."""
    import struct
    import zipfile

    def mask(force=0):
        return int(ask(f'speech 0 {force}'))

    def archive(filename, family, lang='french', corrupt=False):
        # The loader validates the same stream header that Snd_StreamLoadHeader
        # consumes. This test checks layout and routing, not codec playback.
        with zipfile.ZipFile(filename, 'w', compression=zipfile.ZIP_STORED) as bank:
            for group in family:
                bank.writestr(f'{lang}/sound/{group}/test.wav', b'RIFF' if corrupt else packet)
            bank.writestr(f'{lang}/sound/mus/ambient.wav', packet)
            bank.writestr(f'{lang}/sound/evt/demo.wav', packet)

    families = ('dds', 'vox/mpl', 'vox/mp') + tuple(
        'vox/scripted/' + scene for scene in (
            'cuba', 'vorkuta', 'pentagon', 'fullahead', 'flashpoint', 'khe_sanh',
            'hue_city', 'kowloon', 'river', 'creek_1', 'wmd_sr71', 'wmd', 'pow',
            'rebirth', 'int_escape', 'underwaterbase', 'zombie_pentagon', 'zombie_theater'))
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
    with alter(bank1):
        expect(lambda: mask(1), 0, 'invalidated voice data with original timestamp')
        expect(lambda: ask(f'clip 1 0 {path}'), '0 0', 'stale voice range not exposed')
        for _ in range(10):
            if mask():
                raise AssertionError('invalid payload republished')
            time.sleep(.04)
    expect(lambda: mask(1), 2, 'restored voice data', 10)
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


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('game', type=Path)
    parser.add_argument('build', type=Path, help='CMake build directory for engine/languages')
    parser.add_argument('--scratch', type=Path)
    args = parser.parse_args()
    build = args.build.resolve()
    with tempfile.TemporaryDirectory(prefix='bo1-live-', dir=args.scratch) as stage:
        check(Path(stage).resolve(), args.game.resolve(), build.parent / 'bin',
              build / 'Release/LocaleProbe.exe')


if __name__ == '__main__':
    main()
