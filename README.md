# Alpha DCO

Alpha DCO is an open-source six-voice synthesizer inspired by the Roland Alpha Juno-1, Alpha Juno-2, and MKS-50. Start with pulse, saw, sub and noise, then shape the sound with a resonant filter, a multi-stage envelope with four time controls and three levels and stereo chorus.

**[Play in your browser](https://hexsecs.github.io/alpha-dco/emu/)** · [iPhone and AUv3](#iphone-and-auv3) · [FM-1 and RemoteFM1](#m-vave-fm-1-beta) · [Maschine+](#maschine-preview)

![Alpha DCO’s landscape oscillator editor with waveform selectors, faders, and an on-screen keyboard](docs/design/alpha-dco-landscape.png)

*The standalone development build in landscape.*

## M-VAVE FM-1 beta

Play Alpha DCO on the FM-1, in RemoteFM1, or in a browser. The firmware has six voices, a four-target performance macro, live envelope and spectrum displays, chord memory, an arpeggiator, and a step sequencer.

- Try the instrument online. [Browser player](https://hexsecs.github.io/alpha-dco/emu/)
- Download the `.rfm1` and choose **Add Firmware** in RemoteFM1. [FM-1 beta 0.1.5](https://github.com/hexsecs/alpha-dco/releases/tag/fm1-v0.1.5)
- Install on the physical FM-1 with desktop Chrome or Edge. [USB installer](https://hexsecs.github.io/alpha-dco/install/)
- Import Alpha Juno and MKS-50 tone SysEx files into named banks. On the FM-1, hold **HOME** and turn **PRESETS** to open the browser. [Preset Manager](https://hexsecs.github.io/alpha-dco/presets/)

[Alpha DCO homepage](https://hexsecs.github.io/alpha-dco/) · [FM-1 controls and build guide](https://github.com/hexsecs/alpha-dco/blob/fm1-v0.1.5/fm1/README.md)

## iPhone and AUv3

- **Six-voice DCO synthesis** with pulse and saw PWM, a resonant low-pass filter, a multi-stage envelope, and stereo chorus.
- **Touch editing in portrait and landscape** with a playable keyboard, direct graph editing, and live envelope, filter spectrum, and oscilloscope views.
- **Standalone MIDI** with USB and Bluetooth MIDI input and MIDI Learn.
- **Performance controls** in the app and the AUv3: Chord Memory, portamento, and modulation sensitivity.
- **Preset management** with search, favorites, and user banks. Import Roland tone SysEx from the Alpha Juno-1, Alpha Juno-2, MKS-50, and compatible HS-series instruments. Export individual tones or imported tone banks.

## Maschine+ preview

Run Alpha DCO directly on Maschine+ as a Linux VST3. The optional dual-screen panel puts eight encoders under seven pages of controls — Play, DCO, VCF, ENV, LFO, VCA/FX and Voice.

**VCF** — Turn the cutoff encoder to see the filter response over a live FFT of the instrument output. The right display shows both the patch value and its nominal frequency.

![Maschine+ filter screen with live spectrum and cutoff at 2.10 kHz](docs/design/maschine-vcf.png)

**ENV** — Follow up to six voices along the envelope. Vertical guides separate T1, T2, T3, Hold and T4. Touch an encoder to highlight its stage or level.

![Maschine+ envelope screen with L1 through L3 and the T4 release highlighted](docs/design/maschine-env.png)

These captures come from Maschine+ hardware. The filter shows a silent test instance playing a chord. The envelope is shown at rest.

**[Build and install on Maschine+](maschine/README.md)** · [Set up the optional panel](maschine/README.md#optional-dual-screen-panel) · [Encoder map](maschine/README.md#play-and-edit)

The preview targets NativeOS 2.4 and Maschine 3.7.3. The standard plug-in works without the custom panel. Back up your SD card before installing.

## Build and follow development

[Build and test on iPhone](docs/first-build.md#build-the-app-and-auv3) · [Explore the Soft Focus design](docs/design/soft-focus/README.md) · [Platform roadmap](docs/platform-targets.md) · [GitHub issues](https://github.com/hexsecs/alpha-dco/issues)

Alpha DCO is independently developed. Roland and its model names identify the reference hardware and supported file formats.

## License

[GNU General Public License v3.0](LICENSE).
