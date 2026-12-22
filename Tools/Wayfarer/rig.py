# The Wayfarer's skeleton (Unreal's usual names, so other animations can be fitted to her with an IK Retargeter), how her
# skin and clothes hang on it, and her movements. A movement is a few poses at given moments; hands and feet are told
# where to be and the elbows and knees follow. The game moves the hero itself and holds her hips over one spot
# (PWSimpleAnimInstance, bPinToSpot), so the hips here only rise, sink and turn.
import math

import bpy
import numpy as np
from mathutils import Matrix, Quaternion, Vector
from scipy.interpolate import CubicSpline, PchipInterpolator

import body
from outfit import CUFF, smooth

FPS = 30
S, E, W = body.SHOULDER, body.ELBOW, body.WRIST
HIP, KNEE, ANKLE, BALL = np.array([9.3, -.4, 91.5]), np.array([13.0, -1.6, 51.5]), np.array([16.1, 2.2, 9.6]), np.array([17.5, -9.5, 2.6])


def bones():
    """(name, parent, head, tail)"""
    out = [('root', None, (0, 0, 0), (0, 0, 12)), ('pelvis', 'root', (0, -.4, 95), (0, -.2, 101)),
           ('spine_01', 'pelvis', (0, -.2, 101), (0, -.6, 108)), ('spine_02', 'spine_01', (0, -.6, 108), (0, -.6, 116)), ('spine_03', 'spine_02', (0, -.6, 116), (0, .3, 125)),
           ('spine_04', 'spine_03', (0, .3, 125), (0, 1.6, 134)), ('spine_05', 'spine_04', (0, 1.6, 134), (0, 2.8, 145)),
           ('neck_01', 'spine_05', (0, 2.8, 146), (0, 2.2, 151)), ('neck_02', 'neck_01', (0, 2.2, 151), (0, 1.4, 156.5)), ('head', 'neck_02', (0, 1.4, 156.5), (0, 1.4, 176))]
    for side, s in (('l', 1), ('r', -1)):
        m = lambda p: (p[0] * s, p[1], p[2])
        out += [('clavicle_' + side, 'spine_05', m((2.2, -.8, 144)), m(S)), ('upperarm_' + side, 'clavicle_' + side, m(S), m(E)), ('lowerarm_' + side, 'upperarm_' + side, m(E), m(W)),
                ('hand_' + side, 'lowerarm_' + side, m(W), m((36.6, 0, 87.5)))]
        t = body.THUMB
        for k in range(3):
            out.append(('thumb_0%d_%s' % (k + 1, side), 'hand_' + side if k == 0 else 'thumb_0%d_%s' % (k, side), m(t[k]), m(t[k + 1])))
        for f in ('index', 'middle', 'ring', 'pinky'):
            q = body.FINGERS[f]
            for k in range(3):
                out.append(('%s_0%d_%s' % (f, k + 1, side), 'hand_' + side if k == 0 else '%s_0%d_%s' % (f, k, side), m(q[k]), m(q[k + 1])))
        out += [('thigh_' + side, 'pelvis', m(HIP), m(KNEE)), ('calf_' + side, 'thigh_' + side, m(KNEE), m(ANKLE)), ('foot_' + side, 'calf_' + side, m(ANKLE), m(BALL)), ('ball_' + side, 'foot_' + side, m(BALL), m((17.6, -17, 2.4)))]
    out += [('ik_foot_root', 'root', (0, 0, 0), (0, 0, 8)), ('ik_hand_root', 'root', (0, 0, 0), (0, 0, 8)), ('ik_hand_gun', 'ik_hand_root', (-W[0], W[1], W[2]), (-W[0], W[1], W[2] + 6))]
    for side, s in (('l', 1), ('r', -1)):
        out += [('ik_foot_' + side, 'ik_foot_root', (ANKLE[0] * s, ANKLE[1], ANKLE[2]), (ANKLE[0] * s, ANKLE[1], ANKLE[2] + 6)),
                ('ik_hand_' + side, 'ik_hand_gun', (W[0] * s, W[1], W[2]), (W[0] * s, W[1], W[2] + 6))]
    return out


BONES = bones()
REST = {b[0]: np.array(b[2], float) for b in BONES}
PARENT = {b[0]: b[1] for b in BONES}
FOLLOW = {'ik_foot_l': 'foot_l', 'ik_foot_r': 'foot_r', 'ik_hand_l': 'hand_l', 'ik_hand_r': 'hand_r', 'ik_hand_gun': 'hand_r'}


