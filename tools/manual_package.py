"""Transparent alternate distribution. Use the exact verified installer payload."""
from hashlib import sha256
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

if __package__:
    from . import private_images
else:
    import private_images


def digest(path):
    return sha256(path.read_bytes()).hexdigest()


def make(payload: Path, installer: Path):
    host = payload / 'BlackOps.exe'
    private_images.verify(host, payload / 'NexoBO1')
    files = {}
    for src in sorted(payload.rglob('*')):
        if src.is_symlink() or src.resolve() != src:
            raise ValueError(f'Unexpected link: {src}')
        if src.is_dir():
            continue
        name = 'NEXO-BO1.exe' if src == host else src.relative_to(payload).as_posix()
        if src != host and not name.startswith('NexoBO1/'):
            raise ValueError(name)
        if src.suffix.lower() not in {'.txt', '.md', '.exe', '.dll', '.bgra', '.png', '.json', '.ini'}:
            raise ValueError(name)
        files[name] = src
    if len(files) != 47 or len({name.lower() for name in files}) != 47:
        raise ValueError('Unexpected file list')
    expected = {'NEXO-BO1.exe'} | {'NexoBO1/' + name for name in
                                    private_images.ENGINE + private_images.FILES + private_images.SPATIAL}
    if {n for n in files if n.lower().endswith(('.exe', '.dll'))} != expected:
        raise ValueError('Unexpected program or library')
    readme = f"""NEXO BO1 {installer.stem.removeprefix('Nexo-BO1-')} | Manual installation / Instalación manual

Close the game. Back up %LOCALAPPDATA%\\BO1 Local first.
Use either this ZIP or the guided installer. Never combine builds.
Requires your own complete Windows game and its DirectX 9 and C runtime dependencies.
Extract to an empty folder. Verify the archive checksum against the GitHub release.
Copy NEXO-BO1.exe and the NexoBO1 folder next to the original BlackOps.exe.
Do not overwrite the original game. Never merge with an existing NexoBO1 folder.
Start NEXO-BO1.exe. Everyone in LAN or Online needs the same release.
For removal, close the game and remove only the two items you copied.
This ZIP has no setup program, installation scripts, prerequisite installer or automatic backup.

Cierra el juego. Respalda %LOCALAPPDATA%\\BO1 Local antes de actualizar.
Elige este ZIP o el instalador guiado. Nunca combines versiones.
Necesitas el juego completo de Windows y sus dependencias de DirectX 9 y del entorno de C.
Extrae en una carpeta vacía y comprueba la huella del ZIP publicada en GitHub.
Copia NEXO-BO1.exe y la carpeta NexoBO1 junto al BlackOps.exe original.
Conserva el ejecutable original. Evita mezclar carpetas NexoBO1 de distintas versiones.
Abre NEXO-BO1.exe. En LAN y Online todos deben usar la misma versión.
Para desinstalar, cierra el juego y retira solo los dos elementos que copiaste.
La instalación manual no ejecuta scripts, instala requisitos ni crea respaldos automáticos.

https://github.com/XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-
"""
    notice = {'INSTALL.txt': readme.replace('\n', '\r\n').encode('utf-8'),
              'FILES.sha256': ''.join(f'{digest(src)}  {name}\n' for name, src in files.items()).encode('ascii')}
    target = installer.with_name(installer.stem + '-Manual.zip')
    with ZipFile(target, 'x') as archive:
        for name in sorted([*notice, *files]):
            info = ZipInfo(name, date_time=(2026, 1, 1, 0, 0, 0))
            info.create_system = 0
            info.external_attr = 0x20
            archive.writestr(info, notice[name] if name in notice else files[name].read_bytes(),
                             compress_type=ZIP_DEFLATED, compresslevel=6)
    with ZipFile(target) as archive:
        if archive.testzip() or set(archive.namelist()) != set(files) | set(notice):
            raise ValueError('Archive member mismatch')
        for name, src in files.items():
            if archive.getinfo(name).flag_bits & 1 or archive.read(name) != src.read_bytes():
                raise ValueError(f'Payload mismatch: {name}')
    (installer.parent / 'SHA256SUMS.txt').write_bytes(
        ''.join(f'{digest(path)}  {path.name}\n' for path in (installer, target)).encode('ascii'))
    print('PASS manual ZIP, 47 byte-identical payload files and two text files')
