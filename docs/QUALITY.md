# Quality: what is read, computed, estimated

State of version 0.1.2. Numbers here are the ones the tests check (`tests/core_tests.cpp`, `tools/qa.cpp`, `tools/plugin_tests.cpp`).

## How each module was modelled

| Module | From | Confidence |
|---|---|---|
| VCO | Manual: 8 mV per Hz at 8' (p. 16), scale 32' to 4', PITCH +/-600 cents, FM 1 octave per volt at 10, outputs 3 Vp-p. Schematic: sawtooth core, triangle by rectifying it, pulse by comparator, 15 V / 11 on the empty Hz/V jack | Read. Pulse width range and PWM depth estimated |
| VCF | Schematic: two-pole Sallen-Key low-pass on a CA3019 bridge, C11 C12 C13 0.022 uF, IC4 gain 123 with eight feedback diodes, PEAK network R50 VR10 R48 R46. Manual: sings from PEAK 8, FcM 2 octaves per volt at 10 | Topology read. Cutoff law computed: the control summer gives 13k / 180k = 72 mV per volt at FcM 10 across four bridge diodes in series, which is 2.0 octaves per volt as the manual says, and +/-15 V through R57 1M gives the knob 10.8 octaves. **Estimated:** cutoff at knob 5 (1.7 kHz: it is set by a trimmer, and no adjustment figure exists); feedback scaled by 1.375 so that it sings from 8; pass-band gain set to 1 |
| VCA | Schematic: low-cut C23 0.0068 uF into 4.7k + 1M, CA3019, control clamped at 0 V. Manual: 0 to +5 V | Read. The bridge's curve is a soft clip at 4 V (estimated) |
| EG-1 | Schematic: C26 6.8 uF, attack 2M A, decay and release 1M A, attack towards 8.87 V ending at 4.96 V. Manual: three outputs | Times computed from the parts |
| EG-2 | Schematic: one-shots on 10 uF through 2M A, attack and release 2M A into 3.3 uF, 5 V. Manual p. 25, fig. 12 | Computed. One-shot period taken as 0.693 RC (estimated) |
| MG | Manual: 0.1 to 25 Hz, 0.01 to 200 Hz with FM, 5 Vp-p, rectangle 0 / +5 V | Read. Knob law is exponential: VR24 is linear and feeds the exponential converter (schematic); the schematic prints the same 0.1 to 25 Hz and 0.01 to 200 Hz |
| Adding amp, inverter, integrator, voltage supply | Schematic values | Computed |
| Modulation VCA | Schematic: lamp and photocell | **Estimated:** 4 ms up, 60 ms down, x^1.5 curve, unity at +5 V |
| Ring modulator | Manual: A x B / 3 | Read |
| Sample and hold | Schematic: 555 with 4.7k, 2.2k + 1M, 4.7 uF: 0.15 to 33.7 Hz | Computed |
| Noise | Schematic: transistor noise, "pink" is white through 33 Hz | Levels estimated (0.5 V rms white) |
| Divider | Manual: threshold about 1 V | Read |
| Audio amplifier | Schematic gains; follower 22 ms and 10 ms | Trigger threshold estimated (1 V on, 0.7 V off) |
| Trigger inputs (EG-1, EG-2) | Schematic: R99 220k, D15, D14, R98 100k / R94 33k into Tr5 | Computed: on below 2.2 V |
| Voltmeter | Manual | DC plus peak-to-peak of the AC input |

What would settle the estimates: a recording of a real unit with the panel settings noted (VCO sawtooth direct; VCF with PEAK at 9 at cutoff 3, 5 and 7; a slow MG through the modulation VCA).

## Not on the instrument

The keyboard interface under the panel (KBD CV Hz/V and OCT/V, KBD TRIG, MOD WHEEL, EXT IN and EXT TRIG on the side-chain's left and right, EXT B and EXT C on a second side-chain (whether Cubase routes a second side-chain is to be confirmed), AMP), the settings sheet (volume, bend range, tuning, drift, note priority, retrigger, "keys press trig switch"), programs. The power switch and the second headphone channel are left out.

## Setting charts

34 charts are entered from their numbers and block diagrams. Where a knob is drawn as a pointer without a number, it was read from the angle. All 34 were checked again against the print in version 0.1.1, knob by knob, and the cables where the drawing can be followed; corrected then: Oboe (EG-2 attack 2 was missing), Violin 2 (FM B 1, decay 2, the MG vibrato through the modulation VCA, EG-1 OUT 2 to the pitch and OUT 1 to the filter), Tympani (white noise through a junction to CH-2 and FREQ A, pink to CH-3), Cow Bell (the filter's tone, not the triangle, beside the ring modulator), Chimes, Cat, Chirping Bird and Police Car Siren (the voltage supply goes to OCT/V, not Hz/V), Breaking Waves (MG pulse width 5). Deviations from the print:

| Program | Deviation | Why |
|---|---|---|
| Xylophone | KBD TRIG and the MG rectangle are mixed in the adding amplifier at 8 and 8 | As printed (levels 4, 8, 5 and the trigger routing) the sum does not cross the trigger threshold in this model |
| Guitar Picking Wow | VCA controlled by ENV OUT | The chart's control cable could not be traced with certainty |
| Programs played from the TRIG SWITCH | "Keys press trig switch" is on | So a note from the host plays them |
| Synthesizer Stereo Ping Pong (p. 87) | Not entered | Needs two outputs |
| Voice from Outer Space | Voltage supply +3 V (chart +2 V), A-AMP level 8 (chart leaves it blank); cables as drawn (A-AMP OUT to both RM inputs and the S/H clock, ADD OUT to EG-1) | With +2 V the adding amplifier rests at 1.5 V, under the 2.2 V trigger threshold, and the inverted ring-modulator signal only pulls it lower: EG-1 is triggered once and held, silent. The ring modulator's sign could not be read from the schematic; Drum Synthesizer 2 needs the sign as modelled |
| Machine Gun | VCA intensity 10 (chart 5) | At 5 the audio-taper pot passes 10%: peak -28 dBFS, the bursts ring at 40 to 180 Hz |
| Tympani | Follows the cable drawing | The block diagram splits the pink noise, the cable drawing the white |
| Chirping Bird | Quiet (peak -31 dB) | As printed: a 2.7 kHz triangle through a filter that opens to about 1.2 kHz |
| Trumpet, Violin, Human Voice | Sound thin or quiet | The charts are for a real unit; filter range is the main estimate |

## Measured

| Check | Result |
|---|---|
| Engine tests | 252 checks pass (pitch within 1 cent at 44.1, 48, 96, 192 kHz) |
| Plugin tests | 195 checks pass |
| Aliasing, sawtooth at C6 to C8, 48 kHz | Strongest inharmonic -75 dB |
| CPU, one core, MSVC Release | 3.9% at 48 kHz, 4.3% at 96 kHz (basic patch); worst program 5.7% |
| Factory programs | 41, none silent, none over full scale; median level -26.8 dB rms on the QA phrase |

## Open

| # | Finding | State |
|---|---|---|
| R1 | Cable handling with the mouse is tested only by rendering; needs hands in Cubase | open |
| R2 | Owner's manual: `docs/MS-50-Manual.pdf`, built into the plugin (0.3.5) | done |
| R3 | Output level against the sibling plugins not compared | open |
| R4 | Median program level is low (-27 dB): several charts are quiet effects | open |
