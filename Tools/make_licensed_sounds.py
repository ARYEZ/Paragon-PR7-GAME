# Mixes heavier versions of some of the game's sounds from a bought sound library that is on this computer.
#
# The library's recordings are licensed to their buyer and are NOT part of this repository, and neither is anything this
# script makes from them: its output goes to Saved/SoundsLicensed and, in the game, to Content/PW/SoundsLicensed, both of
# which git ignores. The game uses such a sound in place of its own of the same name (see Core/PWSound.cpp) and is whole
# without them. This file only holds the recipes: which recordings go under which sound, how loud and when.
#
# Step 1, ordinary Python with numpy and soundfile, after Tools/make_sounds.py (our own sounds are layers too):
#   python Tools/make_licensed_sounds.py "<folder the library is in>"
#   A recipe whose recordings are not there is left out, and the game keeps its own sound for it.
# Step 2, inside Unreal, with the environment variable PW_SOUNDS set to Licensed:
#   UnrealEditor-Cmd.exe ParagonWorld.uproject -run=pythonscript -script=<full path>/Tools/import_sounds.py -EnablePlugins=PythonScriptPlugin
import os
import sys
import wave
import numpy as np
import soundfile as sf

RATE = 44100
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OURS = os.path.join(HERE, 'Saved', 'Sounds')
OUT = os.path.join(HERE, 'Saved', 'SoundsLicensed')


def own(name, gain=0.0, at=0.0, **more):
    """One of our own sounds (Saved/Sounds/<name>.wav) as a layer."""
    return dict(own=name, gain=gain, at=at, **more)


def lib(path, gain=0.0, at=0.0, **more):
    """A recording from the library. gain in decibels against the other layers, at = seconds before it starts.
    More: pitch (1.2 = higher and shorter), start (seconds skipped at its beginning), length, fade (seconds of fading
    out at the end), lo and hi (keeps only what lies between these pitches in Hz), front (start = its loudest moment
    minus this many seconds, so that blows land together)."""
    return dict(lib=path, gain=gain, at=at, **more)


