"""Makes sounds/fan.wav: the air of a car's climate, four seconds that go on without a gap.

    python tools/make_fan.py

It is worked out, not recorded: noise that gets quieter the higher it is, a little louder where a duct hums, and a motor and its
blades very softly below. Everything repeats after exactly four seconds, so nobody hears where it begins again. Needs numpy.
"""

import wave
from pathlib import Path

import numpy as np

RATE, SECONDS = 22050, 4
LOUD = 0.14                                     # of full, on average

TARGET = Path(__file__).resolve().parent.parent / "sounds" / "fan.wav"


def bump(pitches, middle, width):
    """1 at one pitch, less around it. Counted in octaves."""
    return np.exp(-(np.log2(np.maximum(pitches, 1) / middle) / width) ** 2)


def main():
    count = RATE * SECONDS
    pitches = np.fft.rfftfreq(count, 1 / RATE)
    chance = np.random.default_rng(2020)

    # The air. Every pitch in here fits into the four seconds a whole number of times.
    loudness = 1 / (1 + (pitches / 420) ** 1.25) * (1 - np.exp(-(pitches / 70) ** 2))
    loudness *= 1 + 1.1 * bump(pitches, 310, 0.35) + 0.8 * bump(pitches, 760, 0.3) + 0.35 * bump(pitches, 2300, 0.5)
    air = np.fft.irfft(loudness * np.exp(2j * np.pi * chance.random(len(pitches))), count)
    air /= np.sqrt(np.mean(air ** 2))

    # The motor and its blades, and a slow wavering.
    moment = np.arange(count) / RATE
    motor = 0.09 * np.sin(2 * np.pi * 96 * moment) + 0.05 * np.sin(2 * np.pi * 192 * moment + 1) + 0.035 * np.sin(2 * np.pi * 1632 * moment + 2)
    wavering = 1 + 0.035 * np.sin(2 * np.pi * 0.5 * moment) + 0.025 * np.sin(2 * np.pi * 1.25 * moment + 1)

    sound = (air + motor) * wavering
    sound = np.tanh(LOUD * sound / np.sqrt(np.mean(sound ** 2)))
    with wave.open(str(TARGET), "wb") as file:
        file.setnchannels(1)
        file.setsampwidth(2)
        file.setframerate(RATE)
        file.writeframes(np.round(sound * 32767).astype("<i2").tobytes())
    print(f"{TARGET}: {TARGET.stat().st_size:,} bytes, loudest {np.abs(sound).max():.2f}")


if __name__ == "__main__":
    main()
