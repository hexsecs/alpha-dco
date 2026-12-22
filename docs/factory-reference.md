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

Each run produces a shared MIDI file, stereo WAV pairs, and a CSV. The nine-second phrase plays three notes at different pitches and velocities, then a four-note chord. The CSV uses the middle note to measure held level, spectral centroid, release energy relative to the held note, and stereo side relative to mid. It also reports peak amplitude over the whole phrase. The WAVs retain their output levels for gain checks. Use level-matched playback when comparing timbre.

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

The large negative release values show differences in the measured window. They may include effect tails and the noise floor. For those tones, compare the early release and late tail separately before tuning any envelope parameter.

## Standalone Audio Unit verification

The standalone iPhone app's actual Audio Unit was tested in iOS Simulator using a temporary AVAudioEngine offline capture. The check loaded the eight Roland tones through the Audio Unit parameter tree, read back all 40 parameter values, scheduled the same MIDI phrase, and recorded the stereo app mixer at 48 kHz. All 32 note and chord windows were audible. The captured PCM16 samples matched the portable renders to within one quantization step, so the held level and release results above also apply to the app under these conditions.

This pass used the Audio Unit's MIDI scheduler and the simulator mixer. Measurements of physical iPhone output, live controller timing, and the Roland hardware remain separate tests.

## Capture the hardware

Load the corresponding Roland tone and send `factory-phrase.mid` from a DAW at 120 BPM. Record the synthesizer's stereo outputs at 48 kHz with fixed input gain and without DAW effects. Record from the phrase start and account for recording latency using the first note at 250 ms. Keep the exact patch, capture gain, hardware model, and take number with each recording. Repeat takes on chorus and noise-heavy tones.

Name the aligned stereo PCM16 captures `NNN-hardware.wav`, matching the slot numbers in the CSV. Repeat the comparison command with `--hardware /path/to/captures` to add the hardware columns. Check clipping and the noise floor before interpreting release and stereo measurements.
