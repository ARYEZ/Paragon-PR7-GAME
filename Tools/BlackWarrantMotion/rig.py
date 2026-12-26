# The skeleton the Black Warrant's movements are made on, and how a pose is worked out. Unreal's usual bone names, so the
# movements can be fitted to any character on Unreal's mannequin with an IK Retargeter (Tools/import_black_warrant_motion.py).
# A pose says where the hips, the back, the feet and the WEAPON are; the hands go to the weapon's own grips and the elbows
# and knees follow, so both hands stay on the gun whatever the body does.
# Centimetres. The body faces -y, x is to its left, z is up. In the weapon's own space x runs out along the barrel, y is to
# its left, z is up, and 0,0,0 is the palm of the right hand: as the models in Art/BlackWarrant are made.
import math

import numpy as np
from scipy.interpolate import CubicSpline, PchipInterpolator

FPS = 30
S, E, W = np.array([18.5, 1.5, 147.0]), np.array([38.1, 2.9, 127.1]), np.array([56.1, -1.9, 108.3])
HIP, KNEE, ANKLE, BALL = np.array([9.5, 0, 93.0]), np.array([10.8, -1.2, 51.0]), np.array([11.8, 2.2, 9.5]), np.array([12.6, -11.0, 2.6])
PALM = 8.5                                      # from the wrist to the middle of the palm
unit = lambda v: np.asarray(v, float) / np.linalg.norm(v)
ALONG = unit(W - E)                             # the left hand at rest: which way the fingers point,
INTO = unit(np.array([-1.0, 0, -1.0]) - ALONG * (np.array([-1.0, 0, -1.0]) @ ALONG))      # and which way the palm looks
THUMBWARD = -np.cross(ALONG, INTO)


def bones():
    """(name, parent, head, tail)"""
    out = [('root', None, (0, 0, 0), (0, 0, 12)), ('pelvis', 'root', (0, 0, 98), (0, -.3, 103)),
           ('spine_01', 'pelvis', (0, -.3, 103), (0, -.5, 110)), ('spine_02', 'spine_01', (0, -.5, 110), (0, -.3, 118)), ('spine_03', 'spine_02', (0, -.3, 118), (0, .8, 127)),
           ('spine_04', 'spine_03', (0, .8, 127), (0, 2, 137)), ('spine_05', 'spine_04', (0, 2, 137), (0, 2.6, 152)),
           ('neck_01', 'spine_05', (0, 2.6, 152), (0, 1.6, 157)), ('neck_02', 'neck_01', (0, 1.6, 157), (0, .6, 162)), ('head', 'neck_02', (0, .6, 162), (0, .6, 183))]
    for side, s in (('l', 1), ('r', -1)):
        m = lambda p: (p[0] * s, p[1], p[2])
        out += [('clavicle_' + side, 'spine_05', m((2.5, -1, 147)), m(S)), ('upperarm_' + side, 'clavicle_' + side, m(S), m(E)), ('lowerarm_' + side, 'upperarm_' + side, m(E), m(W)),
                ('hand_' + side, 'lowerarm_' + side, m(W), m(W + ALONG * 9.5))]
        for f, across, back, lens in (('index', 3.0, 9.6, (4.2, 2.6, 2.2)), ('middle', .9, 10.0, (4.6, 3.0, 2.3)), ('ring', -1.2, 9.6, (4.2, 2.8, 2.2)), ('pinky', -3.2, 8.8, (3.4, 2.1, 2.0))):
            at = W + ALONG * back + THUMBWARD * across
            for k in range(3):
                to = at + ALONG * lens[k]
                out.append(('%s_0%d_%s' % (f, k + 1, side), 'hand_' + side if k == 0 else '%s_0%d_%s' % (f, k, side), m(at), m(to)))
                at = to
        at, way = W + ALONG * 2.6 + THUMBWARD * 2.4 + INTO * 1.0, unit(ALONG * .75 + THUMBWARD * .62 + INTO * .25)
        for k in range(3):
            to = at + way * (4.2, 3.2, 2.6)[k]
            out.append(('thumb_0%d_%s' % (k + 1, side), 'hand_' + side if k == 0 else 'thumb_0%d_%s' % (k, side), m(at), m(to)))
            at = to
        out += [('thigh_' + side, 'pelvis', m(HIP), m(KNEE)), ('calf_' + side, 'thigh_' + side, m(KNEE), m(ANKLE)), ('foot_' + side, 'calf_' + side, m(ANKLE), m(BALL)),
                ('ball_' + side, 'foot_' + side, m(BALL), m(BALL + [0, -7, -.4]))]
    return out


