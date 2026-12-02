"""
Makes the game's sound effects: raw PCM files in cd/, which jo plays with jo_audio_load_pcm.

    python scripts/make_sounds.py

Only Python's own library: each sound is worked out sample by sample, so it can be tweaked here
and made again. Previews (.wav, to listen to on a PC) go to tests/build/sounds/.

The sound: dark, electric synthwave, like Com Truise. An analog synth, built the way one works:
  - oscillators: sawtooth waves (bright, buzzy: every harmonic), three per note, each a few
    cents out of tune with the others, so they beat against each other: the warm, wide sound
  - a resonant low-pass filter: lets the low harmonics through and cuts the high ones. Its
    cut-off is swept: snapped open (bright) on the hit, then closing (dark). The resonance makes
    it ring and squelch at the cut-off: the "electric" part
  - an amplitude envelope: how loud over time (a quick attack, then dying away)
  - a slow pitch wobble, like a worn tape, and an echo for space

Format (what jo's JoSoundMono16Bit wants): signed 16-bit samples, big-endian (the SH-2's byte
order), one channel, at RATE samples a second. sound.c sets the chip's pitch to match.
"""

import math
import os
import random
import struct
import wave

RATE = 22050  # samples a second: half of 44100, so the chip plays it an octave down (sound.c)


def note(name):
    """A note's frequency: 'A4' is 440 Hz, each semitone is 2^(1/12) of the last."""
    names = {"C": -9, "C#": -8, "D": -7, "D#": -6, "E": -5, "F": -4, "F#": -3, "G": -2, "G#": -1, "A": 0, "A#": 1, "B": 2}
    pitch, octave = name[:-1], int(name[-1])
    return 440.0 * 2 ** ((names[pitch] + 12 * (octave - 4)) / 12)


class Saw:
    """A sawtooth wave, with its corner smoothed (PolyBLEP) so it doesn't alias into a hiss at this
    low sample rate: a naive saw's jump makes harmonics above what 22050 samples a second can hold"""

    def __init__(self, freq, phase=0.0):
        self.freq = freq
        self.phase = phase

    def next(self, bend=1.0):
        step = self.freq * bend / RATE
        self.phase += step
        if self.phase >= 1.0:
            self.phase -= 1.0
        value = 2.0 * self.phase - 1.0
        # PolyBLEP: round off the drop from +1 to -1 over one sample either side of it
        t = self.phase
        if t < step:
            t /= step
            value -= t + t - t * t - 1.0
        elif t > 1.0 - step:
            t = (t - 1.0) / step
            value -= t * t + t + t + 1.0
        return value


class LowPass:
    """A resonant low-pass filter (a state-variable filter, as in many analog synths): cutoff in
    Hz, resonance 0 (none) to ~0.95 (rings at the cutoff)"""

    def __init__(self):
        self.low = 0.0
        self.band = 0.0

    def next(self, x, cutoff, resonance):
        f = 2.0 * math.sin(math.pi * min(cutoff, RATE / 6) / RATE)
        q = 1.0 - resonance
        self.low += f * self.band
        high = x - self.low - q * self.band
        self.band += f * high
        return self.low


def stab(chord, length, cutoff_peak, cutoff_floor, resonance, sweep, decay, detune_cents=9):
    """A synth stab: every note of chord as three detuned saws, through a resonant filter whose
    cutoff jumps to cutoff_peak and falls to cutoff_floor (sweep: how fast), dying away (decay)."""
    rng = random.Random(1)
    voices = []
    for freq in chord:
        for cents in (-detune_cents, 0, detune_cents):
            voices.append(Saw(freq * 2 ** (cents / 1200), rng.random()))
    lpf = LowPass()
    out = []
    for i in range(int(RATE * length)):
        t = i / RATE
        wobble = 1.0 + 0.004 * math.sin(2 * math.pi * 5.5 * t)  # tape wobble: +-7 cents at 5.5 Hz
        x = sum(v.next(wobble) for v in voices) / len(voices)
        cutoff = cutoff_floor + (cutoff_peak - cutoff_floor) * math.exp(-t * sweep)
        y = lpf.next(x, cutoff, resonance)
        attack = min(1.0, t / 0.003)
        out.append(y * attack * math.exp(-t * decay))
    return out


def zap(start, end, length, loud):
    """An electric zap: a square wave whose pitch dives from start to end (Hz), like a discharge."""
    out = []
    phase = 0.0
    for i in range(int(RATE * length)):
        t = i / RATE
        freq = end + (start - end) * math.exp(-t * 18.0)
        phase = (phase + freq / RATE) % 1.0
        out.append((1.0 if phase < 0.5 else -1.0) * loud * math.exp(-t * 9.0))
    return out


