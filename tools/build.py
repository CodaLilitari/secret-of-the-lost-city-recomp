"""Build the Lost City 1.3c edition from a local disc image. No network or installer."""

import argparse
import ctypes
import hashlib
import io
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import zipfile

ROOT = Path(__file__).resolve().parents[1]
CONFIG = ROOT / "config"
EDITION = json.loads((ROOT / "edition.json").read_bytes())
PATCHES = ("01-ne-selector.patch", "02-global-handle.patch",
           "03-openfile-parse.patch", "04-task-command-line.patch",
           "05-ne-named-imports.patch", "06-ne-near-return-width.patch",
           "07-ne-huge-arithmetic.patch", "08-getmessage-quit.patch",
           "09-city-host.patch", "10-ne-call-tables.patch")
TOOLKIT = (
    "LICENSE", "NOTICE", "runtime/win16", "runtime/recomp16",
    "tools/__init__.py", "tools/ne", "tools/lift", "tools/disasm",
)
PIN = "a21419f672449b719a658c2edcc6c2bac198eaab"
LOAD_ORDER = ("DAMESSAG.DLL", "ATLASRES.DLL", "ATSND4.DLL", "RKEEPER4.DLL",
              "MENU.DLL", "CREATURE.DLL", "MAZE.DLL", "SHOOT.DLL", "AMAZE.DLL",
              "E2MAINCD.DLL", "E2CD.DLL", "E2CD16.EXE")
ALLOWED = set(LOAD_ORDER) | {"LOSTCITY.ICO", "ATLAS4.INI", "E2CD.BAP",
                             "E2CD.RES", "MBDATA.E2D", "LOSTCITY.HLP"}


def require(ok, error):
    if not ok:
        raise ValueError(error)


