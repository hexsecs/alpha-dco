<p align="center">
  <img src="docs/readme/banner.png" width="900" alt="Alpha DCO. An eighties polysynth for your browser, iPhone, FM-1 and Maschine+">
</p>

<p align="center">
  <a href="https://hexsecs.github.io/alpha-dco/emu/"><img src="docs/readme/play-button.png" height="46" alt="Play in your browser"></a>
  <a href="https://hexsecs.github.io/alpha-dco/#listen"><img src="docs/readme/listen-button.png" height="46" alt="Hear four patches"></a>
  <a href="https://hexsecs.github.io/alpha-dco/"><img src="docs/readme/homepage-button.png" height="46" alt="Visit the homepage"></a>
</p>

Alpha DCO is a free, open-source six-voice synth inspired by the Roland Alpha Juno-1, Alpha Juno-2 and MKS-50. It has their unusual pulse-width modulated saw, a multi-stage envelope and a wide stereo chorus. Bring your own Juno SysEx tones or start with 64 original patches, including a bank of Hoovers.

## Get it

| Play on | What you get | Start here |
| --- | --- | --- |
| **Browser** | The FM-1 instrument, with nothing to install | [Play now](https://hexsecs.github.io/alpha-dco/emu/) |
| **iPhone** | Standalone app and AUv3, with touch editing and MIDI Learn | [Build with Xcode](docs/first-build.md#build-the-app-and-auv3) |
| **M‑VAVE&nbsp;FM‑1** | Beta firmware with a macro knob, arpeggiator and 16-step sequencer | [Install over USB](https://hexsecs.github.io/alpha-dco/install/) or [get it for RemoteFM1](https://github.com/hexsecs/alpha-dco/releases/tag/v0.1.7) |
| **Maschine+** | Preview VST3 with an optional dual-screen panel | [Build and install](maschine/README.md) |

Back up your FM-1 or Maschine+ SD card before installing. The USB installer needs desktop Chrome or Edge. For RemoteFM1, download the `.rfm1` and choose **Add firmware**.

## What makes it sound like that

<img src="docs/readme/iphone-envelope.png" alt="Alpha DCO envelope editor on iPhone, with an envelope graph, eight faders and a keyboard">

- **A saw with pulse-width modulation.** Mix it with pulse, sub and noise.
- **An envelope with four times and three levels.** Draw swells and double hits that an ADSR can’t.
- **A resonant filter** with envelope, LFO, key and aftertouch modulation.
- **Stereo chorus** built in, from slow drift to fast shimmer.
- **Tuning and transpose.** Tune A4 from 430 to 454 Hz and use a volume or expression pedal.
- **Compare on iPhone.** Hold a button to hear the saved sound against your edits.
- **Chord Memory.** Store up to six notes and play the shape from one key. The iPhone app stores 16 chords.

## Bring your Juno tones

Import tone SysEx from the Alpha Juno-1, Alpha Juno-2, MKS-50 and compatible HS-series instruments in the iPhone app. You can export tones from there too. MKS-50 patches and chord memories come along with their tones. To send Alpha Juno and MKS-50 banks to the FM-1, use the [Preset Manager](https://hexsecs.github.io/alpha-dco/presets/).

## On Maschine+

Eight encoders, seven pages and a live spectrum behind the filter curve. These screens were captured from the hardware. The plug-in has all 64 factory sounds and can [read SysEx files from the SD card](maschine/README.md#import-sysex-sounds).

![Maschine+ filter page with a live spectrum and cutoff at 2.10 kHz](docs/design/maschine-vcf.png)

![Maschine+ envelope page with release time selected](docs/design/maschine-env.png)

The preview targets NativeOS 2.4 and Maschine 3.7.3. The standard plug-in works without the panel. [Set up the panel](maschine/README.md#optional-dual-screen-panel) · [Encoder map](maschine/README.md#play-and-edit)

## Build and contribute

[iPhone build guide](docs/first-build.md) · [FM-1 controls and build](fm1/README.md) · [Interface design](docs/design/soft-focus/README.md) · [Roadmap](docs/platform-targets.md) · [Issues](https://github.com/hexsecs/alpha-dco/issues)

Rebuild the homepage sound demos with `tools/render_demos.sh`.

## License

[GNU General Public License v3.0](LICENSE). Alpha DCO is an independent project, not affiliated with Roland, M-VAVE or Native Instruments.
