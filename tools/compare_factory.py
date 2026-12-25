#!/usr/bin/env python3
"""Render the same factory tone and MIDI phrase in AlphaJuno and TAL-Pha."""
import argparse
import csv
import re
import subprocess
import wave
from pathlib import Path

import numpy as np

RATE = 48000
FRAMES = RATE * 9


def run(*args):
    return subprocess.check_output([str(arg) for arg in args], text=True).strip()


def read_wave(path):
    with wave.open(str(path), 'rb') as source:
        if (source.getnchannels(), source.getsampwidth(), source.getframerate()) != (2, 2, RATE):
            raise ValueError(f'{path} must be a 48 kHz stereo PCM16 WAV')
        return np.frombuffer(source.readframes(FRAMES), dtype='<i2').reshape(-1, 2) / 32768


def write_wave(path, audio):
    with wave.open(str(path), 'wb') as target:
        target.setparams((2, 2, RATE, 0, 'NONE', 'not compressed'))
        target.writeframes(np.rint(np.clip(audio, -1, 1) * 32767).astype('<i2').tobytes())


def measures(audio):
    if audio.shape != (FRAMES, 2) or not np.isfinite(audio).all() or not np.any(audio):
        raise ValueError('Expected nine seconds of audible 48 kHz stereo audio')

    def power(signal):
        return max(float(np.mean(signal**2)), 1e-12)

    def audible_power(signal):
        # Leave out TAL-Pha's DC drift, which settles at about 2 Hz after a note.
        window = np.hanning(len(signal))
        energy = np.abs(np.fft.rfft(signal * window[:, None], axis=0))**2
        band = np.fft.rfftfreq(len(signal), 1 / RATE) >= 20
        scale = 2 / (len(signal) * np.sum(window**2))
        return max(float(np.mean(np.sum(energy[band], axis=0)) * scale), 1e-12)

    held = audio[round(2.45 * RATE):round(3.15 * RATE)]
    released = audio[round(3.35 * RATE):round(3.70 * RATE)]
    spectrum = np.abs(np.fft.rfft(held * np.hanning(len(held))[:, None], axis=0)).sum(axis=1)
    hz = np.fft.rfftfreq(len(held), 1 / RATE)
    centroid = float(np.sum(hz[1:] * spectrum[1:]) / max(np.sum(spectrum[1:]), 1e-12))
    mid = (held[:, 0] + held[:, 1]) / 2
    side = (held[:, 0] - held[:, 1]) / 2
    return (10 * np.log10(power(held)), centroid,
            10 * np.log10(audible_power(released) / audible_power(held)),
            10 * np.log10(power(side) / power(mid)), float(np.max(np.abs(audio))))


def compare(args):
    args.output.mkdir(parents=True, exist_ok=True)
    run(args.alpha, '--factory-midi', args.output / 'factory-phrase.mid')
    catalog = {}
    for path in sorted(args.tal_bank.glob('*.talalpha')):
        match = re.fullmatch(r'(\d+) (.+)', path.stem)
        if match:
            slot = int(match[1])
            catalog.setdefault(slot, []).append((match[2], path))
    slots = args.slot or sorted(catalog)
    if not slots:
        raise ValueError('No numbered TAL-Pha factory presets found')
    columns = ('held_rms_dbfs', 'centroid_hz', 'release_vs_held_db', 'side_vs_mid_db', 'peak')
    if args.hardware:
        sources = ('alpha', 'tal', 'hardware')
    else:
        sources = ('alpha', 'tal')
    with (args.output / 'comparison.csv').open('w', newline='') as report:
        csv_writer = csv.writer(report)
        csv_writer.writerow(['slot', 'name'] + [f'{source}_{key}' for source in sources for key in columns])
        for slot in slots:
            label = f'{slot:03}'
            alpha_path = args.output / f'{label}-alpha.wav'
            name, cutoff = run(args.alpha, '--factory-tone', args.roland_bank, slot, alpha_path).splitlines()
            candidates = [path for tal_name, path in catalog.get(slot, [])
                          if name.strip().casefold() == tal_name.strip().casefold()]
            if len(candidates) != 1:
                raise ValueError(f'{label} {name}: expected one TAL-Pha match by slot and name')
            preset = candidates[0]
            raw = args.output / f'{label}-tal.f32'
            tal_cutoff = float(run(args.tal_renderer, args.plugin, preset, raw).splitlines()[-1])
            if abs(tal_cutoff * 127 - int(cutoff)) > 0.51:
                raise ValueError(f'{label} {name}: mismatched cutoff settings')
            tal = np.fromfile(raw, dtype='<f4').reshape(-1, 2)
            result = [measures(read_wave(alpha_path)), measures(tal)]
            write_wave(args.output / f'{label}-tal.wav', tal)
            raw.unlink()
            if args.hardware:
                result.append(measures(read_wave(args.hardware / f'{label}-hardware.wav')))
            csv_writer.writerow([label, name] + [round(value, 3) for group in result for value in group])
            report.flush()
            print(f'{label} {name}: AlphaJuno and TAL-Pha rendered', flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--alpha', type=Path, default=Path('build/juno_render'))
    parser.add_argument('--tal-renderer', type=Path, default=Path('build/tal_factory_render'))
    parser.add_argument('--plugin', type=Path, default=Path('/Library/Audio/Plug-Ins/CLAP/TAL-Pha.clap'))
    parser.add_argument('--roland-bank', type=Path, required=True)
    parser.add_argument('--tal-bank', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--slot', action='append', type=int, help='Zero-based slot. Repeat to select multiple tones')
    parser.add_argument('--hardware', type=Path, help='Directory of aligned NNN-hardware.wav captures')
    args = parser.parse_args()
    try:
        compare(args)
    except (OSError, ValueError, KeyError, subprocess.CalledProcessError) as error:
        parser.exit(1, f'{error}\n')


if __name__ == '__main__':
    main()
