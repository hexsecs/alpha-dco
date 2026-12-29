# Alpha DCO for Maschine+

Experimental standalone Linux x86-64 VST3. The plug-in renders six voices through the same C++ engine as the iPhone version. The optional Alpha Panel uses the two displays. The VST3 runs independently of the panel. Version 0.3.0 adds the full 64-sound factory bank, SysEx import, tuning and MIDI volume. After upgrading both the panel and plug-in, save your work and restart Maschine+ to load the new binary.

## Install the instrument

1. Back up the SD card and save your project. Start with Maschine+ NativeOS 2.4 and Maschine 3.7.3. See [Maschine Plus Lab](https://docs.native-instruments.com/online-guides/maschine-plus-manual/en/maschine-plus-lab).
2. Unzip the build. With the card mounted on your computer, copy only `Native Instruments/VST/AlphaDCO.vst3` into the card's `Native Instruments/VST/` folder. Keep the whole bundle intact. Never replace the parent folder.
3. Eject, boot, enable **Settings → System → Advanced → Custom VSTs** and press **RESCAN**. Load **Instrument → VST3 → Alpha DCO** in the first Sound slot. Try Keyboard mode. The standard parameter pages work without Custom Resources.
4. To remove, delete only the AlphaDCO.vst3 bundle from the card and rescan. Back up projects first.

## Import SysEx sounds

1. On your computer, make a folder named `Alpha DCO` in the card's `Native Instruments` folder, next to `VST`.
2. Copy `.syx` files for the Alpha Juno-1, Alpha Juno-2 or MKS-50 into it. Subfolders and files over 256 KB are skipped.
3. Load a new Alpha DCO, or reopen your project. The plug-in reads the folder only when it loads.
4. Turn Bank past H. Imported sounds use banks I1 to I32, 256 sounds in all. Files load in name order, and each one starts on a new bank. An MKS-50 file with patches lists its tones first, then the patches on the next free bank.

An MKS-50 patch brings its volume, glide, key shift, detune and modulation sensitivity, and turns Chord on or off with its stored chord. A plain tone keeps your glide and chord settings. Selecting an empty slot keeps the current sound.

Your project stores the sound itself, so it plays the same without the file. Adding or removing files changes the bank numbers of the files after them.

Import passes in the desktop test host. Reading the folder on Maschine+ hardware is untested.

## Optional dual-screen panel

This version targets a clean **Maschine 3.7.3** resource export. It modifies the same three resource files as some other custom panels, including CreativeCave. If you already use an overlay, keep the standard VST view until the files have been merged separately.

1. Use **Settings → System → Advanced → Custom Resources → EXPORT**. On your computer, open a terminal in the unzipped folder. Run the following command with Python 3, substituting your SD card name and a fresh output directory.

```sh
python3 prepare.py "/Volumes/CARD/Native Instruments/Maschine Resources/Built-in/3.7.3" "$HOME/AlphaDCO-panel"
```

2. The command only reads the export. Keep the generated files private because they include parts of NI's software. Back up any existing Custom folder. Copy the generated `Native Instruments/Maschine Resources/Custom/3.7.3` into the corresponding clean Custom folder on your card. Never copy the unprocessed Panel folder directly.
3. Eject, reboot, enable Custom Resources and select **RELOAD**. On Alpha DCO's Plug-in view use button 4 for **PANEL**. Button 1 returns. SHIFT retains the normal Save action. To roll back disable Custom Resources, restore your backup and reload.

## Play and edit

Each row lists encoders 1–4 and 5–8 in physical order. The host draws the top 35 pixels of each 480 × 272 display. The panel supplies the 480 × 237 area below. On VCF and ENV, touch an encoder or change a value to focus the amber screen. The bottom row aligns active values with their encoders.

| Button | Page | Left display | Right display |
|---|---|---|---|
| 1 | Back | Return to Plug-in view | |
| 2 | Play | Bank, tone, assign, chord | Brilliance, envelope time, modulation rate, modulation depth |
| 3 | DCO | Range, pulse, saw, sub | Sub level, noise, PW depth, PWM rate |
| 4 | VCF | HPF, cutoff, resonance, LFO depth | Envelope mode, envelope depth, key follow, aftertouch |
| 5 | ENV | T1, L1, T2, L2 | T3, L3, T4, key follow |
| 6 | LFO | Rate, delay, modulation sensitivity, bend range | Pitch envelope mode, pitch LFO, pitch envelope depth, pitch aftertouch |
| 7 | VCA/FX | Amp mode, level, amp aftertouch, unused | Chorus, chorus rate, two unused |
| 8 | Voice | Assign, chord, portamento, glide time | Octave, transpose, bend range, modulation sensitivity |

- Start with A01 Soft Focus. Bank selects A to H, then imported banks I1 to I32, and Tone selects 01–08. Changing either recalls the tone immediately, replacing edits. Save your project first. Assign, chord, transpose, octave, master tune, portamento, glide and modulation sensitivity survive tone changes, except where an MKS-50 patch sets its own.
- Assign offers six voices or last-note mono. For a single-key chord, set Chord to Learn, play up to six notes together relative to MIDI 60, release, then set Chord to On. Learn captures each new group until you leave it. The initial chord is C major. Chord mode takes priority over mono. Switching assign, chord or octave clears sounding notes.
- VCF plots the base response from cutoff, resonance and HPF. Cutoff shows the original value and nominal frequency. Tone Modify and per-voice modulation can change the audible cutoff. A 90-band FFT of the instrument output appears behind the curve.
- An eighth page in the standard view has Master Tune (430–454 Hz), Key Shift, Detune and Patch Volume. The custom panel doesn't show it.
- ENV labels L1–L3 above the breakpoints and T1–T4 below their stages. Touch an encoder to highlight the corresponding label and point or segment. Very short stages have a minimum display width for legibility. Each of the six voices has a dot. Simultaneous notes spread out on the line for visibility. Hold has a fixed display width. Releasing early moves the marker straight to T4.
- The panel reads reduced display data from RAM at `/dev/shm/alpha-dco-live-v1`. The plug-in computes the FFT on a background thread. No raw audio is written. The panel matches the eight controls on the active page. Stale frames and multiple matching streams hide the overlay. Two slots with identical settings can share the same trace if only one is sounding.
- The [interactive study](https://github.com/hexsecs/alpha-dco/blob/codex/glide-and-midi-performance/docs/design/maschine-plus.html) uses an illustrative spectrum.
- In the custom panel, only DCO exposes PW depth and PWM rate. Use VCF for filter aftertouch. On VCA/FX, encoder 5 switches chorus on or off and encoder 6 sets its rate. The two moving markers trace the left and right delay curves at the displayed frequency. They use the screen timer, so their phase is independent of the audio engine. Bypass stops the markers and dims the graph.
- The standard host view retains its original linked controls for project compatibility. The host receives 60 visible parameter slots. IDs 0–42 keep the shared patch order. IDs 43–48 are performance and browser controls. IDs 49–55 link repeated controls. IDs 60–63 are tuning and patch settings. Automate one copy of a linked control at a time. Hidden MIDI assignments (IDs 56–59 and 64–67) handle pitch bend, modulation wheel, channel pressure, sustain, volume (CC7), expression (CC11), portamento time (CC5) and the portamento switch (CC65) across channels. The plug-in also handles poly pressure. Audio is stereo, 32-bit float.
- Project data begins with the shared AJ patch, then six performance/browser bytes, a chord count and six note bytes. Projects from 0.2.0 still load. Their Bank automation needs redoing, because Bank now has 40 positions instead of two. Projects saved with 0.3.0 don't open in 0.2.0. The plug-in does not read an iPhone user library.

## Build from the repository root

Use Docker with Linux amd64 execution, Git, Node.js 18+, Python 3.10+, Lua 5.3+ and zip. The first build downloads the Steinberg VST3 SDK tag `v3.8.0_build_66` into the ignored build directory. Set `VST3_SDK` to an absolute path to an existing checkout of that tag to reuse it. The container compiles the instrument, runs Steinberg's validator and loads the output in a test host. The probe checks both sample rates, all 64 tones, SysEx import, MIDI volume, event timing, linked parameters, chord capture, edited state recall, 0.2.0 projects and invalid state rejection.

```sh
maschine/build.sh
python3 -m venv build-maschine/venv
. build-maschine/venv/bin/activate
python -m pip install playwright
python -m playwright install chromium
maschine/package.sh
```

Use `CHROME_CHANNEL=chrome` for an installed Chrome. Packaging renders the backgrounds and sprites from the design study, tests the panel with Lua host doubles, and creates `build-maschine/AlphaDCO-MaschinePlus.zip`. The ZIP includes the standalone VST bundle, panel resources and local preparation tool. Keep generated NI exports out of the repo.

## Hardware acceptance checklist

The Linux validator passed 47 tests. A separate silent instance on Maschine+ verified the spectrum and voice markers with the hardware displays. The following checks cover a normal playing session.

1. Scan without the panel first. Confirm stereo output from A01, six-note chords, note release, mono glide and sustained notes. Test the busiest patch for CPU headroom.
2. Enable the panel. Verify button 4, Back, SHIFT Save, all seven pages and encoder assignments, including PWM on DCO. Check that VCA/FX encoders 4, 7 and 8 leave the filter and oscillator unchanged. Switch chorus off and on and sweep its rate.
3. Sweep HPF, cutoff and resonance. Verify the curve and selected readout. Play a chord and check the spectrum. Edit each ENV time and level. Release during T1 and check that the dots enter T4. Check the button row and text for clipping and verify navigation after switching slots.
4. Copy a tone file and an MKS-50 file into `Native Instruments/Alpha DCO`. Load a new Alpha DCO, turn Bank to I1 and check the names and sound. Reopen a project made with 0.2.0. Check that a pedal sending CC7 or CC11 changes the volume.
5. Learn a minor chord, select On, edit a patch, save the project, restart and confirm the sound, graph values and learned chord return.

The panel follows the [JN-106](https://github.com/photogeen/maschine-vst-jn-106) page layout, the [DCO-2 editor](https://fredconte-code.github.io/dco-2/) visual direction and [inMusic's MIT panel example as used by CreativeCave](https://github.com/photogeen/creativecave-plugins/tree/6ae04351b8a9e46cc0e8a291c381ab3358919fa4/panel). See Panel-LICENSE.txt and the SDK notice in the package.