def armature():
    a = bpy.data.armatures.new('Armature')
    o = bpy.data.objects.new('Armature', a)     # (Unreal leaves out a node of this name, so "root" is really the root)
    bpy.context.scene.collection.objects.link(o)
    bpy.context.view_layer.objects.active = o
    bpy.ops.object.mode_set(mode='EDIT')
    for name, parent, head, tail in BONES:
        b = a.edit_bones.new(name)
        b.head, b.tail = head, tail
        b.roll = 0
        if parent:
            b.parent = a.edit_bones[parent]
        b.use_deform = not name.startswith('ik_') and name != 'root'
    bpy.ops.object.mode_set(mode='OBJECT')
    return o


# ---- how the skin and the clothes follow the bones ----
def skin_weights(arm, full):
    """Weights of the whole skin (before the hidden parts were left out), by the heat method."""
    from lowpoly import to_object
    p, t = full
    o = to_object('whole', p, t)
    bpy.ops.object.select_all(action='DESELECT')
    o.select_set(True)
    arm.select_set(True)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.parent_set(type='ARMATURE_AUTO')
    names = [g.name for g in o.vertex_groups]
    w = np.zeros((len(p), len(BONES)))
    index = {b[0]: i for i, b in enumerate(BONES)}
    for v in o.data.vertices:
        for g in v.groups:
            w[v.index, index[names[g.group]]] = g.weight
    empty = w.sum(1) < 1e-4
    print('weights: %d of %d points had none' % (empty.sum(), len(p)))
    if empty.any():
        from scipy.spatial import cKDTree
        w[empty] = w[~empty][cKDTree(p[~empty]).query(p[empty])[1]]
    bpy.data.objects.remove(o)
    # a head does not bend
    hard = smooth(p[:, 2] - .12 * (p[:, 1] - 2), 154.5, 158.0)[:, None]
    w = w * (1 - hard)
    w[:, index['head']] += hard[:, 0]
    # neighbours even each other out a little, so no crease runs along a border between two bones
    e = np.unique(np.sort(np.concatenate([t[:, :2], t[:, 1:], t[:, ::2]]), 1), axis=0)
    hands = (np.abs(p[:, 0]) > 30) & (p[:, 2] < 93)
    n = np.bincount(e.ravel(), minlength=len(p))[:, None]
    for _ in range(3):
        s = np.zeros_like(w)
        np.add.at(s, e[:, 0], w[e[:, 1]])
        np.add.at(s, e[:, 1], w[e[:, 0]])
        w = np.where((hands | (n[:, 0] == 0))[:, None], w, w * .5 + s / np.maximum(n, 1) * .5)
    return w / w.sum(1, keepdims=True)


def hang(parts, full, w):
    """Gives every point of every part its weights: at most four bones each."""
    from mathutils.bvhtree import BVHTree
    index = {b[0]: i for i, b in enumerate(BONES)}
    P, T = full
    tree = BVHTree.FromPolygons(P.tolist(), T.tolist())

    def near(p):
        out = np.zeros((len(p), len(BONES)))
        for i, q in enumerate(p):
            at, _, f, _ = tree.find_nearest(Vector(q))
            a, b, c = P[T[f]]
            m = np.linalg.lstsq(np.stack([a, b, c], 1) + 1e-9, np.array(at), rcond=None)[0]
            m = np.clip(m, 0, 1)
            out[i] = (m / m.sum()) @ w[T[f]]
        return out

    def fixed(p, **shares):
        out = np.zeros((len(p), len(BONES)))
        for k, v in shares.items():
            out[:, index[k]] = v
        return out

    def shoe(p):
        s = 'l' if p[:, 0].mean() > 0 else 'r'
        x, y, z = p.T
        ball = smooth(y, -6.5, -12.0) * smooth(z, 12, 8)
        calf = smooth(z, 8.0, 15.0) * (1 - ball)
        return fixed(p, **{'ball_' + s: ball, 'calf_' + s: calf, 'foot_' + s: 1 - ball - calf})

    def cloth(p):
        x, y, z = p.T
        leg = .97 * smooth(z, 104, 89)
        left = smooth(x, -8.5, 8.5)
        waist = .55 * smooth(z, 104, 112.5)
        return fixed(p, thigh_l=leg * left, thigh_r=leg * (1 - left), spine_01=waist, pelvis=1 - leg - waist)
    for q in parts:
        p, k = q['p'], q['kind']
        if k in ('skin', 'top', 'shorts'):
            r = near(p)
        elif k == 'boot':
            r = shoe(p)
        elif k in ('bracer', 'lace'):
            r = np.zeros((len(p), len(BONES)))
            for s, on in (('l', p[:, 0] > 0), ('r', p[:, 0] <= 0)):
                low = on & (p[:, 2] < 60)
                if low.any():
                    r[low] = shoe(p[low])
                r[on & ~low, index['lowerarm_' + s]] = 1
        elif k in ('hair', 'eye', 'earring', 'lash'):
            r = fixed(p, head=1.0)
        else:
            r = cloth(p)
            if k in ('pouch', 'brass'):     # (a stiff thing goes with one point of the cloth, not with many)
                r[:] = cloth(np.array([[12.0, -11, 98]]))
        if k == 'top':                      # (cloth is held by the chest: a raised arm hardly pulls at it)
            pull = .30 + .5 * smooth(p[:, 2], 138, 145)
            for s in 'lr':
                r[:, index['upperarm_' + s]] *= pull
            r /= r.sum(1, keepdims=True)
        few = np.argsort(-r, 1)[:, :4]
        keep = np.zeros_like(r)
        np.put_along_axis(keep, few, np.take_along_axis(r, few, 1), 1)
        keep[keep < .01] = 0
        q['w'] = keep / keep.sum(1, keepdims=True)


