import json
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import build

class Disc(unittest.TestCase):
    def test_profiles_are_local_and_single_use(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            ini = root / "ATLAS4.INI"
            initial = b"FileOpenDir=D:\\E2\\\r\nPATH=D:\\APPGEM~1\\\r\n[Sound]\r\n"
            ini.write_bytes(initial)
            build.make_ini(root)
            self.assertEqual(ini.read_bytes(), initial)
            name = root / "E2CD16.INI"
            self.assertEqual(name.read_bytes().count(b"C:\\E2\\"), 2)
            name.write_bytes(b"existing setting")
            with self.assertRaises(FileExistsError):
                build.make_ini(root)
            self.assertEqual(name.read_bytes(), b"existing setting")

    def test_operator_table(self):
        valid = "\n".join(f"void seg052_{v:04X}(CPU *cpu)" for v in build.OPS)
        build.validate_ops(valid)
        with self.assertRaisesRegex(ValueError, "54FE"):
            build.validate_ops(valid.replace("seg052_54FE", "seg042_54FE"))
        with self.assertRaisesRegex(ValueError, "56EE"):
            build.validate_ops(valid.replace("seg052_56EE", "seg052_56E0"))

    def test_every_library_numeric_entry_is_callable(self):
        keys = [(seg, base + v - build.OPS[0])
                for seg, base in build.NUMERIC_TABLES.items() for v in build.OPS]
        self.assertEqual(len(set(keys)), 140)
        self.assertIn((16, 0x1DB6), keys)
        valid = "\n".join(f"    {{0x{seg:04X}{addr:04X}u, seg{seg:03d}_{addr:04X}}},"
                          for seg, addr in keys)
        build.validate_tables(valid)
        for key in ("seg016_1DB6", "seg042_20F4", "seg052_54FE"):
            with self.subTest(key=key), self.assertRaisesRegex(ValueError, key):
                build.validate_tables(valid.replace(key, "wrong_target"))

    def test_startup_returns_only_to_the_verified_caller(self):
        jump = "dispatch_far(cpu, _s, _o); return; } /* jmp far word ds:[0x3A3C] */"
        source = "push16(cpu, 0x00A7); /* pop word ds:[0x3A3C] */ " + jump
        fixed = build.crt_return(source)
        self.assertIn("if (_s==52 && _o==0x00A7) return; " + jump, fixed)
        with self.assertRaises(ValueError):
            build.crt_return(source.replace("00A7", "00A8"))

    def test_edition_isolated(self):
        paths = [p.as_posix() for row,p in build.members()]
        self.assertIn("LOSTCITY.ICO", paths)
        self.assertIn("E2CD16.EXE", paths)
        self.assertIn("E2CD.RES", paths)
        self.assertNotIn("MB9_12.EXE", paths)
        self.assertNotIn("SH30W16.DLL", paths)
        self.assertEqual(set(build.LOAD_ORDER),{s for s in paths if s.endswith((".DLL",".EXE"))})
        self.assertEqual(build.LOAD_ORDER[-1], "E2CD16.EXE")

    def test_reject_alias(self):
        edition = dict(build.EDITION)
        edition["files"] = [dict(edition["files"][0], name="../escape")]
        with self.assertRaises(ValueError): list(build.members(edition))

    def test_reject_wrong_disc(self):
        with tempfile.TemporaryDirectory() as tmp:
            iso = Path(tmp)/"a.iso"
            iso.write_bytes(b"wrong")
            target = iso.parent/"new"
            with self.assertRaises(ValueError): build.unpack(iso, target)
            self.assertFalse(target.exists())

    def test_tracker(self):
        data = json.loads((ROOT/".recomp.json").read_bytes())
        self.assertEqual(data["game"],build.EDITION["game"])
        self.assertEqual(data["original"]["size"],build.EDITION["image_bytes"])

    def test_dispatch_table_preserves_only_real_entries(self):
        a = "    case 0x00010002u: seg001_0002(cpu); return 1;\n"
        b = "    case 0x0039A53Eu: seg057_A53E(cpu); return 1;\n"
        out = build.dispatch_table(a+b)
        self.assertIn("{0x00010002u, seg001_0002}", out)
        self.assertIn("{0x0039A53Eu, seg057_A53E}", out)
        for broken in (a+a,b+a,a+b.replace("A53E(cpu)", "AAAA(cpu)"), a+" case 1: break;"):
            with self.assertRaises(ValueError):
                build.dispatch_table(broken)

    def test_record_keeper_constructor(self):
        heads = [0x899D,0x899F,0x89A1,0x89A4,0x89A7,0x89A8,0x89AD]
        data = {"1":{"heads":heads,"functions":[0x899D]}}
        build.record_keeper(data)
        self.assertEqual(data["1"]["heads"], [0x899D,0x899F,0x89A2,0x89A5,0x89A8,0x89AD])
        with self.assertRaises(ValueError):
            build.record_keeper({"1":{"heads":[0x89A0],"functions":[]}})
