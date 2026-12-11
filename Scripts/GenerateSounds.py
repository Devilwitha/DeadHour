"""
Synthesizes Dead Hour's creature and player sounds (none of the asset packs has any voices).

    python Scripts/GenerateSounds.py            -> Saved/GeneratedAudio/*.wav

Run it with a normal Python that has numpy (not the editor's). Scripts/SetupAssets.py then imports
the WAVs into /Game/DeadHour/Audio/Generated. Everything is seeded by the file name, so the same
files come out every time. Our own synthesis: no licence attached.

The voices are a source-filter model:
  - a glottal pulse train (jittered pitch contour, shimmer, period doubling for the growl),
  - rasp: noise pulsed by the glottis, plus breath noise,
  - a vocal tract: formant resonances (vowel shapes that move over time), applied per STFT frame,
  - drive (tanh), a little room, an envelope.
"""

import math
import os
import sys
import wave
import zlib

import numpy as np

SR = 44100
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Saved", "GeneratedAudio")

# vowel formants (Hz) of an adult male tract; creatures scale them by their size
VOWELS = {
    "uh": (600, 1170, 2400, 3300),
    "ah": (730, 1090, 2440, 3400),
    "oh": (450, 800, 2830, 3300),
    "oo": (300, 870, 2240, 3200),
    "ae": (660, 1720, 2410, 3400),
    "er": (490, 1350, 1690, 3200),
    "ee": (270, 2290, 3010, 3700),
    "eh": (530, 1840, 2480, 3500),
}


def rng_for(name):
    return np.random.default_rng(zlib.crc32(name.encode()))


def smooth_noise(rng, n, rate_hz, amount=1.0):
    """Random wobble with about rate_hz changes per second, roughly -1..1."""
    points = max(2, int(n / SR * rate_hz) + 2)
    knots = rng.uniform(-1.0, 1.0, points)
    x = np.linspace(0, points - 1, n)
    # cosine interpolation between knots
    i = np.floor(x).astype(int)
    i = np.minimum(i, points - 2)
    t = x - i
    t = (1 - np.cos(t * math.pi)) * 0.5
    return (knots[i] * (1 - t) + knots[i + 1] * t) * amount


def contour(n, points):
    """Piecewise-linear curve through (time 0..1, value) points."""
    xs = np.array([p[0] for p in points]) * (n - 1)
    ys = np.array([p[1] for p in points])
    return np.interp(np.arange(n), xs, ys)


def vowel_track(n, vowels, scale):
    """Formant frequencies over time: a list of (time 0..1, vowel name)."""
    tracks = []
    for k in range(4):
        pts = [(t, VOWELS[v][k] * scale) for t, v in vowels]
        tracks.append(contour(n, pts))
    return np.stack(tracks)  # (4, n)


def glottal(rng, f0, jitter=0.06, shimmer=0.15, doubling=0.0, rough=0.0, rough_rate=32.0, tilt=1.15):
    """Band-limited pulse train following f0 (per sample)."""
    n = len(f0)
    f = f0 * (1.0 + smooth_noise(rng, n, 45.0, jitter))
    phase = np.cumsum(2.0 * math.pi * f / SR)
    out = np.zeros(n)
    nyq = SR * 0.5
    for k in range(1, 90):
        mask = (k * f) < nyq * 0.92
        if not mask.any():
            break
        out += np.where(mask, np.sin(k * phase) / (k ** tilt), 0.0)
    # period doubling: every other pulse weaker -> f0/2 undertone (growl, vocal fry)
    if doubling > 0:
        out *= 1.0 + doubling * np.sin(phase * 0.5)
    # shimmer and roughness (fast amplitude flutter)
    amp = 1.0 + smooth_noise(rng, n, 25.0, shimmer)
    if rough > 0:
        amp *= 1.0 - rough * (0.5 + 0.5 * np.sin(np.cumsum(2 * math.pi * (rough_rate + smooth_noise(rng, n, 8.0, 6.0)) / SR)))
    return out * amp, phase


def rasp(rng, phase, n, sharp=4.0):
    """Noise that comes in bursts with each glottal pulse (a torn, wet throat)."""
    gate = np.maximum(0.0, np.sin(phase)) ** sharp
    return rng.standard_normal(n) * (0.25 + 0.75 * gate)


