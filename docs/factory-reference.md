# Factory preset comparison

Use the Roland factory SysEx archive and TAL-Pha's installed Factory Banks A and B. The runner pairs presets by zero-based slot and tone name, then checks the loaded TAL-Pha cutoff against the decoded Roland value. This catches wrong banks and common preset-load errors. The cutoff check covers one parameter. Review the full preset or import the same APR tone if a comparison looks inconsistent. [TAL-Pha manual](https://tal-software.com/downloads/docs/TAL-Pha-UserManual.pdf#page=10)

## Run the comparison

Build the portable renderer and the optional macOS TAL-Pha CLAP host. The latter needs local CLAP SDK headers. The Python runner requires NumPy.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target juno_render
clang++ -std=c++17 -framework AppKit -I/path/to/clap/include \
  tools/tal_factory_render.mm -o build/tal_factory_render

python3 tools/compare_factory.py \
  --roland-bank /path/to/FACTORYA.SYX \
  --tal-bank "$HOME/Library/Application Support/ToguAudioLine/TAL-Pha/presets/Factory Bank A" \
  --output build/factory-reference/A --slot 0 --slot 1 --slot 3 --slot 6
```

Use `FACTORYB.SYX` and `Factory Bank B` for bank B. Repeat `--slot` for each desired tone. Omitting it checks every numbered entry and stops at the first unresolved match. Keep the archive, TAL presets, and generated recordings local.

Each run produces a shared MIDI file, stereo WAV pairs, and a CSV. The nine-second phrase plays three notes at different pitches and velocities, then a four-note chord. The CSV uses the middle note to measure held level, spectral centroid, release energy relative to the held note (both above 20 Hz), and stereo side relative to mid. It also reports peak amplitude over the whole phrase. The WAVs retain their output levels for gain checks. Use level-matched playback when comparing timbre.

## First pass

Eight factory tones were compared with TAL-Pha 1.4.3 at 48 kHz. These are measurements from one render per preset. Phase, modulation, and noise can vary across takes.

| Bank / slot | Tone | Alpha DCO minus TAL-Pha held level | Alpha DCO minus TAL-Pha release energy relative to held |
| --- | --- | ---: | ---: |
| A / 000 | PolySynth1 | −10.0 dB | +2.3 dB |
| A / 001 | JazzGuitar | −10.4 dB | +1.7 dB |
| A / 003 | Low String | −12.3 dB | +1.9 dB |
| A / 006 | SynthBass1 | −12.5 dB | −42.9 dB |
| B / 000 | Brass 2 | −9.2 dB | −41.7 dB |
| B / 001 | Brass 3 | −10.2 dB | +1.5 dB |
| B / 003 | FatBrass 1 | −7.9 dB | −38.9 dB |
| B / 006 | PolySynth2 | −5.7 dB | −42.0 dB |

The large negative release values came from the measurement. See the calibration below.

## Output level calibration

The first pass recordings and the isolated TAL-Pha renders were measured again at 48 kHz. Both sets stay outside the repository.

**Level.** With VCA level 127 and full envelope levels, Alpha DCO was 12.2 to 13.1 dB quieter than TAL-Pha for the matched saw, pulse, sub and noise renders, and for the plain saw across all four HPF settings and cutoffs from 32 to 127. A dry C4 saw measured −35.6 dBFS against −22.9 dBFS. The offset is a fixed gain. The engine's `mixGain` was 0.35 / 6, which kept six plain saws under 0.35 of full scale.

The factory tones differ by less because their VCA levels and velocity settings vary. Those curves were then measured with TAL-Pha 1.4.3 over CLAP, using the dry C4 saw and changing one control at a time.

| Control | TAL-Pha amplitude, x = value / 127 | Largest fit error | Alpha DCO before |
| --- | --- | ---: | --- |
| VCA level | 0.05 + 0.95 x² | 0.001 dB | x, up to 7 dB too loud at 32 |
| Velocity in dynamics modes | 0.1 + 0.9 x | 0.001 dB | x, 0.8 dB too quiet at 64 |
| Envelope level (L3) | x | 0.001 dB | x, unchanged |

The reductions multiply when controls are combined. At VCA level 0, TAL-Pha still plays 26 dB below full level, and Alpha DCO now does the same. The engine uses these curves and `mixGain` is 0.25, which matches the single source level.

| Bank / slot | Tone | First pass | Gain only (0.18) | With measured curves | Peak | TAL-Pha peak |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| A / 000 | PolySynth1 | −10.0 dB | −0.2 dB | −1.3 dB | 0.42 | 0.46 |
| A / 001 | JazzGuitar | −10.4 dB | −0.6 dB | +1.0 dB | 0.64 | 0.70 |
| A / 003 | Low String | −12.3 dB | −2.5 dB | −2.5 dB | 0.29 | 0.36 |
| A / 006 | SynthBass1 | −12.5 dB | −2.7 dB | −0.3 dB | 0.70 | 0.65 |
| B / 000 | Brass 2 | −9.2 dB | +0.6 dB | +1.1 dB | 0.56 | 0.61 |
| B / 001 | Brass 3 | −10.2 dB | −0.4 dB | −0.9 dB | 0.48 | 0.42 |
| B / 003 | FatBrass 1 | −7.9 dB | +1.9 dB | +0.5 dB | 0.46 | 0.42 |
| B / 006 | PolySynth2 | −5.7 dB | +4.0 dB | +1.5 dB | 0.43 | 0.32 |
| | Mean absolute difference | 9.8 dB | 1.6 dB | 1.1 dB | | |

Levels are Alpha DCO minus TAL-Pha for the held note. Both later columns are new renders of the decoded Roland tones, compared with the first pass TAL-Pha recordings.

**Release.** SynthBass1, Brass 2, FatBrass 1 and PolySynth2 stop within about 25 ms of note-off in both synths. TAL-Pha then leaves a DC offset that drifts at about 2 Hz, near −65 dBFS in the release window. Above 20 Hz its output is at the PCM16 noise floor, −101 dBFS. Alpha DCO is digitally silent there. The envelope is unchanged, and `compare_factory.py` now measures release above 20 Hz. For these four tones, treat any release level near −100 dBFS as silence.

| Tone | Alpha DCO release relative to held, above 20 Hz | TAL-Pha |
| --- | ---: | ---: |
| PolySynth1 | −24.4 dB | −30.9 dB |
| JazzGuitar | −27.8 dB | −31.0 dB |
| Low String | −2.6 dB | −5.4 dB |
| Brass 3 | −14.7 dB | −16.7 dB |

**Remaining differences**

- Low String is 2.5 dB quiet. The other tones are within 1.5 dB on the held note. Other notes in the phrase differ by up to 3.2 dB (Brass 2 at C5).
- The four audible tails above run 2 to 6.5 dB hotter than TAL-Pha relative to the held note. PolySynth1 is the largest.
- Aftertouch to VCA level, and velocity to pitch and filter depth, were not measured and are unchanged.
- Dense patches reach the output limiter sooner. Six notes of a full-level pulse, saw and sub patch with the bass shelf spend 77% of samples above the 0.75 threshold, and one note spends 35%. For six notes of the default patch it is 0.21%.
- No JU-1 hardware recording exists yet. All of these targets are TAL-Pha.

## Standalone Audio Unit verification

The standalone iPhone app's actual Audio Unit was tested in iOS Simulator using a temporary AVAudioEngine offline capture. The check loaded the eight Roland tones through the Audio Unit parameter tree, read back all 40 parameter values, scheduled the same MIDI phrase, and recorded the stereo app mixer at 48 kHz. All 32 note and chord windows were audible. The captured PCM16 samples matched the portable renders to within one quantization step, so the first pass results above also apply to the app under these conditions. This check predates the output level calibration.

This pass used the Audio Unit's MIDI scheduler and the simulator mixer. Measurements of physical iPhone output, live controller timing, and the Roland hardware remain separate tests.

## Capture the hardware

Load the corresponding Roland tone and send `factory-phrase.mid` from a DAW at 120 BPM. Record the synthesizer's stereo outputs at 48 kHz with fixed input gain and without DAW effects. Record from the phrase start and account for recording latency using the first note at 250 ms. Keep the exact patch, capture gain, hardware model, and take number with each recording. Repeat takes on chorus and noise-heavy tones.

Name the aligned stereo PCM16 captures `NNN-hardware.wav`, matching the slot numbers in the CSV. Repeat the comparison command with `--hardware /path/to/captures` to add the hardware columns. Check clipping and the noise floor before interpreting release and stereo measurements.
