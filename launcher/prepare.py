"""Offline build backend for the Windows launcher. Uses only the unpacked kit."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys

APP = Path(__file__).resolve().parent
ROOT = APP / 'project'
KIT = APP / 'kit'
CC = APP / 'cc' / 'bin'
CONFIG = json.loads((APP / 'edition.json').read_bytes())
sys.path.insert(0, str(ROOT / 'tools'))


def progress(percent, status):
    print(f'@{percent} {status}', flush=True)


def run(args, where, timeout=180):
    result = subprocess.run([str(x) for x in args], cwd=where, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, timeout=timeout)
    if result.returncode:
        print(result.stdout.decode('utf-8', 'replace')[-4000:], flush=True)
        raise RuntimeError(f'{Path(args[0]).name} returned {result.returncode}')


def resource(path):
    target = 'windres.exe'
    run([CC / target, '-i', path.name, '-O', 'coff', '-o', 'player-icon.o'], path.parent)
    return path.with_name('player-icon.o')


def compile_units(work, flags, sources, exe, res, link):
    # Serial by design. The largest source files contain hundreds of translated routines.
    obj = work / 'objects'
    obj.mkdir()
    objects = []
    for i, src in enumerate(sources):
        progress(36 + i * 52 // len(sources), f'Compiling {i + 1} of {len(sources)}')
        unit = obj / f'unit{i}.o'
        run([*flags, '-c', src, '-o', unit], obj)
        objects.append(unit)
    progress(89, 'Linking the Windows player')
    run([flags[0], '-fuse-ld=lld', '-mwindows', '-o', exe, *objects, res,
         '-Wl,--no-insert-timestamp,--dynamicbase,--nxcompat', *link], obj)
    return objects


def build64(work):
    import build
    import pefile
    play, src = work / 'play', ROOT / 'src'
    lift = build.lift_game(KIT, work, play)
    text = (work / "lift/src/_dispatch.c").read_text(encoding="utf-8")
    build.require(text.count("u, seg") == 38505, "Unexpected dispatch count")
    host = KIT / 'runtime/win16/host'
    flags = [CC / 'clang.exe', '-std=gnu11', '-fms-extensions', '-ffp-contract=off',
             '-D_CRT_SECURE_NO_WARNINGS', '-DRECOMP_DATA_DIR="game"', '-DRECOMP_GAME_DIR="game"',
             '-DRECOMP_IMAGE_PATH="mem_image.bin"', '-O0', '-Wno-incompatible-library-redeclaration']
    flags.extend('-I' + str(folder) for folder in (host.parent, host, src, lift / 'runtime'))
    sources = [f for d in (host, src, lift / 'src') for f in sorted(d.glob('*.c'))]
    rc = work / 'game.rc'
    rc.write_text('1 ICON "play/game/LOSTCITY.ICO"\n', encoding='ascii')
    libs = 'user32 gdi32 advapi32 winmm shell32 comdlg32 ole32 msimg32 comctl32 version'
    link = ['-Wl,--stack,33554432', *['-l' + lib for lib in libs.split()]]
    exe = play / CONFIG['game']
    objects = compile_units(work, flags, sources, exe, resource(rc), link)
    with pefile.PE(str(exe)) as pe:
        build.require(pe.FILE_HEADER.Machine == 0x8664 and pe.OPTIONAL_HEADER.Subsystem == 2,
                      'Expected a Windows x64 player')


        build.require(any(item.id == 14 for item in pe.DIRECTORY_ENTRY_RESOURCE.entries),
                      'Missing icon')
        imports = [d.dll.decode("ascii").upper() for d in pe.DIRECTORY_ENTRY_IMPORT]
        build.require(not set(imports).intersection(build.LOAD_ORDER), "Unexpected original DLL import")
    build.write_json(work / 'build.json', {
        "edition": build.EDITION["game"], "version": build.EDITION["revision"],
        "pcrecomp": build.PIN, "image_sha256": CONFIG["sha256"], "imports": imports,
        "entries": 38505, "objects": len(objects),
        "members": len(build.EDITION["files"]), "python": sys.version.split()[0],
        "clang": build.run([flags[0], "--version"], work).decode().splitlines()[0],
        "inputs": {f.relative_to(ROOT).as_posix(): build.sha(f) for f in build.sources()},
        "player": {p.name: build.sha(p) for p in sorted(play.iterdir()) if p.is_file()},
    })


def prepare(image, work):
    if work.exists() or any((p / '.git').exists() for p in work.parents):
        raise ValueError('Choose a fresh directory outside source control.')
    if not image.is_file() or image.stat().st_size != CONFIG['size']:
        raise ValueError('This image does not match the supported disc size.')
    import build
    build.unpack(image, work / 'play/game')
    build.make_ini(work / 'play/game')
    progress(21, 'Translating twelve Windows 3.1 modules')
    build64(work)
    play = work / 'play'
    progress(95, 'Checking player files')
    for name in ['LICENSE', 'NOTICE']:
        if (KIT / name).is_file():
            shutil.copyfile(KIT / name, play / ('PCRecomp-' + name + '.txt'))
    # Keep a record of this exact clean installation. Saves are created later.
    files = []
    for path in sorted(play.rglob('*')):
        # Atlas writes settings here. Track it with user progress.
        if path.is_file() and path != play / 'game/E2CD16.INI':
            with path.open('rb') as stream:
                digest = hashlib.file_digest(stream, 'sha256').hexdigest()
            files.append(digest + '  ' + path.relative_to(play).as_posix())
    if sorted(line[66:] for line in files) != sorted(CONFIG["files"]):
        raise ValueError("The local installation differs from this edition's file list.")
    (work / 'player.sha256').write_text('\n'.join(files) + '\n', encoding='utf-8', newline='\n')
    progress(98, 'Finishing installation')


if __name__ == '__main__':
    try:
        prepare(Path(sys.argv[1]).resolve(strict=True), Path(sys.argv[2]).resolve())
    except Exception as error:
        print('Setup failed:', error, file=sys.stderr, flush=True)
        raise
