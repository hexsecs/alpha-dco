# First iPhone build

The first milestone tests the audio path, parameter automation and host recall. A01 Soft Focus supplies the initial control settings. The sound is a single triangle oscillator with velocity, last-note priority, short gain ramps and a smoothed one-pole filter. The six-voice DCO, authentic envelope, chorus and five-page editor are later [milestones](https://github.com/hexsecs/alpha-juno-vst/issues/18).

## Run the engine locally

Use CMake 3.20 or newer and a C++17 compiler. The portable build has no network or Apple dependencies. Run the separate design tests with Node.js.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
build/juno_render build/first-voice.wav
(cd docs/design/soft-focus && node prototype/test.cjs)
```

The WAV contains a repeated four-second test pattern with increasing cutoff. Tests check the patch format, invalid input, overlapping notes, MIDI timestamps, overflow recovery, pitch, filtering, release and block-size independence.

## Build the app and AUv3

On a Mac with Xcode and the iOS SDK, run from the repository root. CMake verifies the pinned iPlug2 archive by SHA-256 and stages the iOS resources in the build directory. The first configure requires network access unless you pass `-DFETCHCONTENT_SOURCE_DIR_IPLUG2=/path/to/checkout` for the same revision.

```sh
cmake -S . -B build-ios -G Xcode -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0
cmake --build build-ios --config Release --target AlphaJuno-ios-app
python3 tools/check_bundle.py build-ios/out/Release/AlphaJuno.app
```

The unsigned build is for package inspection. The checker verifies the app, framework, extension, executables, storyboards, font and instrument identity. The development IDs are `com.hexsecs.AlphaJuno`, `com.hexsecs.AlphaJuno.AUv3` and `aumu / Aj01 / HxSc`. Confirm ownership before distributing builds.

For a device build, add `-DJUNO_TEAM=YOUR_TEAM_ID` to the configure command. Open `build-ios/AlphaJunoCore.xcodeproj`, select the AlphaJuno-ios-app scheme and a connected iPhone, verify signing for the app and extension, and run. No signing credentials belong in the repository.

## What is connected

- The instrument receives note events from the touch keyboard and AUv3 host. Standalone external MIDI routing still needs implementation and device testing.
- The host has 40 stable parameter addresses. Cutoff (16) and Brilliance (36) affect this test voice. The other 38 values are stored for later DSP work. Moving the slider changes the base cutoff. Brilliance adds a signed offset without changing that base. Only the effective result clips at 0 or 127.
- The audio thread reads cutoff once per block and smooths changes over approximately 4 ms. MIDI uses sample offsets. All channels share one voice. A full event queue silences the voice to prevent a stuck note.
- The 44-byte v1 patch starts with ASCII AJ, version 1 and count 40, followed by one byte per [programmer and performance control](design/soft-focus/README.md). Each byte is the value minus the minimum in [Patch.h](../core/Patch.h). Offset zero encodes as 32. Invalid chunks leave the current patch unchanged. This is an internal format. JU-1 SysEx is separate.

## Physical acceptance test

Record results on [issue 5](https://github.com/hexsecs/alpha-juno-vst/issues/5) with the commit, phone, iOS and Loopy Pro versions, audio route, sample rate and buffer size. Leave untested items open.

1. Launch standalone. Play overlapping notes and release in both orders. Sweep cutoff while playing. Rotate the phone, interrupt audio, resume and check for stuck notes and clipped controls.
2. Test a connected MIDI keyboard in standalone when routing is available. Disconnect with a note held and verify silence.
3. Load two AlphaJuno instruments in Loopy Pro. Send the same MIDI clip to each, set cutoffs to 28 and 108 and confirm independent sound and UI. Set Brilliance to zero.
4. Record a cutoff sweep on one instance and verify playback with its editor closed. Save, quit the host, reopen the session and compare both parameter values and playback at the same transport position.
5. Resize the AUv3, reopen the editor, remove each instance and check for stale notes, errors or state leakage. Attach reproduction steps for failures.
