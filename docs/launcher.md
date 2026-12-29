# Secret of the Lost City · Disc Edition

**Already set up v0.1.0?** Extract the new ZIP into its own folder and
open the new launcher. It uses your existing installation, settings and
saves. If you use a custom library, keep the same `--library` argument.

## First launch

1. Get the [Windows x64 ZIP](https://github.com/CodaLilitari/secret-of-the-lost-city-recomp/releases/download/v0.1.1/LostCity-Windows-x64.zip) and
   [checksum](https://github.com/CodaLilitari/secret-of-the-lost-city-recomp/releases/download/v0.1.1/SHA256SUMS.txt).
   Extract the entire ZIP, including the `Notices` folder.
2. Open `LostCity.exe` on Windows 10 or 11 x64 with .NET Framework 4.8.
   Drop your **1997 English MB9_12CD ISO** on the window or choose **Browse**.
   Keep it on a local fixed drive. Setup needs 1 GiB free on the library drive.
3. Choose **Set up and play**. Let setup finish translating and compiling
   the game. The tools are included, so you can do this offline.
4. Reopen the launcher and choose **Play**. Keep your ISO for future rebuilds.
   You can play without it. The launcher builds a 64-bit player from the Windows 3.1 game.

The same ISO contains both games. Each launcher installs only its own
game, with separate settings and saves. No administrator privileges,
disc mount or original installer are required. This is an independent,
unsigned preview. Verify the ZIP before running it.

| File | Expected SHA-256 |
| --- | --- |
| `LostCity-Windows-x64.zip` | `7124e178c3feea5dc362a5a13fdddd8d12371d3affe655e798a3f8ed8b2134f7` |
| Your 644,298,752-byte ISO | `34ae7f36a687d1c682c8b239961a39d9d1987068fdb0b7ea17509dade0acbbe6` |

```powershell
(Get-FileHash '.\LostCity-Windows-x64.zip' -Algorithm SHA256).Hash
(Get-FileHash 'C:\Discs\MB9_12CD.iso' -Algorithm SHA256).Hash
```

## Picture, reading and sound

**Original** is the default. **Enhanced** selects three changes together.
You can adjust any of them independently.

| Control | What changes |
| --- | --- |
| Reading lens | Hold **Shift** with the pointer over the active game window for 2× or 3× magnification. Release Shift to hide it. Enhanced uses 2×. |
| Lift darker colors | Brightens shadows on the displayed game picture. Original pixels in the game's memory stay intact. |
| Game audio | **Clear speech** adds presence to the whole mix and softens peaks. **Night** reduces the gap between quiet and loud sounds. Enhanced uses Clear speech. |

**Use native pixels** disables Windows display scaling for the player.
**Back up changed saves before play** takes a snapshot when your progress
has changed. Both checkboxes keep their own settings when you switch
presets. Preferences apply at the next launch.

The lens uses a Windows desktop-composition thumbnail of the game's own
drawing area. It hides over other applications and separate dialogs.
It doesn't record the desktop. The sound settings affect the game alone.
Lost City processes a private copy of its PCM audio before applying the
game's volume. The original sample data and playback rate stay intact.

## Saves and repairs

In the city, choose **Save Mission** and finish saving before you quit.
To continue, sign in with the same name and choose **Restore Mission**.
The launcher backs up the DAT files and `E2CD16.INI` in `play\game`.
The original `ATLAS4.INI` stays with the verified disc files.

Choose **Library → Back up now** after an important session. An unchanged
backup is reused after its files pass verification. To restore, choose a
date and **Restore**. The launcher checks that copy, backs up current
progress and replaces matching saves. Other files stay in place.
A backup on the same drive cannot protect you from losing the drive.

The default library is `%LOCALAPPDATA%\CodaLilitari\LostCity`.
Copy the whole library while the game and launcher are closed if you
are moving computers. Keep built players and disc data private.

| Location in this library | Purpose |
| --- | --- |
| `current.txt` | Points to the active version. |
| `versions\<id>\play` | Built player, private game files and saves. |
| `backups` | Dated save snapshots with file checksums. |
| `preferences.json` | Your launcher settings. |
| `setup.log` | Diagnostics for the last setup. |

**Library → Check files** verifies the installation. If it reports a
change, choose **Set up again** with the same ISO. The launcher copies
recognized saves forward and checks the new installation before
switching to it. The old version remains on disk. When replacing just
the launcher, extract the new ZIP to a fresh folder and keep the library.

## Troubleshooting

- **Disc rejected.** Check the size and SHA-256 above. Renaming a BIN, a
  different edition or an extracted folder will not produce the needed ISO.
- **Folder rejected.** Use a short local path without junctions, cloud
  placeholders or links. Keep the library outside source control. The
  legacy player needs a path readable in the Windows system code page.
- **Game already open.** Close this game's other launcher or player
  before starting setup or restoring a backup.
- **Playback issues.** Try Original with an active Windows audio output.
  Use the game menu to adjust its own volume.
- **Still stuck.** [Report the problem](https://github.com/CodaLilitari/secret-of-the-lost-city-recomp/issues) with the Windows
  version, launcher version and last action. Remove private paths and
  player names from log excerpts. Keep game files and saves local.

## Command line

From the extracted folder in PowerShell, run each command separately.
Setup and verification exit without opening the game. Play waits for
the game to close. A zero exit code indicates success.

```powershell
$launcher = '.\LostCity.exe'
& $launcher --install 'C:\Discs\MB9_12CD.iso' | Out-Host
& $launcher --verify | Out-Host
& $launcher --play | Out-Host
& $launcher --backup | Out-Host
```

To use another library, put `--library "D:\Games"` before the command
every time. Leaving the command out opens the launcher for that library.
The base directory gains a `CodaLilitari\LostCity` subfolder.
[setup.json](../launcher/setup.json) records the arguments, package
hash and supported ISO for front ends.

## Rebuilding the release

This section is for maintainers. For a local developer build, see the
[README](../README.md#build-from-source). To build the offline ZIP,
use the pinned PCRecomp checkout and Python from those instructions.
Windows needs the .NET Framework 4.8 C# compiler and WPF assemblies.
Put the following original distribution files together in a directory
outside all Git checkouts. Their required SHA-256 values are in
[pack.py](../launcher/pack.py).

- `python-3.13.15-embed-amd64.zip`
- `capstone-5.0.9-py3-none-win_amd64.whl`
- `pefile-2024.8.26-py3-none-any.whl`
- `llvm-mingw-20261215-ucrt-x86_64.zip`

```powershell
$inputs = 'C:\BuildTools\Pinned'
$out = 'C:\BuildTools\LostCity-release'
& $python -B .\launcher\pack.py --kit $kit --inputs $inputs --out $out
```

Choose a new output directory. The packer checks its inputs and stages the
[project source list](../launcher/project-files.txt) and the required
toolkit and compiler files. It does not take a disc or an installed player
as input. Keep `Notices` with the release. Source and archive timestamps
can change the digest of a local rebuild.

## Repeating the release checks

Set `$version` to the active **version directory**, one level above
`play`. Use a fresh PowerShell from the source tree with the developer
tools above. These tests run a disposable profile on a private desktop.
They read the installed assets and put their own results in a new
`checks-…` directory. Use a Windows session with audio output.

```powershell
$library = Join-Path $env:LOCALAPPDATA 'CodaLilitari\LostCity'
$id = (Get-Content -LiteralPath (Join-Path $library 'current.txt') -Raw).Trim()
$version = Join-Path $library "versions\$id"
& $python -B .\tools\smoke.py $version --clang 'C:\Program Files\LLVM\bin\clang.exe' --check-presets --screenshots
```

Leave off `--check-presets` for the unfiltered baseline. With that option,
the test requires both sound modes to change real PCM data and shadow
lift to run on a game frame. It does not grade sound quality. The optional
`--screenshots` writes samples of the test game's drawing surface with
its active display palette. Leave off `--check-presets` for original colors. Launcher images come from the executable's
`--preview setup` and `--preview ready` modes, each followed by a new PNG
path. The ready example shows Enhanced with optional backups enabled.
