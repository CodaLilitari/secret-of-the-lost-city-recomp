"""Disc-free checks for the launcher and optional presentation settings."""
from hashlib import sha256
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
APP = ROOT / "launcher"
BOOK = json.loads((APP / "edition.json").read_bytes())


def run(args, folder):
    result = subprocess.run(args, cwd=folder, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                            text=True, errors="replace", timeout=65)
    if result.returncode:
        raise AssertionError(result.stdout)
    return result.stdout


def scratch():
    tmp = Path(tempfile.gettempdir()).resolve()
    if any((p / ".git").exists() for p in [tmp, *tmp.parents]):
        raise unittest.SkipTest("Choose a temporary directory outside source control")
    return tempfile.TemporaryDirectory(dir=tmp)


class LauncherTests(unittest.TestCase):
    def test_tracker_and_front_end_agree_with_player(self):
        tracker = json.loads((ROOT / ".recomp.json").read_bytes())
        self.assertEqual(tracker["type"], "recomp")
        self.assertEqual(tracker["project"], BOOK["project"])
        self.assertEqual(tracker["launchers"], [{"path": "launcher/setup.json", "in": "repo"}])
        setup = json.loads((APP / "setup.json").read_bytes())
        disc = setup["input"]
        for field in ("size", "sha1", "crc32"):
            self.assertEqual(disc[field], tracker["original"][field])
        self.assertEqual(disc["size"], BOOK["size"])
        self.assertEqual(disc["sha256"], BOOK["sha256"])
        self.assertEqual(disc["edition"], BOOK["disc"] + " " + BOOK["edition"])
        target = json.loads((ROOT / "edition.json").read_bytes())
        self.assertEqual(disc["type"], "ISO")
        self.assertEqual(disc["sector_bytes"], target["sector_bytes"])
        self.assertEqual(disc["sha256"], target["image_sha256"])
        self.assertEqual(setup["library"]["directory"], "CodaLilitari/" + BOOK["slug"])
        exe = BOOK["slug"] + ".exe"
        self.assertEqual(setup["commands"]["install"], [exe, "--install", disc["placeholder"]])
        for action in ("play", "verify", "backup"):
            self.assertEqual(setup["commands"][action], [exe, "--" + action])
        self.assertEqual(setup["package"]["url"],
                         f"https://github.com/CodaLilitari/{BOOK['project']}/releases/download/"
                         f"v{BOOK['version']}/{BOOK['slug']}-Windows-x64.zip")
        self.assertRegex(setup["package"]["sha256"], r"^[a-f0-9]{64}$")

    def test_download_links_and_checksum(self):
        package = json.loads((APP / "setup.json").read_bytes())["package"]
        guide = (ROOT / "docs" / "launcher.md").read_text(encoding="utf-8")
        readme = (ROOT / "README.md").read_text(encoding="utf-8")
        for page in (guide, readme):
            self.assertIn(f"]({package['url']})", page)
        name = package["url"].rsplit("/", 1)[1]
        self.assertIn(f"| `{name}` | `{package['sha256']}` |", guide.splitlines())

    def test_edition_and_build_inputs(self):
        listing = (APP / "project-files.txt").read_text(encoding="ascii").splitlines()
        self.assertGreater(len(listing), 5)
        self.assertEqual(len(listing), len(set(name.lower() for name in listing)))
        for name in listing:
            path = ROOT / name
            self.assertTrue(path.is_file() and path.resolve() == path and path.is_relative_to(ROOT))
            self.assertIn(path.suffix, {".c", ".h", ".json", ".patch", ".py", ".rc"})
        self.assertRegex(BOOK["sha256"], "^[0-9a-f]{64}$")
        self.assertRegex(BOOK["pin"], "^[0-9a-f]{40}$")
        self.assertIn(BOOK["sha256"], (APP / "START-HERE.txt").read_text(encoding="utf-8"))
        self.assertIn(BOOK["pin"], (ROOT / "README.md").read_text(encoding="utf-8"))
        self.assertIn(BOOK["sha256"], "".join((ROOT / n).read_text(encoding="utf-8") for n in listing))

    @unittest.skipUnless(os.name == "nt", "Windows presentation framework required")
    def test_library_and_rendering(self):
        fx = Path(os.environ["WINDIR"]) / "Microsoft.NET/Framework64/v4.0.30319"
        args = [fx / "csc.exe", "/nologo", "/target:winexe", "/platform:x64", "/warnaserror+",
                "/codepage:65001", "/out:checks.exe", "/main:LauncherChecks"]
        args += ["/r:" + str(fx / "WPF" / (name + ".dll"))
                 for name in ("PresentationFramework", "PresentationCore", "WindowsBase")]
        args += ["/r:System." + name + ".dll" for name in (
            "Xaml", "Web.Extensions", "IO.Compression", "IO.Compression.FileSystem", "Windows.Forms", "Drawing")]
        args += ["/resource:" + str(APP / name) + "," + name for name in ("edition.json", "Screen.xaml")]
        args += [APP / name for name in ("Library.cs", "Launcher.cs", "Lens.cs", "Cover.cs")]
        with scratch() as folder:
            base = Path(folder)
            run([*args, ROOT / "tests/LauncherChecks.cs"], base)
            self.assertIn("checks passed", run([base / "checks.exe", base / "Test folder"], base))
            seen = set()
            for state in ("setup", "working", "ready"):
                data = (base / (state + ".png")).read_bytes()
                self.assertEqual(data[:8], b"\x89PNG\r\n\x1a\n")
                self.assertEqual(int.from_bytes(data[16:20], "big"), 864)
                self.assertEqual(int.from_bytes(data[20:24], "big"), 568)
                self.assertGreater(len(data), 12000)
                seen.add(sha256(data).digest())
            self.assertEqual(len(seen), 3)

    @unittest.skipUnless(shutil.which("clang") and os.name == "nt", "Windows Clang and SDK required")
    def test_filters(self):
        include = ROOT / "src" / "win16"
        with scratch() as folder:
            for name in ("mix", "picture"):
                exe = Path(folder) / (name + ".exe")
                run(["clang", "-std=c11", "-I", include, ROOT / "tests" / (name + ".c"), "-o", exe], folder)
                run([exe], folder)


if __name__ == "__main__":
    unittest.main()
