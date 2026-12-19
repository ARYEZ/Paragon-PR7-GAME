# Makes every sound effect of the game from nothing but maths: thuds, whooshes, footsteps, powers, car engines, chimes.
# No recordings are used, so the results belong to the game and are kept in git (Content/PW/Sounds).
#
# Step 1, ordinary Python with numpy: writes wav files to Saved/Sounds (listen to them there)
#   python Tools/make_sounds.py
# Step 2, inside Unreal: brings them into the game
#   UnrealEditor-Cmd.exe ParagonWorld.uproject -run=pythonscript -script=Tools/import_sounds.py -EnablePlugins=PythonScriptPlugin
import os
import wave
import numpy as np

RATE = 44100
OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'Saved', 'Sounds')
rng = np.random.default_rng(7)


# ---- building blocks ----
def t(sec):
    return np.arange(int(sec * RATE)) / RATE


def decay(sec, tau, attack=0.001):
    x = t(sec)
    return np.exp(-x / tau) * np.clip(x / attack, 0, 1)


def hump(sec, peak, width):
    """A swell that rises and falls around a moment."""
    return np.exp(-((t(sec) - peak) / width) ** 2)


def band(x, lo, hi, soft=0.5):
    """Keeps the part of a sound between two pitches, with gentle edges."""
    f = np.maximum(np.fft.rfftfreq(len(x), 1 / RATE), 1e-3)
    o = np.log2(f)
    g = 1 / (1 + np.exp(-(o - np.log2(lo)) / (soft / 4))) / (1 + np.exp((o - np.log2(hi)) / (soft / 4)))
    return np.fft.irfft(np.fft.rfft(x) * g, len(x))


def noise(sec, lo=20, hi=20000, tilt=0.0):
    """Noise between two pitches. tilt -0.5 is like rain, -1 like rumble. Being made from a circle of waves, it loops."""
    n = int(sec * RATE)
    f = np.maximum(np.fft.rfftfreq(n, 1 / RATE), 1)
    s = (rng.normal(size=len(f)) + 1j * rng.normal(size=len(f))) * (f / 1000) ** tilt
    x = band(np.fft.irfft(s, n), lo, hi)
    return x / (np.std(x) + 1e-12) * 0.3


def sweep(sec, start, end, tau):
    """A tone that falls (or rises) from one pitch to another: the body of every thud."""
    x = t(sec)
    f = end + (start - end) * np.exp(-x / tau)
    return np.sin(2 * np.pi * np.cumsum(f) / RATE)


def moving_noise(sec, pitch, width=1.0):
    """Noise whose pitch moves along a curve: wind, cloth and whooshes."""
    x = noise(sec, 40, 16000)
    n, hop = 1024, 256
    w = np.hanning(n)
    pad = np.concatenate([np.zeros(n), x, np.zeros(n)])
    out = np.zeros(len(pad))
    f = np.maximum(np.fft.rfftfreq(n, 1 / RATE), 20)
    for i in range(0, len(pad) - n, hop):
        c = pitch(np.clip((i - n / 2) / RATE / sec, 0, 1))
        g = np.exp(-(np.log2(f / c) / width) ** 2) / np.sqrt(c / 500)
        out[i:i + n] += np.fft.irfft(np.fft.rfft(pad[i:i + n] * w) * g, n) * w
    return out[n:n + len(x)]


def bell(sec, pitch, tau, parts=((1, 1), (2.01, 0.5), (3.02, 0.22), (4.2, 0.1))):
    x = t(sec)
    return sum(a * np.sin(2 * np.pi * pitch * m * x) * np.exp(-x / (tau / m ** 0.7)) for m, a in parts) * np.clip(x / 0.003, 0, 1)


