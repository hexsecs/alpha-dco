# Alpha Juno development guide

## Project map

- The current product focus is the standalone iPhone synth. It shares a portable C++17 engine with the AUv3. Keep host-specific changes scoped to the requested host.
- `core/` owns synthesis, MIDI voice behavior, patch parameters, and state. Preserve parameter IDs, ranges, and serialized patch compatibility when editing controls.
- `ios/Editor.cpp` renders the native portrait editor. `ios/Landscape.mm` and `ios/SoftFocus.js` drive the landscape editor from the sources in `docs/design/soft-focus/prototype/`. CMake stages the resulting HTML and bundled resources.
- `ios/AlphaJuno.cpp` connects the engine to the iOS adapter. `ios/StandaloneAudio.mm` and `ios/StandaloneMidiInput.mm` own standalone audio and Core MIDI. AUv3 receives external MIDI through its host.

## Design and audio

- Use the checked-in [Soft Focus design](docs/design/soft-focus/README.md) and landscape reference when updating the UI. Check equivalent controls and graphs in portrait and landscape, including Split, Editor, and full screen where applicable.
- Keep graph drags connected to the same parameters as the faders. Page tabs and full-screen buttons handle navigation. Keep live graphs driven by the engine's voice and audio data.
- Keep allocations, locks, UI calls, and FFT processing out of the audio render callback. Use the existing monitor handoff for display data.
- Use Roland documentation for hardware controls and waveform definitions. Use TAL-Pha as a comparison for measured behavior. Record the patch, note, sample rate, and measurement method when documenting calibration changes.

## Build and verify

From the repository root, run the checks relevant to the change.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
node tests/soft-focus.cjs
(cd docs/design/soft-focus && node prototype/test.cjs)
```

For iOS builds, signing, and bundle verification, follow [the build guide](docs/first-build.md#build-the-app-and-auv3). Exercise orientation and touch changes in Simulator or on the iPhone. Verify the selected device before installing and launching. Report separately whether a behavior was checked in Simulator, on an iPhone, or with external hardware.

## Git workflow

- Use the current task branch or a new `codex/` branch. Check the working tree and stage only files that belong to the task.
- Keep generated build directories, signing credentials, private device identifiers, and temporary verification code out of commits.
- Commit and push completed changes to GitHub. Keep merging into `main` a separate action.