def crackle(length, loud):
    """Static: noise in short random bursts, dying away: sparks off the break."""
    rng = random.Random(7)
    out = []
    lpf = LowPass()
    burst = 0
    for i in range(int(RATE * length)):
        t = i / RATE
        if burst <= 0 and rng.random() < 0.004:
            burst = rng.randint(40, 300)  # a spark: a few ms of noise
        x = rng.uniform(-1, 1) if burst > 0 else 0.0
        burst -= 1
        out.append(lpf.next(x, 5000, 0.3) * loud * math.exp(-t * 3.0))
    return out


def whoosh(length, low, high, resonance):
    """Air rushing past as the cycle turns: noise through a band-pass filter (the state-variable
    filter's band output: only what's near the cutoff gets through), its centre swept up from low
    to high and back down (Hz) as the sound swells and fades. Some resonance gives the rush a
    pitch, a glassy edge, so it sits with the synths rather than sounding like plain wind."""
    rng = random.Random(3)
    f_low = f_band = 0.0
    out = []
    n = int(RATE * length)
    for i in range(n):
        t = i / n  # 0 .. 1 through the sound
        # The sweep: a half sine, up to high at 40% of the way through and back down
        shape = math.sin(math.pi * min(1.0, t / 0.8)) ** 1.5
        cutoff = low + (high - low) * shape
        f = 2.0 * math.sin(math.pi * min(cutoff, RATE / 6) / RATE)
        x = rng.uniform(-1, 1)
        f_low += f * f_band
        f_high = x - f_low - (1.0 - resonance) * f_band
        f_band += f * f_high
        # Swells in softly (the first 30%: was 15%, a snap), fades out over the rest
        loud = min(1.0, t / 0.3) ** 2 * (1.0 - t) ** 1.5
        out.append(f_band * loud)
    return out


HUM_RATE = 11025  # the motor's loop is made at half the others' rate: nothing in it is over 2.2 kHz


def hum(samples, root, partials):
    """The cycle's motor: the warning sound electric cars make at low speed (AVAS). Modelled on a
    recording the user chose (Seger's AVAS simulation), measured with a spectrum analyser as it
    played: not one whine but a soft chord. A root (334 Hz stood still, gliding to 398 Hz at
    speed: the game does that by how fast it plays the loop, sound.c) and quieter tones at fixed
    ratios round it: a fifth and a fourth below (2/3, 3/4), a tone, a fourth and a fifth above
    (9/8, 4/3, 3/2), the octave (2) and a ninth over it (9/4); and a faint airy tone ~5.2 times
    the root. In the recording each tone's loudness drifts against the others from moment to
    moment: here each is two or three sines a hair apart, which beat slowly, every tone at its
    own pace, so the chord's balance keeps shifting and no two seconds are quite alike.

    A loop: every sine has a whole number of cycles in it (k), so its end runs into its start
    with no click. root is the root's k; partials are (ratio, loudness, [detunes in k])."""
    rng = random.Random(11)
    tones = []
    for ratio, loud, detunes in partials:
        k = round(root * ratio)
        for d in detunes:
            tones.append((k + d, loud / len(detunes), rng.random() * 2 * math.pi))
    return [sum(loud * math.sin(2 * math.pi * k * n / samples + phase) for k, loud, phase in tones) for n in range(samples)]


def tube_strike(length, ping, loud_buzz):
    """A fluorescent tube's strike (the CD block room's lights, game/tube_light.h): the starter's
    tink as its contacts snap, the arc catching with a burst of mains buzz, and a faint glassy ring
    from the tube itself (the art direction's glass). Three parts, all short:
      - the tink: a few ms of noise, only its highs (noise minus its low-passed self), at once
      - the ring: three sines at inharmonic ratios to ping (Hz), as struck glass rings, dying fast
      - the buzz: the arc at twice the mains (120 Hz: 60 Hz mains, as west Japan's), a square-ish
        wave (a sine clipped) for its harsh edge, swelling in for 10 ms and out over the rest"""
    rng = random.Random(5)
    lpf = LowPass()
    out = []
    phase = 0.0
    for i in range(int(RATE * length)):
        t = i / RATE
        noise = rng.uniform(-1, 1)
        click = (noise - lpf.next(noise, 2500, 0.0)) * math.exp(-t * 900.0)
        ring = sum(a * math.sin(2 * math.pi * ping * r * t) for r, a in ((1.0, 0.5), (2.76, 0.3), (5.4, 0.15)))
        ring *= math.exp(-t * 30.0)
        phase += 120.0 / RATE
        buzz = max(-0.6, min(0.6, math.sin(2 * math.pi * phase))) / 0.6
        buzz *= min(1.0, t / 0.01) * math.exp(-t * 14.0) * loud_buzz
        out.append(click * 0.8 + ring * 0.35 + buzz)
    return out



