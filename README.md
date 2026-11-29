# Contenu MS-50

An instrument by Contenu, modelled on the Korg MS-50 of 1978: seventeen modules and no internal wiring. Everything is patched with cables, as on the unit. Built from the service schematics in `sources/` and the 1978 owner's manual; the instrument's own manual is `docs/MS-50-Manual.pdf`, built into the plugin and opened from its menu. See `docs/SOURCES.md` and `docs/QUALITY.md`.

VST3 and standalone on Windows; VST3, AU and standalone on macOS. Monophonic.

## Using it

- Drag from one jack to another to make a cable. Drag a plug away to move it; drop it on empty panel, or right-click it, to remove it. One plug per jack; the junctions join several.
- The keyboard interface under the panel stands in for the keyboard of the manual's setting charts: KBD CV, KBD TRIG, MOD WHEEL, EXT IN, EXT TRIG and AMP (what the host hears).
- Two side-chain inputs, each a two-wire cable at 0.25 full scale per volt. Side-chain 1: left to EXT IN (a pitch voltage or audio), right to EXT TRIG (rests high without a signal). Side-chain 2: left to EXT B, right to EXT C. A mono side-chain feeds EXT IN only. To play it from an SQ-10 on another track, send the SQ-10's "A + Trig" to side-chain 1 and "B + C" to side-chain 2, then choose Menu > "Patch for SQ-10": pitch to the VCO, trigger to EG-1, B to the filter, C to the amplifier. The programs under "With the SQ-10" are complete voices. Mod Wheel and Pitch Bend are also host parameters (0.3.1), added to what MIDI sends, so automation and Cubase modulators reach them.
- Knobs: drag, Shift for fine, double-click to reset, right-click to type a value.
- The programs are the manual's setting charts, after a few starting points.

## Download

Ready-made builds for Windows and macOS are on the [releases page](https://github.com/rvanraamsdonk/vst3-contenu-ms50/releases/latest).
The website is at https://rvanraamsdonk.github.io/vst3-contenu-ms50/.

## Build

Windows: `build.cmd` (once: `build.cmd -Setup`; automatic builds: `build.cmd -Auto`). macOS: `./build.sh`.

Core only, in seconds: `cmake -B build-dev -DMS50_BUILD_PLUGIN=OFF`, then `ctest`.

| Folder | What |
|---|---|
| `core/` | The engine, no framework: `Ms50Engine.h` (modules, cables as resistor nets), `Presets.cpp` (the charts) |
| `plugin/` | JUCE shell: processor, editor, `Layout.h` (positions measured in the front photo) |
| `contenu/` | The shared Contenu kit |
| `tests/`, `tools/` | Engine tests; `render`, `qa`, `ui_snapshot`, `plugin_tests` |
| `sources/` | Schematics as received |

## Licence

GNU Affero General Public License v3 (`LICENSE`). JUCE is used under the same licence; the fonts are under the SIL Open Font License (`third_party/`). The schematics in `sources/` are included for reference only and remain the property of their publisher.

Contenu MS-50 is an independent instrument. Korg and MS-50 are trademarks of their owner; this project is not affiliated with or endorsed by Korg.
