# Alpha Juno interface designs

These are editable SVG mockups, not screenshots of a working instrument. iPhone remains the first implementation target. The iOS images show standalone layouts; the AUv3 editor must adapt to the host's available area and should not include a device status bar.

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
