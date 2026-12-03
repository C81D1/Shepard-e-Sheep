#!/usr/bin/env python3
"""Write short synthetic tracks for testing the dance system.

These are stand-ins with the rough character of different kinds of music, made
from scratch, so there is nothing copyrighted in the repo. They are NOT a
substitute for real music: use them to check the pipeline works, then try your
own tracks to judge the dance choices.

    python tools/make_test_music.py [output_dir]      (default: build/music)

Writes rock.wav, calm.wav, latin.wav, dance.wav (16-bit stereo, 44.1 kHz).
"""
from __future__ import annotations

import os
import sys
import wave

import numpy as np

SR = 44100
RNG = np.random.default_rng(3)


def env(n: int, decay: float) -> np.ndarray:
    return np.exp(-np.arange(n) / SR * decay)


def kick(level: float = 1.0) -> np.ndarray:
    n = int(0.22 * SR)
    t = np.arange(n) / SR
    freq = 50 + 90 * np.exp(-t * 35)
    phase = 2 * np.pi * np.cumsum(freq) / SR
    return level * (np.sin(phase) * env(n, 18) + 0.3 * RNG.uniform(-1, 1, n) * env(n, 400))


def snare(level: float = 1.0) -> np.ndarray:
    n = int(0.2 * SR)
    t = np.arange(n) / SR
    body = np.sin(2 * np.pi * 190 * t) * env(n, 30) * 0.5
    noise = RNG.uniform(-1, 1, n) * env(n, 22)
    return level * (body + 0.8 * noise)


def hat(level: float = 1.0, open_: bool = False) -> np.ndarray:
    n = int(0.12 * SR) if open_ else int(0.04 * SR)
    noise = RNG.uniform(-1, 1, n)
    noise = np.diff(noise, prepend=0.0)  # crude high-pass
    return level * noise * env(n, 40 if open_ else 110)


def wood(level: float = 1.0, hz: float = 1900.0) -> np.ndarray:
    n = int(0.09 * SR)
    t = np.arange(n) / SR
    return level * np.sin(2 * np.pi * hz * t) * env(n, 55)


def conga(level: float = 1.0, hz: float = 230.0) -> np.ndarray:
    n = int(0.16 * SR)
    t = np.arange(n) / SR
    return level * np.sin(2 * np.pi * hz * (1 + 0.25 * np.exp(-t * 40)) * t) * env(n, 22)


def bass_note(hz: float, dur: float, level: float = 1.0) -> np.ndarray:
    n = int(dur * SR)
    t = np.arange(n) / SR
    return level * (np.sin(2 * np.pi * hz * t) + 0.3 * np.sin(2 * np.pi * 2 * hz * t)) * env(n, 5)


def power_chord(root_hz: float, dur: float, level: float = 1.0) -> np.ndarray:
    """A crunchy, bright guitar-ish chord: stacked saws, then clipped."""
    n = int(dur * SR)
    t = np.arange(n) / SR
    sig = np.zeros(n)
    for ratio in (1.0, 1.5, 2.0):
        for detune in (0.997, 1.003):
            f = root_hz * ratio * detune
            sig += 2.0 * ((t * f) % 1.0) - 1.0
    sig = np.tanh(2.5 * sig / 4.0)
    return level * sig * np.minimum(1.0, env(n, 1.2) * 1.4)


def pad(freqs, dur: float, level: float = 1.0) -> np.ndarray:
    n = int(dur * SR)
    t = np.arange(n) / SR
    sig = sum(np.sin(2 * np.pi * f * t) for f in freqs) / len(freqs)
    swell = np.sin(np.pi * np.arange(n) / n) ** 2
    return level * sig * swell


def place(track: np.ndarray, sound: np.ndarray, t: float) -> None:
    i = int(t * SR)
    if i >= len(track):
        return
    j = min(len(track), i + len(sound))
    track[i:j] += sound[: j - i]


def finish(track: np.ndarray, peak: float) -> np.ndarray:
    track = track / max(1e-9, np.max(np.abs(track))) * peak
    return track.astype(np.float32)


