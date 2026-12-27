"""Apply browser audio startup and recovery to the pinned fm1-base player."""


def configure_audio(html):
    def replace(original, updated):
        nonlocal html
        if html.count(original) != 1:
            raise ValueError("Unexpected fm1-base audio startup")
        html = html.replace(original, updated, 1)

    replace("let appPart = null;", """let appPart = null;
let audioContext = null;
let audioReady = false;

function indicateAudioState() {
  if (!audioReady) return;
  const playing = audioContext.state === "running";
  $("start").hidden = playing;
  $("go").textContent = playing ? "Switch on" : "Resume audio";
  status.textContent = playing ? "On." : "Audio paused. Tap Resume audio to continue.";
}

function audioDeadline(promise) {
  let timer;
  const timeout = new Promise((_, reject) => {
    timer = setTimeout(() => reject(new Error("Audio did not start. Tap Switch on to retry")), 10000);
  });
  return Promise.race([promise, timeout]).finally(() => clearTimeout(timer));
}""")
    replace('  status.textContent = "Starting…";\n  try {\n    const ac = new AudioContext({ sampleRate: 44100, latencyHint: "interactive" });',
            '''  status.textContent = "Starting…";
  showAlert("");
  try {
    if (audioReady) {
      await audioDeadline(audioContext.resume());
      indicateAudioState();
      return;
    }
    // The user explicitly started an instrument. Request media output on iOS
    // and keep the device's native sample rate. The FM-1 worklet resamples.
    if (navigator.audioSession) {
      try { navigator.audioSession.type = "playback"; } catch {}
    }
    const ac = new AudioContext({ latencyHint: "interactive" });
    audioContext = ac;
    // Resume before fetching anything, while the tap still activates audio.
    const running = ac.resume();
    running.catch(() => {});''')
    replace('    const [wasm] = await Promise.all([fetch("app.wasm")',
            '    const [wasm] = await audioDeadline(Promise.all([fetch("app.wasm")')
    replace('.then(() => ac.audioWorklet.addModule("worklet.js"))]);',
            '.then(() => ac.audioWorklet.addModule("worklet.js")), running]));')
    replace('    const ready = new Promise((res) => {',
            '''    const ready = new Promise((res, reject) => {
      node.addEventListener("processorerror", () => reject(new Error("The audio processor stopped")), { once: true });''')
    replace('    await ready;\n    await ac.resume();\n    $("start").hidden = true;',
            '''    await audioDeadline(ready);
    audioReady = true;
    ac.addEventListener("statechange", indicateAudioState);
    indicateAudioState();''')
    replace('    status.textContent = ac.sampleRate === 44100 ? "On." : `On (the browser runs audio at ${ac.sampleRate} Hz).`;\n', '')
    replace('''    node = null;
    go.disabled = false;
    go.textContent = "Switch on";
    status.textContent = "Off.";
    showAlert("Could not start: " + (err && err.message || err) + ". Chrome, Edge, Firefox and Safari should all work.");
  }
}''',
            '''    audioReady = false;
    if (audioContext && audioContext.state !== "closed") audioContext.close().catch(() => {});
    audioContext = null;
    node = null;
    gain = null;
    $("start").hidden = false;
    controls.inert = true;
    go.textContent = "Switch on";
    status.textContent = "Off.";
    showAlert("Could not start audio: " + (err && err.message || err));
  } finally {
    go.disabled = false;
  }
}''')
    return html
