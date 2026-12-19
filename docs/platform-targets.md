# Platform build targets

**iPhone is the first target.** The other targets remain in scope but are not required to finish the iPhone milestone. None of these builds has shipped yet.

| Target | Artifact | First device or host check |
| --- | --- | --- |
| **iPhone (first)** | iOS app with a basic standalone play screen and an AUv3 instrument extension | Install a signed Xcode build on a physical iPhone. Play the standalone app, then load the AUv3 in an iPhone host such as Loopy Pro. Verify MIDI input, audio output, and state recall. |
| iPad (follow-up) | Same app and AUv3 extension, adapted for iPadOS | Check layout and repeat the AUv3 smoke test in Loopy Pro on a physical iPad. |
| Desktop | VST3 instrument for macOS first, with Windows x64 in the build matrix | Load in a desktop VST3 host, play MIDI, automate a parameter, and reopen the session to verify state recall. |
| Maschine+ standalone | Separate, editor-free Linux x86-64 VST3 bundle, built against the NI SDK (glibc 2.35 or older) | On firmware 2.4.0 or later with Custom VSTs enabled, load from the SD card, play from the pads, turn the hardware knobs, and save/reopen a project. |

## One engine, thin host adapters

- Keep the C++ JU-1 voice engine, parameter definitions, and versioned patch state independent of iPlug2, VST3, Apple APIs, and the UI. Use stable parameter IDs and offline MIDI-to-audio tests.
- Evaluate iPlug2 for the desktop VST3 and universal AUv3/app wrappers. Keep it out of the Maschine+ path until its Linux assumptions have been tested. Use Steinberg's MIT-licensed VST3 SDK (3.8 or newer).
- For Maschine+, start with Native Instruments' CMake SDK example and expose the shared engine as a VST3 instrument without a custom editor. The host uses the eight knobs and hardware displays, so parameter order, names, units, and display strings matter. Start with Cutoff, Resonance, PWM, Env Amount, Attack, Decay, Sustain, and Release.
- The Maschine+ bundle is not the Mac/Windows VST3 binary. Copy the compatible bundle into the SD card's `Native Instruments/VST/` folder and rescan in Settings > System > Advanced > Custom VSTs. Normal installation does not require SSH or a custom firmware image.

## First milestone: play and save on iPhone

1. Build a minimal shared tone that responds to note on/off, with one adjustable parameter and versioned state.
2. Install a signed development build on a physical iPhone. Play and adjust the sound in the standalone app. Load the AUv3 in an iPhone host, verify MIDI-to-audio and parameter automation, then save and reopen a host project to verify recall. A simulator build alone does not pass this milestone.
3. After the iPhone path works, validate iPad, desktop VST3, and Maschine+ separately. On Maschine+, check the VST3 validator, dependency and glibc versions, then test a real SD-card scan and project reload. Do not claim a target works until tested. Do not make those checks a gate for moving forward on the iPhone synth.
4. Keep GPL-3.0. Public App Store distribution is a separate decision from building and testing a signed development version on an iPhone.

## Platform references

- [Apple: incorporating audio effects and instruments](https://developer.apple.com/documentation/audiotoolbox/incorporating-audio-effects-and-instruments)
- [Loopy Pro manual](https://loopypro.com/manual/)
- [iPlug2 supported formats and license](https://github.com/iplug2/iplug2)
- [Steinberg VST3 SDK](https://www.steinberg.net/developers/vstsdk/)
- [Native Instruments: Maschine Plus Lab](https://docs.native-instruments.com/online-guides/maschine-plus-manual/en/maschine-plus-lab)
- [Native Instruments: Maschine+ SDK VST3 examples](https://github.com/NativeInstruments/maschine-plus-sdk-examples)
- [Apple App Review Guidelines](https://developer.apple.com/app-store/review/guidelines/)
