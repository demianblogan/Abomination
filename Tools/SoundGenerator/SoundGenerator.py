# Synthesizes the sounds that are made rather than recorded: the swing of the axe through the air and the sound of the
# weapon wheel when its pointer comes to a segment. Every sound is built from noise and tones in numpy and written as
# OGG Vorbis (mono, 44.1 kHz) by the audio library of Blender (aud), which is why it runs inside Blender:
#   "C:/Program Files/Blender Foundation/Blender 5.2/blender.exe" -b --python Tools/SoundGenerator/SoundGenerator.py -- <folder>
# The sounds go into <folder> (Assets/Sounds to install them), with the same random seeds every time.

import os
import sys
import wave

import aud
import numpy as np

RATE = 44100


def seconds(count):
    """The number of samples in count seconds."""
    return int(count * RATE)


def envelope(length, points):
    """A curve over length samples through (time in seconds, value) points, straight between them."""
    times = np.arange(length) / RATE
    return np.interp(times, [p[0] for p in points], [p[1] for p in points])


def band_pass(signal, centers, resonance):
    """Lets through only the tones near a center frequency that may change every sample (centers, Hz): a state variable
    filter, the classic filter of analog synthesizers. resonance 0..1: how narrow the band is (a sharper whistle)."""
    low = band = 0.0
    damping = 2.0 * (1.0 - resonance)
    out = np.empty_like(signal)
    for i, x in enumerate(signal):
        # f is the step of the filter for its center: 2 sin(pi f / rate), small for low tones.
        f = 2.0 * np.sin(np.pi * min(centers[i], RATE / 6) / RATE)
        low += f * band
        high = x - low - damping * band
        band += f * high
        out[i] = band
    return out


def normalize(signal, peak_db=-1.0):
    """Scales the sound so its loudest sample is at peak_db decibels (the peak of every sound of the game)."""
    return signal / np.max(np.abs(signal)) * 10.0 ** (peak_db / 20.0)


def fade(signal, fade_in, fade_out):
    """Short fades at both ends (seconds), so the sound starts and ends without a click."""
    signal = signal.copy()
    a, b = seconds(fade_in), seconds(fade_out)
    if a > 0:
        signal[:a] *= np.linspace(0.0, 1.0, a)
    if b > 0:
        signal[-b:] *= np.linspace(1.0, 0.0, b)
    return signal


def low_pass(signal, cutoff):
    """Takes away the tones above cutoff (Hz), gently: a one-pole filter. White noise through it hisses less and rumbles
    more, like moving air rather than a stream of sand."""
    step = 1.0 - np.exp(-2.0 * np.pi * cutoff / RATE)
    out = np.empty_like(signal)
    value = 0.0
    for i, x in enumerate(signal):
        value += step * (x - value)
        out[i] = value
    return out


def swing(seed, pitch, length, roughness):
    """The axe cutting the air: a low rush of air that rises as the blade speeds up and falls after it passes, loudest at
    the blow (0.19 s after the start of the swing: the wind-up and half the strike, see AxeSettings). Low, dull noise, no
    hiss: hiss sounds like sand. roughness (0..1) makes the air tear unevenly, as around a rough heavy head. pitch moves
    the band (a variant), length is the whole sound in seconds."""
    random = np.random.default_rng(seed)
    n = seconds(length)
    noise = low_pass(random.standard_normal(n), 1200.0)
    peak = 0.19
    centers = envelope(n, [(0.0, 120 * pitch), (peak, 480 * pitch), (length, 140 * pitch)])
    rush = band_pass(noise, centers, 0.55)
    # The tearing: the loudness shaken by slow noise (about 30 changes a second).
    tearing = 1.0 + roughness * low_pass(random.standard_normal(n), 30.0) * 12.0
    volume = envelope(n, [(0.0, 0.0), (0.10, 0.10), (peak - 0.03, 0.8), (peak, 1.0), (peak + 0.08, 0.3),
                          (length, 0.0)])
    return fade(normalize(rush * np.clip(tearing, 0.2, 2.0) * volume, -6.0), 0.01, 0.05)


def hover(body_hz, noise_hz, decay):
    """The pointer of the weapon wheel comes to a segment: one dull knock, as of a fingernail on iron, gone in a few
    hundredths of a second. A low body that drops a little in pitch and a short scratch of noise over it. The game plays
    it higher for every next segment."""
    n = seconds(0.07)
    t = np.arange(n) / RATE
    random = np.random.default_rng(11)
    frequency = body_hz * (1.0 - 0.25 * (1.0 - np.exp(-t / 0.01)))
    body = np.sin(2 * np.pi * np.cumsum(frequency) / RATE) * np.exp(-t / decay)
    scratch = band_pass(random.standard_normal(n), np.full(n, float(noise_hz)), 0.3) * np.exp(-t / (decay * 0.4))
    return fade(normalize(body + 0.8 * scratch, -6.0), 0.0005, 0.015)


def write(folder, name, signal):
    """Writes the sound as <folder>/<name>.ogg: a WAV file first (16 bit), then OGG Vorbis through aud."""
    path = os.path.join(folder, name)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with wave.open(path + ".wav", "wb") as file:
        file.setnchannels(1)
        file.setsampwidth(2)
        file.setframerate(RATE)
        file.writeframes((np.clip(signal, -1.0, 1.0) * 32767).astype("<i2").tobytes())
    aud.Sound(path + ".wav").write(path + ".ogg", rate=RATE, channels=aud.CHANNELS_MONO, container=aud.CONTAINER_OGG,
                                   codec=aud.CODEC_VORBIS, bitrate=96000)
    os.remove(path + ".wav")
    print("Written", path + ".ogg")


def main():
    folder = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "Assets/Sounds"
    for index, (seed, pitch, length) in enumerate(((1, 1.0, 0.42), (2, 0.9, 0.45), (3, 1.1, 0.40)), start=1):
        write(folder, f"Weapons/Axe/Swing{index}", swing(seed, pitch, length, 0.5))
    write(folder, "UI/WheelHover1", hover(220.0, 900.0, 0.010))


if __name__ == "__main__":
    main()