def rock(seconds: float = 24.0, bpm: float = 140.0) -> np.ndarray:
    beat = 60.0 / bpm
    track = np.zeros(int(seconds * SR))
    bar = 0
    t = 0.0
    chords = [55.0, 55.0, 65.4, 73.4]  # A, A, C, D
    while t < seconds:
        for b in range(4):
            tb = t + b * beat
            if b in (0, 2):
                place(track, kick(1.0), tb)
            if b in (1, 3):
                place(track, snare(0.9), tb)
            place(track, hat(0.3), tb)
            place(track, hat(0.25), tb + beat / 2)
        place(track, power_chord(chords[bar % 4], 4 * beat * 0.98, 0.55), t)
        place(track, bass_note(chords[bar % 4] / 1.0, 4 * beat, 0.5), t)
        t += 4 * beat
        bar += 1
    return finish(track, 0.9)


def calm(seconds: float = 24.0, bpm: float = 66.0) -> np.ndarray:
    beat = 60.0 / bpm
    track = np.zeros(int(seconds * SR))
    chords = [(220.0, 277.2, 329.6), (196.0, 246.9, 293.7), (174.6, 220.0, 261.6), (196.0, 246.9, 293.7)]
    t = 0.0
    i = 0
    while t < seconds:
        place(track, pad(chords[i % 4], 4 * beat * 1.1, 0.8), t)
        # a soft pulse and a gentle plucked line
        for b in range(4):
            place(track, kick(0.12), t + b * beat)
            place(track, bass_note(chords[i % 4][0] * 2, beat * 0.9, 0.12), t + b * beat + beat / 2)
        t += 4 * beat
        i += 1
    return finish(track, 0.18)


def latin(seconds: float = 24.0, bpm: float = 100.0) -> np.ndarray:
    beat = 60.0 / bpm
    track = np.zeros(int(seconds * SR))
    clave = [0, 1.5, 3, 5, 6]  # 3-2 son clave in eighth notes (0..7)
    t = 0.0
    while t < seconds:
        for k in clave:
            place(track, wood(0.7), t + k * beat / 2)
        for b in range(4):
            place(track, conga(0.6, 230), t + b * beat + beat / 2)
            place(track, conga(0.5, 330), t + b * beat + beat * 0.75)
            place(track, hat(0.25), t + b * beat)
        # syncopated bass (tumbao): hits on "and of 2" and 4
        place(track, bass_note(98.0, beat * 0.6, 0.7), t + 1.5 * beat)
        place(track, bass_note(110.0, beat * 0.9, 0.7), t + 3 * beat)
        t += 4 * beat
    return finish(track, 0.55)


def dance(seconds: float = 24.0, bpm: float = 128.0) -> np.ndarray:
    beat = 60.0 / bpm
    track = np.zeros(int(seconds * SR))
    t = 0.0
    while t < seconds:
        for b in range(4):
            place(track, kick(1.0), t + b * beat)
            place(track, hat(0.35, open_=True), t + b * beat + beat / 2)
            if b in (1, 3):
                place(track, snare(0.5), t + b * beat)
        place(track, bass_note(55.0, beat * 0.45, 0.6), t + beat / 2)
        place(track, bass_note(55.0, beat * 0.45, 0.6), t + 2.5 * beat)
        t += 4 * beat
    return finish(track, 0.85)


def write_wav(path: str, mono: np.ndarray) -> None:
    pcm = (np.clip(mono, -1, 1) * 32767).astype("<i2")
    stereo = np.repeat(pcm[:, None], 2, axis=1)
    with wave.open(path, "wb") as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(stereo.tobytes())


def main() -> int:
    out = os.path.abspath(sys.argv[1]) if len(sys.argv) > 1 else os.path.join(
        os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "build", "music")
    os.makedirs(out, exist_ok=True)
    for name, fn in (("rock", rock), ("calm", calm), ("latin", latin), ("dance", dance)):
        path = os.path.join(out, name + ".wav")
        write_wav(path, fn())
        print("wrote", path)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