BONES = bones()
REST = {b[0]: np.array(b[2], float) for b in BONES}
PARENT = {b[0]: b[1] for b in BONES}


def turn(axis, degrees):
    a, t = unit(axis), math.radians(degrees)
    K = np.array([[0, -a[2], a[1]], [a[2], 0, -a[0]], [-a[1], a[0], 0]])
    return np.eye(3) + math.sin(t) * K + (1 - math.cos(t)) * K @ K


def rot(x=0, y=0, z=0):
    return turn((0, 0, 1), z) @ turn((0, 1, 0), y) @ turn((1, 0, 0), x)


def frame(d, pole):
    d = unit(d)
    h = unit(np.cross(d, pole))
    return np.stack([d, np.cross(h, d), h], 1)


def reach(a, target, l1, l2, pole):
    """Where the middle joint goes when a limb of two bones reaches from a towards target, bending towards pole."""
    d = target - a
    n = np.linalg.norm(d)
    u = d / n
    n = min(max(n, abs(l1 - l2) * 1.05), (l1 + l2) * .9985)
    q = unit(pole - u * (pole @ u))
    c = (l1 * l1 + n * n - l2 * l2) / (2 * n)
    return a + u * c + q * math.sqrt(max(l1 * l1 - c * c, 0)), a + u * n


# Everything a pose can say, and what it is when it says nothing. Degrees: *x leans forward, *y tips to his left, *z turns to
# his left. The weapon: where the right palm is (gx to his left, gy ahead is minus, gz up), its yaw (to his left), pitch
# (muzzle up) and roll. ga at 0: that is said in the space of the chest, and goes where the chest goes; at 1: where he
# faces, however the chest turns. lon at 1: the left hand is on the weapon; at 0 it is at lx, ly, lz.
# mag at 1: it is under the magazine instead of the front grip, and drop centimetres below it.
# Feet: where the ball of the foot is, how far the heel is lifted, how far it points outwards.
BASE = dict(px=0, py=0, up=-3, hx=0, hy=0, hz=0, sx=0, sy=0, sz=0, nx=0, ny=0, nz=0, shl=0, shr=0, fwl=0, fwr=0,
            gx=-14, gy=-24, gz=122, gyaw=0, gpitch=0, groll=0, ga=0, lon=1, mag=0, drop=0,
            lx=34, ly=-6, lz=108, lf=30, rf=72, trig=38, lpx=.45, lpy=.1, lpz=-1, rpx=.75, rpy=.45, rpz=-.8,
            lfx=15, lfy=-11, lfz=0, lfp=0, lfo=6, rfx=15, rfy=-11, rfz=0, rfp=0, rfo=10, lb=0, rb=0, lkx=.25, rkx=.25)
KEYS = list(BASE)
LEFT_HAND = np.array([31.2, 0, 4.3])            # the front grip: this one is the Rifleman's,
MAGAZINE = np.array([12.5, 0, -14.0])           # and the foot of his magazine


