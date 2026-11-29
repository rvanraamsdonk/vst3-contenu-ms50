# Sources

What the instrument was built from, as received on 2026-11-24. The schematics are in `sources/` for reference; they remain the property of their publisher. The 1978 owner's manual and the photos are not in the repository. No firmware exists: the MS-50 has no processor. No recordings were supplied, and no unit was available.

| File in `sources/` | SHA-1 (12) | Used for |
|---|---|---|
| `korgms-50schematics_jp2/.../korgms-50schematics_0000.jp2` | 0e377d600614 | KOD-A40042, KLM-164B: audio amplifier and noise generator: pink network, envelope follower, trigger |
| `..._0001.jp2` | 6f6fff4c9d14 | KOD-A40041, KLM-164B: divider and trigger switch: threshold, 4013 flip-flops |
| `..._0002.jp2` | b8b33ad0835a | KOD-A40046, KLM-165B: EG-1 (ADSR): timing capacitor, pots, output levels |
| `..._0003.jp2` | 31304abdb5cc | KOD-A40047, KLM-165B: EG-2 (HDAR): one-shots, attack and release |
| `..._0004.jp2` | 45fed48d04b0 | KOD-A40039, KLM-164B: voltmeter, integrator, voltage supply |
| `..._0005.jp2` | 92145d4aa4ea | KOD-A40043, KLM-164B: modulation VCA (lamp and photocell) and inverter |
| `..._0006.jp2` | e569b4322fdd | KOD-A40048, KLM-165B: MG: FREQ pot (linear, into the exponential converter), printed ranges 0.1 to 25 Hz and 0.01 to 200 Hz, outputs +/-2.5 V and 0 / +5 V, PW/PWM |
| `..._0007.jp2` | f3133116ddca | KOD-A40049, KLM-165B: adding amplifier: mixer gains |
| `..._0008.jp2` | a5ec31c59a3a | KOD-A40038, KLM-164B: headphone amplifier and power supply |
| `..._0009.jp2` | f5d6059989c2 | KOD-A40040, KLM-164B: ring modulator (RC4200), sample and hold (555 clock, switch, hold capacitor) |
| `..._0010.jp2` | 290e436642fb | KOD-A40045, KLM-165B: VCF and VCA: CA3019 bridges, feedback amplifier with diode limiter, cutoff summer (R57 1M, R62 180k, R64 13k), low-cut filter |
| `..._0011.jp2` | 3e33316edaf0 | KOD-A40044, KLM-165B: VCO: Hz/V and OCT/V inputs, scale resistors, sawtooth core, triangle and pulse shapers, PW/PWM |
| Owner's manual of 1978 (not in the repository) | a65e46766c4f | Owner's manual, 92 pages (EN/DE/FR): every control and jack, voltage ranges, trigger polarity, specifications (p. 46), 34 setting charts (p. 53 to 86) |
| Front photo, 1800 x 1304 (not in the repository) | ecce55ebd8e5 | Front photo, straight on: every position on the panel was measured in it (`plugin/Layout.h`), colours sampled from it |
| Three photos with cables (not in the repository) | 730e0b129b70, 1237139c8dc0, 39ae8d14ae9b | Photos with cables: knob shape, plugs, cable colours, legends at close range |
| Side view photo (not in the repository) | baca9bb33f86 | Side view: the sloping case (junction strip is a separate face) |
| Four close-up photos (not in the repository) | b26663cf55e3, 43bc2f5d088e, de4779cdc092, b90dafad36e0 | Right half at close range: meter face, trigger button, lamp positions |

The schematic scans are 1600 pixels wide. Part values were read at up to 5x enlargement; where a value could not be read with certainty the module is marked in `QUALITY.md`.

Tools used on the sources (not in the repository): KiCad's Python with Pillow (JPEG 2000 to PNG, crops, colour sampling) and PyMuPDF (manual pages to PNG).

The sheet titles above were re-read from each drawing's title block on 2026-11-25 (version 0.1.1); the earlier table had them against the wrong files. There is no board layout sheet in the set.

## Looked for, not found (2026-11-25)

| What | Result |
|---|---|
| Service manual with adjustment procedure | None is in circulation. Owners and a repairer (Muff Wiggler thread "Korg Ms 50 calibration", read in the Wayback Machine copy of 2019) work from these same schematics. Their notes: VCO trimmers are scale, pulse width (a square at the knob's 0) and pitch; the PW knob has no limit trimmer. No figure for the VCF cutoff trimmer |
| Published measurements of a unit (cutoff range, envelope times) | None found. The specification page (manual p. 46) gives ranges of the jacks only; its "FcM 20 OCT/V" is a misprint of the 2 octaves per volt of p. 19, which the parts confirm |

