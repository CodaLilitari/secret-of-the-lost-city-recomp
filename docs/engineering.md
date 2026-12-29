# Lost City 1.3c build notes

## Translation

The build exports [PCRecomp a21419f](https://github.com/sp00nznet/pcrecomp/tree/a21419f672449b719a658c2edcc6c2bac198eaab)
and translates twelve Windows 3.1 NE modules. The module order in
`tools/build.py` determines the selectors in the test. The executable
uses the Atlas 4 runtime name `ATLAS4R`. The game also needs `E2CD.DLL`,
the city and activity modules, the menu, record keeper and Atlas support
libraries. The ISO contains the complete set required for the tested routes.

- The native code walker uses 46 reviewed entries from
  [seeds.json](../config/seeds.json). The record keeper's first segment
  has a valid entry at 89A2 inside a conflicting decode. The builder
  checks its neighbors before changing the map. It also checks the far
  startup return shape and verifies all 140 numeric operation targets
  across ten modules.
- The segmented memory image uses 71 selectors. The build produced
  38,505 dispatch entries across 33 code segments, with 34,697 distinct
  internal call targets and no unresolved internal stubs. The dispatch
  table uses a binary search over validated, ordered selector-offset keys.
  Entry counts include internal branch targets.
- Of 259 system imports across ten modules, 208 have hand-written
  implementations and 51 use fallbacks. [Ordinal names](../config/ordinals.json)
  and [Pascal stack sizes](../config/purge.json) are edition-specific.
  Reference material includes the [Wine 10 Win16 exports](https://github.com/wine-mirror/wine/tree/wine-10.0/dlls)
  and [version API declarations](https://github.com/wine-mirror/wine/blob/wine-10.0/dlls/ver.dll16/ver.dll16.spec).
  The proprietary allocator's interface was checked against the disc.
  No Wine installation or external disassembler database is required.

## Compatibility

| Area | Source or upstream change |
| --- | --- |
| Selector comparisons | [#428](https://github.com/sp00nznet/pcrecomp/pull/428) handles NE immediates. |
| Heap growth | [#429](https://github.com/sp00nznet/pcrecomp/pull/429) keeps a single-selector handle stable even when a freed tiled range could fit the new block. |
| File lookup and startup | [#430](https://github.com/sp00nznet/pcrecomp/pull/430) and [#431](https://github.com/sp00nznet/pcrecomp/pull/431) preserve file handles and the startup data area. |
| Named DLL calls | [#433](https://github.com/sp00nznet/pcrecomp/pull/433) resolves cross-module names before assigning calls. |
| Near return width | [#434](https://github.com/sp00nznet/pcrecomp/pull/434) balances USE32 near calls and returns. |
| Huge pointer arithmetic | [#435](https://github.com/sp00nznet/pcrecomp/pull/435) honors chained KERNEL constants in arithmetic. |
| Quitting | [#436](https://github.com/sp00nznet/pcrecomp/pull/436) copies WM_QUIT into the guest buffer even when GetMessage returns zero. |
| Score calculation | [#441](https://github.com/sp00nznet/pcrecomp/pull/441) recognizes bounded near calls to routines that share part of their code. |

The ninth patch and the local `src/win16` files handle this game's
startup, dialogs, keyboard, menu messages, DIBs, heap, RIFF reads and
waveOut callbacks. `C:\E2` is a virtual path. The writable data is in
`play\game`. The host does not require a real C:\E2 directory.

## Verify a build

```powershell
& $python -B .\tools\smoke.py $run --clang 'C:\Program Files\LLVM\bin\clang.exe'
```

Pass the directory containing `build.json`. The temporary copy contains
only verified edition files, the player, memory image and fresh settings.
The test writes logs and `result.json` outside the source tree. It reads
an indexed guest canvas directly and checks for calls into all four
activities. No screen capture is needed. The optional
`--allow-no-audio-device` relaxes only the requirement that a PCM device
opened. A broken queue still fails.

The reference run entered Number Hunt (AMAZE), Positron Splash (SHOOT),
Maze Craze (MAZE), Creature Creator (CREATURE) and the city (E2MAINCD).
Changing to subtraction at level 3 changed the status bar. The game saved
a 215-byte test profile. A second process began on addition at level 1,
restored the mission and reproduced the saved status hash `3A426A6D`.
Both exit routes reached INT 21h/4Ch with code zero.

The two runs submitted and retired every PCM buffer, including four
returned on reset per run. The test detected non-silent
sample data before muting. It did not assess audible fidelity. No fallback
hits or dispatch misses appeared in those runs. Untested screens can
still use unsupported calls. Joystick support, printing, help and complete
mission playthroughs have not been verified.

## End-of-round checks

An earlier player awarded points but logged a missing near call to
`MENU.DLL` at selector 16, offset `1DB6`. The code at `1DB4` swaps its
operands and falls through to `1DB6`. The program's table can call either
entry directly. The corrected walker promotes already decoded instruction
heads without changing the code ranges. Across the twelve modules it added
30 dispatch entries and let us remove two manual seeds.

A separate interactive test used the new player on a private desktop,
with a fresh profile, strict dispatch and muted output. The game generated
different boards on successive runs. Use these as checks of the rules
when playing, since the exact solutions will vary.

- **Creature Creator.** On level 1, the arrows required two, two, one
  and one feature changes. Filling four empty squares and pressing
  **Done** gave 600 points, including a bonus of 200.
- **Maze Craze.** With a target of 13 to 19, the five submitted sums
  were 18, 18, 13, 13 and 18. The city showed 700 points including
  a bonus of 200.

Each successful round called `MENU 16:1DB6` and returned to the city.
The same process entered Positron Splash and Number Hunt and exited
through the menu. All 192 submitted PCM buffers returned. There were
zero dispatch misses or unimplemented API hits. The automated test
covers activity entry and save/restore separately from these play checks.

## Disc Edition v0.1.1

The reading lens passes a packed `DWM_THUMBNAIL_PROPERTIES` structure to
Windows. The SDK puts the one-byte opacity at offset 36, followed by two
four-byte flags at 37 and 41. The first release aligned the flags at 40
and 44. The launcher now uses the SDK's 45-byte layout. The launcher test
checks these offsets as well as the crop and placement calculations.

A native SDK probe and the packaged .NET launcher agreed on the layout.
Windows accepted registration, 2× and 3× updates and removal using two
hidden test windows. This checks the calls without a visual assessment
of the overlay during play. The previous library passed verification.
Only the version field changed inside the embedded setup archive.

## Disc Edition v0.1.0

The [offline launcher](launcher.md) verifies the whole ISO, stages the
pinned compiler and translated runtime in the library and builds in a
fresh directory. It records SHA-256 for every immutable player file.
The expected file list lives in [the launcher edition](../launcher/edition.json).
Verification rejects a missing record as well as a changed file. A new
installation becomes active only after checking the player and copying
recognized save files. The prior version stays available in the library.

The packaged compiler is LLVM-MinGW. The offline translator uses the
pinned Capstone 5.0.9 wheel. The standalone developer build still uses
the versions in [requirements.txt](../requirements.txt). The Windows
checks run against the player produced by each path.

### Display and audio

Lost City draws a 640 × 480 indexed picture. The [color
filter](../src/win16/school_picture.h) transforms a temporary copy of
the visible palette. The original color table and index values remain
available to the game. The release test observed a 256-entry palette.

The [wave output adapter](../src/win16/wave.c) keeps PCM data in a private
buffer until Windows returns it. Clear speech and Night operate on that
copy before volume scaling. The release test observed sample changes
at 11,025 Hz, unsigned 8-bit mono. It also checked buffer returns and
the restored mission status in a fresh process.

Clear speech applies a mild presence boost with a soft limit. Night
reduces loud peaks more than quiet passages. Both preserve frame count,
channel count and sample rate. The filters apply to the combined game
mix. They do not isolate dialogue. Tests run with playback muted.

See [repeating the release checks](launcher.md#repeating-the-release-checks)
for the optional preset checks and game-owned bitmap export. The gameplay
screenshots in the README preserve the game's original pixel indices.
The map and Positron Splash use the original palette. Creature Creator
and Maze Craze show shadow lift. The launcher examples are offscreen renders from the packaged WPF application.

### Release player check

The offline ZIP built the 38,505-entry player. Changing the operator
and difficulty, saving and then starting a new process produced matching
restored status hashes (`3A426A6D`). In the preset check, all 39 buffers
in the first run and all 16 in the second returned.

A separate session on this build scored 600 in Creature Creator with
one, two, one and one feature changes. In Maze Craze, the target range
was 12 through 18 and the five accepted sums were 12, 14, 13, 13 and 18.
Both rounds reached the city callback after scoring. The session returned
all 152 audio buffers, reported zero unimplemented API calls and exited
with code zero.

![Number Hunt room with platforms and ladders](number-hunt.png)
