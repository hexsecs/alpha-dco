# Alpha DCO

Alpha DCO is a six-voice synthesizer for iPhone inspired by the Roland Alpha Juno-1, Alpha Juno-2, and MKS-50. Play it as a standalone app or as an AUv3 instrument in an iOS host such as Loopy Pro.

![Alpha DCO’s landscape oscillator editor with waveform selectors, faders, and an on-screen keyboard](docs/design/alpha-dco-landscape.png)

*The standalone development build in landscape.*

## Play and shape sounds

- **Six-voice DCO synthesis** with pulse and saw PWM, a resonant low-pass filter, a multi-stage envelope, and stereo chorus.
- **Touch editing in portrait and landscape** with a playable keyboard, direct graph editing, and live envelope, filter spectrum, and oscilloscope views.
- **Standalone MIDI** with USB and Bluetooth MIDI input and MIDI Learn. The [development branch](https://github.com/hexsecs/alpha-dco/tree/codex/glide-and-midi-performance) adds Chord Memory, portamento, and modulation sensitivity.
- **Preset management** with search, favorites, and user banks. Import Roland tone SysEx from the Alpha Juno-1, Alpha Juno-2, MKS-50, and compatible HS-series instruments. Export individual tones or imported tone banks.

## Maschine+ preview

[Build and install Alpha DCO for Maschine+](maschine/README.md) as a standalone Linux VST3. The optional two-screen panel has seven pages, eight encoders and a live filter spectrum and six envelope voice markers. Both displays were checked on Maschine+ using a separate silent plug-in instance.

## Build and follow development

[Build and test on iPhone](docs/first-build.md#build-the-app-and-auv3) · [Explore the Soft Focus design](docs/design/soft-focus/README.md) · [Platform roadmap](docs/platform-targets.md) · [GitHub issues](https://github.com/hexsecs/alpha-dco/issues)

Alpha DCO is independently developed. Roland and its model names identify the reference hardware and supported file formats.

## License

[GNU General Public License v3.0](LICENSE).