def grains(sec, count, spread, lo, hi, tau=0.006):
    """Lots of tiny clicks and scrapes: gravel, crunch, crackle."""
    out = np.zeros(int(sec * RATE))
    for _ in range(count):
        at = min(abs(rng.exponential(spread)), sec - 0.05)
        pitch = np.exp(rng.uniform(np.log(lo), np.log(hi)))
        g = noise(0.04, pitch * 0.6, pitch * 1.6) * decay(0.04, tau * rng.uniform(0.5, 2)) * rng.uniform(0.2, 1)
        i = int(at * RATE)
        out[i:i + len(g)] += g[:len(out) - i]
    return out


def metal(sec, base, tau, amount=8):
    """Armour and weapons: many unrelated ringing pitches."""
    x = t(sec)
    out = np.zeros(len(x))
    for _ in range(amount):
        p = base * rng.uniform(1, 6.5)
        out += np.sin(2 * np.pi * p * x + rng.uniform(0, 6)) * np.exp(-x / (tau * rng.uniform(0.4, 1.2))) * rng.uniform(0.3, 1) / amount ** 0.5
    return out * np.clip(x / 0.0008, 0, 1)


def mix(*parts):
    """Adds sounds together: each is a sound, or (sound, start in seconds, loudness)."""
    parts = [p if isinstance(p, tuple) else (p, 0, 1) for p in parts]
    n = max(int(s * RATE) + len(x) for x, s, _ in parts)
    out = np.zeros(n)
    for x, s, g in parts:
        i = int(s * RATE)
        out[i:i + len(x)] += x * g
    return out


def punch(x, drive=2.0):
    """Squashes the loudest part, which is what makes a thud feel hard."""
    x = x / (np.max(np.abs(x)) + 1e-9)
    return np.tanh(x * drive) / np.tanh(drive)


def street(x, amount=0.15, sec=0.7, tone=2500):
    """The sound coming back off the buildings."""
    tail = noise(sec, 150, tone) * np.exp(-t(sec) / (sec / 4)) * np.clip(t(sec) / 0.02, 0, 1)
    n = len(x) + len(tail)
    wet = np.fft.irfft(np.fft.rfft(x, n) * np.fft.rfft(tail, n), n)
    wet *= np.max(np.abs(x)) / (np.max(np.abs(wet)) + 1e-9)
    out = np.zeros(n)
    out[:len(x)] = x
    return out + wet * amount


SOUNDS = {}


def heard(x):
    """How loud the loudest eighth of a second is to the ear, which hardly hears deep bass (A-weighting), in decibels."""
    f = np.maximum(np.fft.rfftfreq(len(x), 1 / RATE), 1)
    a = 12194 ** 2 * f ** 4 / ((f ** 2 + 20.6 ** 2) * np.sqrt((f ** 2 + 107.7 ** 2) * (f ** 2 + 737.9 ** 2)) * (f ** 2 + 12194 ** 2)) * 1.26
    y = np.fft.irfft(np.fft.rfft(x) * a, len(x)) ** 2
    n = RATE // 8
    return 10 * np.log10(np.max(np.convolve(np.pad(y, (0, n)), np.ones(n) / n)) + 1e-12)