def formant_filter(x, formants, bandwidths, gains, tilt_db=0.0):
    """Applies time-varying resonances per STFT frame (1024, hop 256, Hann)."""
    n = len(x)
    size, hop = 1024, 256
    pad = np.concatenate([np.zeros(size), x, np.zeros(size)])
    win = np.hanning(size)
    frames = (len(pad) - size) // hop + 1
    freqs = np.fft.rfftfreq(size, 1.0 / SR)
    out = np.zeros(len(pad))
    norm = np.zeros(len(pad))
    for fi in range(frames):
        s = fi * hop
        center = min(max(s + size // 2 - size, 0), n - 1)
        seg = pad[s:s + size] * win
        spec = np.fft.rfft(seg)
        env = np.full(freqs.shape, 0.035)
        for k in range(formants.shape[0]):
            fc = formants[k, center]
            bw = bandwidths[k]
            env += gains[k] / (1.0 + ((freqs - fc) / (bw * 0.5)) ** 2)
        if tilt_db:
            env *= (1.0 + freqs / 1000.0) ** (tilt_db / 6.0)
        out[s:s + size] += np.fft.irfft(spec * env, size) * win
        norm[s:s + size] += win * win
    out = out / np.maximum(norm, 1e-3)
    return out[size:size + n]


def spectral(x, low=None, high=None):
    """Zero-phase high / low pass by an FFT mask with soft edges."""
    n = len(x)
    spec = np.fft.rfft(x)
    f = np.fft.rfftfreq(n, 1.0 / SR)
    g = np.ones_like(f)
    if low:
        g *= 1.0 / (1.0 + (low / np.maximum(f, 1.0)) ** 4)
    if high:
        g *= 1.0 / (1.0 + (f / high) ** 4)
    return np.fft.irfft(spec * g, n)


def drive(x, amount):
    if amount <= 0:
        return x
    peak = np.max(np.abs(x)) + 1e-9
    y = np.tanh(amount * x / peak)
    return y / np.tanh(amount)


def envelope(n, attack, release, shape=None):
    t = np.arange(n) / SR
    dur = n / SR
    a = np.clip(t / max(attack, 1e-3), 0, 1) ** 0.7
    r = np.clip((dur - t) / max(release, 1e-3), 0, 1) ** 1.3
    env = a * r
    if shape is not None:
        env *= shape
    return env


def room(rng, x, length=0.45, wet=0.15, high=3500.0):
    """A small, dark room: convolution with decaying noise."""
    n_ir = int(length * SR)
    t = np.arange(n_ir) / SR
    ir = rng.standard_normal(n_ir) * np.exp(-t / (length * 0.28))
    ir = spectral(ir, low=150.0, high=high)
    ir /= np.sqrt(np.sum(ir ** 2)) + 1e-9
    size = 1 << int(math.ceil(math.log2(len(x) + n_ir)))
    y = np.fft.irfft(np.fft.rfft(x, size) * np.fft.rfft(ir, size), size)[:len(x) + n_ir]
    dry = np.concatenate([x, np.zeros(n_ir)])
    return dry * (1 - wet) + y * wet * (np.max(np.abs(dry)) / (np.max(np.abs(y)) + 1e-9))


def bubbles(rng, n, count, lo=180.0, hi=650.0, level=0.4, start=0.0, end=1.0):
    """Wet gurgle: short rising chirps scattered over the sound."""
    out = np.zeros(n)
    for _ in range(count):
        at = int(rng.uniform(start, end) * n)
        dur = int(rng.uniform(0.015, 0.05) * SR)
        if at + dur >= n:
            continue
        t = np.arange(dur) / SR
        f = rng.uniform(lo, hi) * (1 + 3.0 * t / (dur / SR))
        ph = np.cumsum(2 * math.pi * f / SR)
        out[at:at + dur] += np.sin(ph) * np.exp(-t / (dur / SR * 0.35)) * rng.uniform(0.4, 1.0)
    return out * level


def finish(x, peak_db=-1.0):
    x = x - np.mean(x)
    peak = np.max(np.abs(x)) + 1e-9
    x = x / peak * (10 ** (peak_db / 20.0))
    # 3 ms fades: no clicks at the ends
    fade = int(0.003 * SR)
    x[:fade] *= np.linspace(0, 1, fade)
    x[-fade:] *= np.linspace(1, 0, fade)
    return x


def voice(rng, dur, f0_points, vowels, scale=1.0, breath=0.25, rasp_amt=0.35, jitter=0.06, shimmer=0.15,
          doubling=0.0, rough=0.0, rough_rate=32.0, drive_amt=1.5, attack=0.05, release=0.25, env_shape=None,
          bw=(110, 140, 200, 260), gains=(1.0, 0.75, 0.45, 0.25), tilt=1.15, high=7500.0, low=70.0,
          wobble=0.0, grit=0.25):
    n = int(dur * SR)
    f0 = contour(n, f0_points)
    src, phase = glottal(rng, f0, jitter, shimmer, doubling, rough, rough_rate, tilt)
    src /= np.max(np.abs(src)) + 1e-9
    noise = rasp(rng, phase, n) * rasp_amt + rng.standard_normal(n) * breath
    x = src * (1.0 - 0.5 * breath) + noise
    forms = vowel_track(n, vowels, scale)
    if wobble:
        forms = forms * (1.0 + smooth_noise(rng, n, 9.0, wobble))
    bws = np.array(bw) * (0.8 + 0.4 * scale)
    x = formant_filter(x, forms, bws, gains)
    if grit > 0:
        # a torn throat: rasp in the upper mids, riding on the glottal pulses
        g = spectral(rasp(rng, phase, n, 6.0), low=1500.0, high=5000.0)
        g *= np.sqrt(np.mean(x ** 2)) / (np.sqrt(np.mean(g ** 2)) + 1e-9)
        x = x + g * grit
    x = drive(x, drive_amt)
    x = spectral(x, low=low, high=high)
    return x * envelope(n, attack, release, env_shape)


def layer(*parts):
    n = max(len(p) for p in parts)
    out = np.zeros(n)
    for p in parts:
        out[:len(p)] += p
    return out


# ---------------------------------------------------------------------------- the sounds

def zombie_moan(name):
    r = rng_for(name)
    dur = r.uniform(1.3, 2.4)
    base = r.uniform(68, 105)
    peak = base * r.uniform(1.15, 1.45)
    vow = [(0.0, r.choice(["uh", "er", "oh"])), (r.uniform(0.3, 0.5), r.choice(["ah", "uh", "oh"])), (1.0, r.choice(["oo", "uh", "oh"]))]
    x = voice(r, dur, [(0, base * 0.9), (r.uniform(0.25, 0.45), peak), (0.8, base), (1, base * 0.75)], vow,
              scale=r.uniform(0.82, 0.95), breath=0.18, rasp_amt=r.uniform(0.3, 0.5), jitter=0.07, shimmer=0.2,
              doubling=r.uniform(0.2, 0.5), rough=r.uniform(0.15, 0.35), drive_amt=r.uniform(1.2, 2.2),
              attack=r.uniform(0.12, 0.3), release=r.uniform(0.4, 0.8), wobble=0.04, grit=r.uniform(0.15, 0.3))
    x = layer(x, bubbles(r, len(x), r.integers(2, 7), level=0.25))
    return room(r, x, 0.5, 0.12)


def zombie_growl(name):
    """Aggressive growl while it runs at you."""
    r = rng_for(name)
    dur = r.uniform(0.7, 1.3)
    base = r.uniform(85, 135)
    x = voice(r, dur, [(0, base), (0.3, base * r.uniform(1.2, 1.5)), (1, base * 0.85)],
              [(0.0, "ah"), (0.5, r.choice(["ae", "ah", "uh"])), (1.0, "uh")],
              scale=r.uniform(0.85, 0.98), breath=0.3, rasp_amt=0.7, jitter=0.1, shimmer=0.25,
              doubling=r.uniform(0.5, 0.85), rough=r.uniform(0.35, 0.6), rough_rate=r.uniform(25, 45),
              drive_amt=r.uniform(2.5, 4.0), attack=0.04, release=0.25, wobble=0.06, grit=r.uniform(0.4, 0.6))
    return room(r, x, 0.4, 0.1)


def zombie_attack(name):
    """The bark of a swing: 'hagh!'"""
    r = rng_for(name)
    dur = r.uniform(0.35, 0.6)
    top = r.uniform(170, 260)
    x = voice(r, dur, [(0, top * 1.1), (0.25, top), (1, top * 0.55)],
              [(0.0, "ae"), (0.4, "ah"), (1.0, "uh")],
              scale=r.uniform(0.88, 1.0), breath=0.45, rasp_amt=0.85, jitter=0.12, shimmer=0.3,
              doubling=r.uniform(0.3, 0.7), rough=0.4, drive_amt=r.uniform(3.5, 5.0),
              attack=0.012, release=0.18, grit=r.uniform(0.45, 0.65))
    return room(r, x, 0.35, 0.1)


def zombie_pain(name):
    r = rng_for(name)
    dur = r.uniform(0.28, 0.55)
    top = r.uniform(150, 230)
    x = voice(r, dur, [(0, top * 0.8), (0.15, top), (1, top * 0.6)],
              [(0.0, r.choice(["uh", "eh"])), (1.0, r.choice(["uh", "er"]))],
              scale=r.uniform(0.88, 1.0), breath=0.35, rasp_amt=0.6, jitter=0.1, shimmer=0.25,
              doubling=r.uniform(0.2, 0.5), rough=0.3, drive_amt=r.uniform(2.5, 3.5),
              attack=0.01, release=0.15, grit=0.4)
    return room(r, x, 0.3, 0.08)


def zombie_death(name):
    r = rng_for(name)
    dur = r.uniform(1.1, 1.8)
    top = r.uniform(110, 160)
    shape = contour(int(dur * SR), [(0, 1.0), (0.35, 0.9), (0.75, 0.45), (1, 0.2)])
    x = voice(r, dur, [(0, top), (0.2, top * 1.15), (1, top * 0.4)],
              [(0.0, "ah"), (0.5, "uh"), (1.0, "oo")],
              scale=r.uniform(0.85, 0.97), breath=0.3, rasp_amt=0.6, jitter=0.12, shimmer=0.3,
              doubling=0.5, rough=0.4, drive_amt=2.5, attack=0.03, release=0.6, env_shape=shape, wobble=0.08, grit=0.35)
    x = layer(x, bubbles(r, len(x), r.integers(8, 16), level=0.45, start=0.35, end=0.95))
    # the last breath out
    n = int(0.6 * SR)
    sigh = spectral(r.standard_normal(n), low=300, high=1800) * envelope(n, 0.15, 0.4) * 0.25
    x = layer(x, np.concatenate([np.zeros(int(len(x) * 0.7)), sigh]))
    return room(r, x, 0.5, 0.12)


def zombie_scream(name):
    """The screamer calling the horde: shrill, layered, long."""
    r = rng_for(name)
    dur = r.uniform(1.6, 2.2)
    top = r.uniform(420, 620)
    n = int(dur * SR)
    vib = 1.0 + 0.04 * np.sin(np.cumsum(2 * math.pi * r.uniform(5.0, 7.5) / SR * np.ones(n)))
    parts = []
    for i, detune in enumerate((1.0, 1.013, 0.988)):
        rr = rng_for(name + str(i))
        x = voice(rr, dur, [(0, top * 0.7 * detune), (0.15, top * detune), (0.8, top * 0.95 * detune), (1, top * 0.6 * detune)],
                  [(0.0, "ae"), (0.3, "ee"), (0.8, "ae"), (1.0, "ah")],
                  scale=1.05, breath=0.4, rasp_amt=0.6, jitter=0.05, shimmer=0.2, doubling=0.15, rough=0.2,
                  drive_amt=4.0, attack=0.08, release=0.45, tilt=0.9, high=9000, grit=0.45)
        parts.append(x * (vib[:len(x)] if i == 0 else 1.0))
    return room(r, layer(*parts), 0.9, 0.22, high=6000)


def boss_roar(name):
    """Behemoth: a huge, low roar."""
    r = rng_for(name)
    dur = r.uniform(2.0, 2.8)
    base = r.uniform(48, 62)
    shape = contour(int(dur * SR), [(0, 0.3), (0.2, 1.0), (0.7, 0.9), (1, 0.4)])
    a = voice(r, dur, [(0, base), (0.25, base * 1.5), (0.75, base * 1.3), (1, base * 0.8)],
              [(0.0, "oh"), (0.3, "ah"), (0.8, "ah"), (1.0, "oh")],
              scale=0.66, breath=0.35, rasp_amt=0.8, jitter=0.1, shimmer=0.3, doubling=0.8, rough=0.55,
              rough_rate=22, drive_amt=4.0, attack=0.15, release=0.7, env_shape=shape, low=35, high=5500, grit=0.35)
    b = voice(rng_for(name + "b"), dur, [(0, base * 2), (0.25, base * 2.9), (1, base * 1.6)],
              [(0.0, "ah"), (1.0, "uh")], scale=0.75, breath=0.5, rasp_amt=0.9, doubling=0.6, rough=0.5,
              drive_amt=5.0, attack=0.2, release=0.6, env_shape=shape)
    n = len(a)
    sub = np.sin(np.cumsum(2 * math.pi * contour(n, [(0, 40), (0.3, 52), (1, 36)]) / SR)) * envelope(n, 0.2, 0.8, shape) * 0.5
    return room(r, layer(a, b * 0.45, sub), 1.0, 0.2, high=3000)


def matriarch_shriek(name):
    r = rng_for(name)
    dur = r.uniform(1.6, 2.2)
    top = r.uniform(300, 420)
    hi = voice(r, dur, [(0, top * 0.8), (0.2, top), (0.85, top * 1.1), (1, top * 0.7)],
               [(0.0, "eh"), (0.4, "ee"), (1.0, "ae")], scale=1.0, breath=0.45, rasp_amt=0.7, jitter=0.07,
               shimmer=0.25, doubling=0.3, rough=0.3, drive_amt=4.5, attack=0.08, release=0.5, tilt=0.95, high=8500, grit=0.5)
    lo = voice(rng_for(name + "lo"), dur, [(0, 80), (0.3, 105), (1, 70)], [(0.0, "uh"), (1.0, "oh")],
               scale=0.75, breath=0.3, rasp_amt=0.8, doubling=0.7, rough=0.5, drive_amt=3.5, attack=0.1, release=0.6)
    return room(r, layer(hi, lo * 0.6), 0.9, 0.2, high=5500)


def spitter_hack(name):
    """A wet, hacking cough before it spits."""
    r = rng_for(name)
    parts = []
    t = 0.0
    for i in range(r.integers(2, 4)):
        d = r.uniform(0.12, 0.22)
        x = voice(rng_for(name + str(i)), d, [(0, r.uniform(140, 200)), (1, r.uniform(100, 140))],
                  [(0.0, "ah"), (1.0, "uh")], scale=0.95, breath=0.9, rasp_amt=1.0, jitter=0.15,
                  doubling=0.6, rough=0.5, drive_amt=4.0, attack=0.005, release=0.08)
        parts.append(np.concatenate([np.zeros(int(t * SR)), x]))
        t += d + r.uniform(0.04, 0.09)
    x = layer(*parts)
    x = layer(x, bubbles(r, len(x) + int(0.2 * SR), 14, lo=250, hi=900, level=0.5))
    return room(r, x, 0.3, 0.1)


def horde_siren(name):
    """Midnight: a far-off air-raid siren over the moaning city."""
    r = rng_for(name)
    dur = 9.0
    n = int(dur * SR)
    f = contour(n, [(0, 160), (0.3, 520), (0.5, 540), (0.85, 200), (1, 150)])
    f = f * (1.0 + 0.004 * np.sin(np.arange(n) / SR * 2 * math.pi * 0.7))
    ph = np.cumsum(2 * math.pi * f / SR)
    tone = np.zeros(n)
    for k, a in ((1, 1.0), (2, 0.45), (3, 0.3), (4, 0.15), (5, 0.1)):
        tone += a * np.sin(k * ph)
    tone = drive(tone, 1.6)
    # the rotor makes it pulse a little, distance takes the top off
    tone *= 0.8 + 0.2 * np.sin(np.arange(n) / SR * 2 * math.pi * 3.1)
    tone = spectral(tone, low=120, high=2200)
    tone *= envelope(n, 1.2, 1.8, contour(n, [(0, 0.6), (0.3, 1.0), (0.6, 1.0), (1, 0.5)]))
    # the horde under it, far away
    crowd = np.zeros(n)
    for i in range(14):
        m = zombie_moan(name + "crowd" + str(i))
        at = int(r.uniform(0.2, 0.75) * n)
        m = m[: max(0, min(len(m), n - at))]
        crowd[at:at + len(m)] += m * r.uniform(0.3, 0.7)
    crowd = spectral(crowd, low=90, high=1400)
    crowd /= np.max(np.abs(crowd)) + 1e-9
    return room(r, layer(tone, crowd * 0.3), 2.2, 0.35, high=2000)


def player_hurt(name):
    r = rng_for(name)
    dur = r.uniform(0.22, 0.38)
    top = r.uniform(125, 165)
    x = voice(r, dur, [(0, top * 0.9), (0.2, top * 1.1), (1, top * 0.75)],
              [(0.0, "uh"), (1.0, r.choice(["uh", "er"]))], scale=1.0, breath=0.45, rasp_amt=0.15,
              jitter=0.04, shimmer=0.1, doubling=0.1, rough=0.05, drive_amt=1.6, attack=0.008, release=0.12,
              high=5000, low=90, grit=0.06)
    return room(r, x, 0.25, 0.06)


def heartbeat(name):
    """One 'lub-dub' (the game repeats it faster the less health is left)."""
    r = rng_for(name)
    n = int(0.75 * SR)
    t = np.arange(n) / SR
    out = np.zeros(n)
    for at, f, a in ((0.0, 52.0, 1.0), (0.17, 64.0, 0.7)):
        tt = np.clip(t - at, 0, None)
        on = t >= at
        thump = np.sin(2 * math.pi * f * tt * (1 - 0.25 * tt)) * np.exp(-tt / 0.06) * on
        click = spectral(r.standard_normal(n), low=60, high=400) * np.exp(-tt / 0.012) * on * 0.25
        out += (thump + click) * a
    return finish(out, -2.0)


def breath(name):
    """Out of breath: one inhale and exhale."""
    r = rng_for(name)
    parts = []
    for i, (d, lo, hi, gain) in enumerate(((0.55, 500, 2600, 0.7), (0.7, 300, 1900, 1.0))):
        n = int(d * SR)
        x = r.standard_normal(n)
        forms = vowel_track(n, [(0.0, "uh" if i else "ah"), (1.0, "uh")], 1.0)
        x = formant_filter(x, forms, np.array((200, 250, 300, 350)), (1.0, 0.6, 0.3, 0.15))
        x = spectral(x, low=lo, high=hi) * envelope(n, d * 0.35, d * 0.55) * gain
        parts.append(np.concatenate([np.zeros(int(sum(len(p) for p in parts) + 0.05 * SR) if parts else 0), x]))
    return layer(*parts)


def levelup(name):
    """A bright rising chime."""
    n = int(1.3 * SR)
    t = np.arange(n) / SR
    out = np.zeros(n)
    for i, f in enumerate((523.25, 659.25, 783.99, 1046.5)):
        at = i * 0.09
        tt = np.clip(t - at, 0, None)
        on = t >= at
        for k, a in ((1, 1.0), (2.76, 0.25), (5.4, 0.1)):
            out += np.sin(2 * math.pi * f * k * tt) * a * np.exp(-tt / (0.5 / k ** 0.5)) * on
    return out


def killconfirm(name):
    """A dull, satisfying knock."""
    n = int(0.22 * SR)
    t = np.arange(n) / SR
    r = rng_for(name)
    out = np.sin(2 * math.pi * 190 * t) * np.exp(-t / 0.05) + np.sin(2 * math.pi * 1250 * t) * np.exp(-t / 0.018) * 0.35
    out += spectral(r.standard_normal(n), low=1500, high=6000) * np.exp(-t / 0.006) * 0.3
    return out


SOUNDS = (
    [("Zombie_Moan_%02d" % i, zombie_moan) for i in range(1, 9)]
    + [("Zombie_Growl_%02d" % i, zombie_growl) for i in range(1, 7)]
    + [("Zombie_Attack_%02d" % i, zombie_attack) for i in range(1, 7)]
    + [("Zombie_Pain_%02d" % i, zombie_pain) for i in range(1, 7)]
    + [("Zombie_Death_%02d" % i, zombie_death) for i in range(1, 7)]
    + [("Zombie_Scream_%02d" % i, zombie_scream) for i in range(1, 4)]
    + [("Boss_Roar_%02d" % i, boss_roar) for i in range(1, 4)]
    + [("Matriarch_Shriek_%02d" % i, matriarch_shriek) for i in range(1, 4)]
    + [("Spitter_Hack_%02d" % i, spitter_hack) for i in range(1, 4)]
    + [("Horde_Siren", horde_siren)]
    + [("Player_Hurt_%02d" % i, player_hurt) for i in range(1, 5)]
    + [("Player_Heartbeat", heartbeat)]
    + [("Player_Breath_%02d" % i, breath) for i in range(1, 3)]
    + [("UI_LevelUp", levelup), ("UI_KillConfirm", killconfirm)]
)


def write_wav(path, x):
    data = (np.clip(x, -1, 1) * 32767).astype("<i2").tobytes()
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(data)


def main():
    os.makedirs(OUT, exist_ok=True)
    only = sys.argv[1:]
    for name, fn in SOUNDS:
        if only and not any(o.lower() in name.lower() for o in only):
            continue
        x = finish(fn(name), -1.0 if not name.startswith("UI_") else -3.0)
        write_wav(os.path.join(OUT, name + ".wav"), x)
        print("%-22s %.2fs" % (name, len(x) / SR))


if __name__ == "__main__":
    main()