# Each sound: its layers, and how much louder than our own version it may be to the ear (decibels).
# RECIPES_BEGIN
# The library here is Ghosthack's cinematic packs; the recordings were picked by measuring (how fast they start, how
# long they ring, how much of them is deep bass). Our own sound stays in each mix: it is what makes it electric.
SUB = 'Ghosthack - Cinematic Essentials - Sub Booms/Sub Booms/Ghosthack-CE_Sub Boom_%s.wav'
HIT = 'Ghosthack - Ultimate Cinematic Hits/Destruction Impacts/Ghosthack Impact - %s.wav'
IMPACT = 'Ghosthack - Cinematic Essentials - Impacts/Impacts/Ghosthack-CE_Impact_%s.wav'
DRY = 'Ghosthack - Cinematic Essentials - Whooshes/Dry/Ghosthack-CE_Whoosh_%s.wav'
WHOOSH = 'Ghosthack - Cinematic SFX Volume 3/Whooshes/Ghosthack-CSFX3_Whoosh_%s.wav'
RISER = 'Ghosthack - Ultimate Cinematic Hits/Short Risers/Ghosthack Riser - %s.wav'
SUCK = 'Ghosthack - Ultimate Cinematic Hits/Suckbacks/Ghosthack Suckback - %s.wav'
RECIPES = {
    # Arc Bolt leaving the hand: a dry rush of air and a short thump under the zap.
    'ArcCast_1': ([own('ArcCast_1'), lib(DRY % 'Concussion', -5, front=0.1, length=0.45, fade=0.25), lib(SUB % 'Whump', -7, length=0.4, fade=0.2)], 1.0),
    'ArcCast_2': ([own('ArcCast_2'), lib(DRY % 'Devise', -5, front=0.1, length=0.45, fade=0.25), lib(SUB % 'Isolated', -7, front=0.03, length=0.4, fade=0.2)], 1.0),
    # A bolt landing: something breaks, and the street answers.
    'ArcHit_1': ([own('ArcHit_1'), lib(HIT % 'Strike', -1, length=0.8, fade=0.35), lib(SUB % 'Whump', -3, length=0.7, fade=0.3)], 1.5),
    'ArcHit_2': ([own('ArcHit_2'), lib(HIT % 'Debris', -1, length=0.8, fade=0.35), lib(SUB % 'Isolated', -3, front=0.03, length=0.7, fade=0.3)], 1.5),
    'ArcHit_3': ([own('ArcHit_1', pitch=0.92), lib(HIT % 'Fragments', -1, length=0.8, fade=0.35), lib(SUB % 'Implosion', -3, front=0.03, length=0.7, fade=0.3)], 1.5),
    # Arc Cannon: the heavy shot.
    'ArcCannon': ([own('ArcCannon'), lib(IMPACT % 'Beam', -1, length=1.3, fade=0.5), lib(SUB % 'Surface', -2, length=1.3, fade=0.5), lib(DRY % 'Devise', -7, front=0.08, length=0.5, fade=0.3)], 1.5),
    # Starburst going off.
    'ArcBlast': ([own('ArcBlast'), lib(HIT % 'Blown Off', 0, length=2.2, fade=0.9), lib(HIT % 'Out Break', -4, at=0.02, length=1.5, fade=0.6), lib(SUB % 'Tank', -1, length=2.2, fade=0.9)], 1.5),
    # Arc Wave: a wall of air.
    'ArcWave': ([own('ArcWave'), lib(WHOOSH % 'Rocket', -2, front=0.28, length=1.1, fade=0.5), lib(SUB % 'Whump', -4, at=0.12, length=0.8, fade=0.4)], 1.0),
    # Charging Longshot and Daybreak: the game stretches this to the charge, so it must stay 1.5 s and end at its loudest.
    'ArcCharge': ([own('ArcCharge'), lib(RISER % 'Elevate_C', -2, start=2.42, length=1.5, fade=0.04), lib(SUCK % 'Light Speed', -5, start=0.68, length=1.5, fade=0.04)], 1.0),
    # Longshot let go.
    'ArcBeam': ([own('ArcBeam'), lib(IMPACT % 'Beam', 0, length=1.6, fade=0.6), lib(SUB % 'Clandestine', -1, length=2.0, fade=0.9), lib(WHOOSH % 'Rocket', -6, front=0.1, length=0.8, fade=0.5)], 2.0),
    # Daybreak: everything at once, and a long way down.
    'ArcNova': ([own('ArcNova'), lib(HIT % 'Penetrate', 0, length=3.2, fade=1.5), lib(HIT % 'Storm', -3, at=0.03, length=2.5, fade=1.2), lib(SUB % 'Launch', 0, length=3.2, fade=1.5), lib(SUB % 'Extreme', -3, length=2.4, fade=1.0)], 2.0),
}
# RECIPES_END


def heard(x):
    """How loud the loudest eighth of a second is to the ear (A-weighting), in decibels. The same measure as make_sounds.py."""
    f = np.maximum(np.fft.rfftfreq(len(x), 1 / RATE), 1)
    a = 12194 ** 2 * f ** 4 / ((f ** 2 + 20.6 ** 2) * np.sqrt((f ** 2 + 107.7 ** 2) * (f ** 2 + 737.9 ** 2)) * (f ** 2 + 12194 ** 2)) * 1.26
    y = np.fft.irfft(np.fft.rfft(x) * a, len(x)) ** 2
    n = RATE // 8
    return 10 * np.log10(np.max(np.convolve(np.pad(y, (0, n)), np.ones(n) / n)) + 1e-12)


def band(x, rate, lo, hi):
    f = np.maximum(np.fft.rfftfreq(len(x), 1 / rate), 1e-3)
    o = np.log2(f)
    g = 1 / (1 + np.exp(-(o - np.log2(lo)) / 0.125)) / (1 + np.exp((o - np.log2(hi)) / 0.125))
    return np.fft.irfft(np.fft.rfft(x) * g, len(x))


