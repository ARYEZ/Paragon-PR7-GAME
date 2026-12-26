# The movements of a Black Warrant soldier with a long gun held in both hands. The game's own rules shape them:
# an ordinary shot leaves the moment the attack starts, so he stands with the gun almost up and the first kick comes at
# KICK seconds; the run covers the ground at SPEED; a fall holds its last picture.
import math

import numpy as np

from rig import BASE, KEYS, cycle, keyed, pose

KICK, SPEED = .13, 420.0

# He stands bladed, left foot forward, right shoulder back.
STANCE = dict(lfx=11, lfy=-29, lfo=-4, rfx=15, rfy=14, rfo=34, rfp=8, rb=8, up=-6, hz=-24, hx=3)
READY = pose(**STANCE, sx=8, sz=-12, nx=0, nz=34, gx=-11, gy=-30, gz=132, gyaw=6, gpitch=-20, ga=1, shr=4, fwr=2, fwl=10, lf=52)
AIM = pose(**STANCE, sx=11, sz=-10, nx=9, ny=-15, nz=30, gx=-13.5, gy=-32.5, gz=148.5, gyaw=0, gpitch=0, ga=1, shr=9, fwr=6, fwl=14, lf=52, trig=46)


def but(p, **k):
    bad = set(k) - set(BASE)
    if bad:
        raise KeyError(bad)
    return {**p, **k}


def more(p, **k):
    """The pose with these added to what it says."""
    return {**p, **{n: p[n] + v for n, v in k.items()}}


def run():
    """On the spot, the ground going back under him at SPEED. The gun is carried across the chest."""
    from scipy.ndimage import gaussian_filter1d as smooth
    seconds, stance = .70, .34
    path = SPEED * seconds * stance
    front, back = -.50 * path, .50 * path
    n = 100
    ts = np.linspace(0, 1, n, endpoint=False)
    ys, zs, ps, bs = [], [], [], []
    for t in ts:
        if t < stance:
            u = t / stance
            ys.append(front + (back - front) * u), zs.append(0)
            ps.append(np.interp(u, [0, .15, .45, .8, 1], [-8, 0, 6, 38, 56])), bs.append(np.interp(u, [0, .45, .8, 1], [0, 6, 34, 46]))
        else:
            u = (t - stance) / (1 - stance)
            e = u * u * (3 - 2 * u)
            over = .10 * math.sin(math.pi * 2 * u) * (back - front)
            ys.append(back + (front - back) * e + over * (u < .5) + over * .6 * (u >= .5))
            zs.append(np.interp(u, [0, .25, .5, .8, 1], [0, 34, 27, 10, 0]))
            ps.append(np.interp(u, [0, .25, .6, .9, 1], [56, 62, 24, -12, -8])), bs.append(np.interp(u, [0, .3, 1], [46, 8, 0]))
    zs = [z + 13.6 * math.sin(math.radians(max(-p, 0))) for z, p in zip(zs, ps)]        # (he lands on the heel)
    free = np.clip((ts - stance) * 12, 0, 1) * np.clip((1 - ts) * 12, 0, 1)
    tracks = [cycle(ts, np.array(a, float) * (1 - free) + smooth(np.array(a, float), 2.0, mode='wrap') * free) for a in (ys, zs, ps, bs)]

    def at(sec):
        s = sec / seconds
        o = dict(BASE)
        swing = math.cos(2 * math.pi * (s - .04))
        for side, off in (('l', 0), ('r', .5)):
            y, z, p, b = (f(s + off) for f in tracks)
            o.update({side + 'fy': y, side + 'fz': max(z, 0), side + 'fp': p, side + 'b': b, side + 'fx': 9.0, side + 'fo': 3})
        wave = math.cos(4 * math.pi * (s - stance * .5))
        o.update(up=-9.5 - 3.0 * wave, hx=5, sx=14, nx=-13, hz=-7 * swing, sz=9 * swing - 4, nz=-2 * swing + 4, hy=1.8 * math.sin(2 * math.pi * (s - .02)), sy=-2.2 * math.sin(2 * math.pi * (s - .02)),
                 gx=-15 + 1.0 * swing, gy=-22, gz=117 + 1.4 * math.cos(4 * math.pi * (s - stance * .5 - .08)), gyaw=48 + 3 * swing, gpitch=26 + 1.5 * wave, groll=-14, ga=0, fwl=6, lf=52, shl=3, shr=3)
        return np.array([o[k] for k in KEYS])
    return seconds, at, True


