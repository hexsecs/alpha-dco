# Alpha DCO for M-VAVE FM-1

New here? The [cheat sheet](https://hexsecs.github.io/alpha-dco/cheat/) has every knob, button and page on one printable sheet.

[Play in your browser](https://hexsecs.github.io/alpha-dco/emu/) or download the [RemoteFM1 beta](https://github.com/hexsecs/alpha-dco/releases/tag/v0.1.7). In RemoteFM1, open the firmware picker, choose **Add firmware**, and select the downloaded `.rfm1`. This runs on the host without flashing a hardware synth.

## Install on an M-VAVE FM-1

**Experimental hardware beta.** The host simulator runs the same app and DSP as the device. Installing, switching away and USB MIDI/audio have been checked on one FM-1 (below). Audio deadlines under load, panel calibration, TRS MIDI, flash persistence and recovery from an interrupted update still need a physical FM-1 test. Back up the instrument before attempting an update. An interrupted or unsuccessful update can leave the FM-1 unable to start.

1. Back up your current settings and sounds using your existing firmware's tools. Close MIDI apps and connect the FM-1 directly to the computer with a USB data cable.
2. Open the [Alpha DCO installer](https://hexsecs.github.io/alpha-dco/install/) in desktop Chrome or Edge. Check the displayed version and choose **Install**. Allow MIDI access and confirm the update for the FM-1.
3. Keep USB connected until the installer finishes and the unit restarts. Start with the volume low and check A01 Soft Focus. Turn MACRO and confirm the enlarged value appears above the live envelope.

The installer loads the hardware `.fwsc` automatically. The `.rfm1` file is for RemoteFM1 only. To restore the official firmware, follow **Back to the stock firmware** on the installer page. If the unit will not start, see the [Felucca recovery tools](https://github.com/hugelton/felucca-bsp/tree/main/tools).

### Hardware install checks

Checked on 2026-12-27 on one FM-1 over USB from macOS, using the release 0.1.6 `.fwsc` and `tools/fm1_install.py` from fm1-base `6701f09`. After each restart the FM-1 reported the expected firmware identity.

| From | To | Result |
| --- | --- | --- |
| RemoteFM1 0.4.1 | Alpha DCO 0.1.6 | Passed |
| Alpha DCO 0.1.6 | M-VAVE stock V15 | Passed |
| M-VAVE stock V15 | Alpha DCO 0.1.6 | Passed |
| Alpha DCO 0.1.6 | RemoteFM1 0.4.1 | Passed |

After the V15 to Alpha DCO install, a note and a chord sent over USB MIDI sounded and released in a 44.1 kHz recording of the FM-1's USB audio output. The screen, knobs, keys and browser installer were not part of this check. Release 0.1.5 passed the same four installs. It has the same synth code under a longer firmware identity.

Release 0.1.7 has not been installed on a physical FM-1 yet. Its device build passed the simulator, stack and memory checks, and a pre-release build of the same synth was played in RemoteFM1.

## Build

Use a dedicated [fm1-base checkout](https://github.com/charlesvestal/fm1-base/tree/6701f09b64f5ae2ec0f1a79f69b8b72af5f19bd5). The script stages sources and generated data in its `alpha-dco/` subdirectory. You'll need Git, uv, Node, C++17 and the SDK prerequisites including Docker on macOS. Run from the Alpha DCO repository root.

```sh
export FM1_BASE="$PWD/build-fm1/sdk"
git clone https://github.com/charlesvestal/fm1-base.git "$FM1_BASE"
(
  cd "$FM1_BASE"
  git checkout 6701f09b64f5ae2ec0f1a79f69b8b72af5f19bd5
  git submodule update --init --recursive
  tools/setup_toolchain.sh --only python,jieli,ac79-sdk,fm1-reader
)
fm1/build.sh --host
"$FM1_BASE/alpha-dco/build/host/alpha-dco_host" fm1/demo.txt build-fm1
fm1/build.sh
```

The host test writes screenshots and a note recording to `build-fm1/`. The demo records a Soft Focus macro sweep to `soft-focus.wav`. The device build checks static stack bounds and memory layout, then copies `alpha-dco.fwsc` to the same directory. It never flashes the instrument. See the [platform licensing notes](https://github.com/charlesvestal/fm1-base/blob/6701f09b64f5ae2ec0f1a79f69b8b72af5f19bd5/LICENSING.md) before redistributing a package.

## Browser and RemoteFM1 builds

Activate Emscripten (tested with 7.0.5) and run these commands from the checked-out release commit. The RemoteFM1 build stages its sources under `build-fm1/remote` so that the embedded source URL identifies this repository and commit. The web build uses the fm1-base emulator and the colors in `RemoteFM1Metadata.json`.

```sh
fm1/build.sh --rfm1 --release 0.1.7
node "$FM1_BASE/tests/rfm1_test.mjs" build-fm1/alpha-dco-0.1.7.rfm1
fm1/build.sh --web --release 0.1.7
python3 -m http.server 8000 --directory build-fm1/site --bind 127.0.0.1
```

Open [the local player](http://127.0.0.1:8000/emu/), switch on, then play with Q–I or A–K. The hardware build uses `fm1/build.sh --release 0.1.7`. Before submitting a release to The Firmware Hub, verify its identity against the live hub registry and repeat the [hardware install checks](#hardware-install-checks). Tag the release `vX.Y.Z`, such as `v0.1.7`. The Hub reads the version from the first digit in the tag, so `fm1-v0.1.6` was listed as `1-v0.1.6`. Set `target` in `RemoteFM1Metadata.json` to the same tag, because RemoteFM1 skips betas otherwise.

### Publish a release

Pushing a `vX.Y.Z` tag runs [release.yml](../.github/workflows/release.yml). GitHub runs [release.sh](release.sh), signs the `.fwsc` and publishes the release. The Hub then shows **Built from source on GitHub** on the card. Never replace or re-upload the `.fwsc` by hand, because the Hub compares it with the signed file.

```sh
git tag v0.1.8 && git push origin v0.1.8
# When the run is green, add the RemoteFM1 build and the notes, and mark it as a beta:
fm1/build.sh --rfm1 --release 0.1.8
gh release upload v0.1.8 build-fm1/alpha-dco-0.1.8.rfm1
gh release edit v0.1.8 --prerelease --notes-file notes.md
# Check the signature:
gh release download v0.1.8 --pattern '*.fwsc'
gh attestation verify alpha-dco-0.1.8.fwsc --repo hexsecs/alpha-dco \
  --signer-workflow zvenson/fm1-build/.github/workflows/build.yml
```

Update the [cheat sheet](cheat/index.html) when a release changes the controls. It is published with the browser player at `/cheat/`.

## Play

MASTER sets output level. PRESETS cycles A01–H08 and U01–U16. Changing presets discards unsaved edits. SAVE writes the corresponding user slot, including the macro, chord and sequence. **Saving A01 overwrites U01**, for example. C01–H08 have no matching user slot, so SAVE asks for one. Hold SAVE to choose a different destination with K1, then press SAVE to replace it or HOME to cancel. The last saved slot loads at startup.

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

### Preset browser and imported banks

Hold HOME and turn PRESETS to open the browser. Turn SELECT to cycle Factory, User, and imported banks. Imported tones are numbered 11–88 by bank and sound digit, as on the Juno. Turn PRESETS to highlight a patch, press PLAY to load, or press HOME to close. If the current patch has edits, PLAY asks before discarding them. Outside the browser, PRESETS cycles the factory and user slots, or the tones of the imported bank you loaded from. Load a factory or user patch in the browser to leave an imported bank.

After building the browser player, open `/presets/` on the same server in desktop Chrome or Edge. Connect an FM-1 running this build over USB, or switch on the player in another tab. Choose an Alpha Juno or MKS-50 tone `.syx`, name the bank, connect and import. The FM-1 has four slots of up to 64 tones each. A file with 65–256 tones is split into numbered banks and needs a free slot for each. Importing the same tones and names again skips the duplicate. Import leaves the current patch loaded and won't replace any occupied bank.

To back up or clear a bank slot, use the SDK's [companion CLI](https://github.com/charlesvestal/fm1-base/blob/6701f09b64f5ae2ec0f1a79f69b8b72af5f19bd5/docs/COMPANION.md) with files named `bank1` through `bank4`. Press SAVE on an imported tone to choose a user slot, then press SAVE again to store the copy. The new user copy is labeled “Imported tone.” SysEx imports tones only. MKS-50 patch and chord messages are skipped.

## MIDI

| Message | Action |
| --- | --- |
| Notes, channel and poly pressure, pitch bend | Play the synth |
| CC 1 | Modulation |
| CC 5, CC 65 | Portamento time and on/off. Turn the panel's Glide or Porta to take over again |
| CC 7, CC 11 | Volume and expression, multiplied together. They stay below the MASTER knob |
| CC 64 | Sustain pedal, for MIDI and panel keys. With ARP on, it keeps the arpeggio running |
| CC 120, CC 123 | Panic |
| CC 121 | Resets modulation, bend, pressure, pedal, portamento and expression, but not volume |
| Program Change 1–64 | Tones 11–88 of the imported bank in use, otherwise user slots 1–16 |
| Program Change 65–128 | Factory A01–H08 |

Program Change numbers here start at 1. Some equipment counts from 0. A program with no sound behind it is ignored. Like the PRESETS knob, Program Change replaces the current sound without asking about unsaved edits.

Tune on the SYSTEM page (press GLO three times, or GLOBE and knob 5 on the SMK-37 Elite) sets A4 from 430 to 454 Hz in steps of 0.2 Hz. It applies to every sound and is stored once the knob rests and no notes are playing.

## SMK-37 Elite

**Experimental hardware beta.** The same synth also builds for the M-VAVE SMK-37 Elite, with a control layout of its own. It has run on one Elite (below). **The first start clears the data the previous firmware stored on the keyboard**, such as projects, presets and samples. RemoteFM1 and browser builds are for the FM-1 only.

This build needs the newer fm1-base commit below, in a checkout separate from the FM-1's. Settings are in [smk37.toml](smk37.toml).

```sh
export FM1_BASE="$PWD/build-fm1/sdk-smk37"
git clone --branch smk37-inhouse https://github.com/charlesvestal/fm1-base.git "$FM1_BASE"
(
  cd "$FM1_BASE"
  git checkout d5d27c66a29020ba902832b9a3f64f1d0cccf3d5
  git submodule update --init --recursive
  tools/setup_toolchain.sh --only python,jieli,ac79-sdk,fm1-reader
)
fm1/build.sh --smk37 --host
fm1/build.sh --smk37
```

The host command runs [a test of every control](smk37-test.txt) and writes screenshots to `build-fm1/`. The device command writes `build-fm1/alpha-dco-smk37-elite.fwsc`. It never flashes the instrument.

### Install and hardware checks

1. Connect the keyboard directly to the computer. Use [M-Flasher](https://github.com/jvitkauskas/m-flasher) to back up the whole flash. Keep the backup, because it includes your unit's factory calibration.
2. Install `alpha-dco-smk37-elite.fwsc` with M-Flasher and keep the unit's own bootloader. The plan should only write `0x04000`–`0x9CFFF`.
3. Restart with the volume low. To go back, restore the backup in M-Flasher.

Checked on 2026-12-29 on one SMK-37 Elite (flash chip `856014`), installed over Baud Girl's SMK-37+VA 103 with M-Flasher 0.13.0 on macOS:

| Check | Result |
| --- | --- |
| Starts and reports `SMK-37 Elite_600` | Passed |
| Note and chord over USB MIDI, recorded over USB audio | Sound and release |
| Screen, 37 keys with velocity | Passed, by the owner |
| Knobs, faders, pads, wheels | Passed, by the owner |
| Saved sound survives switching off | Passed, by the owner |
| Restoring the backup, stock firmware as the starting point, tuning, audio under load, imported banks | Not checked |

### Controls

The eight knobs edit the page on screen. PLAY has volume, sound, macro, glide and the four Tone Modify controls. The top row of pads picks a page: PLAY, OSC, PITCH, FILTER, ENV, LFO, AMP and ARP/SEQ. The bottom row loads the eight sounds of the current bank. With unsaved edits, press the pad twice to load.

FADER BANK switches the faders between tone (cutoff, resonance, filter envelope, filter LFO), envelope times (T1–T4) and levels (L1–L3, amp level). A fader takes hold when it reaches the current value. All 37 keys play from C3 to C6. The mod wheel adds vibrato, and the pedal holds notes.

| Button | Tap | Hold, or combine |
| --- | --- | --- |
| KNOB BANK | Switch between PLAY and the last page | Return the pads to pages and sounds |
| FADER BANK | Next fader bank | |
| < / > | Previous or next bank of eight sounds. On the macro page, the other two targets | |
| OCTAVE − / + | Octave | Both together reset it |
| ARP | Arpeggiator on or off | ARP/SEQ page |
| NOTE REPEAT | Arpeggiator latch | Clear the latched notes |
| SCALE | Clear transpose | With a key: transpose, where C4 is none |
| CHORD | Chord Memory on or off. Pads choose the chord | With keys: learn that chord |
| GLOBE | System page | All notes off |
| BT | Save | Choose the user slot on the pads, then BT |
| PATCH | Play page and pads, then all banks | With a knob: use the PLAY page's knob |
| PARA | Macro page | With a knob: add its parameter to the macro |
| FX | Amp and chorus page | Chorus on or off |
| SEQ | Steps on the pads | Clear all steps, after a second press |
| SEQ PLAY | Start or stop the sequence | All notes off |
| SEQ REC | Record steps | |

In the view of all banks, the top pads pick a bank and `<` / `>` change between factory, user and imported sounds. While the pads show steps, hold one and press a key to set its note, or keep holding it to make a rest. Holds take 450 ms, and a rest takes 800 ms.

## Implementation limits

The single-precision C engine has six voices at 44.1 kHz. It imports the 64 factory programs, parameter limits and calibration tables from the desktop and iOS sources at build time. Oscillator edges, linear envelope segments, filter tracking, glide, chorus and control-rate modulation differ from the C++ engine. The filter curve is illustrative, with a live 256-point FFT behind it. The display reads from a monitor buffer. No FFT or drawing runs in the render interrupt.

USB and TRS MIDI input support the messages in [MIDI](#midi). No Bluetooth, external clock sync, or MIDI performance output in this build. The app stores its own versioned bank on the FM-1. It leaves the shared preset serialization and iPhone targets unchanged.

To stage the installer alongside the player after both builds, run `python3 fm1/installer.py "$FM1_BASE" 0.1.7 build-fm1/site`.
