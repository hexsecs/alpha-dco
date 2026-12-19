# Platform build targets

These are development targets, not available builds or compatibility claims.

| Target | Artifact | First device or host check |
| --- | --- | --- |
| iPhone and iPad | Universal iOS/iPadOS container app with an AUv3 instrument extension; a basic standalone play screen in the same app | Install a signed development build from Xcode. Play it standalone on the iPhone and load the instrument in Loopy Pro on the iPad. Check MIDI input, audio output, and state recall. |
| Desktop | VST3 instrument for macOS first, with Windows x64 in the build matrix | Load in a desktop VST3 host, play MIDI, automate a parameter, and reopen the session to verify state recall. |
| Maschine+ standalone | Separate, editor-free Linux x86-64 VST3 bundle, built against the NI SDK (glibc 2.35 or older) | On firmware 2.4.0 or later with Custom VSTs enabled, load from the SD card, play from the pads, turn the hardware knobs, and save/reopen a project. |

## One engine, thin host adapters

- Keep the C++ JU-1 voice engine, parameter definitions, and versioned patch state independent of iPlug2, VST3, Apple APIs, and the UI. Use stable parameter IDs and offline MIDI-to-audio tests.
- Evaluate iPlug2 for the desktop VST3 and universal AUv3/app wrappers. Keep it out of the Maschine+ path until its Linux assumptions have been tested. Use Steinberg's MIT-licensed VST3 SDK (3.8 or newer).
- For Maschine+, start with Native Instruments' CMake SDK example and expose the shared engine as a VST3 instrument without a custom editor. The host uses the eight knobs and hardware displays, so parameter order, names, units, and display strings matter. Start with Cutoff, Resonance, PWM, Env Amount, Attack, Decay, Sustain, and Release.
- The Maschine+ bundle is not the Mac/Windows VST3 binary. Copy the compatible bundle into the SD card's `Native Instruments/VST/` folder and rescan in Settings > System > Advanced > Custom VSTs. Normal installation does not require SSH or a custom firmware image.

## First milestone: prove the build paths

1. Build a minimal shared tone that responds to note on/off, with one automatable parameter and a versioned saved state.
2. Test that tone as a macOS VST3, a signed universal AUv3 build on real devices, and a Maschine+ SDK VST3 build. On Maschine+, check the VST3 validator, dependency and glibc versions, then try a real SD-card scan and project reload. Keep compatibility marked unverified until those tests pass.
3. Add the six-voice JU-1 model only after the wrappers work. Use the same MIDI test sequence and patch settings to compare the renders across wrappers and against the hardware.
4. Keep GPL-3.0. Building from source and installing a signed development build on a device is the first Apple-platform milestone. Treat public App Store publication as a separate decision: review the distribution terms and rights for every dependency before promising it or accepting code that would constrain that path.

## Platform references

- [Apple: incorporating audio effects and instruments](https://developer.apple.com/documentation/audiotoolbox/incorporating-audio-effects-and-instruments)
- [Loopy Pro manual](https://loopypro.com/manual/)
- [iPlug2 supported formats and license](https://github.com/iplug2/iplug2)
- [Steinberg VST3 SDK](https://www.steinberg.net/developers/vstsdk/)
- [Native Instruments: Maschine Plus Lab](https://docs.native-instruments.com/online-guides/maschine-plus-manual/en/maschine-plus-lab)
- [Native Instruments: Maschine+ SDK VST3 examples](https://github.com/NativeInstruments/maschine-plus-sdk-examples)
- [Apple App Review Guidelines](https://developer.apple.com/app-store/review/guidelines/)