# ---- movement ----
def rot(x=0, y=0, z=0):
    x, y, z = np.radians([x, y, z])
    cx, sx, cy, sy, cz, sz = math.cos(x), math.sin(x), math.cos(y), math.sin(y), math.cos(z), math.sin(z)
    X = np.array([[1, 0, 0], [0, cx, -sx], [0, sx, cx]])
    Y = np.array([[cy, 0, sy], [0, 1, 0], [-sy, 0, cy]])
    Z = np.array([[cz, -sz, 0], [sz, cz, 0], [0, 0, 1]])
    return Z @ Y @ X


def frame(d, pole):
    d = d / np.linalg.norm(d)
    h = np.cross(d, pole)
    h /= np.linalg.norm(h)
    return np.stack([d, np.cross(h, d), h], 1)


def reach(a, target, l1, l2, pole):
    """Where the middle joint goes when a limb of two bones reaches from a towards target, bending towards pole."""
    d = target - a
    n = np.linalg.norm(d)
    far = (l1 + l2) * .9985
    if n > far:
        target = a + d / n * far
        n = far
    n = max(n, abs(l1 - l2) * 1.05)
    u = d / np.linalg.norm(d)
    q = pole - u * (pole @ u)
    q /= np.linalg.norm(q)
    c = (l1 * l1 + n * n - l2 * l2) / (2 * n)
    return a + u * c + q * math.sqrt(max(l1 * l1 - c * c, 0)), a + u * n


# Everything a pose can say, and what it is when it says nothing. Degrees: *x leans forward, *y tips to her left, *z turns to
# her left. Hands are given in the space of the chest as it stands at rest. Feet: where the ball of the foot is, how far
# the heel is lifted (degrees), how far it points outwards. la and ra at 1: that hand goes where she faces, however the chest turns.
BASE = dict(up=-2.2, hx=0, hy=0, hz=0, sx=0, sy=0, sz=0, nx=0, ny=0, nz=0,
            lx=30.0, ly=-3.0, lz=94.0, rx=30.0, ry=-3.0, rz=94.0, lpx=.9, lpy=1.0, lpz=-.1, rpx=.9, rpy=1.0, rpz=-.1,
            lf=8, rf=8, lw=0, rw=0, lt=0, rt=0, shl=0, shr=0,
            lfx=15.0, lfy=-9.5, lfz=0, lfp=0, lfo=2, rfx=15.0, rfy=-9.5, rfz=0, rfp=0, rfo=2, lb=0, rb=0, lkx=.22, rkx=.22, la=0, ra=0)
KEYS = list(BASE)