def shots(times, end, base=AIM, kick=1.0, enter=.09):
    """Up to the shoulder, a kick at each of the times, and down again."""
    keys = [(0, more(READY, gz=3, gpitch=6)), (enter, base)]
    for i, t in enumerate(times):
        climb = .35 * i * kick
        a = more(base, gpitch=climb, sx=-climb * .5)
        if t - .012 > keys[-1][0]:
            keys.append((t - .012, a))
        keys.append((t + .022, more(a, gy=2.6 * kick, gz=.7 * kick, gpitch=2.6 * kick, sx=-2.6 * kick, sz=-1.6 * kick, hz=-.8 * kick, nx=-1.0 * kick, py=.7 * kick, shr=1.5 * kick)))
        gap = (times[i + 1] - t if i + 1 < len(times) else .20)
        keys.append((t + gap * .80, more(a, gpitch=.5 * kick, sx=-.4 * kick)))
    hold = keys[-1][0]
    keys += [(hold + (end - hold) * .35, base), (end, READY)]
    return keyed(keys)


def clips():
    out = {}
    # ---- standing: gun almost up, breathing, the eyes moving over the street ----
    a = READY
    b = more(a, up=-.5, sx=-1.4, shl=1.4, shr=1.4, gz=.7, nx=.8)
    c = more(a, hy=1.0, sy=-1.0, nz=-7, gyaw=-3, up=.2, px=.8)
    d = more(b, hy=.4, nz=8, gyaw=4, px=.3, gx=.5)
    out['Idle'] = keyed([(0, a), (1.1, b), (2.2, c), (3.3, d), (4.4, a)], True)
    out['Run'] = run()
    # ---- shooting ----
    out['Attack_Burst'] = shots([KICK, KICK + .10, KICK + .20], .95)
    out['Attack_Single'] = shots([KICK], .80, kick=1.7)
    lean = more(AIM, up=-6, sx=5, hx=2, nx=-6, lfy=-7, py=-3, lkx=.1)       # he steps into it: two aimed pairs
    out['Attack_Steady'] = shots([KICK, KICK + .14, KICK + .46, KICK + .60], 1.35, lean, 1.15)
    # ---- being hit: from the front, from behind, from his left, from his right ----
    carry = but(READY, ga=.35)
    out['Hit_Front'] = keyed([(0, READY), (.08, more(carry, sx=-24, hx=-7, nx=-12, up=-3, py=5, gz=4, gpitch=18, gyaw=10, rfy=7, shl=6, shr=6)), (.24, more(carry, sx=-9, hx=-2, nx=6, up=-4, py=3, gz=1, gpitch=4, rfy=7)), (.55, READY)])
    out['Hit_Back'] = keyed([(0, READY), (.08, more(carry, sx=20, hx=7, nx=-24, up=-4, py=-6, gz=-3, gpitch=-14, lfy=-8, shl=5, shr=5)), (.25, more(carry, sx=8, hx=3, nx=2, up=-5, py=-4, gpitch=-6, lfy=-8)), (.55, READY)])
    out['Hit_Left'] = keyed([(0, READY), (.08, more(carry, sy=-20, hy=-4, sz=-14, ny=-10, nz=-10, up=-3, px=-5, gyaw=2, gpitch=2, groll=8, gx=4, rfx=5)), (.25, more(carry, sy=-7, sz=-5, ny=5, up=-4, px=-3, gyaw=0, gx=2, rfx=5)), (.55, READY)])
    out['Hit_Right'] = keyed([(0, READY), (.08, more(carry, sy=20, hy=4, sz=18, ny=12, nz=-8, up=-3, px=5, gyaw=16, gpitch=4, groll=-8, lfx=5)), (.25, more(carry, sy=7, sz=6, ny=-4, up=-4, px=3, gyaw=5, lfx=5)), (.55, READY)])
    # ---- dazed: bent over, the gun hanging, swaying ----
    a = pose(up=-13, hx=9, sx=26, sy=5, nx=16, ny=8, nz=-6, ga=0, gx=-9, gy=-23, gz=113, gyaw=38, gpitch=-20, lfx=15, lfy=-20, rfx=17, rfy=6, rfo=22, lf=46, lkx=.5, rkx=.5)
    b = more(a, sy=-10, ny=-16, nz=12, sx=4, up=-2, px=-3, gyaw=-6, gpitch=-4)
    out['Stun'] = keyed([(0, a), (.95, b), (1.9, a)], True)
    # ---- thrown up or back: off his feet, a hard landing in a crouch, up again ----
    fly = pose(up=4, hx=-24, sx=-16, nx=26, ga=0, gx=-11, gy=-27, gz=124, gyaw=34, gpitch=2, lfx=13, lfy=-48, lfz=34, lfp=-14, rfx=15, rfy=-34, rfz=18, rfp=-4, shl=8, shr=8, lf=52)
    crouch = pose(up=-38, py=6, hx=14, sx=24, nx=-24, ga=0, gx=-13, gy=-30, gz=121, gyaw=12, gpitch=-4, lfx=14, lfy=-26, lfo=4, rfx=15, rfy=24, rfo=14, rfp=44, rb=40, lkx=.5, rkx=.4, lf=52)
    out['Knock'] = keyed([(0, READY), (.13, fly), (.42, more(fly, hx=-4, gpitch=6, lfz=-3)), (.64, crouch), (.84, more(crouch, up=1.5)), (1.30, READY)])
    # ---- standing about: a slow look round, and a look at the gun ----
    relaxed = but(READY, gz=121, gpitch=-34, gyaw=20, sx=3, nx=2)
    out['Emote_Look'] = keyed([(0, READY), (.5, relaxed), (1.1, more(relaxed, nz=34, sz=12, gyaw=10)), (1.9, more(relaxed, nz=38, sz=14, gyaw=11, nx=-3)), (2.7, more(relaxed, nz=-50, sz=-8, gyaw=-8)), (3.5, more(relaxed, nz=-54, sz=-9, gyaw=-9, nx=2)), (4.3, READY)])
    check = pose(**STANCE, sx=5, sz=-6, nx=24, nz=16, ny=4, gx=-12, gy=-27, gz=129, gyaw=52, gpitch=24, groll=34, ga=1, fwl=8, lf=52)
    under = but(check, mag=1, drop=9, lf=18, groll=16, gpitch=18)
    tap = but(under, drop=0)
    out['Emote_Check'] = keyed([(0, READY), (.55, check), (1.05, more(check, groll=-6, gpitch=3)), (1.45, under), (1.58, tap), (1.68, more(tap, gz=1.2)), (1.85, under), (2.3, check), (2.9, READY)])
    # ---- beaten: backwards off his feet, and forwards over his knees; the gun stays in his right hand ----
    jolt = more(carry, sx=-24, hx=-6, nx=-14, up=-5, py=6, gz=3, gpitch=16, gyaw=8, rfy=8)
    sit = pose(up=-62, py=34, hx=-28, sx=4, nx=14, ga=0, gx=-24, gy=-20, gz=116, gyaw=0, gpitch=-12, lon=0, lx=40, ly=14, lz=112, lf=16, rf=66, lfx=13, lfy=-24, lfp=-14, lfz=2, rfx=17, rfy=-8, rfo=20, lkx=.5, rkx=.6)
    back = pose(up=-86, py=44, hx=-86, sx=-2, nx=8, ga=0, gx=-33, gy=-3, gz=126, gyaw=-62, gpitch=0, groll=88, lon=0, lx=52, ly=5, lz=136, lpz=.2, rpz=.2, lpx=1, rpx=1, lf=22, rf=60, lfx=19, lfy=-42, lfz=4, lfp=-56, lfo=28, rfx=17, rfy=-28, rfz=2, rfp=-8, rfo=26, lkx=.6, rkx=.7)
    out['Death_Back'] = keyed([(0, READY), (.12, jolt), (.55, sit), (.86, more(back, up=1)), (.97, more(back, up=2.5, nx=10)), (1.12, back), (1.8, back)])
    knees = pose(up=-50, hx=4, sx=22, nx=22, ga=0, gx=-20, gy=-22, gz=108, gyaw=10, gpitch=-36, lon=0, lx=30, ly=-16, lz=100, lf=20, lfx=13, lfy=40, lfz=1, lfp=62, lb=62, rfx=13, rfy=42, rfz=1, rfp=62, rb=62)
    tip = pose(up=-64, hx=50, sx=12, nx=-12, ga=0, gx=-26, gy=-34, gz=134, gyaw=-22, gpitch=40, lon=0, lx=34, ly=-32, lz=132, lf=8, lfx=13, lfy=60, lfz=7, lfp=84, lb=20, rfx=13, rfy=62, rfz=7, rfp=84, rb=20)
    front = pose(up=-85, hx=88, sx=-2, sy=2, nx=-6, nz=58, ga=0, gx=-38, gy=-8, gz=150, gyaw=-52, gpitch=86, groll=0, lon=0, lx=44, ly=-9, lz=162, lpx=1, lpy=-.2, lpz=-.3, rpx=1, rpy=-.2, rpz=.2, lf=14, rf=62, lfx=15, lfy=94, lfz=5, lfp=140, rfx=17, rfy=90, rfz=5, rfp=140, lkx=.3, rkx=.3)
    out['Death_Front'] = keyed([(0, READY), (.14, jolt), (.60, knees), (.80, more(knees, sx=5, up=-1)), (1.06, tip), (1.32, front), (1.44, more(front, up=1.4)), (1.6, front), (2.1, front)])
    return out
