# Alpha Juno VST

An independent virtual instrument project inspired by the Roland Alpha Juno-1 (JU-1). The goal is to make a playable software instrument, not just a MIDI editor for the original hardware.

**v0.1 in development.** The first build has a single triangle voice, a keyboard and a low-pass cutoff slider. The iPhone app and AUv3 share a C++17 engine. Signing, playback and session recall on a physical iPhone are still pending.

[Build and test](docs/first-build.md) · [Release tracker](https://github.com/hexsecs/alpha-juno-vst/issues/18) · [Milestones](https://github.com/hexsecs/alpha-juno-vst/milestones)

## Build targets

- **iPhone first:** standalone iOS app and AUv3 instrument with physical-device testing planned.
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
- Evaluate JU-1 tone SysEx import after the core instrument works. Document any differences rather than promising exact patch recall.

This is an unofficial project and is not affiliated with Roland. Roland and Alpha Juno are used to identify the reference hardware.

## License

[GNU General Public License v3.0](LICENSE).