def weapon(o, C, c0):
    """The weapon's own axes (as columns) and where its grip is."""
    G = np.array([[0, 1, 0], [-1, 0, 0], [0, 0, 1.0]])
    G = turn((0, 0, 1), o['gyaw']) @ G
    G = G @ turn((0, 1, 0), -o['gpitch']) @ turn((1, 0, 0), o['groll'])
    at = np.array([o['gx'], o['gy'], o['gz']]) - REST['spine_05']
    a = o['ga']
    if a < 1:
        half = C if a <= 0 else blend(C, np.eye(3), a)
        return half @ G, c0 + half @ at
    return G, c0 + at


def blend(A, B, t):
    """Part of the way from one turn to another."""
    from scipy.spatial.transform import Rotation as R
    a, b = R.from_matrix(A), R.from_matrix(B)
    return (a * R.from_rotvec((a.inv() * b).as_rotvec() * t)).as_matrix()


def solve(v, left=None):
    """From what a pose says to where each bone is: {name: (turn, place)}, and the weapon."""
    o = dict(zip(KEYS, v))
    left = LEFT_HAND if left is None else left
    out = {'root': (np.eye(3), REST['root'])}

    def put(name, local, place=None):
        D, at = out[PARENT[name]]
        out[name] = (D @ local, at + D @ (REST[name] - REST[PARENT[name]]) if place is None else place)
    put('pelvis', rot(o['hx'], o['hy'], o['hz']), REST['pelvis'] + [o['px'], o['py'], o['up']])
    for i, k in enumerate((.14, .2, .24, .22, .2)):
        put('spine_0%d' % (i + 1), rot(o['sx'] * k, o['sy'] * k, o['sz'] * k))
    for name, k in (('neck_01', .25), ('neck_02', .3), ('head', .45)):
        put(name, rot(o['nx'] * k, o['ny'] * k, o['nz'] * k))
    C, c0 = out['spine_05']
    G, g0 = weapon(o, C, c0)
    hold = np.asarray(left) * (1 - o['mag']) + MAGAZINE * o['mag'] - [0, 0, o['drop']]
    # where each wrist sits, seen from the grip; a gun held out too far for an arm comes in until both hands reach it
    sit = {'r': -(G @ unit([.95, .10, -.22])) * PALM - G @ np.array([0, 1.6, 0]), 'l': G @ hold - G @ unit([.50, -.80, .26]) * PALM - G @ unit([-.05, .30, 1.0]) * 1.8}
    long = (np.linalg.norm(E - S) + np.linalg.norm(W - E)) * .995
    for _ in range(12):
        for s, m in (('l', 1), ('r', -1)):
            if s == 'r' or o['lon'] > 0:
                D, at = out['spine_05']
                clav = 'clavicle_' + s
                at = at + D @ (REST[clav] - REST['spine_05'])
                sh = at + D @ rot(0, -m * o['sh' + s], -m * o['fw' + s]) @ (REST['upperarm_' + s] - REST[clav])
                d = g0 + sit[s] - sh
                far = np.linalg.norm(d)
                if far > long:
                    g0 = g0 - d / far * (far - long) * (1 if s == 'r' else o['lon'])
    for s, m in (('l', 1), ('r', -1)):
        M = np.array([m, 1, 1.0])
        put('clavicle_' + s, rot(0, -m * o['sh' + s], -m * o['fw' + s]))
        put('upperarm_' + s, np.eye(3))
        a = out['upperarm_' + s][1]
        along0, into0 = ALONG * M, INTO * M
        if s == 'r':
            d, p = G @ unit([.95, .10, -.22]), G @ np.array([0, 1.0, 0])
            wrist = g0 - d * PALM - p * 1.6
        else:
            d, p = G @ unit([.50, -.80, .26]), G @ unit([-.05, .30, 1.0])
            wrist = g0 + G @ hold - d * PALM - p * 1.8
            if o['lon'] < 1:
                t = o['lon']
                free = c0 + C @ (np.array([o['lx'], o['ly'], o['lz']]) - REST['spine_05'])
                wrist = wrist * t + free * (1 - t)
        pole = C @ (np.array([o[s + 'px'], o[s + 'py'], o[s + 'pz']]) * M)
        el, wr = reach(a, wrist, np.linalg.norm(E - S), np.linalg.norm(W - E), pole)
        e0, w0 = E * M, W * M
        n0, n1 = np.cross(e0 - S * M, w0 - e0), np.cross(el - a, wr - el)
        if np.linalg.norm(n1) < 1e-3:
            n1 = np.cross(el - a, -pole)
        out['upperarm_' + s] = (frame(el - a, n1) @ frame(e0 - S * M, n0).T, a)
        fore = frame(wr - el, n1) @ frame(w0 - e0, n0).T
        H = frame(d, p) @ frame(along0, into0).T
        if s == 'l' and o['lon'] < 1:
            H = blend(fore, H, o['lon'])
        # the forearm goes part of the way round with the hand, as a real one does
        rel = fore.T @ H @ along0
        swing = turn(np.cross(along0, rel), math.degrees(math.acos(np.clip(along0 @ rel, -1, 1)))) if np.linalg.norm(np.cross(along0, rel)) > 1e-6 else np.eye(3)
        roll = swing.T @ fore.T @ H
        q = roll @ into0
        round_ = math.degrees(math.atan2(np.cross(into0, q) @ along0, into0 @ q))
        out['lowerarm_' + s] = (fore @ turn(along0, round_ * .5), el)
        out['hand_' + s] = (H, wr)
        curl, f = np.cross(along0, into0), o[s + 'f']
        for q, g in (('index', .95), ('middle', 1.0), ('ring', 1.03), ('pinky', 1.06)):
            h = o['trig'] if s == 'r' and q == 'index' else f * g
            for k in range(3):
                put('%s_0%d_%s' % (q, k + 1, s), turn(curl, h * (.85, 1.0, .65)[k]))
        for k in range(3):
            put('thumb_0%d_%s' % (k + 1, s), turn(np.cross(THUMBWARD * M, into0), f * (.30, .30, .40)[k]))
        # legs
        put('thigh_' + s, np.eye(3))
        h = out['thigh_' + s][1]
        T = rot(0, 0, m * o[s + 'fo'])
        F = T @ rot(o[s + 'fp'], 0, 0)
        ball = np.array([m * o[s + 'fx'], o[s + 'fy'], BALL[2] + o[s + 'fz']])
        an = ball + F @ ((ANKLE - BALL) * M)
        k0, a0 = KNEE * M, ANKLE * M
        kn, an = reach(h, an, np.linalg.norm(KNEE - HIP), np.linalg.norm(ANKLE - KNEE), (out['pelvis'][0] * .45 + T * .55) @ np.array([m * o[s + 'kx'], -1.0, .12]))
        n0, n1 = np.cross(k0 - HIP * M, a0 - k0), np.cross(kn - h, an - kn)
        out['thigh_' + s] = (frame(kn - h, n1) @ frame(k0 - HIP * M, n0).T, h)
        out['calf_' + s] = (frame(an - kn, n1) @ frame(a0 - k0, n0).T, kn)
        out['foot_' + s] = (F, an)
        put('ball_' + s, rot(-o[s + 'b'], 0, 0))
    return out, (G, g0)


def pose(**said):
    bad = set(said) - set(BASE)
    if bad:
        raise KeyError(bad)
    return {**BASE, **said}


def keyed(keys, loop=False):
    """A movement through poses: [(seconds, pose)]"""
    t = [k[0] for k in keys]
    v = np.array([[k[1][n] for n in KEYS] for k in keys], float)
    f = CubicSpline(t, v, bc_type='periodic') if loop else PchipInterpolator(t, v)
    return t[-1], (lambda s: f(np.clip(s, 0, t[-1]))), loop


def cycle(ts, vs):
    """One number that goes round and round."""
    t, v = list(ts) + [ts[0] + 1], list(vs) + [vs[0]]
    f = CubicSpline(t, v, bc_type='periodic')
    return lambda s: float(f((s - t[0]) % 1 + t[0]))
