# FreeInkUI desktop rendering

[Spike index](README.md) · 24 December 2026 · **No X3 required**

**Passed with one compiler warning workaround.** The stock SDK test script failed under G++ 11.4.
In `components/lists/list.h:863`, a conditional mixes an enum with an integer.
The rerun kept the warning visible and relaxed `-Werror` for the `-Wextra` group.

Run from the pinned SDK root. The second command changes flags in memory only.

```sh
sh libs/ui/FreeInkUI/test/host/run.sh
(cd libs/ui/FreeInkUI/test/host && sed 's/-Werror/-Werror -Wno-error=extra/g' run.sh | sh)
```

| SDK suite | Verification |
|---|---|
| One-bit build | 321,945 checks, zero failures |
| 16-level drawing enabled | 322,469 checks, zero failures |
| GfxRendererTarget text | All checks passed |

## Sample screens

| Swiss sample | Retro sample |
|---|---|
| ![Swiss test render](swiss.png) | ![Retro test render](retro.png) |

These are simplified test screens. The [design mockups](../design.md#switchable-themes) remain the visual reference.

- Generated bitmap fonts from DejaVu Sans Bold and DejaVu Sans Mono Bold at 28, 44 and 112 pixels.
- Drew both layouts into a 792 × 528 one-bit buffer using FreeInkUI's portrait orientation.
- Built once with `g++ -std=c++17` and again with PlatformIO's native platform using `pio run -c desktop.ini -e desktop`.
- Ran both headlessly with `SDL_VIDEODRIVER=dummy`. Compared each pair of BMP files using `cmp`. Both matched byte for byte.
- Exported the PNGs above. ImageMagick's `compare -metric AE` reported zero differing pixels against each original BMP.

## Test environment

- Linux Mint 21.3, G++ 11.4, SDL2 2.0.20, Python 3.11.18 and PlatformIO 6.2.0.
- [FreeInk SDK revision 4aee76c](https://github.com/Free-Ink/freeink-sdk/tree/4aee76c9d865acfadceb27cd3d44c725b46d9f57).
- Temporary test programs outside the repository. The commands in this report describe the checks performed.
- Only the SDK test commands run directly from a clean SDK checkout.