def solve(v):
    """From what a pose says to where each bone is: {name: (turn, place)}"""
    o = dict(zip(KEYS, v))
    out = {'root': (np.eye(3), REST['root'])}

    def put(name, local, place=None):
        D, at = out[PARENT[name]]
        out[name] = (D @ local, at + D @ (REST[name] - REST[PARENT[name]]) if place is None else place)
    put('pelvis', rot(o['hx'], o['hy'], o['hz']), REST['pelvis'] + [0, 0, o['up']])
    for i in range(1, 6):
        k = (.14, .2, .24, .22, .2)[i - 1]
        put('spine_0%d' % i, rot(o['sx'] * k, o['sy'] * k, o['sz'] * k))
    put('neck_01', rot(o['nx'] * .25, o['ny'] * .25, o['nz'] * .25))
    put('neck_02', rot(o['nx'] * .3, o['ny'] * .3, o['nz'] * .3))
    put('head', rot(o['nx'] * .45, o['ny'] * .45, o['nz'] * .45))
    C, c0 = out['spine_05']
    chest = lambda p: c0 + C @ (np.asarray(p, float) - REST['spine_05'])
    for s, m in (('l', 1), ('r', -1)):
        M = np.array([m, 1, 1.0])
        sh = o['sh' + s]
        put('clavicle_' + s, rot(0, -m * sh, m * sh * .3))
        put('upperarm_' + s, np.eye(3))
        a = out['upperarm_' + s][1]
        e0, w0 = E * M, W * M
        pole0 = np.array([.35 * m, 1.0, -.1])
        to, aim = np.array([o[s + 'x'], o[s + 'y'], o[s + 'z']]) * M, o[s + 'a']
        hand = chest(to) * (1 - aim) + (c0 + to - REST['spine_05']) * aim
        pole = np.array([o[s + 'px'], o[s + 'py'], o[s + 'pz']]) * M
        pole = C @ pole * (1 - aim) + pole * aim
        el, wr = reach(a, hand, np.linalg.norm(E - S), np.linalg.norm(W - E), pole)
        n0 = np.cross(e0 - S * M, w0 - e0)
        n1 = np.cross(el - a, wr - el)
        if np.linalg.norm(n1) < 1e-3:
            n1 = np.cross(el - a, -pole)
        out['upperarm_' + s] = (frame(el - a, n1) @ frame(e0 - S * M, n0).T, a)
        out['lowerarm_' + s] = (frame(wr - el, n1) @ frame(w0 - e0, n0).T, el)
        fd = (wr - el) / np.linalg.norm(wr - el)
        twist = np.array(Matrix.Rotation(math.radians(o[s + 't'] * m), 3, Vector(fd)))
        out['hand_' + s] = (twist @ out['lowerarm_' + s][0] @ rot(0, m * o[s + 'w'], 0), wr)
        f = o[s + 'f']
        for k in range(3):
            put('thumb_0%d_%s' % (k + 1, s), rot(f * (.42, .38, .45)[k], m * f * (.02, .22, .25)[k], 0))
            for q, g in (('index', .95), ('middle', 1.0), ('ring', 1.03), ('pinky', 1.06)):
                put('%s_0%d_%s' % (q, k + 1, s), rot(0, m * f * g * (.85, 1.0, .65)[k], 0))
        # legs
        put('thigh_' + s, np.eye(3))
        h = out['thigh_' + s][1]
        turn = rot(0, 0, m * o[s + 'fo'])
        lift = o[s + 'fp']
        F = turn @ rot(lift, 0, 0)
        ball = np.array([m * o[s + 'fx'], o[s + 'fy'], BALL[2] + o[s + 'fz']])
        an = ball + F @ ((ANKLE - BALL) * M)
        k0, a0 = KNEE * M, ANKLE * M
        kn, an = reach(h, an, np.linalg.norm(KNEE - HIP), np.linalg.norm(ANKLE - KNEE), (out['pelvis'][0] * .45 + turn * .55) @ np.array([m * o[s + 'kx'], -1.0, .12]))
        n0 = np.cross(k0 - HIP * M, a0 - k0)
        n1 = np.cross(kn - h, an - kn)
        out['thigh_' + s] = (frame(kn - h, n1) @ frame(k0 - HIP * M, n0).T, h)
        out['calf_' + s] = (frame(an - kn, n1) @ frame(a0 - k0, n0).T, kn)
        out['foot_' + s] = (F, an)
        put('ball_' + s, rot(-o[s + 'b'], 0, 0))
    for name in ('ik_foot_root', 'ik_hand_root'):
        out[name] = (np.eye(3), REST[name])
    for name, who in FOLLOW.items():
        out[name] = out[who]
    return out


def pose(**said):
    bad = set(said) - set(BASE)
    if bad:
        raise KeyError(bad)
    return {**BASE, **said}


def swap(p):
    """The same pose, left for right."""
    out = {}
    for k, v in p.items():
        if k in ('shl', 'shr'):
            j = 'shr' if k == 'shl' else 'shl'
        elif k[0] in 'lr' and len(k) > 1:
            j = ('r' if k[0] == 'l' else 'l') + k[1:]
        else:
            j = k
        out[j] = -v if k in ('hy', 'hz', 'sy', 'sz', 'ny', 'nz') else v
    return out


def keyed(keys, loop=False):
    """A movement through poses: [(seconds, pose)]"""
    t = [k[0] for k in keys]
    v = np.array([[k[1][n] for n in KEYS] for k in keys], float)
    f = CubicSpline(t, v, bc_type='periodic') if loop else PchipInterpolator(t, v)
    return t[-1], (lambda s: f(np.clip(s, 0, t[-1]))), loop


