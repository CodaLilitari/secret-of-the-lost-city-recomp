"""Create an offline Windows launcher from pinned tools and an explicit source list.

Release engineering only. Read docs/launcher.md for inputs and how to rebuild.
No disc image, local game, student files or translated source is a package input.
"""
import argparse
import hashlib
import io
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
TITLE = json.loads((HERE / 'edition.json').read_bytes())
PINS = {
    'python-3.13.15-embed-amd64.zip':
        'd1f04d990aee1253d8569e8e5104e30fa9f5fa830899f14843448872d936a2cf',
    'capstone-5.0.9-py3-none-win_amd64.whl':
        '732cedbbb56d42e723f14d7af6387f1454194a820b4b96b56d1e53f865ef85d0',
    'pefile-2024.8.26-py3-none-any.whl':
        '76f8b485dcd3b1bb8166f1128d395fa3d87af26360c2358fb75b80019b957c6f',
    'llvm-mingw-20261215-ucrt-x86_64.zip':
        '3a8a99a53ba23f48e8f9c41214e3170a97aeb1b0b7d9dd2eb4e2c514669a2797',
}


def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def check(condition, message):
    if not condition:
        raise ValueError(message)


def run(argv, directory, timeout=60):
    return subprocess.run([str(a) for a in argv], cwd=directory, check=True,
                          stdout=subprocess.PIPE, timeout=timeout).stdout


def collect(target):
    # Only collect reviewed files in the game's packaging manifest.
    paths = (HERE / 'project-files.txt').read_text(encoding='ascii').splitlines()
    check(len(set(paths)) == len(paths) > 0, 'Bad packaging list')
    for name in paths:
        src = ROOT / name
        check(src.is_file() and src.resolve() == src and src.is_relative_to(ROOT)
              and src.suffix in {'.c', '.h', '.py', '.json', '.rc', '.patch'}, name)
        dst = target / 'project' / name
        dst.parent.mkdir(exist_ok=True, parents=True)
        dst.write_bytes(src.read_bytes().replace(b'\r\n', b'\n'))
    check((ROOT / 'requirements.txt').is_file(), 'Missing package requirements')
    shutil.copyfile(ROOT / 'requirements.txt', target / 'project' / 'requirements.txt')
    for name in ['edition.json', 'prepare.py']:
        shutil.copyfile(HERE / name, target / name)


def prepare_kit(repo, target):
    # The same ten patches, private Win16 adapter and regression tests
    # as the developer build. Only ship the prepared source, never test logs.
    sys.path.insert(0, str(ROOT / 'tools'))
    import build
    check(build.PIN == TITLE["pin"], "Toolkit revision mismatch")
    with tempfile.TemporaryDirectory(dir=target.parent) as scratch:
        exported = build.prepare_toolkit(repo, Path(scratch))
        shutil.copytree(exported, target / "kit")


# Release builds use only the pinned archives, never a local Python environment
# or the contents of an installed compiler. Headers are kept with their runtime.
PY_PATH = """python313.zip
.
../project/tools
../kit/tools/ne
../kit/tools/lift
../kit/tools/disasm
../kit/tools/pe
../kit
"""


def add(z, name, data):
    check(name and '\\' not in name and ':' not in name and
          all(c not in ('', '.', '..') for c in name.split('/')), name)
    check(name not in z.NameToInfo, 'Duplicate package entry ' + name)
    info = zipfile.ZipInfo(name, (2026, 12, 1, 0, 0, 0))
    info.external_attr = 0o100644 << 16
    z.writestr(info, data, zipfile.ZIP_DEFLATED, 6)


def dependencies(folder, z, notices):
    files = set((HERE / 'compiler-files.txt').read_text(encoding='ascii').splitlines())
    for filename, expected in PINS.items():
        path = folder / filename
        check(digest(path) == expected, 'Input checksum mismatch for ' + filename)
        with zipfile.ZipFile(path) as archive:
            for member in archive.infolist():
                if member.is_dir():
                    continue
                rel = member.filename
                if filename.startswith('llvm-'):
                    rel = rel.split('/', 1)[1]
                    if rel in files:
                        files.remove(rel)
                    elif not ((rel.startswith('include/') and rel.count('/') == 1)
                              or rel.startswith('include/psdk_inc/')
                              or (rel.startswith('lib/clang/23/include/') and rel.endswith('.h'))):
                        continue
                    name = 'cc/' + rel
                else:
                    name = 'py/' + rel
                    if rel == 'python313._pth':
                        continue
                data = archive.read(member)
                if Path(name).name.upper().startswith(('LICENSE', 'COPYING', 'NOTICE')):
                    notices[name] = data
                add(z, name, data)
    check(not files, 'Missing compiler parts ' + str(sorted(files)))
    add(z, 'py/python313._pth', PY_PATH.encode('ascii'))
    wrapper = 'cc/llvm-mingw-wrapper-LICENSE.txt'
    notices[wrapper] = (HERE / Path(wrapper).name).read_bytes()
    add(z, wrapper, notices[wrapper])


