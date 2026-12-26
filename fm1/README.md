# Alpha DCO for M-VAVE FM-1

Experimental device firmware. The host simulator runs the same app and DSP as the device. Hardware audio deadlines, panel calibration, MIDI ports, flash persistence and update/recovery still need a physical FM-1 test. Back up the instrument before attempting an update. No installer or release has been published.

## Build

Use a dedicated [fm1-base checkout](https://github.com/charlesvestal/fm1-base/tree/6701f09b64f5ae2ec0f1a79f69b8b72af5f19bd5). The script stages sources and generated data in its `alpha-dco/` subdirectory. You'll need Git, uv, Node, C++17 and the SDK prerequisites including Docker on macOS. Run from the Alpha DCO repository root.

```sh
export FM1_BASE="$PWD/build-fm1/sdk"
git clone https://github.com/charlesvestal/fm1-base.git "$FM1_BASE"
(
  cd "$FM1_BASE"
  git checkout 6701f09b64f5ae2ec0f1a79f69b8b72af5f19bd5
  git submodule update --init --recursive
  tools/setup_toolchain.sh --only python,jieli,ac79-sdk
)
fm1/build.sh --host
"$FM1_BASE/alpha-dco/build/host/alpha-dco_host" fm1/demo.txt build-fm1
fm1/build.sh
```

The host test writes screenshots and a note recording to `build-fm1/`. The demo records a Soft Focus macro sweep to `soft-focus.wav`. The device build checks static stack bounds and memory layout, then copies `alpha-dco.fwsc` to the same directory. It never flashes the instrument. See the [platform licensing notes](https://github.com/charlesvestal/fm1-base/blob/6701f09b64f5ae2ec0f1a79f69b8b72af5f19bd5/LICENSING.md) before redistributing a package.

## Play

MASTER sets output level. PRESETS cycles A01–B08 and U01–U16. Changing presets discards unsaved edits. SAVE writes the corresponding user slot, including the macro, chord and sequence. **Saving A01 overwrites U01**, for example. Hold SAVE to choose a different destination with K1, then press SAVE to replace it or HOME to cancel. The last saved slot loads at startup.

Turn ALGORITHM to sweep cutoff. Hold SEL and turn a page knob to add its parameter to the macro. Hold SEL and turn ALGORITHM to open the editor, then use the same gesture to select one of four rows. Release SEL and turn K1–K4 to set the target, start, end and curve. Start above end for reverse motion. Select Off before the first target to clear a route. A full macro replaces the selected row on assignment. Double-tap HOME to return the macro to its saved position.

| Button | Tap or repeat | Hold |
| --- | --- | --- |
| HOME | Play and four Tone Modify controls | Cycle envelope, spectrum and scope |
| EDIT | Oscillator, mixer, pitch | Temporary page |
| SEL | Filter, modulation | Filter or assignment modifier |
| ENV | T1 through L2, then T3 through Key Follow | Temporary page |
| FX | Chorus, amplifier | Temporary page |
| LFO | LFO, PWM | Temporary page |
| GLO | Voice, MIDI, system | Temporary page |
| OCT− / OCT+ | Octave | Turn ALGORITHM for semitones |
| ARP | Toggle arpeggiator | Tempo, direction, octaves and gate |
| SEQ | Step editor | Step editor |
| PLAY | Start or stop sequence | Panic |
| REC | Toggle step recording | Capture held chord on release, or clear with no notes |

SELECT scrolls pages. Hold SEL and press black keys from left to right for oscillator, mix, filter, amp, envelope, chorus, pitch, voice, mono, poly and macro. Hold gestures take 450 ms. Channel 0 receives all MIDI channels. Recording enters up to 16 successive local key presses. Sequence note 0 is a rest. Speed 0–3 selects 1, 2, 4 or 8 steps per beat. Tempo is 40–127 BPM. Chord memory uses the lowest held key and works in poly mode with ARP off.

## Implementation limits

The single-precision C engine has six voices at 44.1 kHz. It imports the 16 factory programs, parameter limits and calibration tables from the desktop and iOS sources at build time. Oscillator edges, linear envelope segments, filter tracking, glide, chorus and control-rate modulation differ from the C++ engine. The filter curve is illustrative, with a live 256-point FFT behind it. The display reads from a monitor buffer. No FFT or drawing runs in the render interrupt.

USB and TRS MIDI input support notes, pressure, pitch bend, modulation and panic. No Bluetooth, external clock sync, SysEx librarian or MIDI output in this build. The app stores its own versioned bank on the FM-1. It leaves the shared preset serialization and iPhone targets unchanged.