def cycle(points):
    """One number that goes round and round: [(share of the cycle, value)]"""
    p = sorted(points)
    t = [q[0] for q in p] + [p[0][0] + 1]
    v = [q[1] for q in p] + [p[0][1]]
    f = CubicSpline(t, v, bc_type='periodic')
    return lambda s: float(f((s - t[0]) % 1 + t[0]))


def gait(seconds, reach_f, reach_b, stance, lift_back, lift_fwd, bob, sink, lean, twist, arm, wide):
    """A run or a walk on the spot. The foot goes back at an even speed while it is on the ground, so it can grip it."""
    n = 40
    ts = np.linspace(0, 1, n, endpoint=False)
    ys, zs, ps, bs = [], [], [], []
    for t in ts:
        if t < stance:
            u = t / stance
            ys.append(reach_f + (reach_b - reach_f) * u)
            zs.append(0)
            ps.append(np.interp(u, [0, .15, .55, 1], [-10, 0, 4, 38]))
            bs.append(np.interp(u, [0, .55, 1], [0, 4, 32]))
        else:
            u = (t - stance) / (1 - stance)
            e = u * u * (3 - 2 * u)
            over = .10 * math.sin(math.pi * 2 * u) * (reach_b - reach_f)
            ys.append(reach_b + (reach_f - reach_b) * e + over * (u < .5) + over * .6 * (u >= .5))
            zs.append(np.interp(u, [0, .25, .5, .8, 1], [0, lift_back, lift_back * .75, lift_fwd, 0]))
            ps.append(np.interp(u, [0, .25, .6, .9, 1], [38, 70 * lift_back / 46, 25, -14, -10]))
            bs.append(np.interp(u, [0, .3, 1], [32, 8, 0]))
    zs = [z + 16.5 * math.sin(math.radians(max(-p, 0))) * (t < stance or t > .95) for t, z, p in zip(ts, zs, ps)]     # (she lands on the heel)
    from scipy.ndimage import gaussian_filter1d as g
    free = np.clip((ts - stance) * 12, 0, 1) * np.clip((1 - ts) * 12, 0, 1)
    soft = [g(np.array(a, float), 1.0, mode='wrap') for a in (ys, zs, ps, bs)]
    tracks = [cycle(list(zip(ts, np.array(a) * (1 - free) + b * free))) for a, b in zip((ys, zs, ps, bs), soft)]

    def at(sec):
        s = sec / seconds
        o = dict(BASE)
        swing = math.cos(2 * math.pi * (s - .04))
        for side, off, m in (('l', 0, 1), ('r', .5, -1)):
            y, z, p, b = (f(s + off) for f in tracks)
            o.update({side + 'fy': y, side + 'fz': max(z, 0), side + 'fp': p, side + 'b': b, side + 'fx': wide, side + 'fo': 1})
            w = -m * swing              # the arm swings against the leg of its own side
            fwd, back = max(w, 0), max(-w, 0)
            o.update({side + 'x': 22 - arm['in'] * fwd + 3 * back, side + 'y': arm['y'] - arm['swing'] * w, side + 'z': arm['z'] + arm['up'] * fwd + arm['back'] * back,
                      side + 'px': .55, side + 'py': 1.0, side + 'pz': -.35, side + 'f': arm['fist']})
        wave = math.cos(4 * math.pi * (s - stance * .5))
        o.update(up=sink - bob * wave, hx=lean * .35, sx=lean * .75, nx=-lean * .75, hz=-twist * swing, sz=twist * 2.1 * swing, nz=-twist * 1.1 * swing, hy=1.8 * math.sin(2 * math.pi * (s - .02)), sy=-2.2 * math.sin(2 * math.pi * (s - .02)))
        return np.array([o[k] for k in KEYS])
    return seconds, at, True


