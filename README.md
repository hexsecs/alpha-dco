# Alpha DCO

Alpha DCO is an independent six-voice DCO synthesizer for iPhone inspired by the Roland Alpha Juno-1, Alpha Juno-2, and MKS-50. It features a resonant filter, a multi-stage envelope, and stereo chorus. Play it standalone or load it as an AUv3 instrument.

The standalone preset browser imports tone SysEx files from the Alpha Juno-1, Alpha Juno-2, MKS-50, and compatible Roland HS-series instruments. It also exports individual tones and imported banks as SysEx files.

[Build and test](docs/first-build.md) · [Release tracker](https://github.com/hexsecs/alpha-juno-vst/issues/18) · [Milestones](https://github.com/hexsecs/alpha-juno-vst/milestones)

## Build targets

- **iPhone first:** standalone iOS app and AUv3 instrument.
- **iPad follow-up:** adapt the same app and AUv3 extension for iPadOS and test in Loopy Pro.
- **Mac standalone:** native macOS app playable without a DAW.
- **Desktop plug-in:** VST3 instrument for macOS and Windows x64.
- **Maschine+ standalone:** a separate Linux x86-64 VST3 build for firmware 2.4.0 or later. No computer required for playback once installed.

See the [platform build and validation plan](docs/platform-targets.md).

Explore the [Soft Focus interface prototype](docs/design/soft-focus/README.md) or the [original mockups and design research](docs/design/README.md).

## Initial scope

- Start with the JU-1's six-voice architecture, distinctive DCO waveforms (including pulse-width-modulated saw), and envelopes.
- Build a playable signal path through the filter, amplifier, and chorus.
- Compare the same MIDI notes and control settings against recordings from a real JU-1.
- Import Roland tone SysEx into the standalone preset library and export individual tones.

Alpha DCO is independently developed. Roland and its model names identify the reference hardware and supported file formats.

## License

[GNU General Public License v3.0](LICENSE).
