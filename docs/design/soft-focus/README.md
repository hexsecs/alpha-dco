# Soft Focus · Alpha DCO interface study

[Download the interactive HTML](Alpha-Juno-Presets.html?raw=1) · [View the 41-page PDF](Alpha-Juno-Presets.pdf) · [Historical references](../historical-references.md)

The reference artwork preserves the interface study’s working title. Open the downloaded HTML in a browser with JavaScript and Web Audio enabled. It runs offline and starts on **A01 Soft Focus**. GitHub displays the HTML source. Use the raw download to try the controls.

![Preset browser with Soft Focus selected](presets/Presets.png)

## Try the browser

1. Search by name, program number or sound type. Filter by bank or tap a star to mark a favorite.
2. Select **A02 Sub Transit** and press **Preview**. Try **Show keys** to audition individual notes. Selection leaves the current patch intact.
3. Press **Load** to open the editor. Move the filter cutoff. Tap the preset name to browse again. Loading a different patch now asks whether to discard your edits.
4. Use the keyboard icon to switch between the full editor and the split view. The four-corner button expands the keyboard.

The two banks contain 16 original example patches. The preview waveform follows the synthesized phrase. Only the browser generates audio. The editor demonstrates parameter changes visually. Reloading resets the working sound. Favorites and recent loads use local storage where available.

[Full browser](presets/Presets.svg) · [Keyboard visible](presets/Presets-Keys.svg) · [Favorites](presets/Favorites.svg) · [Type filter](presets/Presets-Types.svg) · [Selection](presets/Presets-Select.svg) · [Unsaved edits](presets/Presets-Confirm.svg)

## Landscape editor

The iPhone 16 Pro artboard is 874 × 402 pt, exported at 2622 × 1206 px. Keeping the keyboard in one place lets a player switch tabs without moving the keys. Hiding it gives the vertical programmer faders 166 pt of travel, up from 62 pt. On PLAY the extra height restores the envelope preview.

![Oscillator with the keyboard hidden](landscape/Editor-OSC.png)

| Page | Full editor | Split keyboard | Expanded keyboard | Purpose |
| --- | --- | --- | --- | --- |
| PLAY | [Editor](landscape/Editor-PLAY.svg) | [Split](landscape/Split-PLAY.svg) | [Keys](landscape/Keys-PLAY.svg) | Brilliance, envelope time, modulation rate and depth. Zero retains the stored sound. |
| OSC | [Editor](landscape/Editor-OSC.svg) | [Split](landscape/Split-OSC.svg) | [Keys](landscape/Keys-OSC.svg) | Pulse, saw, sub, noise, LFO, pitch modulation and bend range |
| FILTER | [Editor](landscape/Editor-FILTER.svg) | [Split](landscape/Split-FILTER.svg) | [Keys](landscape/Keys-FILTER.svg) | High-pass filter, cutoff, resonance and modulation with a response sketch |
| AMP/FX | [Editor](landscape/Editor-AMP-FX.svg) | [Split](landscape/Split-AMP-FX.svg) | [Keys](landscape/Keys-AMP-FX.svg) | Amplifier level, mode, aftertouch and chorus |
| ENV | [Editor](landscape/Editor-ENV.svg) | [Split](landscape/Split-ENV.svg) | [Keys](landscape/Keys-ENV.svg) | T1, L1, T2, L2, T3, L3, T4 and key follow |

![Envelope above the C3–C5 keyboard](landscape/Split-ENV.png)

### Programmer controls

The [PG-300 service notes, page 7](https://www.synfo.nl/servicemanuals/Roland/PG-300_SERVICE_NOTES.pdf#page=7) identify 36 tone parameters. The prototype uses those numbers as indexes. PLAY adds four relative offsets. The hardware Manual button transmits the panel state and is outside this parameter set.

| Group | IDs | Count | Selectors |
| --- | --- | ---: | --- |
| OSC and LFO | 0, 3–8, 11–15, 24–25, 35 | 15 | [Pulse](landscape/Editor-Pulse.svg), [saw](landscape/Editor-Saw.svg), [sub](landscape/Editor-Sub.svg), [range](landscape/Editor-Range.svg), [bend](landscape/Editor-Bender.svg), [pitch envelope](landscape/Editor-DCO-Mode.svg) |
| FILTER | 1, 9, 16–21 | 8 | [Filter envelope](landscape/Editor-VCF-Mode.svg) |
| AMP/FX | 2, 10, 22–23, 34 | 5 | [Amplifier mode](landscape/Editor-VCA-Mode.svg) |
| ENV | 26–33 | 8 | Four times, three levels and key follow |

Select Pulse 03 or Saw 03 to enable PW/PWM. At rate zero, Depth becomes [manual Width](landscape/Editor-PW-Manual.svg). Other waveform combinations [disable both controls](landscape/Editor-PW-Inactive.svg). Sub 00 is an active waveform. Set Sub level to zero to turn it off. The waveform drawings follow the [JU-1 manual, pages 17–18](https://synthfool.com/docs/Roland/Juno_Series/Roland_Alpha_Juno_1.pdf#page=17).

## Companion layouts

| Target | Size | Design |
| --- | --- | --- |
| [iPhone portrait](platforms/Alpha-Juno-iPhone.svg) | 1206 × 2622 px | Earlier four-tab PLAY study with vertical offsets and one octave |
| [iPad Air 4](platforms/Alpha-Juno-iPad.svg) | 2360 × 1640 px | Full programmer, envelope and three octaves |
| [Mac standalone](platforms/Alpha-Juno-Mac.svg) | 2400 × 1520 px | 1200 × 760 pt window with MIDI input and audio output |
| [Maschine+](platforms/Alpha-Juno-Maschine.svg) | Two 480 × 272 px screens | [Left](platforms/Alpha-Juno-Maschine-L.svg) and [right](platforms/Alpha-Juno-Maschine-R.svg) displays, with a 20 px gap in the paired preview |

The iPhone landscape study defines the current five-tab navigation. The companion designs show the earlier cross-platform concept. For AUv3, let the host handle routing and status chrome. Hide the keyboard when the host provides one, move the preview into ENV when height is constrained, and show one group at a time in narrow windows.

The proposed Maschine+ page maps knobs 1–4 to cutoff, resonance, PWM depth and filter envelope amount. Knobs 5–8 control T1, L1, L3 and T4. The host draws this page. Verify the names, order and pagination on hardware.

## Files and validation

Each [landscape](landscape/), [preset](presets/) and [platform](platforms/) SVG has a same-name PNG. The PNGs preserve the rendered appearance. Install [Inter](Fonts/Inter/) and [DM Mono](Fonts/DM-Mono/) before editing the SVGs. Their respective [Inter license](Fonts/Inter/OFL.txt) and [DM Mono license](Fonts/DM-Mono/OFL.txt) travel with the fonts.

The PDF links six browser states to 35 editor views. It demonstrates fixed examples. The [JavaScript source](prototype/) builds the standalone HTML. From this directory with Node.js 20 or later, run

```sh
node prototype/build.cjs
node prototype/test.cjs
```

The tests simulate input, exercise the parameter ranges and menus, check edit protection and inspect all 16 preview buffers. The tests use stand-ins for the DOM and Web Audio. Validate touch behavior on an iPhone, host resizing in AUv3 and timbre against a real JU-1 before using the study as a hardware fidelity reference.

**Shortcuts** — P opens the browser. K toggles the keyboard. In the browser, slash focuses search, arrows select sounds, Space previews and Enter loads. Escape closes the current panel. In the editor, 1–5 select tabs.