def clips():
    rest = pose(sx=1, lf=14, rf=14)
    out = {}
    # ---- standing: weight on one leg, breathing ----
    a = pose(up=-2.6, hy=1.6, sy=-1.8, sz=-3, hz=2, sx=1, lx=29, ly=-5, lz=95, rx=28, ry=-2, rz=95.5, lf=20, rf=24, lfy=-12.5, lfx=14.5, rfy=-7, rfx=14.5, lfo=6, rfo=12, nz=2)
    b = {**a, 'up': -3.0, 'sx': -1.2, 'shl': 2.2, 'shr': 2.2, 'nx': 1.0, 'lz': 95.8, 'rz': 96.2, 'lx': 30, 'rx': 29}
    c = {**a, 'hy': .4, 'sy': -.6, 'nz': 9, 'nx': 0, 'sz': -1, 'up': -2.5}
    d = {**b, 'hy': .8, 'sy': -1, 'nz': 6}
    out['Idle'] = keyed([(0, a), (1.0, b), (2.0, c), (3.0, d), (4.0, a)], True)
    out['Run'] = gait(.6667, -52, 68, .30, 46, 12, 3.4, -6.5, 15, 7, dict(y=-9, swing=23, z=113, up=16, back=2, fist=60, **{'in': 8}), 8.5)
    out['Walk'] = gait(1.0667, -32, 36, .60, 13, 6, 1.3, -3.6, 3, 4, dict(y=-3, swing=13, z=95, up=3, back=2, fist=22, **{'in': 3}), 10.0)
    # ---- in the air ----
    a = pose(up=2, hx=4, sx=6, nx=-6, lx=38, ly=-8, lz=122, rx=42, ry=6, rz=118, lpz=-.5, rpz=-.5, lf=18, rf=18, lfx=11, lfy=-34, lfz=38, lfp=18, lfo=0, rfx=12, rfy=22, rfz=14, rfp=48, rfo=4, rb=10)
    b = {**a, 'lz': 126, 'rz': 114, 'lfz': 35, 'rfz': 17, 'sx': 4, 'lfy': -32, 'sz': 4}
    out['Air'] = keyed([(0, a), (.6, b), (1.2, a)], True)
    # ---- fighting: she stands left foot forward, guard up ----
    g = pose(up=-9, hz=-26, sz=-8, sx=8, hx=2, nz=30, nx=-4, lx=9, ly=-33, lz=134, rx=9, ry=-20, rz=132, lpx=.55, lpy=.35, lpz=-1, rpx=.7, rpy=.5, rpz=-1, lf=72, rf=72, lt=35, rt=35,
             lfx=8, lfy=-34, lfo=-8, rfx=14, rfy=17, rfo=34, rfp=14, rb=12)
    cock = {**g, 'hz': -40, 'sz': -22, 'nz': 56, 'ry': -6, 'rz': 130, 'rx': 16, 'up': -11, 'lz': 136}
    hit = {**g, 'hz': 22, 'sz': 34, 'sx': 14, 'nz': -46, 'ra': 1, 'rx': 2, 'ry': -72, 'rz': 142, 'rpz': -.6, 'rpx': 1, 'rt': 80, 'lx': 13, 'ly': -14, 'lz': 130, 'up': -12, 'rfp': 42, 'rb': 38, 'rfy': 13, 'rfo': 8, 'shr': 6}
    out['Attack_Cross'] = keyed([(0, rest), (.16, cock), (.24, cock), (.34, hit), (.44, hit), (.68, g), (1.0, rest)])
    wind = {**g, 'hz': -44, 'sz': -30, 'nz': 62, 'lx': 36, 'ly': -14, 'lz': 126, 'lpx': 1, 'lpy': .6, 'lpz': -.1, 'up': -13, 'sx': 12}
    land = {**g, 'hz': -48, 'sz': -34, 'nz': 74, 'la': 1, 'lx': -2, 'ly': -50, 'lz': 145, 'lpx': 1, 'lpy': .1, 'lpz': .15, 'lt': 0, 'up': -9, 'shl': 8, 'lfp': 26, 'lb': 24, 'lfo': -26}
    wind.update(hz=10, sz=28, nz=-34)
    out['Attack_Hook'] = keyed([(0, rest), (.18, wind), (.25, wind), (.36, land), (.44, land), (.70, g), (1.0, rest)])
    # a kick off the back leg, straight out in front
    chamber = {**g, 'hz': 6, 'sz': -12, 'nz': 6, 'hx': -6, 'sx': 14, 'rfx': 6, 'rfy': -32, 'rfz': 52, 'rfp': 10, 'rfo': 0, 'rb': -10, 'up': -5, 'lfx': 5, 'lfy': -10, 'lfo': 20, 'lx': 16, 'rx': 18, 'rkx': .1}
    kick = {**chamber, 'hz': 18, 'hx': -26, 'sx': 18, 'rfx': 1, 'rfy': -92, 'rfz': 96, 'rfp': -48, 'rb': -18, 'up': -3, 'lx': 28, 'ly': -14, 'lz': 124, 'rx': 30, 'ry': 2, 'rz': 116, 'nx': 8}
    out['Attack_Kick'] = keyed([(0, rest), (.20, chamber), (.33, kick), (.43, kick), (.58, chamber), (.82, g), (1.1, rest)])
    # power gathered at the hip and thrown from both palms
    draw = pose(up=-14, hz=-34, sz=-26, sx=10, nz=54, nx=-4, lx=-14, ly=-16, lz=108, rx=24, ry=2, rz=108, lpx=.8, lpy=.2, lpz=-.5, rpx=.6, rpy=1, rpz=.1, lf=26, rf=26, lw=-30, rw=-30, lfx=10, lfy=-36, lfo=0, rfx=15, rfy=20, rfo=36, rfp=10, rb=10)
    throw = pose(la=1, ra=1, up=-15, hz=-4, sz=4, sx=16, nz=0, nx=-12, lx=5, ly=-66, lz=133, rx=5, ry=-66, rz=133, lpx=1, lpy=.2, lpz=-.6, rpx=1, rpy=.2, rpz=-.6, lf=6, rf=6, lw=-68, rw=-68, lt=62, rt=62, lfx=10, lfy=-36, lfo=0, rfx=14, rfy=22, rfo=14, rfp=30, rb=28, shl=4, shr=4)
    hold = {**throw, 'ly': -62, 'ry': -62, 'sx': 13, 'up': -13}
    out['Attack_Throw'] = keyed([(0, rest), (.24, draw), (.34, draw), (.46, throw), (.66, hold), (.90, g), (1.2, rest)])
    # both fists brought down on the ground
    rise = pose(up=0, hx=-6, sx=-20, nx=6, lx=6, ly=-8, lz=184, rx=6, ry=-8, rz=184, lpx=1, lpy=.3, lpz=.2, rpx=1, rpy=.3, rpz=.2, lf=74, rf=74, lfx=13, lfy=-12, lfp=28, lb=26, rfx=13, rfy=-4, rfp=28, rb=26, shl=16, shr=16)
    slam = pose(up=-44, hx=30, sx=46, nx=-40, lx=5, ly=-58, lz=112, rx=5, ry=-58, rz=112, lpx=1, lpy=.3, lpz=.1, rpx=1, rpy=.3, rpz=.1, lf=78, rf=78, lfx=17, lfy=-24, rfx=16, rfy=16, rfp=42, rb=40, lfo=14, rfo=10, lkx=.5, rkx=.5)
    out['Attack_Slam'] = keyed([(0, rest), (.34, rise), (.46, rise), (.60, slam), (.86, {**slam, 'up': -42}), (1.25, g), (1.6, rest)])
    # ---- being hit: from the front, from behind, from the left, from the right ----
    out['Hit_Front'] = keyed([(0, rest), (.09, pose(up=-6, hx=-8, sx=-22, nx=-14, lx=30, ly=-24, lz=112, rx=32, ry=-20, rz=110, lf=30, rf=30, rfy=6, rfp=8, rb=9)), (.22, pose(up=-7, sx=-10, nx=6, lx=28, ly=-22, lz=112, rx=28, ry=-20, rz=112, lf=40, rf=40, rfy=8, rfp=8, rb=9)), (.55, rest)])
    out['Hit_Back'] = keyed([(0, rest), (.09, pose(up=-7, hx=12, sx=26, nx=-26, lx=34, ly=6, lz=106, rx=34, ry=6, rz=106, lf=20, rf=20, lfy=-24)), (.24, pose(up=-7, hx=6, sx=16, nx=4, lx=28, ly=-14, lz=104, rx=28, ry=-14, rz=104, lfy=-24)), (.55, rest)])
    side = pose(up=-6, hy=-5, sy=-20, sz=-14, nx=4, ny=-16, nz=-12, lx=20, ly=-24, lz=112, rx=40, ry=-6, rz=110, lf=40, rf=20, rfx=21, rfo=10)
    after = pose(up=-6, sy=-8, sz=-6, ny=4, lx=22, ly=-22, lz=108, rx=34, ry=-8, rz=104, lf=40, rf=30, rfx=21, rfo=10)
    out['Hit_Left'] = keyed([(0, rest), (.09, side), (.24, after), (.55, rest)])
    out['Hit_Right'] = keyed([(0, rest), (.09, swap(side)), (.24, swap(after)), (.55, rest)])
    # ---- thrown up or back ----
    fly = pose(up=6, hx=-24, sx=-20, nx=24, lx=48, ly=-26, lz=140, rx=48, ry=-22, rz=136, lpz=-.6, rpz=-.6, lf=20, rf=20, lfx=13, lfy=-46, lfz=30, lfp=-14, rfx=15, rfy=-34, rfz=16, rfp=-6)
    crouch = pose(up=-30, hx=16, sx=26, nx=-24, lx=34, ly=-26, lz=104, rx=30, ry=-34, rz=98, lf=20, rf=14, lfx=16, lfy=-24, rfx=16, rfy=10, rfp=36, rb=34, lkx=.5, rkx=.5)
    out['Knock'] = keyed([(0, rest), (.14, fly), (.42, {**fly, 'lz': 146, 'rz': 130, 'hx': -28}), (.66, crouch), (.86, crouch), (1.25, rest)])
    # ---- dazed ----
    a = pose(up=-6, hx=4, sx=16, sy=4, nx=20, ny=8, nz=-6, lx=24, ly=-14, lz=95, rx=25, ry=-15, rz=95, lf=16, rf=16, lfo=0, rfo=0)
    b = {**a, 'sy': -4, 'ny': -8, 'nz': 6, 'sx': 19, 'up': -7, 'lx': 26, 'rx': 23}
    out['Stun'] = keyed([(0, a), (.9, b), (1.8, a)], True)
    # ---- a greeting ----
    up = pose(sz=-3, nz=3, rx=33, ry=-18, rz=160, rpx=1, rpy=.35, rpz=-.8, rf=2, rt=96, lf=20, nx=-3, sy=2, hy=1.5, sx=-1)
    out['Emote_Wave'] = keyed([(0, rest), (.4, up), (.62, {**up, 'rx': 42}), (.84, {**up, 'rx': 29}), (1.06, {**up, 'rx': 42}), (1.28, {**up, 'rx': 30}), (1.5, {**up, 'nx': 5}), (2.0, rest)])
    # ---- beaten: knees give way, she sinks and falls on her front ----
    stag = pose(up=-9, hx=-4, sx=-14, nx=-10, lx=30, ly=-16, lz=112, rx=22, ry=-24, rz=112, lf=30, rf=30, rfy=6, rfp=8, rb=9)
    knees = pose(up=-49, hx=2, sx=20, nx=22, lx=27, ly=-14, lz=98, rx=27, ry=-14, rz=98, lf=18, rf=18, lfx=13, lfy=40, lfz=1, lfp=62, lb=62, rfx=13, rfy=42, rfz=1, rfp=62, rb=62)
    tip = pose(up=-62, hx=48, sx=16, nx=-14, lx=30, ly=-32, lz=122, rx=30, ry=-32, rz=122, lpx=1, rpx=1, lf=8, rf=8, lw=-30, rw=-30, lfx=13, lfy=60, lfz=7, lfp=84, lb=20, rfx=13, rfy=62, rfz=7, rfp=84, rb=20)
    lie = pose(up=-82, hx=88, sx=-2, sy=2, nx=-6, nz=62, lx=40, ly=-10, lz=158, rx=36, ry=-9, rz=112, lpx=1, lpy=-.2, lpz=-.3, rpx=1, rpy=-.2, rpz=.4, lf=12, rf=16, lw=0, rw=0, lfx=14, lfy=92, lfz=5, lfp=140, rfx=16, rfy=90, rfz=5, rfp=140, lkx=.3, rkx=.3)
    out['Death'] = keyed([(0, rest), (.16, stag), (.62, knees), (.82, {**knees, 'sx': 26, 'up': -50}), (1.08, tip), (1.36, lie), (1.5, {**lie, 'up': -80.8}), (1.7, lie), (2.2, lie)])
    return out