def payload(repo, folder, tmp, notices):
    stage = tmp / 'inputs'
    stage.mkdir()
    disc = json.loads((ROOT / "edition.json").read_bytes())
    check(TITLE["sha256"] == disc["image_sha256"] and TITLE["size"] == disc["image_bytes"]
          and TITLE["disc"] == disc["volume"], "Edition and disc receipt disagree")
    collect(stage)
    prepare_kit(repo, stage)
    target = tmp / 'setup.zip'
    with zipfile.ZipFile(target, 'x') as z:
        dependencies(folder, z, notices)
        for path in sorted(stage.rglob('*')):
            if not path.is_file():
                continue
            name = path.relative_to(stage).as_posix()
            if name in ('kit/LICENSE', 'kit/NOTICE'):
                notices[name] = path.read_bytes()
            elif name.startswith('kit/') and path.suffix not in ('.py', '.c', '.h', '.inc'):
                continue
            check(path.resolve() == path and path.is_relative_to(stage), name)
            add(z, name, path.read_bytes())
        check(len(set(s.casefold() for s in z.namelist())) == len(z.namelist()), 'Case collision')
        check('kit/LICENSE' in notices and 'py/LICENSE.txt' in notices, 'Missing notices')
    return target


def build_launcher(tmp, setup):
    fx = Path(os.environ['WINDIR']) / 'Microsoft.NET/Framework64/v4.0.30319'
    csc = fx / 'csc.exe'
    icon = tmp / 'disc.ico'
    writer = tmp / 'IconWriter.exe'
    run([csc, '/nologo', '/r:System.Drawing.dll', '/out:' + str(writer), HERE / 'IconWriter.cs'], tmp)
    run([writer, icon, TITLE['accent'], TITLE['baseColor']], tmp)
    metadata = tmp / 'Version.cs'
    metadata.write_text('using System.Reflection;\n' +
                        '[assembly: AssemblyTitle("' + TITLE['titleFull'] + '")]\n' +
                        '[assembly: AssemblyProduct("Disc Edition")]\n' +
                        '[assembly: AssemblyVersion("' + TITLE['version'] + '.0")]\n',
                        encoding='utf-8-sig')
    exe = tmp / (TITLE['slug'] + '.exe')
    args = [csc, '/nologo', '/warnaserror+', '/target:winexe', '/optimize+', '/platform:x64', '/codepage:65001',
            '/out:' + str(exe), '/win32icon:' + str(icon), '/win32manifest:' + str(HERE / 'app.manifest')]
    args += ['/r:' + str(fx / 'WPF' / (s + '.dll'))
             for s in ['PresentationFramework', 'PresentationCore', 'WindowsBase']]
    args += ['/r:System.' + s + '.dll'
             for s in ['Xaml', 'Web.Extensions', 'IO.Compression', 'IO.Compression.FileSystem',
                       'Windows.Forms', 'Drawing']]
    args += ['/resource:' + str(path) + ',' + path.name
             for path in [HERE / 'edition.json', HERE / 'Screen.xaml', setup]]
    args += [metadata] + [HERE / f for f in ['Launcher.cs', 'Library.cs', 'Cover.cs', 'Lens.cs']]
    run(args, tmp, timeout=160)
    return exe


def outside(path):
    full = path.resolve()
    check(not any((f / '.git').exists() for f in [full, *full.parents]),
          'Choose an output folder outside source control')
    return full


def release(repo, inputs, dest):
    output = outside(dest)
    output.mkdir(parents=True, exist_ok=False)
    notices = {}
    with tempfile.TemporaryDirectory(dir=output) as temp:
        tmp = Path(temp)
        print('Packing verified offline inputs', flush=True)
        setup = payload(repo, inputs, tmp, notices)
        print('Compiling launcher', flush=True)
        exe = build_launcher(tmp, setup)
        archive = output / (TITLE['slug'] + '-Windows-x64.zip')
        with zipfile.ZipFile(archive, 'x') as z:
            # The embedded payload already uses DEFLATE.
            z.write(exe, exe.name, compress_type=zipfile.ZIP_STORED)
            add(z, 'START HERE.txt', (HERE / 'START-HERE.txt').read_bytes())
            for name, data in sorted(notices.items()):
                add(z, 'Notices/' + name, data)
        with zipfile.ZipFile(archive) as z:
            check(z.testzip() is None, 'Damaged release archive')
        total = digest(archive) + '  ' + archive.name + '\n'
        (output / 'SHA256SUMS.txt').write_text(total, encoding='ascii', newline='\n')
        print(total, end='')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--kit', required=True, type=Path, help='PCRecomp checkout with the pinned revision')
    parser.add_argument('--inputs', required=True, type=Path, help='Directory containing the four pinned archives')
    parser.add_argument('--out', required=True, type=Path, help='New, external release folder')
    args = parser.parse_args()
    try:
        release(args.kit.resolve(strict=True), args.inputs.resolve(strict=True), args.out)
    except subprocess.CalledProcessError as error:
        if error.stdout:
            print(error.stdout.decode('utf-8', 'replace'), file=sys.stderr)
        raise


if __name__ == '__main__':
    main()
