# Build Alpha DCO for iPhone

The first milestone tests the audio path, parameter automation and host recall. A01 Soft Focus supplies the initial control settings. The engine uses a six-voice DCO bank with a four-stage envelope, per-note LFO, HPF, resonant VCF, VCA and stereo chorus. Hardware comparison and calibration are later [milestones](https://github.com/hexsecs/alpha-dco/issues/18).

## Run the engine locally

Use CMake 3.20 or newer and a C++17 compiler. The portable build has no network or Apple dependencies. Run the separate design tests with Node.js.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
build/juno_render build/first-voice.wav
build/juno_render --stereo build/chorus-demo.wav
build/juno_render --fixtures build/dco-fixtures
(cd docs/design/soft-focus && node prototype/test.cjs)
```

The demo WAVs contain a four-second test phrase with increasing cutoff. The stereo render preserves both chorus outputs. The fixture command renders isolated pulse, saw, sub and noise settings at 44.1 and 48 kHz. Each WAV contains A4 followed by A7, with PWM running on the high note for the PWM waveform selections. Tests check patch compatibility, timestamped MIDI, overflow recovery, allocation, sustain, bend, release, tuning, filtering, block-size independence and folded spectral energy at A7. The signal-path tests cover all 36 tone controls and four offsets, filter stability from 8 to 384 kHz, and stereo chorus bypass.

## Build the app and AUv3

On a Mac with Xcode, the iOS SDK, and Node.js, run from the repository root. CMake verifies the pinned iPlug2 archive by SHA-256 and stages the iOS resources in the build directory. Node generates the MIDI program table from the same factory library shown by the preset browser. The first configure requires network access unless you pass `-DFETCHCONTENT_SOURCE_DIR_IPLUG2=/path/to/checkout` for the same revision.

```sh
cmake -S . -B build-ios -G Xcode -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0
cmake --build build-ios --config Release --target AlphaJuno-ios-app
python3 tools/check_bundle.py build-ios/out/Release/AlphaJuno.app
```

The unsigned build is for package inspection. The checker verifies the app, framework, extension, executables, storyboards, font and instrument identity. The app and Audio Unit appear as Alpha DCO. The build paths and identifiers retain their original spelling for compatibility. The development IDs are `com.hexsecs.AlphaJuno`, `com.hexsecs.AlphaJuno.AUv3` and `aumu / Aj01 / HxSc`. Confirm ownership before distributing builds.

For a device build, add `-DJUNO_TEAM=YOUR_TEAM_ID` to the configure command. Open `build-ios/AlphaJunoCore.xcodeproj`, select the AlphaJuno-ios-app scheme and a connected iPhone, verify signing for the app and extension, and run. No signing credentials belong in the repository.

## What is connected

The standalone and AUv3 use the same Soft Focus PLAY, OSC, FILTER, AMP/FX and ENV panels. The four detailed pages expose all 36 tone settings. PLAY edits the four relative offsets, and Zero returns them to the stored patch values. The envelope and filter graphs reflect the current settings. Landscape renders the original Soft Focus editor artwork for the five panels and their Editor, Split and Keys modes. The controls send edits and keyboard MIDI to the same Audio Unit used by the compact native editor. Portrait follows the iPhone reference, with full-height PLAY faders, a live envelope preview, and a one-octave keyboard with octave shift and Hold. Tap the keyboard icon in portrait to show or hide the keyboard. Landscape also has a full-screen Keys mode. The camera and home indicator belong to iOS. Tap the preset name to open the browser.

Run `node tests/soft-focus.cjs` to compare all 15 landscape views against the checked-in SVGs and exercise the native parameter and keyboard message paths.

Select 03 under Pulse, Saw, or both to enable PW/PWM. At rate zero, depth fixes the width. With a positive rate, it sets the modulation limit. Pulse 03 starts square at depth 0 and narrows as depth increases. [Roland Alpha Juno-1 owner’s manual, pp. 20–22](https://synthfool.com/docs/Roland/Juno_Series/Roland_Alpha_Juno_1.pdf#page=19) The envelope drives the amp and can sweep oscillator pitch in either direction. Gate modes bypass envelope amplitude shaping. Dynamics modes scale amp or pitch-envelope depth by note velocity. Sustain holds off T4 until pedal release, and early note-offs start T4 from the current level. The per-note LFO fades in after its delay and modulates pitch. Channel and polyphonic aftertouch can add up to two semitones. Envelope Time and the two modulation offsets act on the relevant envelope and pitch LFO settings without editing the stored tone.

Envelope time uses separate measured curves for T1–T4. At 64, the model reaches 90% attack in about 0.36 seconds and releases to 10% in about 0.90 seconds. Key follow speeds up the envelope as pitch rises. The envelope graphs use schematic stage widths based on T1–T4, with a minimum of 20 units and a fixed 52-unit Hold. Live voice dots follow the engine’s actual stage progress. Timing and pitch modulation depths are provisional until the hardware comparison. The HPF settings provide a bass shelf, flat response, and two high-pass settings near 200 Hz and 800 Hz. The resonant low-pass runs per voice with a 24 dB/octave slope. The cutoff control interpolates measured frequency points with 8 Hz and 33 kHz endpoint targets, and limits the upper end by the render sample rate. Filter envelope mode selects normal, inverted, velocity-scaled envelope, or velocity alone. Key follow, LFO and aftertouch also modulate cutoff. The amp combines gate or envelope level with the selected dynamics mode, amp level and aftertouch. Chorus modulates two delay taps and fades to dry mono when switched off. HPF frequencies, filter shape and chorus timing are provisional until the hardware comparison.

- The instrument receives notes from its touch keyboard, standalone Core MIDI sources and the AUv3 host. The standalone app connects available Core MIDI sources automatically. It tracks held and sustained notes per source and releases them on disconnect. Route and interruption handling live in the standalone host. In AUv3, all external routing remains with the host.
- The host has 48 parameter addresses. Glide Time retains address 40. Portamento (41) and Modulation Sensitivity (42) are global performance settings alongside Glide Time, as are Master Tune (43) and Transpose (44). Patch Volume (45), Key Shift (46) and Detune (47) belong to the sound. Cutoff (16) and Brilliance (36) control the filter. Brilliance adds a signed offset without changing the base cutoff. Only the effective result clips at 0 or 127.
- The audio thread reads the patch controls once per block and smooths filter changes over approximately 4 ms. MIDI uses sample offsets. The six voices are shared across MIDI channels. A repeated channel/key retriggers its slot. A new key first uses an empty slot, then steals the oldest releasing voice, then the oldest pedal-held voice, then the oldest held voice. Note-off releases the key or holds it until CC64 is lifted. Pitch bend and sustain are channel-specific. A full event queue silences all voices to prevent stuck notes.
- The DCO shapes follow the editor's waveform drawings. PolyBLEP smooths waveform discontinuities and unresolved high-frequency content is attenuated. JU-1 hardware matching is tracked separately in [issue 13](https://github.com/hexsecs/alpha-dco/issues/13).
- The internal patch starts with ASCII AJ, version 1 and a parameter count, followed by one byte per control. The current 52-byte patch stores 48 values. Earlier 40-, 41- and 43-value patches and user bank files still load, with neutral tuning and full volume. Saving a preset writes version 4 of the user bank file, which earlier app builds decline to change. When restoring a 41-value session, a nonzero Glide value restores Portamento on. Zero resets the four Tone Modify offsets. The performance settings survive a tone change and are recalled with the AUv3 session. Tone SysEx keeps the hardware layout.

## MIDI performance controls

PLAY has separate **Porta** and **Time** controls. Time runs from 0 (no slide) to 127 (longest slide). **Mod Sens** sets the depth of the modulation lever from 0 to 127, independently of the current tone. The app starts at 32, the example setting in the JU-1 manual. [Roland Alpha Juno-2 manual](https://cdn.roland.com/assets/media/pdf/JUNO-2_OM.pdf#page=15) · [Roland Alpha Juno-1 manual](https://synthfool.com/docs/Roland/Juno_Series/Roland_Alpha_Juno_1.pdf#page=14)

The app uses a constant-time ramp in semitones, lasting `4 × (value / 127)²` seconds. Each reused voice starts from its most recent pitch on the same MIDI channel. A fresh voice starts on target. The ramp, voice assignment, and lever response curve are app approximations pending measurements from a physical Alpha Juno.

| MIDI CC | Behavior |
| --- | --- |
| 1 | Adds DCO vibrato on the receiving channel, up to Mod Sens. The tone's own pitch and filter LFO depths remain independent. |
| 5 | Sets glide time on the receiving channel until the panel time is changed or controllers are reset. |
| 7 | Volume of the receiving channel, on a squared curve. Full until a controller sends it. |
| 11 | Expression on the same curve. It multiplies with volume. |
| 64 | Holds released notes at 64–127 and releases them at 0–63. |
| 65 | Turns portamento on at 64–127 or off at 0–63. The panel switch can take over again. |
| 120 | Silences the channel immediately. |
| 121 | Resets the channel's controllers, including mod wheel, expression and portamento overrides. Volume stays. |
| 123 | Releases held notes, respecting sustain. |

In the standalone app, disconnecting the controller that last set the volume returns it to full. A CC 7 or 11 control assigned in MIDI Learn moves only its parameter.

## Tuning and patch settings

In the standalone app, open the gear and choose **Tuning**. In a plug-in host, use the same controls in its parameter list.

| Control | Range | Kept with |
| --- | --- | --- |
| Master Tune | A4 from 430 to 454 Hz in 0.1 Hz steps | The instrument. The app remembers it between launches. |
| Transpose | −12 to +12 semitones | The instrument, until the app closes. |
| Patch Volume | 0 to 127 | The sound |
| Key Shift | −12 to +12 semitones | The sound |
| Detune | −63 to +63, about ±25 cents | The sound |

Transpose and Key Shift move filter and envelope key follow too, as if you had played another key. An AUv3 host saves all five with its session.

## Compare

**Compare** appears once the current sound differs from the saved one: beside the preset number in portrait and in the right margin in landscape. Hold it to play the saved sound and release it to return to your edits. Your edits, the controls on screen and host automation don't change. Glide, tuning, transpose, volume and Chord Memory stay as they are.

MIDI Program Change follows the JU-1/JU-2 split. Wire values 0–63 address Memory and 64–127 address Preset. In Alpha DCO, Memory uses My Presets until a user tone is loaded, then uses that tone's bank. Preset values 64–127 address the 64 included tones, A01–H08. In a user bank, codes 11–88 match Memory values 0–63. Empty slots are ignored. Selection runs on the UI timer, so send a Program Change ahead of the notes that use it. MIDI selection replaces working tone edits. [Roland Alpha Juno-2 MIDI implementation](https://cdn.roland.com/assets/media/pdf/JUNO-2_OM.pdf#page=48)

## Chord Memory

Chord Memory works in the standalone app and the AUv3. Press and hold **Chord** beside the keyboard controls, play a chord on the touch keyboard or a MIDI controller, and release every key. The first six different pitches are stored, in any order and from any channel, and Chord Memory turns on. The control shows **Learning** (**Learn** in landscape) meanwhile, and tapping it cancels and keeps the previous chord. Tapping with no stored chord also starts learning. Hold is off while learning, and the octave buttons are ignored so middle C is always C4.

Tap **Chord** to turn it on or off. The stored notes appear under the label. Play **C4** to hear the original pitches or another key to transpose them. Pitches outside the MIDI range are left out. Chord notes share the six voices, so a new six-note chord replaces the last one and three-note chords can overlap twice. A one-note chord plays monophonically. With portamento on, each note glides from the note in the same position of the previous chord.

There is one chord per instance, separate from presets. An AUv3 host saves the chord and its on/off setting with the session. The standalone app remembers both between launches. Sessions saved before Chord Memory open with no chord. Older builds cannot open sessions saved by this one. In the standalone app, a sustain pedal held during learning keeps its keys down until the pedal lifts. [Roland Alpha Juno-2 owner's manual](https://cdn.roland.com/assets/media/pdf/JUNO-2_OM.pdf#page=9)

The standalone app also stores 16 chords. Open the gear and choose **Chord Memories**, then tap a number to use its chord, store the chord in use, or clear it.

## Standalone MIDI settings

Tap the gear at the right of the editor header in portrait or landscape. **Bluetooth MIDI** opens the device picker. Connected USB and virtual Core MIDI sources are available automatically.

Open **MIDI Learn**, tap a synth parameter, then move a controller knob or fader. The mapping shows the MIDI channel and CC number. Move the control again to change the parameter. Mappings are saved for the standalone app across presets and launches. Assigning the same channel and CC to another parameter moves the mapping. Swipe a mapping left to remove it.

## Filter reference sweep

Roland documents a 24 dB/octave VCF and 8 Hz–33 kHz cutoff endpoints in the [JU-1/HS-10 service notes](https://www.synfo.nl/servicemanuals/Roland/JUNO-1_SERVICE_NOTES.pdf). Use those as design targets. The control positions between those endpoints and the resonance curve remain candidates for hardware measurement.

The software comparison uses TAL-Pha 1.4.3 over CLAP and our core renderer at 48 kHz. Both play MIDI note 60 at velocity 100 using the 8′ saw, HPF setting 1, zero resonance and modulation, and chorus off. Measurements use a steady half-second window and express the fourth harmonic relative to cutoff 127 on the same synth.

| Cutoff | TAL-Pha | Previous Alpha DCO | 24 dB/octave Alpha DCO |
| --- | ---: | ---: | ---: |
| 32 | −73.6 dB | −32.7 dB | −91.9 dB |
| 64 | −24.3 dB | −6.6 dB | −24.1 dB |
| 96 | +0.2 dB | 0.0 dB | 0.0 dB |
| 127 | 0.0 dB | 0.0 dB | 0.0 dB |

At cutoff 32 the new model attenuates the upper harmonics more strongly than TAL-Pha. Confirm the low-cutoff response on a JU-1 before adjusting that part of the curve. The core filter test checks the cutoff endpoints, about 3 dB attenuation at cutoff, and about 24 dB of additional attenuation per octave well above cutoff.

## TAL-Pha comparison pass

See the [factory preset comparison](factory-reference.md) for repeatable whole-preset renders and hardware capture instructions.

The next pass used TAL-Pha 1.4.3 as the software reference. It measured dry saw notes at multiple pitches, isolated envelope stages, and chorus with saw and noise inputs. The measurements informed independent cutoff, resonance, HPF, envelope, LFO rate, and chorus curves. HPF 0 has a low shelf, HPF 1 is flat, and HPF 2 and 3 are approximately 200 and 800 Hz. Higher resonance now lowers the gain away from the peak. The chorus adds two short, filtered delay taps to the dry signal.

| Observable | TAL-Pha | Alpha DCO |
| --- | ---: | ---: |
| C4 fourth harmonic at cutoff 64 relative to 127 | −24.7 dB | −24.9 dB |
| C2 at HPF 3 relative to HPF 1 | −21.8 dB | −21.8 dB |
| C5 at cutoff 64, resonance 64 relative to 0 | +8.1 dB | +8.3 dB |
| T1 at 64, time to 90% amplitude | 365 ms | 355 ms |
| T4 at 64, time to 10% amplitude | 925 ms | 895 ms |
| Chorus modulation rate at 64 | 0.299 Hz | 0.299 Hz |
| Chorus stereo difference/sum ratio at 64 | −3.8 dB | −4.1 dB |

The cutoff calculation here uses a Hann window, which reduces leakage at strongly attenuated settings relative to the earlier sweep above. The endpoints, intermediate curves, and wet-delay topology are approximations.

The oscillator pass rendered isolated pulse, saw and sub modes at 48 kHz with the cutoff open, HPF 1, and effects and other modulation disabled. In the C2 comparison, each waveform was averaged over steady cycles, normalized, and aligned in phase before computing correlation. Sub and noise levels use the RMS ratio to the dry C2 saw at maximum level.

| Observable | Before | After | TAL-Pha |
| --- | ---: | ---: | ---: |
| Pulse 2 waveform correlation | 0.465 | 0.998 | 1.000 |
| Saw 4 waveform correlation | 0.279 | 0.994 | 1.000 |
| Sub 03 waveform correlation | 0.343 | 0.998 | 1.000 |
| Sub 00 to saw RMS ratio | 3.46 | 1.26 | 1.26 |
| Noise to saw RMS ratio | 0.94 | 1.51 | 1.51 |

Saw mode 3 controls how much of each half-cycle ramp passes through. Manual width 0 gives the plain saw, width 64 approximates Saw 2, and width 127 closes both windows. With PWM running, the width sweeps from zero to the selected depth. The measured rate anchors include about 0.60 Hz at 64, 3.56 Hz at 96, and 20 Hz at 127. Intermediate rates are interpolated. Absolute output gain and note-on phase were outside this comparison.

The modulation pass used held dry notes. Pitch depth was estimated from the periods of a C6 saw. Filter depth was estimated from C3 harmonics against a static cutoff sweep for each engine. The DCO envelope depth was checked at each of its 128 settings with the envelope held at full level.

| Observable | TAL-Pha | Alpha DCO |
| --- | ---: | ---: |
| Peak vibrato at depth 64 | 122 cents | 122 cents |
| Peak vibrato at depth 127 | 401 cents | 400 cents |
| LFO onset at delay 64 | 417 ms | 417 ms |
| LFO fade after onset at delay 64 | 392 ms | 392 ms |
| Filter LFO swing at rate 64 and full depth | ±31.7 cutoff steps | ±31.9 cutoff steps |
| Filter envelope at cutoff 64 and depth 32 | 94.8 cutoff | 95.0 cutoff |
| Maximum pitch envelope rise | 31.5 semitones | 31.5 semitones |

A single triangle LFO runs continuously. Each note applies its own delay and linear fade to both modulation destinations. Delay zero applies full depth immediately. At delay 127, the onset is about 34 seconds and the fade takes another 490 ms. The held-note comparison uses TAL-Pha's default LFO waveform and trigger setting.

## Presets and user banks

Search by name, code or type, star favorites, and use Previous and Next to move through the filtered results. Preview plays the selected tone through a separate synth instance. Load adopts the selection, and Cancel leaves the working tone in place. Manage offers Save As and, for a user tone, Rename, Overwrite and Delete. Factory tones are protected.

In the standalone preset browser, choose **Manage → Import SysEx** to open a Roland Alpha Juno tone file. It accepts APR single tones and BLD tone banks from the Alpha Juno, HS, and MKS-50. Each import creates a user bank named after the file and keeps your current patch loaded. A file with more than 64 tones becomes several numbered banks of up to 64. Importing the same decoded tones again opens the existing bank, even if the file was renamed.

The 64 included tones are one Factory bank, A01–H08. Tones in each user bank are numbered 11–88 by bank and sound digit, as on the Juno. Tones past the 64th show their position instead, such as #65, and MIDI Program Change can't reach them. Deleting a tone moves the later ones up. Save As puts a patch in My Presets. Presets saved before bank support appear in Existing Presets. The importer validates tone data before saving and supports up to 4,096 user presets.

An MKS-50 file can also hold patches and 16 chord memories. Patches go into a second bank named after the file, such as “Factory Patches”. Each combines the tone it refers to with its glide, portamento, modulation sensitivity, volume, key shift, detune and chord. Loading one sets all of these, unlike other presets, which leave glide and chord alone. Overwriting such a preset keeps its chord. Key range, bender range in mono, the MIDI function switch and MIDI mono mode are ignored. The file's chords go to empty Chord Memories. The importer needs the tones in the same file as the patches, takes the first 64 tones as group a and the next 64 as group b, and leaves out patches whose tone is missing. Tone export writes tones only. The format follows the MKS-50 owner's manual, but hasn't been tested with a file from the hardware.

Open **Manage → Browse User Banks** to find an imported bank. Within that bank, Manage offers **Rename Bank**, **Delete Bank**, and **Export Bank**. Bank export writes one APR message per remaining preset. **Export Preset** writes just the selected tone. Save any working edits as a user preset first if you want to export them. A Roland tone carries 36 hardware parameters and a ten-character name. The four Alpha DCO performance offsets are stored in the app's native presets. [Roland Alpha Juno-1 MIDI implementation](https://synthfool.com/docs/Roland/Juno_Series/Roland_Alpha_Juno_1.pdf).

Tap the current preset name to open the browser in either orientation. The browser remembers the selected collection, sound type, and search. Scroll the list in either orientation and tap a preset name to load it. Tap the play icon beside a preset to audition it and the star to add it to Favorites. The audition keyboard starts hidden. Use **Show keys** to play the highlighted preset. If the current patch has unsaved edits, Alpha DCO asks before replacing it.

In Manage, **Select Presets** lets you choose several to delete at once. **Review Duplicates** finds exact matches within each bank and lets you choose a copy to keep. **Clear All User Presets** removes the whole user library after you confirm the count. Deleting presets leaves the loaded patch and its edits intact.

User-bank files live in Application Support. Standalone and AUv3 use their respective iOS containers. Updates use a file lock and atomic replacement. When the current bank is malformed, the previous valid snapshot is used. User tones have stable UUIDs. Bank version 1 migrates to version 2 without relying on the factory bank order.

AUv3 session state contains the full edited patch and source label, plus the source tone used as the edit baseline. The host can restore that state after the source preset is renamed or deleted. The earlier 44- and 45-byte patch formats still load.

Run the portable session and browser tests with `ctest --test-dir build -R preset-session --output-on-failure` and `node tests/soft-focus.cjs`. On macOS, run the bank persistence and recovery test with:

```sh
mkdir -p build/factory-programs
node ios/factory-programs.cjs docs/design/soft-focus/prototype/state.js docs/design/soft-focus/prototype/library.js build/factory-programs/FactoryPrograms.h
xcrun --sdk macosx clang++ -std=c++17 -fobjc-arc -Icore -Ibuild/factory-programs -framework Foundation ios/PresetBank.mm tests/preset-bank.mm -o build/preset-bank-tests
build/preset-bank-tests
```

## Issue 5 device verification

On December 20, 2026, an opt-in development build from the working tree based on `2753cea` ran on Neil Armsloth (iPhone 16 Pro, iOS 27.2). The standalone route reported **Speaker, 48 kHz, 128 frames**. Loopy Pro 2.1 (build 834) was installed on the same phone. The diagnostic executable SHA-256 was `a974b1345e935862b1dc3f6ffa85c5c68b9ce22a34403ae62a69b27ed5107864`.

| Check | Result |
| --- | --- |
| Core MIDI virtual source sent note-on, sustain and note-off | Passed. Mixer peak was 0.036042 while the released key was sustained. |
| Virtual source disconnected with sustain active | Passed. Mixer peak fell to 0.000000 after the release interval. |
| Simulated AVAudioSession interruption notifications | Passed. The engine paused and resumed. Playback from a replacement MIDI source reached a mixer peak of 0.032047. |
| Physical controller, touch and live audio interruption | Still to verify with this build. |
| Two Loopy Pro instances, cutoff automation, save/quit/reopen, UI recall and resizing | Still to verify with this build. |

The portable routing test is `ctest --test-dir build -R standalone-midi --output-on-failure`. It exercises per-source sustain, overlapping notes, stale input after disconnect and panic recovery. For the on-device smoke test, configure the signed iOS build with `-DJUNO_VERIFY_STANDALONE_MIDI=ON` and launch the standalone with `JUNO_VERIFY_MIDI=1` in its environment. The assertions appear in the launch console. The standard build defaults to excluding the diagnostic.

## Physical acceptance test

Record results on [issue 5](https://github.com/hexsecs/alpha-dco/issues/5) with the commit, phone, iOS and Loopy Pro versions, audio route, sample rate and buffer size. Leave untested items open.

1. Launch standalone. Play overlapping notes and release in both orders. Sweep cutoff while playing. Rotate the phone, interrupt audio, resume and check for stuck notes and clipped controls.
2. Test a connected MIDI keyboard in standalone when routing is available. Disconnect with a note held and verify silence.
3. Load two Alpha DCO instruments in Loopy Pro. Send the same MIDI clip to each, set cutoffs to 28 and 108 and confirm independent sound and UI. Set Brilliance to zero.
4. Record a cutoff sweep on one instance and verify playback with its editor closed. Save, quit the host, reopen the session and compare both parameter values and playback at the same transport position.
5. Resize the AUv3, reopen the editor, remove each instance and check for stale notes, errors or state leakage. Attach reproduction steps for failures.