def action(arm, name, clip):
    """Writes a movement onto the skeleton, frame by frame."""
    seconds, at, loop = clip
    n = int(round(seconds * FPS))
    act = bpy.data.actions.new(name)
    arm.animation_data_create()
    arm.animation_data.action = act
    if hasattr(act, 'slots') and not act.slots:
        arm.animation_data.action_slot = act.slots.new(id_type='OBJECT', name='Armature')
    rest = {b.name: b.matrix_local.copy() for b in arm.data.bones}
    prev = {}
    for f in range(n + 1):
        world = solve(at(seconds * f / n))
        mats = {}
        for name_, (D, p) in world.items():
            m = Matrix(D.tolist()).to_4x4() @ rest[name_].to_3x3().to_4x4()
            m.translation = Vector(p)
            mats[name_] = m
        for b, parent, _, _ in BONES:
            if parent:
                base = mats[parent] @ rest[parent].inverted() @ rest[b]
            else:
                base = rest[b]
            loc = base.inverted() @ mats[b]
            pb = arm.pose.bones[b]
            q = loc.to_quaternion()
            if b in prev and prev[b].dot(q) < 0:
                q.negate()
            prev[b] = q
            pb.rotation_mode = 'QUATERNION'
            pb.rotation_quaternion = q
            pb.location = loc.translation
            pb.keyframe_insert('rotation_quaternion', frame=f)
            pb.keyframe_insert('location', frame=f)
    act.use_fake_user = True
    return act, n