def panel_click(length):
    """A control on the CD block room's panel (game/cd_panel.h): a short mechanical click, the game
    playing it at other pitches for each kind (sound.c). Two parts: the snap (noise, its highs,
    gone in 4 ms) and the body (a low knock, a sine at 210 Hz dying in 40 ms), with a faint glassy
    ring over it (the art direction's glass), so it's a panel of glass and metal, not plastic"""
    rng = random.Random(17)
    lpf = LowPass()
    out = []
    for i in range(int(RATE * length)):
        t = i / RATE
        noise = rng.uniform(-1, 1)
        snap = (noise - lpf.next(noise, 1800, 0.0)) * math.exp(-t * 1100.0)
        knock = math.sin(2 * math.pi * 210 * t) * math.exp(-t * 60.0)
        ring = math.sin(2 * math.pi * 3150 * t) * math.exp(-t * 45.0) * 0.12
        out.append(snap * 0.9 + knock * 0.6 + ring)
    return out


def panel_buzz(length):
    """A control pushed past its end: a dull electric buzz, twice (two short pulses of a clipped
    120 Hz wave): no, that's as far as it goes"""
    out = []
    for i in range(int(RATE * length)):
        t = i / RATE
        wave = max(-0.5, min(0.5, math.sin(2 * math.pi * 120 * t) + 0.3 * math.sin(2 * math.pi * 360 * t))) / 0.5
        pulse = 1.0 if (t % 0.09) < 0.06 else 0.0
        out.append(wave * pulse * math.exp(-t * 6.0))
    return out


def bit_voice(syllables, loud_edge):
    """Bit's chirps (game/cd_bit.h; its wake now: its yes and no are spoken, make_bit_voice.sh): a
    glassy chirp of syllables, each (start s, length s, Hz). A syllable is an FM tone, the way a DX7's bells are made: a sine (the carrier) whose phase
    is pushed by another sine at 2.01 times it (the modulator; the .01 a slight shimmer). How hard it
    pushes (the index) starts high and dies away, so each syllable starts bright and glassy, a
    strike, and settles to a purer tone. loud_edge adds a little of the tone squared off (clipped),
    a harder edge, for the no. Each syllable comes in over 3 ms (no click) and dies away by its end.
    Short on purpose: bit says the same word every 12 frames when it's excited (cd_bit.c, plan), and
    each play takes a channel of its own: a long tail would smear into the next"""
    length = max(start + dur for start, dur, _ in syllables) + 0.01
    out = [0.0] * int(RATE * length)
    for start, dur, freq in syllables:
        first = int(RATE * start)
        for i in range(int(RATE * dur)):
            t = i / RATE
            env = min(1.0, t / 0.003) * (1.0 - t / dur) ** 1.5
            index = 2.2 * math.exp(-t * 40.0) + 0.3
            tone = math.sin(2 * math.pi * freq * t + index * math.sin(2 * math.pi * freq * 2.01 * t))
            edge = max(-0.4, min(0.4, tone)) / 0.4
            out[first + i] += env * (tone * (1.0 - loud_edge) + edge * loud_edge)
    return out


def bit_fizzle(length):
    """Bit's answer gone stale before it said it (the cursor moved off): a fizz, not a word. Noise
    through a low-pass whose cutoff falls from 3 kHz to 200 Hz, under a faint tone gliding down an
    octave and a half: it loses its thread, rather than saying no"""
    rng = random.Random(23)
    lpf = LowPass()
    out = []
    phase = 0.0
    for i in range(int(RATE * length)):
        t = i / RATE
        k = t / length
        cutoff = 3000 * (200 / 3000) ** k  # an even fall, in octaves
        fizz = lpf.next(rng.uniform(-1, 1), cutoff, 0.5)
        phase += 880 * (0.35 ** k) / RATE
        out.append((fizz * 0.8 + math.sin(2 * math.pi * phase) * 0.3) * min(1.0, t / 0.005) * (1.0 - k))
    return out


def mix(*parts):
    length = max(len(p) for p in parts)
    return [sum(p[i] for p in parts if i < len(p)) for i in range(length)]


def echo(samples, delay, feedback, wet, tail):
    """A dub echo: each repeat delay seconds later and feedback as loud, darkened a little each
    time (a one-pole low-pass in the loop), mixed in at wet. tail: seconds added for the echoes."""
    d = int(RATE * delay)
    out = list(samples) + [0.0] * int(RATE * tail)
    buffer = [0.0] * d
    dark = 0.0
    for i in range(len(out)):
        delayed = buffer[i % d]
        dark += 0.35 * (delayed - dark)
        buffer[i % d] = out[i] + dark * feedback
        out[i] += dark * wet
    return out


