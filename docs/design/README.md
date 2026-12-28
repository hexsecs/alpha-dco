# Alpha DCO interface designs

## Current prototype

Start with [Soft Focus](soft-focus/README.md) for the five-page iPhone landscape editor, preset browser, keyboard layouts, and companion designs. [Download the offline HTML](soft-focus/Alpha-Juno-Presets.html?raw=1) to audition the 64 example sounds or [open the linked PDF](soft-focus/Alpha-Juno-Presets.pdf) for a visual walkthrough.

[![Soft Focus preset browser](soft-focus/presets/Presets.png)](soft-focus/README.md)

## Original interaction references

These editable sketches establish the first iPhone layout and the other platform targets. The iOS images show standalone apps. The AUv3 editor should fit the host’s available space and omit the device status bar.

| Target | Artboard | Intent |
| --- | --- | --- |
| [iPhone 16 Pro](iphone-tone-modify.svg) | 1206 × 2622 px, portrait (402 × 874 design points) | Play view with Tone Modify, envelope preview, and a visible keyboard. OSC, FILTER, and ENV remain separate deep-edit views. |
| [iPad Air (4th generation)](ipad-programmer.svg) | 2360 × 1640 px, landscape (1180 × 820 design points) | Full fader panel with waveform icons, envelope graph, and keyboard. |
| [Mac standalone](mac-standalone.svg) | 2400 × 1520 px export (1200 × 760 pt at 2×) | Proposed app window, not a physical display resolution. Full fader panel, preset controls, and audio/MIDI access. |
| [Maschine+](maschine-plus-parameters.svg) | Two 480 × 272 px displays shown with a 20 px illustrative separator | Four parameter slots per display, eight hardware controls total. This proposes names and ordering, not a custom editor or a screenshot of the NI host. Verify the actual display and parameter pagination on device. |

## iPhone: Tone Modify first

The Play view gives Brilliance, Envelope Time, Modulation Rate, and Modulation Depth their own touch controls. Each mockup slider is relative to the unmodified preset: 0 means no offset. The displayed values and ranges are illustrative, not verified hardware mappings. Keep detailed oscillator, filter, and envelope controls available separately. The full envelope uses T1–T4 and L1–L3, not a generic ADSR. Verify the four Tone Modify behaviors against a real JU‑1 before claiming a match.

## Visual and platform references

See [original ads, brochure, and programmer research](historical-references.md).

- [Apple iPhone 16 Pro specifications](https://support.apple.com/en-us/121031)
- [Apple iPad Air (4th generation) specifications](https://support.apple.com/en-us/111905)
- [NI Maschine+ hardware specifications](https://www.native-instruments.com/products/maschine-plus/)
- [NI Maschine Plus Lab: custom VST support](https://docs.native-instruments.com/online-guides/maschine-plus-manual/en/maschine-plus-lab)

## Maschine+ interactive panel study

See the [Maschine+ build, installation and parameter guide](../../maschine/README.md) for the hardware version and verification checklist.

Open [the self-contained mockup](maschine-plus.html) in a browser. The upper buttons switch pages. Drag the eight encoders vertically or use the arrow keys after focusing an encoder. Play recalls example tones with encoders 1 and 2. Open [VCF](maschine-plus.html#vcf) or [ENV](maschine-plus.html#env) to see the selected parameter and graph. VCF shows the base filter response over an illustrative saw chord spectrum. The spectrum is simulated, with no live FFT. This visual study simulates the host navigation and values without sound or a device connection.

The [JN-106 panel](https://github.com/photogeen/maschine-vst-jn-106) informed the seven-page layout and the [DCO-2 editor](https://fredconte-code.github.io/dco-2/) informed the amber display and faders. The Alpha DCO controls follow `core/Patch.h`, with diagrams from `ios/Waveform.h` and sample tones from the Soft Focus prototype.