def sha(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def write_json(path, obj):
    path.write_text(json.dumps(obj, indent=2) + "\n", encoding="utf-8", newline="\n")


def fixed_path(path):
    """Reject removable/network storage, including redirecting junctions."""
    p = Path(path).absolute()
    if os.name == "nt":
        drive_type = ctypes.windll.kernel32.GetDriveTypeW
        require(drive_type(str(p.anchor)) == 3, "Stage on a fixed local disk first")
        for parent in [*reversed(p.parents), p]:
            require(not parent.is_symlink() and not os.path.isjunction(parent),
                    f"Use a real local path without links or junctions: {parent}")
    return p.resolve()


def output_path(path):
    p = fixed_path(path)
    require(not p.exists(), f"Choose a new output directory: {p}")
    require(not any((parent / ".git").exists() for parent in p.parents),
            "Keep the output outside all Git checkouts")
    require(not p.is_relative_to(ROOT), "Keep the output outside the source tree")
    require(len(str(p)) <= 154, "Use a shorter output path for the Win32 host")
    return p


def members(edition=EDITION):
    seen = set()
    for row in edition["files"]:
        name = row["name"]
        path = "LOSTCITY/" + ("" if name == "LOSTCITY.ICO" else "WIN31/") + name
        require(name in ALLOWED and name not in seen and row["path"] == path,
                f"Unexpected member: {name}")
        start = row["lba"] * 2048
        n = row["size"]
        require(0 <= start and 0 < n <= edition["image_bytes"] - start, f"Bad extent for {name}")
        seen.add(name)
        yield row, Path(name)
    require(seen == ALLOWED, "Missing game module")


def unpack(image, game, edition=EDITION):
    """Authenticate the entire input and each selected extent before writing."""
    require(image.stat().st_size == edition["image_bytes"], "Wrong disc image length")
    files = list(members(edition))
    with image.open("rb") as f:
        require(hashlib.file_digest(f, "sha256").hexdigest() == edition["image_sha256"],
                "Wrong disc image SHA-256 (expected the MB9_12CD ISO)")
        for row, relative in files:
            f.seek(row["lba"] * 2048)
            buf = f.read(row["size"])
            require(len(buf) == row["size"] and hashlib.sha256(buf).hexdigest() == row["sha256"],
                    "Wrong data for " + row["path"])
            target = game / relative
            target.parent.mkdir(parents=True, exist_ok=True)
            with target.open("xb") as member:
                member.write(buf)


def make_ini(game):
    """Use a game-local record keeper. Leave the extracted template intact."""
    base = (game / "ATLAS4.INI").read_bytes()
    for old in (b"D:\\E2\\", b"D:\\APPGEM~1\\"):
        require(base.count(old) == 1, "Unexpected ATLAS4.INI template")
        base = base.replace(old, b"C:\\E2\\")
    with (game / "E2CD16.INI").open("xb") as ini:
        ini.write(base)


# E2CD16.EXE (module ATLAS4R), DGROUP:39E2. Nine companion libraries
# use copies of the same 14 routines with different code segment bases.
OPS = (0x5506, 0x581B, 0x54FE, 0x57F8, 0x54FC, 0x57F6, 0x5668,
       0x5A21, 0x56EE, 0x5A84, 0x56EC, 0x5A82, 0x5457, 0x54AA)
NUMERIC_TABLES = {
    1: 0x48EA, 6: 0x4210, 16: 0x1BCE, 21: 0x33F4, 26: 0x2DC6,
    31: 0x2B24, 36: 0x2BEC, 42: 0x1B76, 47: 0x2686, 52: 0x5506,
}


def validate_tables(text):
    for seg, base in NUMERIC_TABLES.items():
        for v in OPS:
            addr = base + v - OPS[0]
            symbol = f"seg{seg:03d}_{addr:04X}"
            require(f"{{0x{seg:04X}{addr:04X}u, {symbol}}}," in text,
                    f"Missing numeric dispatch {symbol}")


def validate_ops(text):
    for addr in OPS:
        require(f"void seg052_{addr:04X}(CPU *cpu)" in text, f"Missing numeric target {addr:04X}")


def child_env():
    clean = {k: v for k, v in os.environ.items()
             if not k.upper().startswith(("RECOMP_", "PCRECOMP_", "E2_", "RAVE_", "GIT_DIR",
                                          "GIT_WORK_TREE", "PYTHONPATH", "PYTHONHOME"))}
    clean.update(PCRECOMP_WIN16_IMPORTS=str(CONFIG / "ordinals.json"),
                 PYTHONDONTWRITEBYTECODE="1", PYTHONIOENCODING="utf-8",
                 GIT_TERMINAL_PROMPT="0", GIT_NO_LAZY_FETCH="1")
    return clean


def run(argv, cwd, *, log=None, timeout=90):
    p = subprocess.run(list(map(str, argv)), cwd=cwd, env=child_env(), timeout=timeout,
                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if log:
        log.write_bytes(p.stdout)
    if p.returncode:
        sys.stderr.write(p.stdout.decode("utf-8", "replace")[-3000:])
        raise RuntimeError(f"{Path(argv[0]).name} exited {p.returncode} (log {log})")
    return p.stdout


def prepare_toolkit(checkout, work, patches=PATCHES):
    pin = PIN
    require(re.fullmatch("[a-f0-9]{40}", pin), "Bad toolkit revision")
    kit = work / "pcrecomp"
    kit.mkdir()
    payload = run(["git", "-C", checkout, "archive", "--format=zip", pin, "--", *TOOLKIT],
                  work, timeout=60)
    with zipfile.ZipFile(io.BytesIO(payload)) as z:
        z.extractall(kit)
    for patch in patches:
        run(["git", "apply", "--no-index", "--whitespace=error", ROOT / "patches" / patch],
            kit, timeout=30)
    sizes = json.loads((CONFIG / "purge.json").read_bytes())
    purge = {tuple(k.split("_", 1)): v for k, v in sizes.items()}
    with (kit / "tools/ne/win16.py").open("a", encoding="utf-8", newline="\n") as f:
        f.write("\n# Lost City Win16 Pascal stack cleanup, in bytes\nPURGE.update(" + repr(purge) + ")\n")
    with (kit / "runtime/win16/host/win16_impl.c").open("a", encoding="utf-8", newline="\n") as f:
        f.write('\n/* Lost City host additions. */\n#include "win16/heap16.c"\n')
    run([sys.executable, "-B", kit / "tools/ne/test_ne_link.py"], kit, log=work / "names.log")
    run([sys.executable, "-B", kit / "tools/ne/test_ne_call_table.py"], kit, log=work / "tables.log")
    run([sys.executable, "-B", kit / "tools/lift/test_ne_call_width.py"], kit, log=work / "returns.log")
    run([sys.executable, "-B", kit / "tools/lift/test_ne_huge_arithmetic.py"], kit, log=work / "huge.log")
    return kit


def crt_return(text):
    """The far startup jump already has a live native caller on this build."""
    mark = "dispatch_far(cpu, _s, _o); return; } /* jmp far word ds:[0x3A3C] */"
    require(text.count(mark) == 1 and "/* pop word ds:[0x3A3C] */" in text
            and "push16(cpu, 0x00A7);" in text, "Changed Win16 CRT return shape")
    return text.replace(mark, "if (_s==52 && _o==0x00A7) return; " + mark)


def record_keeper(data):
    """Restore the aligned pair of pushes at the RKEEPER4 startup entry.

    The native walk starts one byte too early in the preceding table. The
    callback seed alone cannot dislodge those two overlapping instructions.
    """
    segment = data["1"]
    heads = segment["heads"]
    span = [h for h in heads if 0x89A1 <= h <= 0x89A8]
    require(span == [0x89A1, 0x89A4, 0x89A7, 0x89A8] and
            not set(span[:-1]).intersection(segment["functions"]),
            "Changed record keeper startup boundary")
    i = heads.index(0x89A1)
    heads[i:i+3] = [0x89A2, 0x89A5]


def native_map(kit, play, work):
    """Use PCRecomp's native walker and its map input for one reviewed entry."""
    sys.path[:0] = [str(kit / "tools" / part) for part in ("ne","disasm","lift")]
    from ne_parse import parse_ne
    from ne_codemap import build as walk

    keeper = parse_ne(str(play / "game/RKEEPER4.DLL"))
    seeds = json.loads((CONFIG / "seeds.json").read_bytes())["RKEEPER4"]
    data = walk(keeper, [(int(k),int(o,16)) for k,v in seeds.items() for o in v])
    record_keeper(data)
    maps = work / "maps"
    maps.mkdir()
    write_json(maps / "RKEEPER4.json", data)
    return maps


def dispatch_table(text):
    """Preserve every indirect target. Avoid clang -O0's linear switch chain."""
    entries = []
    previous = -1
    for line in text.splitlines():
        if not line.lstrip().startswith("case "):
            continue
        m = re.fullmatch(r"    case 0x([0-9A-F]{8})u: (seg(\d{3})_([0-9A-F]{4}))\(cpu\); return 1;", line)
        require(m, f"Unknown dispatch entry: {line}")
        key = int(m[1],16)
        require(key > previous and key == (int(m[3]) << 16 | int(m[4],16)),
                f"Invalid dispatch entry: {line}")
        entries.append(f"    {{0x{m[1]}u, {m[2]}}},")
        previous = key
    require(entries, "No dispatch entries")
    return """#include "segments.h"
extern int e2_testing;
extern void e2_observe(uint16_t seg, uint16_t off);
static const struct { uint32_t key; void (*entry)(CPU *); } calls[] = {
""" + "\n".join(entries) + """
};
int recomp_dispatch_lookup(CPU *cpu, uint16_t seg, uint16_t off) {
    uint32_t key = (uint32_t)seg << 16 | off;
    unsigned first = 0, last = sizeof calls / sizeof calls[0];
    while (first < last) {
        unsigned mid = first + (last - first) / 2;
        if (calls[mid].key < key) first = mid + 1;
        else if (calls[mid].key > key) last = mid;
        else {
            if (e2_testing) e2_observe(seg, off);
            calls[mid].entry(cpu);
            return 1;
        }
    }
    return 0;
}
"""


def lift_game(kit, work, play):
    lift = work / "lift"
    host = kit / "runtime/win16/host"
    src = ROOT / "src"
    log = run([sys.executable, "-B", kit / "tools/ne/ne_link.py", "--work", lift,
               "--shims", host, "--shims", src, "--shims", src / "win16",
               "--ida-dir", native_map(kit, play, work),
               "--seeds", CONFIG / "seeds.json", *(play / "game" / name for name in LOAD_ORDER)],
              work, log=work / "lift.log", timeout=300)
    require(b"0 unresolved stubs (" in log and b"259 imports across 10 modules" in log,
            "Unexpected NE link coverage")
    dispatch = lift / "src/_dispatch.c"
    table = dispatch_table(dispatch.read_text(encoding="utf-8"))
    validate_tables(table)
    dispatch.write_text(table, encoding="utf-8", newline="\n")
    seg = lift / "src/seg052.c"
    validate_ops(seg.read_text(encoding="utf-8"))
    seg.write_text(crt_return(seg.read_text(encoding="utf-8")), encoding="utf-8", newline="\n")
    shutil.copyfile(lift / "mem_image.bin", play / "mem_image.bin")
    for line in log.decode("utf-8", "replace").splitlines():
        if "generated," in line or "native code map" in line or "dispatch over" in line:
            print(line.split(": ")[-1], flush=True)
    return lift


def tool(name):
    found = shutil.which(str(name))
    if not found and str(name) == "clang":
        default = Path(os.environ.get("ProgramFiles", "C:/Program Files")) / "LLVM/bin/clang.exe"
        if default.is_file():
            found = str(default)
    if not found:
        raise FileNotFoundError(f"Missing {name}")
    return fixed_path(found)


def compile_game(clang, kit, work, lift, play):
    host = kit / "runtime/win16/host"
    src = ROOT / "src"
    obj = work / "objects"
    obj.mkdir()
    flags = [clang, "-std=gnu11", "-fms-extensions", "-D_CRT_SECURE_NO_WARNINGS",
             '-DRECOMP_DATA_DIR="game"', '-DRECOMP_GAME_DIR="game"',
             '-DRECOMP_IMAGE_PATH="mem_image.bin"', "-ffp-contract=off", "-O0",
             "-Wno-pointer-sign", "-Wno-unused-value", "-Wno-macro-redefined",
             "-Wno-deprecated-declarations", "-Wno-constant-conversion",
             "-Wno-incompatible-library-redeclaration", "-ffile-prefix-map=" + str(ROOT) + "=.",
             "-ffile-prefix-map=" + str(work) + "=work"]
    flags += ["-I" + str(d) for d in (host.parent, host, src, lift / "runtime")]
    objects = []
    for directory in (host, src, lift / "src"):
        for unit in sorted(directory.glob("*.c")):
            target = obj / (unit.stem + ".obj")
            require(not target.exists(), f"Duplicate compilation unit {unit.name}")
            run([*flags, "-c", unit, "-o", target], work, log=target.with_suffix(".log"), timeout=180)
            objects.append(target)
    # Keep the original icon local to the player's executable.
    rc = obj / "player.rc"
    rc.write_text('1 ICON "game/LOSTCITY.ICO"\n', encoding="ascii")
    resource = obj / "player.res"
    run([tool(clang.with_name("llvm-rc.exe")), "/no-preprocess", "/fo", resource, rc],
        play, log=obj / "rc.log")
    libraries = "user32 gdi32 advapi32 winmm shell32 comdlg32 ole32 msimg32 comctl32 version"
    opts = ["/stack:33554432", "/incremental:no", "/opt:ref", "/subsystem:windows",
            "/entry:mainCRTStartup", "/timestamp:0"]
    run([clang, "-fuse-ld=lld", "-o", play / "LostCity.exe", *objects, resource,
         *(v for opt in opts for v in ("-Xlinker", opt)),
         *("-l" + lib for lib in libraries.split())], work, log=work / "link.log")
    shutil.copyfile(kit / "LICENSE", play / "PCRecomp-LICENSE.txt")
    shutil.copyfile(kit / "NOTICE", play / "PCRecomp-NOTICE.txt")


def sources():
    for mask in ("edition.json", "config/*.json", "src/*.c", "src/win16/*.c", "src/win16/*.h",
                 "tools/build.py", "patches/*.patch", "requirements.txt"):
        yield from sorted(ROOT.glob(mask))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--image", required=True)
    parser.add_argument("--pcrecomp", required=True)
    parser.add_argument("--output-root", required=True)
    parser.add_argument("--clang", default="clang")
    args = parser.parse_args()
    require(os.name == "nt" and sys.version_info >= (3, 12), "Use Windows and Python 3.12+")
    image = fixed_path(args.image)
    checkout = fixed_path(args.pcrecomp)
    out = output_path(args.output_root)
    clang = tool(args.clang)
    tool(clang.with_name("llvm-rc.exe"))
    tool(clang.with_name("lld-link.exe"))
    require(shutil.disk_usage(out.anchor).free >= 512 * 1024 * 1024,
            "Allow at least 512 MiB of free scratch space")
    work, play = out / "work", out / "play"
    print("Checking the ISO and each selected file...", flush=True)
    unpack(image, play / "game")
    make_ini(play / "game")
    work.mkdir()
    print("Exporting pinned toolkit and applying patches...", flush=True)
    kit = prepare_toolkit(checkout, work)
    print("Recompiling the Atlas player and its DLLs...", flush=True)
    lift = lift_game(kit, work, play)
    print("Building the Windows player...", flush=True)
    compile_game(clang, kit, work, lift, play)
    report = {
        "edition": EDITION["game"], "version": EDITION["revision"],
        "image_sha256": EDITION["image_sha256"], "pcrecomp": PIN,
        "members": len(EDITION["files"]), "python": sys.version.split()[0],
        "clang": run([clang, "--version"], work).decode().splitlines()[0],
        "inputs": {f.relative_to(ROOT).as_posix(): sha(f) for f in sources()},
        "player": {p.name: sha(p) for p in sorted(play.iterdir()) if p.is_file()},
    }
    write_json(out / "build.json", report)
    print("Player:", play / "LostCity.exe", flush=True)


if __name__ == "__main__":
    main()
