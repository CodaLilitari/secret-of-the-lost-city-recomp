# Math Blaster Episode 2 · Secret of the Lost City

Play the **English 1.3c Windows 3.1** game on a modern Windows PC. Explore the city, solve a Creature Creator puzzle and save your mission for later.

**[Download for Windows x64](https://github.com/CodaLilitari/secret-of-the-lost-city-recomp/releases/download/v0.1.0/LostCity-Windows-x64.zip)** · [Release notes](https://github.com/CodaLilitari/secret-of-the-lost-city-recomp/releases/tag/v0.1.0) · [SHA-256](https://github.com/CodaLilitari/secret-of-the-lost-city-recomp/releases/download/v0.1.0/SHA256SUMS.txt) · [Setup guide](docs/launcher.md)

| The city map · Original | Creature Creator · Shadow lift |
| --- | --- |
| ![The crew looks down on the city at the start of a mission](docs/city-map.png) | ![A completed puzzle worth 600 points](docs/creature-creator.png) |

## One-time setup

1. Extract the entire ZIP on Windows 10 or 11 x64 with .NET Framework 4.8.
2. Open `LostCity.exe` and choose your **1997 English MB9_12CD ISO** on a local fixed drive. Allow 1 GiB free for setup.
3. Choose **Set up and play**. Next time open the same launcher and choose **Play**. Keep the ISO for future rebuilds.

This independent preview builds the game from your own disc. You can set it up offline without mounting the ISO or installing developer tools. The same ISO works with the [Math Blaster Ages 9–12 launcher](https://github.com/CodaLilitari/math-blaster-9-12-recomp/releases/latest). Each game gets a separate library and saves.

| First launch | Ready to play |
| --- | --- |
| ![One-time ISO setup for Secret of the Lost City](docs/launcher-setup.png) | ![Enhanced preset with optional backups enabled](docs/launcher-ready.png) |

**Original** keeps the original picture and sound. **Enhanced** brightens shadows, selects Clear speech and adds a 2× reading lens while you hold **Shift** over the game. You can choose a 3× lens or Night audio instead. Native pixels and automatic save backups are independent options.

**Library** lets you verify installed files, back up saves, restore a snapshot or set up again. See [presets and saves](docs/launcher.md) and the [launcher manifest](launcher/setup.json) for command-line use.

## How to play

Sign in, then choose a building on the city map or select an activity from the menu. Use **Save Mission** before quitting. To continue, sign in under the same name and choose **Restore Mission**.

Try **Creature Creator** first. Pick one feature from each row, click the creature in the tube, then click an empty square. Count the arrows between neighbors to find how many features must change. When the grid is full, use the lower-right button to submit your solution.

| Maze Craze · Shadow lift | Positron Splash · Original |
| --- | --- |
| ![Five sums in the range of 12 to 18 with all five green lights on](docs/maze-craze.png) | ![Finding a missing addend in Positron Splash](docs/positron-splash.png) |

## How it works

PCRecomp translates the Windows 3.1 program and eleven companion modules locally. The resulting 64-bit player runs on x64 Windows. Use a session with an active audio output.

The Windows checks enter Number Hunt, Positron Splash, Maze Craze and Creature Creator, then save a mission and restore it in a new process. Separate play checks completed a Creature Creator puzzle and a Maze Craze round. A full mission remains unverified.

The [engineering notes](docs/engineering.md) describe the tested routes and compatibility limits. [Tracker metadata](.recomp.json) identifies the whole disc.

For independent native practice, open `play\game\E2CD.BAP` in OpenAtlasEngine.
Keep the RES and `MBDATA.E2D` beside it. Opening the original ISO there
also allows switching between Ages 9–12 and Secret of the Lost City.

## Build from source

These steps are for developers. The downloadable launcher already includes its build tools. After a developer build, run `play\LostCity.exe` and keep the full `play` folder together.

Use Windows x64, PowerShell 7, Git, Python 3.12+ (tested on 3.13) and
LLVM with Clang, llvm-rc and lld-link (tested on 20.1.8). Install the
Visual Studio C++ libraries and Windows SDK for x64. Use a short local
path and a new output directory outside all Git checkouts. Allow at
least 512 MiB for the build and extra space for the temporary test.

```powershell
$disc = 'C:\Discs\MB9_12CD.iso'
$tools = Join-Path $env:LOCALAPPDATA 'CityTools'
$kit = Join-Path $tools 'pcrecomp'
git clone https://github.com/sp00nznet/pcrecomp.git $kit
git -C $kit checkout --detach a21419f672449b719a658c2edcc6c2bac198eaab
py -3.13 -m venv "$tools\venv"
$python = "$tools\venv\Scripts\python.exe"
& $python -m pip install -r requirements.txt
& $python -B -m unittest discover -s tests -v
$run = Join-Path $env:LOCALAPPDATA 'LostCity-1.3c'
.\build-city.ps1 -Image $disc -PCRecomp $kit -OutputRoot $run -Python $python -Clang 'C:\Program Files\LLVM\bin\clang.exe' -SmokeTest
```

Reuse an existing toolkit checkout if it contains the pinned commit.
The builder exports its files to disposable storage. It makes no changes
to your toolkit or disc and refuses to overwrite an existing output path.
See [edition.json](edition.json) for the 18 input files. The supported ISO
is 644,298,752 bytes. Its SHA-256 is
`34ae7f36a687d1c682c8b239961a39d9d1987068fdb0b7ea17509dade0acbbe6`.
[Tracker metadata](.recomp.json) uses the whole ISO.

The Windows display scale applies by default. For 1:1 pixels set
`E2_NATIVE_PIXELS=1`. For silent play set `PCRECOMP_MUTE=1`. The
smoke test uses a private desktop and disposable files. It checks
PCM output at zero volume, so an audio output device is useful.
[Build notes](docs/engineering.md) explain coverage, limits and the
upstream fixes.

Keep generated executables, game data, saves and generated code private.
The repository includes screenshots for documentation. The PCRecomp license is in
[patches/LICENSE.pcrecomp](patches/LICENSE.pcrecomp).
