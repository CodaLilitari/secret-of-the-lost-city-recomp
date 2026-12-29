# Lost City 1.3c build notes

## Translation

The build exports [PCRecomp a21419f](https://github.com/sp00nznet/pcrecomp/tree/a21419f672449b719a658c2edcc6c2bac198eaab)
and translates twelve Windows 3.1 NE modules. The module order in
`tools/build.py` determines the selectors in the test. The executable
uses the Atlas 4 runtime name `ATLAS4R`. The game also needs `E2CD.DLL`,
the city and activity modules, the menu, record keeper and Atlas support
libraries. The ISO contains the complete set required for the tested routes.

- The native code walker uses 48 reviewed entries from
  [seeds.json](../config/seeds.json). The record keeper's first segment
  has a valid entry at 89A2 inside a conflicting decode. The builder
  checks its neighbors before changing the map. It also checks 14
  numeric operation targets in selector 52 and the exact far startup
  return shape before adjusting the generated C.
- The segmented memory image uses 71 selectors. The build produced
  38,475 dispatch entries across 33 code segments, with 34,667 distinct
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

The two runs submitted and retired 40 and 15 PCM buffers respectively,
including four returned on reset per run. The test detected non-silent
sample data before muting. It did not assess audible fidelity. No fallback
hits or dispatch misses appeared in those runs. Untested screens can
still use unsupported calls. Joystick support, printing, help and complete
mission playthroughs have not been verified.
