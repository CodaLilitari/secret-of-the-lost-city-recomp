# Math Blaster Episode 2 · Secret of the Lost City

Build the English **1.3c** Windows 3.1 game from its directory on the
1997 **MB9_12CD** compilation. PCRecomp translates the player and
eleven companion modules locally. Run `play\LostCity.exe` on Windows
x64 after setup. Keep the `game` directory and `mem_image.bin` beside it.
The ISO can stay offline.

Start a player, click a building on the city map or choose an activity
from the menu. Try a different operator and level, use **Save Mission**,
exit and sign in under the same name to **Restore Mission**. Back up
the writable `play\game` directory before replacing an installation.

**Development build.** The Windows test enters Number Hunt, Positron
Splash, Maze Craze and Creature Creator, returns to the city, saves a
mission and restores it in a new process. It also checks File → Exit
and the window close button. A separate test finished a Creature Creator
puzzle and a Maze Craze round. A full mission remains unverified.

Tip for Creature Creator · Pick one feature in each of the four rows,
click the finished creature in the tube, then click an empty square.
Count the arrows between each pair to see how many features must change.
Choose **Done** when the grid is full.

For independent native practice, open `play\game\E2CD.BAP` in OpenAtlasEngine.
Keep the RES and `MBDATA.E2D` beside it. Opening the original ISO there
also allows switching between Ages 9–12 and Secret of the Lost City.

## Build once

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
No game content ships in the source tree. The PCRecomp license is in
[patches/LICENSE.pcrecomp](patches/LICENSE.pcrecomp).