def save(name, x, level=-17.0, loop=False):
    """level is how loud it is to the ear: every sound comes out alike, and the game's own table sets who is louder."""
    x = np.asarray(x, float)
    x = x - np.mean(x)
    if not loop:
        # Small speakers have no deep bass, so a thud may not live on that alone.
        f = np.maximum(np.fft.rfftfreq(len(x), 1 / RATE), 1e-3)
        x = np.fft.irfft(np.fft.rfft(x) * (0.3 + 0.7 / (1 + (170 / f) ** 2)), len(x))
        x = band(x, 30, 17000)
        quiet = np.nonzero(np.abs(x) > np.max(np.abs(x)) * 0.003)[0]
        x = x[:quiet[-1] + 1]
        k = min(len(x) // 4, int(0.02 * RATE))
        x[-k:] *= np.linspace(1, 0, k)
        x[:32] *= np.linspace(0, 1, 32)
    for _ in range(6):
        x = x * 10 ** ((level - heard(x)) / 20)
        over = np.abs(x) > 0.7
        x[over] = np.sign(x[over]) * (0.7 + 0.25 * np.tanh((np.abs(x[over]) - 0.7) / 0.25))  # rounds off what would clip
    SOUNDS[name] = x
    with wave.open(os.path.join(OUT, name + '.wav'), 'wb') as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes((np.clip(x, -1, 1) * 32767).astype('<i2').tobytes())


def make():
    # ---- feet ----
    for i in range(5):
        p = rng.uniform(0.88, 1.14)
        heel = sweep(0.09, 170 * p, 75 * p, 0.015) * decay(0.09, 0.02) * 0.9 + noise(0.09, 350, 2600) * decay(0.09, 0.011) * 1.1
        toe = noise(0.08, 600, 4200) * decay(0.08, 0.010, 0.003) * 0.5
        grit = noise(0.14, 3000, 9000) * decay(0.14, 0.03, 0.01) * 0.12
        save('Step_%d' % (i + 1), street(mix(heel, (toe, rng.uniform(0.045, 0.065), 1), (grit, 0.02, 1)), 0.05, 0.3))
    for i in range(2):
        save('StepGiant_%d' % (i + 1), street(mix(punch(sweep(0.5, 95, 34, 0.05) * decay(0.5, 0.12)), (noise(0.4, 80, 900, -0.5) * decay(0.4, 0.06), 0, 0.8), (grains(0.6, 30, 0.12, 600, 4000), 0.03, 0.5)), 0.2, 0.9, 1200))
    save('Land', street(mix(punch(sweep(0.22, 150, 55, 0.03) * decay(0.22, 0.05)), (noise(0.2, 250, 2400) * decay(0.2, 0.025), 0, 0.8), (moving_noise(0.25, lambda a: 900 - 400 * a) * decay(0.25, 0.06), 0, 0.5)), 0.08, 0.4))
    save('LandHard', street(mix(punch(sweep(0.9, 110, 32, 0.07) * decay(0.9, 0.2), 3), (noise(0.5, 100, 2500, -0.4) * decay(0.5, 0.06), 0, 1.0), (grains(1.1, 70, 0.2, 700, 6000), 0.02, 0.8)), 0.25, 1.1, 1800))

    # ---- moving through the air ----
    for i in range(2):
        p = rng.uniform(0.9, 1.15)
        save('Swing_%d' % (i + 1), moving_noise(0.3, lambda a: p * (500 + 1500 * np.sin(np.pi * a)), 0.8) * hump(0.3, 0.14, 0.06))
    save('TakeOff', mix(moving_noise(0.9, lambda a: 250 + 1400 * a ** 0.6, 1.0) * hump(0.9, 0.25, 0.2), (sweep(0.5, 60, 130, 0.2) * hump(0.5, 0.12, 0.1), 0, 0.12)))
    sec = 8.0
    x = t(sec)
    gust = 1 + 0.25 * np.sin(2 * np.pi * x / sec * 3) + 0.18 * np.sin(2 * np.pi * x / sec * 7 + 1)
    save('WindLoop', noise(sec, 120, 900, -0.5) * gust + noise(sec, 900, 4500, -0.7) * 0.35 * gust ** 2, -23.0, True)

    # ---- blows ----
    for i in range(3):
        p = rng.uniform(0.9, 1.15)
        save('Hit_%d' % (i + 1), street(mix(punch(sweep(0.16, 230 * p, 85 * p, 0.02) * decay(0.16, 0.035)), (noise(0.12, 900 * p, 5000) * decay(0.12, 0.009), 0, 1.0), (noise(0.16, 250, 1100) * decay(0.16, 0.03), 0, 0.6)), 0.08, 0.35))
        save('HitHeavy_%d' % (i + 1), street(mix(punch(sweep(0.5, 170 * p, 42 * p, 0.04) * decay(0.5, 0.11), 3), (noise(0.2, 700 * p, 6000) * decay(0.2, 0.014), 0, 1.2), (noise(0.35, 180, 900) * decay(0.35, 0.06), 0, 0.8), (grains(0.3, 16, 0.035, 900, 4500), 0.004, 0.9)), 0.18, 0.6))
        thud = [(punch(sweep(0.25, 120 * p, 48, 0.03) * decay(0.25, 0.06)), s, g) for s, g in ((0, 1), (rng.uniform(0.13, 0.17), 0.5), (rng.uniform(0.27, 0.36), 0.25))]
        scrape = (noise(0.6, 400, 3000, -0.4) * hump(0.6, 0.2, 0.18), 0, 0.2)
        save('BodyFall_%d' % (i + 1), street(mix(*thud, scrape, (metal(0.5, 420 * p, 0.07), 0.01, 0.35), (metal(0.4, 610 * p, 0.05), thud[1][1], 0.25)), 0.12, 0.5))
    save('Slam', street(mix(punch(sweep(1.6, 85, 24, 0.12) * decay(1.6, 0.42), 3.5), (noise(1.2, 60, 1600, -0.6) * decay(1.2, 0.2), 0, 1.2), (noise(0.3, 1500, 7000) * decay(0.3, 0.02), 0, 0.5), (grains(1.8, 150, 0.4, 500, 5500), 0.05, 0.8)), 0.35, 1.6, 1400))

    # ---- the mind powers ----
    def psi(sec, a, b, tau, wobble=9.0, depth=0.04):
        x = t(sec)
        f = (b + (a - b) * np.exp(-x / tau)) * (1 + depth * np.sin(2 * np.pi * wobble * x))
        ph = 2 * np.pi * np.cumsum(f) / RATE
        return np.sin(ph + 1.6 * np.sin(ph * 1.5) * np.exp(-x / tau)) + 0.4 * np.sin(ph * 2.01) + 0.2 * np.sin(ph * 2.99)
    for i in range(2):
        p = 1 + 0.07 * i
        save('PsiCast_%d' % (i + 1), street(mix(psi(0.4, 380 * p, 1150 * p, 0.09) * decay(0.4, 0.09, 0.006), (moving_noise(0.4, lambda a: 900 + 3500 * a, 0.7) * hump(0.4, 0.08, 0.06), 0, 1.6)), 0.15, 0.6, 5000))
        save('PsiHit_%d' % (i + 1), street(mix(psi(0.45, 1300 * p, 190 * p, 0.06, 23, 0.1) * decay(0.45, 0.09), (punch(sweep(0.3, 190, 60, 0.03) * decay(0.3, 0.06)), 0, 1.2), (noise(0.2, 1500, 7000) * decay(0.2, 0.015), 0, 0.8)), 0.18, 0.6, 4000))
    x = t(0.65)
    buzz = sum(np.sign(np.sin(2 * np.pi * f * x + 2 * np.sin(2 * np.pi * 31 * x))) for f in (174, 176.5, 262))
    save('PsiBeam', street(mix(band(buzz, 300, 3500) * hump(0.65, 0.16, 0.16) * 0.3, psi(0.65, 900, 520, 0.2, 14) * hump(0.65, 0.14, 0.14) * 0.6, (noise(0.65, 2500, 9000) * hump(0.65, 0.1, 0.1), 0, 0.6)), 0.2, 0.7, 5000))
    save('PsiBurst', street(mix((moving_noise(0.16, lambda a: 400 + 3000 * a, 0.7) * t(0.16) / 0.16, 0, 1.0), (punch(sweep(1.0, 150, 30, 0.08) * decay(1.0, 0.24), 3), 0.1, 1.1), (psi(0.8, 900, 130, 0.12, 17, 0.07) * decay(0.8, 0.18), 0.1, 0.6), (moving_noise(0.9, lambda a: 2600 - 2200 * a ** 0.5, 1.0) * decay(0.9, 0.2), 0.1, 1.4)), 0.3, 1.2, 3000))
    save('PsiStorm', street(mix((psi(1.4, 1500, 70, 0.25, 11, 0.08) * decay(1.4, 0.35), 0, 0.7), (punch(sweep(1.4, 110, 26, 0.1) * decay(1.4, 0.4), 3), 0.05, 1.2), (noise(1.2, 900, 8000) * decay(1.2, 0.08) + grains(1.2, 60, 0.3, 1500, 8000), 0.04, 0.7)), 0.4, 1.8, 3500))
    save('PsiHold', street(mix(psi(0.9, 640, 300, 0.3, 6, 0.06) * hump(0.9, 0.22, 0.2), (psi(0.9, 320, 150, 0.3, 6, 0.06) * hump(0.9, 0.3, 0.25), 0, 0.8)), 0.3, 1.0, 3000))
    save('Heal', street(mix(*[(bell(1.0, f, 0.28), 0.09 * i, 0.7) for i, f in enumerate((523, 659, 784, 1047))], (noise(1.1, 5000, 11000) * hump(1.1, 0.4, 0.25), 0, 0.08)), 0.35, 1.2, 6000))
    save('Shield', street(mix((psi(1.0, 110, 220, 0.18, 5, 0.02) * hump(1.0, 0.25, 0.22), 0, 0.8), (bell(1.0, 987, 0.35, ((1, 1), (2.76, 0.5), (5.4, 0.25))), 0.16, 0.5)), 0.3, 1.0, 5000))
    save('Buff', street(mix((psi(0.8, 260, 780, 0.25, 8, 0.02) * hump(0.8, 0.28, 0.18), 0, 0.6), (noise(0.8, 3000, 9000) * hump(0.8, 0.3, 0.16), 0, 0.15), (bell(0.8, 1175, 0.2), 0.3, 0.3)), 0.25, 0.9, 5000))
    save('Teleport', street(mix((psi(0.45, 180, 2400, 0.35, 20, 0.04) * (t(0.45) / 0.45) ** 2, 0, 0.6), (punch(sweep(0.4, 260, 60, 0.03) * decay(0.4, 0.07)), 0.43, 1.0), (noise(0.5, 1500, 9000) * decay(0.5, 0.05), 0.43, 0.9)), 0.3, 1.0, 5000))

    # ---- fire ----
    def crackle(sec, count, spread):
        return grains(sec, count, spread, 1200, 7000, 0.003)
    save('FireCast', street(mix((moving_noise(0.6, lambda a: 350 + 900 * np.sin(np.pi * min(1, a * 1.4)), 1.1) * hump(0.6, 0.13, 0.11), 0, 1.6), (crackle(0.5, 20, 0.12), 0.05, 0.6)), 0.12, 0.5))
    save('FireHit', street(mix((punch(sweep(0.6, 130, 38, 0.06) * decay(0.6, 0.14), 2.5), 0, 1.0), (noise(0.8, 120, 2200, -0.5) * decay(0.8, 0.15, 0.004), 0, 1.3), (crackle(1.0, 50, 0.25), 0.04, 0.8)), 0.2, 0.8))
    save('FireBurst', street(mix((moving_noise(1.3, lambda a: 1400 - 1100 * a ** 0.4, 1.3) * decay(1.3, 0.3, 0.05), 0, 1.8), (punch(sweep(1.2, 100, 28, 0.1) * decay(1.2, 0.3), 3), 0.02, 1.0), (crackle(1.4, 90, 0.4), 0.1, 0.8)), 0.3, 1.2))

    # ---- the other side ----
    for i in range(2):
        p = 1 + 0.12 * i
        save('EnemyShot_%d' % (i + 1), street(mix((sweep(0.22, 1900 * p, 260 * p, 0.035) * decay(0.22, 0.05), 0, 0.7), (noise(0.2, 800, 8000) * decay(0.2, 0.012), 0, 1.0), (punch(sweep(0.2, 160, 60, 0.02) * decay(0.2, 0.04)), 0, 0.7)), 0.2, 0.6))
    save('Spit', street(mix((moving_noise(0.35, lambda a: 1600 - 1200 * a, 0.5) * hump(0.35, 0.07, 0.05), 0, 1.5), (grains(0.35, 25, 0.06, 500, 2200, 0.01), 0.03, 1.0)), 0.08, 0.4))
    save('Mortar', street(mix((punch(sweep(0.6, 140, 45, 0.04) * decay(0.6, 0.12), 3), 0, 1.0), (noise(0.6, 150, 3000, -0.4) * decay(0.6, 0.07), 0, 1.0)), 0.3, 1.2, 1600))
    save('Break', street(mix((noise(0.25, 800, 6000) * decay(0.25, 0.02), 0, 0.8), (grains(0.9, 60, 0.18, 700, 5000), 0, 1.0), (metal(0.6, 500, 0.08), 0.01, 0.3)), 0.15, 0.6))

    # ---- rewards and buttons ----
    save('LevelUp', street(mix(*[(bell(1.8, f, 0.6), 0.1 * i, 0.6) for i, f in enumerate((392, 523, 659, 784, 1047))], (sum(bell(1.8, f, 0.8) for f in (523, 659, 784)), 0.5, 0.35), (noise(1.6, 5000, 12000) * hump(1.6, 0.7, 0.35), 0, 0.07)), 0.4, 1.8, 6000))
    save('MissionDone', street(mix((sum(bell(1.4, f, 0.45) for f in (392, 494, 587)), 0, 0.5), (sum(bell(1.8, f, 0.7) for f in (523, 659, 784, 1047)), 0.28, 0.5)), 0.35, 1.5, 5000))
    save('Pickup', mix((bell(0.4, 988, 0.1), 0, 0.7), (bell(0.5, 1319, 0.16), 0.07, 0.8)))
    save('Click', mix((bell(0.09, 1500, 0.012), 0, 0.6), (noise(0.03, 2000, 7000) * decay(0.03, 0.003), 0, 0.5)))
    buzzer = np.tanh(3 * np.sin(2 * np.pi * 150 * t(0.09))) * np.hanning(int(0.09 * RATE)) ** 0.3
    save('Deny', band(mix((buzzer, 0, 1), (buzzer, 0.12, 0.9)), 90, 1400))

    # ---- the city ----
    sec = 4.0  # everything repeats exactly after four seconds, so the joint cannot be heard
    x = t(sec)
    engine = np.zeros(len(x))
    for k in range(1, 26):
        engine += np.sin(2 * np.pi * 27.5 * k * x + rng.uniform(0, 6.28)) / k ** 0.9 * rng.uniform(0.4, 1) * (1 + 0.2 * np.sin(2 * np.pi * rng.integers(1, 9) / sec * x + rng.uniform(0, 6)))
    save('CarLoop', band(engine, 45, 700) / 3 + noise(sec, 250, 2200, -0.6) * 0.8, -23.0, True)
    for i, (a, b, sec) in enumerate(((415, 523, 0.38), (370, 466, 0.75))):
        x = t(sec)
        tone = sum(np.sin(2 * np.pi * a * k * x) / k + np.sin(2 * np.pi * b * k * x) / k for k in range(1, 9))
        edge = np.clip(x / 0.012, 0, 1) * np.clip((sec - x) / 0.05, 0, 1)
        save('Horn_%d' % (i + 1), street(band(np.tanh(tone) * edge, 300, 4200), 0.2, 0.9))

    # ---- the energy powers (last, so that the sounds above come out exactly as before) ----
    def zap(sec, a, b, tau, buzz=55):
        """An electric tone: a falling pitch with a fast rattle in it."""
        x = t(sec)
        ph = 2 * np.pi * np.cumsum(b + (a - b) * np.exp(-x / tau)) / RATE
        return np.tanh(1.8 * np.sin(ph + 0.9 * np.sin(2 * np.pi * buzz * x))) * (0.7 + 0.3 * np.sign(np.sin(2 * np.pi * buzz * 1.5 * x))) + 0.3 * np.sin(2.01 * ph)
    for i in range(2):
        p = 1 + 0.09 * i
        save('ArcCast_%d' % (i + 1), street(mix((band(zap(0.34, 2300 * p, 420 * p, 0.05), 250, 7000) * decay(0.34, 0.06), 0, 0.7), (punch(sweep(0.25, 210, 70, 0.025) * decay(0.25, 0.05)), 0, 0.9), (noise(0.2, 2500, 10000) * decay(0.2, 0.014), 0, 0.8)), 0.15, 0.6, 5500))
        save('ArcHit_%d' % (i + 1), street(mix((punch(sweep(0.4, 200 * p, 52, 0.035) * decay(0.4, 0.08), 3), 0, 1.1), (band(zap(0.4, 1500 * p, 160, 0.05, 83), 200, 6000) * decay(0.4, 0.07), 0, 0.5), (noise(0.25, 1200, 9000) * decay(0.25, 0.02), 0, 1.0), (grains(0.5, 26, 0.1, 2500, 9000, 0.003), 0.02, 0.7)), 0.2, 0.7, 4500))
    save('ArcCannon', street(mix((punch(sweep(0.7, 190, 36, 0.06) * decay(0.7, 0.15), 3.2), 0.03, 1.2), (band(zap(0.7, 1700, 130, 0.09, 47), 150, 6000) * decay(0.7, 0.14), 0.02, 0.7), (noise(0.4, 1500, 9000) * decay(0.4, 0.03), 0.03, 0.9), (moving_noise(0.6, lambda a: 2400 - 2000 * a ** 0.6, 0.9) * decay(0.6, 0.12), 0.03, 1.0)), 0.25, 0.9, 4000))
    save('ArcBlast', street(mix((punch(sweep(1.3, 140, 28, 0.09) * decay(1.3, 0.3), 3.5), 0, 1.2), (moving_noise(1.2, lambda a: 3200 - 2900 * a ** 0.4, 1.2) * decay(1.2, 0.22), 0, 1.6), (band(zap(0.9, 1300, 70, 0.12, 38), 120, 5000) * decay(0.9, 0.16), 0, 0.5), (grains(1.3, 80, 0.3, 2500, 9000, 0.003), 0.04, 0.8)), 0.35, 1.5, 3200))
    save('ArcWave', street(mix((moving_noise(0.9, lambda a: 500 + 3500 * np.sin(np.pi * min(1, a * 1.3)) ** 2, 0.9) * hump(0.9, 0.2, 0.17), 0, 2.0), (band(zap(0.8, 420, 1500, 0.2, 61), 250, 6000) * hump(0.8, 0.16, 0.14), 0, 0.45), (punch(sweep(0.7, 130, 40, 0.07) * decay(0.7, 0.15), 2.5), 0.04, 0.9)), 0.3, 1.0, 4500))
    x = t(1.5)
    part = x / 1.5
    rise = np.sin(2 * np.pi * np.cumsum(130 * 2 ** (part * 3.2)) / RATE + 1.2 * np.sin(2 * np.pi * np.cumsum(9 + 40 * part ** 2) / RATE))
    save('ArcCharge', mix(rise * part ** 1.5 * np.clip((1.5 - x) / 0.04, 0, 1) * 0.6, (moving_noise(1.5, lambda a: 400 * 2 ** (a * 4), 0.6) * part ** 2 * np.clip((1.5 - x) / 0.04, 0, 1), 0, 1.0), (grains(1.5, 40, 0.8, 3000, 9000, 0.003), 0, 0.35)))
    x = t(0.9)
    hum = sum(np.sign(np.sin(2 * np.pi * f * x + 1.5 * np.sin(2 * np.pi * 43 * x))) for f in (110, 111.7, 220.5, 331))
    save('ArcBeam', street(mix((punch(sweep(0.8, 220, 34, 0.05) * decay(0.8, 0.16), 3.5), 0, 1.2), (band(hum, 200, 5000) * decay(0.9, 0.2, 0.004), 0, 0.28), (noise(0.5, 2000, 11000) * decay(0.5, 0.035), 0, 1.1), (band(zap(0.9, 3200, 240, 0.12, 71), 250, 8000) * decay(0.9, 0.18), 0, 0.45)), 0.4, 1.6, 4500))
    save('ArcNova', street(mix((punch(sweep(2.4, 120, 22, 0.16) * decay(2.4, 0.65), 4), 0, 1.3), (moving_noise(2.2, lambda a: 4500 - 4200 * a ** 0.35, 1.3) * decay(2.2, 0.45), 0, 1.8), (band(zap(1.6, 2600, 50, 0.2, 33), 100, 6000) * decay(1.6, 0.3), 0, 0.5), (sum(bell(2.2, f, 0.9) for f in (392, 587, 784, 1175)), 0.06, 0.12), (grains(2.4, 160, 0.6, 2000, 9000, 0.003), 0.05, 0.8)), 0.45, 2.2, 3500))
    # A mission door: the steel shutter rolling up (slats rattling over a motor, a clunk as it stops), and going through it
    # (the heavy leaf thudding to behind the hero, the air of a closed place).
    motor = band(np.tanh(3 * np.sin(2 * np.pi * 58 * t(1.0) + 0.5 * np.sin(2 * np.pi * 116 * t(1.0)))), 50, 900) * hump(1.0, 0.45, 0.4)
    slats = sum(np.roll(grains(1.0, 26, 0.5, 600, 3800, 0.004), int(RATE * 0.031 * k)) for k in range(3)) * hump(1.0, 0.45, 0.42)
    save('Shutter', street(mix((motor, 0, 0.45), (slats, 0, 0.9), (metal(0.5, 260, 0.07), 0.9, 0.5), (punch(sweep(0.25, 120, 50, 0.03) * decay(0.25, 0.05)), 0.9, 0.7)), 0.2, 0.8, 4500))
    save('DoorThrough', street(mix((punch(sweep(0.7, 95, 30, 0.07) * decay(0.7, 0.16), 3), 0.12, 1.2), (metal(0.7, 170, 0.12), 0.13, 0.35), (moving_noise(0.9, lambda a: 900 - 650 * a, 0.9) * hump(0.9, 0.2, 0.25), 0, 0.5), (noise(1.4, 60, 500, -0.5) * decay(1.4, 0.45, 0.2), 0.15, 0.5)), 0.35, 1.4, 1400))


os.makedirs(OUT, exist_ok=True)
for old in os.listdir(OUT):
    if old.endswith('.wav'):
        os.remove(os.path.join(OUT, old))
make()
total = 0
for name, x in sorted(SOUNDS.items()):
    spec = np.abs(np.fft.rfft(x)) ** 2
    f = np.fft.rfftfreq(len(x), 1 / RATE)
    c = np.cumsum(spec) / np.sum(spec)
    top = np.argmax(np.abs(x)) / RATE
    total += len(x)
    print('%-14s %.2fs  peak %.2f at %.3fs  heard %.1f  half the energy below %5.0f Hz, nine tenths below %5.0f Hz' % (
        name, len(x) / RATE, np.max(np.abs(x)), top, heard(x), f[np.searchsorted(c, 0.5)], f[np.searchsorted(c, 0.9)]))
print(len(SOUNDS), 'sounds, %.1f MB' % (total * 2 / 1e6))