def write(name, samples, volume, rate=RATE):
    """Its loudest sample made volume (1.0: as loud as 16 bits allow, short of clipping): the
    game's 16-bit big-endian file in cd/, and a .wav preview in tests/build/sounds/."""
    peak = max(abs(s) for s in samples) or 1.0
    values = [int(s / peak * volume * 32000) for s in samples]
    here = os.path.dirname(__file__)
    with open(os.path.join(here, "..", "cd", name + ".PCM"), "wb") as f:
        f.write(b"".join(struct.pack(">h", v) for v in values))
    previews = os.path.join(here, "..", "tests", "build", "sounds")
    os.makedirs(previews, exist_ok=True)
    with wave.open(os.path.join(previews, name + ".wav"), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(rate)
        w.writeframes(b"".join(struct.pack("<h", v) for v in values))  # WAV is little-endian
    print(f"{name}: {len(samples) / rate:.2f} s, {len(values) * 2} bytes")


if __name__ == "__main__":
    # The first press: a low D minor stab (D, F, A), the filter snapping open and shut
    hit1 = stab([note("D3"), note("F3"), note("A3")], 0.45, 2600, 300, 0.55, 14, 6.5)
    write("HIT1", echo(hit1, 0.16, 0.35, 0.4, 0.35), 0.6)

    # The second: the loop strains. A diminished stab, tenser (F, G#, B over D), more resonance
    hit2 = stab([note("D3"), note("F3"), note("G#3"), note("B3")], 0.5, 3400, 260, 0.75, 11, 5.5)
    hit2 = mix(hit2, zap(900, 120, 0.25, 0.12))
    write("HIT2", echo(hit2, 0.16, 0.4, 0.45, 0.4), 0.8)

    # The third: it breaks. A heavy D minor chord over an octave of bass, the filter wide open and
    # slow to close, a falling zap and a crackle of sparks; a longer echo
    hit3 = stab([note("D2"), note("D3"), note("A3"), note("D4"), note("F4")], 1.0, 5000, 220, 0.8, 4.5, 2.6, 12)
    hit3 = mix(hit3, zap(1600, 60, 0.6, 0.2), crackle(1.0, 0.25))
    write("HIT3", echo(hit3, 0.21, 0.45, 0.5, 0.5), 1.0)

    # A turn on the cycle: a short whoosh, quieter than the hits (it's heard on every turn), panned
    # to the side you turn by the game (sound.c). 0.32 s: over before the next turn the gate allows
    # Subtler (the user, 2026-11-14: "less aggressive"): half as loud (0.45 to 0.22, -6 dB), its
    # sweep's top lower and darker (2600 Hz to 1500: less hiss), less resonance (0.6 to 0.3: less
    # of a pitched edge), and a softer swell in (whoosh). A breath of air past you, not a swipe
    write("WHOOSH", whoosh(0.34, 400, 1500, 0.3), 0.22)

    # The cycle's motor: 16384 samples at 11025 a second (1.49 s, 32 KB; a k is 0.673 Hz). The
    # root's k 544: 366 Hz played at 11025, between the recording's 334 and 398. Detunes of 1 to
    # 3 k: beats of 0.7 to 2 Hz, a different set for each tone
    write("HUM", hum(16384, 544, [(2 / 3, 0.30, [0, 2]), (3 / 4, 0.35, [0, 1, 3]), (1, 1.0, [0, 1]), (9 / 8, 0.40, [0, 3]),
                                  (4 / 3, 0.35, [0, 2]), (3 / 2, 0.40, [0, 1, 2]), (2, 0.35, [0, 3]), (9 / 4, 0.15, [0, 1]),
                                  (5.2, 0.10, [0, 2, 5])]), 0.5, HUM_RATE)

    # The CD block room's strip lights (game/tube_light.h): a strike for each flash as they
    # flicker on (the game plays it a tone lower for the tube that comes on first, so the run steps
    # up at the end, sound.c). No hum once they hold: a loop was tried, and taken out as too annoying
    # (the user, 2026-11-25)
    write("TINK", tube_strike(0.28, 2350, 0.5), 0.45)

    # The CD block room's panel (game/cd_panel.h): a click for every press (pitched by sound.c for
    # each kind) and a buzz for a control pushed past its end
    write("CLICK", panel_click(0.09), 0.5)
    write("BUZZ", panel_buzz(0.2), 0.35)

    # Bit, the CD block's helper (game/cd_bit.h). Its spoken yes and no aren't made here: a speech
    # engine says them (scripts/make_bit_voice.sh, the user's pick of 2026-11-28: they wanted real
    # words, not chirps). Here, its fizz and its wake, which aren't words
    write("BITFIZ", bit_fizzle(0.22), 0.35)
    # Switched on: its wake, three syllables up a major chord, E5 G#5 B5, the last held a little
    write("BITON", bit_voice([(0.0, 0.05, note("E5")), (0.06, 0.05, note("G#5")), (0.12, 0.12, note("B5"))], 0.0), 0.45)
