"""Exercise the translated game in a disposable profile on a private desktop."""
import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

from build import (ROOT, EDITION, PIN, child_env, fixed_path, make_ini, members, require, run,
                   sha, tool, write_json)

LOGIN = "3,901,27;6,901,27;9,902,0;11,903,1"
PLAY = (LOGIN + ";14,440,228;22,908,39;25,909,39;26,907,663;33,907,664"
        ";40,907,665;43,152,159;45,578,347;48,907,661;52,907,679;54,907,671"
        ";56,907,654;60,320,351;63,907,660;66,285,352")
RESTORE = LOGIN + ";15,907,653;20,906,0;23,285,352"
ACTIVITIES = ("AMAZE 37:A0B4", "SHOOT 32:0814", "MAZE 27:D366",
              "CREATURE 22:9CB0", "E2MAINCD 43:3D46")


def validate(text, first, silent_ok=False):
    require("[INT21/4C] program exit, code=0" in text and "[test] exit 00000000" in text,
            "Guest did not confirm exit")
    for error in ("unimplemented:", " MISS ", "[fatal]", "Lost one WAVEHDR", "[watchdog]",
                  "timed interval complete", "galloc(", "FAILED:", "[MessageBox]"):
        require(error not in text, "Unexpected diagnostic " + error)
    require("[input] typing test player [Edit]" in text and "[canvas] 640x480" in text,
            "No focused edit field or full canvas")
    samples = re.findall(r"\[surface\] sample (\d+) distinct (\d+) status ([0-9A-F]+)", text)
    require(len(samples) >= (12 if first else 3) and max(int(s[1]) for s in samples) > 100,
            "No changing game-owned DIB")
    if first:
        after = text
        for action in ACTIVITIES:
            _, found, after = after.partition("[guest] " + action)
            require(found, f"Missing activity callback {action}")
        require("[input] menu 654" in text, "Save command absent")
    else:
        require("[input] menu 653" in text and "SaveTemplate" in text and
                re.search(r'Save, def=""\) -> "[^"]+', text), "No saved mission read")
    sound = re.findall(r"\[audio\] close 0, (\d+) written, (\d+) returned, (\d+) reset", text)
    if sound or not silent_ok:
        require("signal 1 muted 1" in text and sound, "No PCM played. Check the output device")
        require(all(int(a) == int(b) and int(a) > int(c) for a, b, c in sound),
                "Incomplete waveOut queue")
    return {"frames_sampled": len(samples), "last_status": samples[-1][2],
            "waveout": [dict(written=int(a), returned=int(b), reset=int(c)) for a,b,c in sound]}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build")
    parser.add_argument("--clang", default="clang")
    parser.add_argument("--allow-no-audio-device", action="store_true")
    parser.add_argument("--check-presets", action="store_true",
                        help="Require shadow lift and both audio filters on real game data")
    parser.add_argument("--screenshots", action="store_true",
                        help="Keep sample game bitmaps from the test player in the checks directory")
    args = parser.parse_args()
    if args.check_presets and args.allow_no_audio_device:
        parser.error("--check-presets needs an audio device")
    out = fixed_path(args.build)
    require(not any((p / ".git").exists() for p in (out, *out.parents)), "Use an external build")
    report = json.loads((out / "build.json").read_bytes())
    require(report["pcrecomp"] == PIN and report["image_sha256"] == EDITION["image_sha256"],
            "Expected this game's build")
    play = out / "play"
    clang = tool(args.clang)
    checks = Path(tempfile.mkdtemp(prefix="checks-", dir=out))
    print("Logs", checks, flush=True)
    # Never clone a user's saves, preferences or any extra files.
    with tempfile.TemporaryDirectory(prefix="sandbox-", dir=checks) as tmp:
        sandbox = Path(tmp)
        (sandbox / "game").mkdir()
        (sandbox / ".disposable-test").touch()
        for file in ("LostCity.exe", "mem_image.bin"):
            source = fixed_path(play / file)
            require(sha(source) == report["player"][file], "Changed " + file)
            shutil.copyfile(source, sandbox / file)
        for row, leaf in members():
            source = fixed_path(play / "game" / leaf)
            require(sha(source) == row["sha256"], "Changed " + str(leaf))
            shutil.copyfile(source, sandbox / "game" / leaf)
        make_ini(sandbox / "game")
        common = [clang, "-std=c11", "-fuse-ld=lld", "-O1"]
        run([*common, "-D_CRT_SECURE_NO_WARNINGS", ROOT / "tests/sound.c",
             "-o", "sound.exe"], sandbox)
        run([sandbox / "sound.exe"], sandbox, log=checks / "riff.log", timeout=5)
        run([*common, ROOT / "tests/desktop.c", "-o", "driver.exe", "-luser32"], sandbox)
        evidence = {"sha256": sha(sandbox / "LostCity.exe"), "activity_callbacks": ACTIVITIES}
        for label, actions, ms in (("save", PLAY, 39000), ("restore", RESTORE, 17000)):
            print("Testing", label, flush=True)
            env = dict(child_env(), E2_CLICK="1", E2_SCRIPT=actions, RECOMP_STUB_HITS="1",
                       RECOMP_DISPATCH_STRICT="1")
            env = {k: v for k, v in env.items() if not k.upper().startswith("SCHOOL_")}
            mix = "speech" if label == "save" else "night"
            if args.check_presets:
                env.update(SCHOOL_SOUND=mix, SCHOOL_COLOR="light")
            if args.screenshots:
                folder_out = checks / label
                folder_out.mkdir()
                env.update(E2_CAPTURE_DIR=str(folder_out),
                           E2_FRAMES="11,14,15,16,19,20,22,27,30,35,38,42,45,47,50")
            log = checks / (label + ".log")
            with log.open("xb") as stream:
                result = subprocess.run([sandbox / "driver.exe", str(ms)], cwd=sandbox, env=env,
                                        timeout=ms//1000+10, stdout=stream, stderr=subprocess.STDOUT)
            require(result.returncode == 0, f"Guest failed ({result.returncode}). See {log}")
            data = log.read_bytes()
            evidence[label] = validate(data.decode("utf-8","replace"), label=="save",
                                       args.allow_no_audio_device)
            if args.check_presets:
                require(b"[picture] shadow lift on 256 palette entries" in data and
                        f"[mix] {mix} applied to ".encode() in data, f"Missing presentation check in {log}")
                evidence[label]["mix"] = mix
            else:
                require(b"[mix]" not in data and b"[picture]" not in data, "Unexpected presentation filter")
            if args.screenshots:
                require(any(folder_out.glob("*-guest.bmp")), f"No game bitmaps for {label}")
            if label == "save":
                profile = sandbox / "game/TESTER99.dat"
                require(profile.is_file() and b"Save=" in profile.read_bytes(), "Missing save")
                evidence["profile_bytes"] = profile.stat().st_size
                require(len(set(re.findall(rb"status ([0-9A-F]{8})",data.partition(b"[input] menu 679")[2]))) >= 2,
                        "Operator and level never changed")
            else:
                fresh = re.findall(rb"status ([0-9A-F]{8})",data.partition(b"[input] menu 653")[0])
                require(fresh and fresh[-1].decode() != evidence[label]["last_status"],
                        "Restoring the mission did not change the initial status")
        require(evidence["restore"]["last_status"] == evidence["save"]["last_status"],
                "Different restored operator or level")
        write_json(checks / "result.json", evidence)
        print("Passed all four activities, mission save/restore and both quit paths.")


if __name__ == "__main__":
    main()