def read(layer, root):
    """The layer as mono at our rate, trimmed, pitched and faded, at a common loudness; None when its file is missing."""
    path = os.path.join(OURS, layer['own'] + '.wav') if 'own' in layer else os.path.join(root, layer['lib'])
    if not os.path.isfile(path):
        return None
    x, rate = sf.read(path, dtype='float64', always_2d=True)
    x = x.mean(axis=1)
    step = rate * layer.get('pitch', 1.0) / RATE
    if step > 1.0:
        x = band(x, rate, 10, 0.45 * rate / step)  # nothing may be left above what the new rate can carry
    x = np.interp(np.arange(0, len(x) - 1, step), np.arange(len(x)), x)
    if 'front' in layer:
        x = x[max(0, int(np.argmax(np.abs(x)) - layer['front'] * RATE)):]
    x = x[int(layer.get('start', 0.0) * RATE):]
    if 'length' in layer:
        x = x[:int(layer['length'] * RATE)]
    if 'lo' in layer or 'hi' in layer:
        x = band(x, RATE, layer.get('lo', 15), layer.get('hi', 19000))
    k = min(len(x), int(layer.get('fade', 0.03) * RATE))
    x[-k:] *= np.linspace(1, 0, k) ** 2
    x[:64] *= np.linspace(0, 1, 64)
    # Layers are weighed by what they carry, bass included, so that "gain" means the same for a boom and a crack.
    n = RATE // 8
    loud = np.sqrt(np.max(np.convolve(np.pad(x * x, (0, n)), np.ones(n) / n)) + 1e-12)
    return x / loud * 0.1


def mix(name, recipe, root):
    layers, lift = recipe
    parts = []
    for layer in layers:
        x = read(layer, root)
        if x is None:
            print('%-12s left out: no %s' % (name, layer.get('own', layer.get('lib'))))
            return None
        parts.append((int(layer['at'] * RATE), x * 10 ** (layer['gain'] / 20)))
    out = np.zeros(max(at + len(x) for at, x in parts))
    for at, x in parts:
        out[at:at + len(x)] += x
    out = band(out - np.mean(out), RATE, 24, 18000)
    quiet = np.nonzero(np.abs(out) > np.max(np.abs(out)) * 0.002)[0]
    out = out[:quiet[-1] + 1]
    # As loud to the ear as our own version, plus the lift. The bass the ear hardly hears comes on top: that is the weight.
    ours = os.path.join(OURS, name + '.wav')
    level = (heard(sf.read(ours, dtype='float64')[0]) if os.path.isfile(ours) else -17.0) + lift
    for _ in range(6):
        out = out * 10 ** ((level - heard(out)) / 20)
        over = np.abs(out) > 0.75
        out[over] = np.sign(out[over]) * (0.75 + 0.22 * np.tanh((np.abs(out[over]) - 0.75) / 0.22))
    return out


def main():
    if len(sys.argv) < 2:
        print(__doc__ or 'python Tools/make_licensed_sounds.py "<folder the library is in>"')
        return
    os.makedirs(OUT, exist_ok=True)
    for old in os.listdir(OUT):
        if old.endswith('.wav'):
            os.remove(os.path.join(OUT, old))
    made = 0
    for name, recipe in sorted(RECIPES.items()):
        x = mix(name, recipe, sys.argv[1])
        if x is None:
            continue
        with wave.open(os.path.join(OUT, name + '.wav'), 'wb') as w:
            w.setnchannels(1)
            w.setsampwidth(2)
            w.setframerate(RATE)
            w.writeframes((np.clip(x, -1, 1) * 32767).astype('<i2').tobytes())
        spec = np.abs(np.fft.rfft(x)) ** 2
        f = np.fft.rfftfreq(len(x), 1 / RATE)
        made += 1
        print('%-12s %.2fs  peak %.2f at %.3fs  heard %.1f  below 90 Hz %2.0f%%, above 3 kHz %2.0f%%' % (
            name, len(x) / RATE, np.max(np.abs(x)), np.argmax(np.abs(x)) / RATE, heard(x), 100 * spec[f < 90].sum() / spec.sum(), 100 * spec[f > 3000].sum() / spec.sum()))
    print(made, 'of', len(RECIPES), 'sounds mixed to', OUT)


main()
