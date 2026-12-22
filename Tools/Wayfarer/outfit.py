# What the Wayfarer wears. Close-fitting pieces (top, shorts, boots, bracers) are sculpted as the body is; hanging and
# strung ones (skirt, fringe, belt, beads, pouch, laces, hair) are laid out point by point. Centimetres, facing -Y.
import numpy as np
from scipy.interpolate import PchipInterpolator
from skimage.measure import marching_cubes
import body
from field import Field, ball, limb, loft, muscle

RNG = np.random.default_rng(7)


def smooth(t, a, b):
    t = np.clip((t - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


# ---- the top ----
def top_edges(x, y):
    """Where the cloth of the top ends above and below, for a point round the chest."""
    back = smooth(y, -6, 7)
    up_f = 136 + (x + 11.9) * .465 + np.maximum(x - 7.0, 0) * 2.6
    up_b = 128.6 + (x + 14) * .77 + np.maximum(x - 8.6, 0) * 3
    lo_f = np.interp(x, [-14, -11.2, -6, 2.5, 8, 13.5], [117.3, 118.0, 121.6, 127.4, 128.6, 126.6])
    lo_b = np.interp(x, [-14, -11.5, 12, 14], [117.5, 117.8, 124, 124.6])
    return up_f + (up_b - up_f) * back, lo_f + (lo_b - lo_f) * back


def slot(d_arm):
    return 1.7 - d_arm


def top():
    f = Field((-3, -17, 108), (24, 16, 154), .2)
    body.torso(f, plain=True)
    body.soften(f)
    a = Field((-3, -17, 108), (24, 16, 154), .2)
    a.put(limb(body.SHOULDER, body.ELBOW, 4.3, 3.5), 2.4)
    a.put(ball((17.8, 3.2, 139.6), (5.3, 5.7, 6.6), body.along_arm()), 2.6)
    m = int(round(-f.lo[0] / f.step))
    both = lambda v: np.concatenate([v[:m:-1], v[m:]], 0)
    d, da = both(f.v), both(a.v)
    n = f.v.shape[0] - 1 - m
    x = (np.arange(-n, n + 1) * f.step)[:, None, None]
    _, y, z = f.points()
    up, lo = top_edges(x, y)
    rim = np.maximum(np.maximum((z - up) * .85, (lo - z) * .95), slot(da) * 1.0)
    g = np.gradient(rim, f.step)
    rim = rim / np.clip(np.sqrt(sum(q * q for q in g)), .6, 3)      # (so an edge is as far away as it says)
    from scipy.ndimage import gaussian_filter
    rim = gaussian_filter(rim, 1.4)
    # (a few soft folds pull from the shoulder strap down to her right side)
    fold = .13 * np.sin((x * .42 + z * .75) * 1.15 + .5 * np.sin(x * .5)) * smooth(-d * 0 + rim, 0, -4)
    cloth = np.maximum(np.maximum(d - .72 - fold, .28 - d), rim)
    p, t, _, _ = marching_cubes(cloth, 0.0)
    p = p * f.step + np.array([-n * f.step, f.lo[1], f.lo[2]])
    lo3 = np.array([-n * f.step, f.lo[1], f.lo[2]])
    cloth_b, rim_b, d_b = (Block(v, lo3, f.step) for v in (cloth, rim, d))
    c = p[t].mean(1)
    lining = (d_b.at(c) < .4) & (rim_b.at(c) < -1.0)
    return p, t[~lining], cloth_b, rim_b


class Block:
    """A block of space that is not the same on both sides of her."""
    def __init__(self, v, lo, step):
        self.v, self.lo, self.step = v.astype(np.float32), lo, step

    def at(self, p, order=1):
        from scipy.ndimage import map_coordinates
        return map_coordinates(self.v, ((np.asarray(p, float) - self.lo) / self.step).T, order=order, mode='nearest')

    slope = Field.slope


# ---- shorts, boots, bracers (her left ones; the right ones are mirrored) ----
def shorts():
    f = Field((-3, -15, 68), (24, 15, 112), .25)
    body.torso(f, plain=True)
    body.legs(f)
    body.soften(f)
    x, y, z = f.points()     # (cuts are kept off the grid's own levels: there they would leave triangles of no size)
    crease = .07 * np.sin(z * 1.9 + x * .5) * smooth(z, 82, 74)
    hem = .14 * smooth(np.abs(z - 74.1), 1.15, .95)
    f.v = np.maximum(np.maximum(f.v - .62 - crease - hem, np.maximum(73.07 - z, z - 101.07)), -9).astype(np.float32)
    return f


BOOT_ROWS = [(5, 16.2, 4.7, -4.0, 7.3), (8, 16.1, 4.6, -5.2, 7.1), (12, 15.9, 4.6, -5.2, 7.0), (16.5, 16.0, 4.5, -4.9, 6.7), (19.5, 15.9, 4.4, -4.3, 6.7), (25.5, 15.6, 5.1, -4.1, 7.6),
             (31.5, 15.2, 6.0, -4.3, 8.7), (37.5, 14.75, 6.85, -4.9, 9.6), (43.5, 14.4, 7.0, -5.7, 9.7), (44.6, 14.4, 7.0, -5.7, 9.7)]


def foot_print(x, y):
    d = np.full(np.broadcast(x, y).shape, 99.0)
    for (ax, ay, ar), (bx, by, br) in (((16.3, 2.9, 4.35), (17.5, -8.6, 4.95)), ((17.5, -8.6, 4.95), (17.6, -13.9, 4.45))):
        vx, vy = bx - ax, by - ay
        h = np.clip(((x - ax) * vx + (y - ay) * vy) / (vx * vx + vy * vy), 0, 1)
        d = np.minimum(d, np.sqrt((x - ax - h * vx) ** 2 + (y - ay - h * vy) ** 2) - (ar + (br - ar) * h))
    return d


def boots():
    f = Field((5, -23, -1), (27, 13, 47), .2)
    f.put(loft(BOOT_ROWS, 2.1), 1.0)
    f.put(limb((16.3, 2.6, 5.0), (17.2, -5.5, 4.6), 4.5, 4.7), 2.0)
    f.put(limb((16.1, -.5, 12.5), (17.4, -9.5, 5.0), 4.3, 3.7), 2.4)
    f.put(ball((17.6, -11.4, 3.2), (5.2, 7.3, 4.0)), 2.2)
    x, y, z = f.points()
    # leather that has been walked in: rolls round the ankle, softer ones higher up
    a = np.arctan2(y - 1.5, x - 16)
    roll = .24 * np.sin(z * 1.25 + 1.6 * np.sin(a + .6) + .8 * np.sin(2 * a)) * smooth(z, 7, 9.5) * smooth(z, 21, 14)
    roll += .13 * np.sin(z * .8 + 2 * np.sin(a * 2 + 1)) * smooth(z, 17, 21) * smooth(z, 39, 36)
    cuff = .32 * smooth(np.abs(z - 42), 2.45, 2.15)
    step = .22 * smooth(z, 9.0, 9.5) * smooth(z, 14, 10)
    f.v = f.v - (roll + cuff + step).astype(np.float32)
    leg = Field((5, -23, -1), (27, 13, 47), .2)
    body.legs(leg)
    f.v = np.maximum(np.maximum(f.v, z - 44.07), .93 - z)
    f.v = np.maximum(f.v, np.where(z > 42.2, .35 - leg.v, -9))
    sole = np.maximum(foot_print(x, y) - .12, np.abs(z - .68) - .65)
    f.v = np.minimum(f.v, sole).astype(np.float32)
    return f


ARM = (body.WRIST - body.ELBOW) / np.linalg.norm(body.WRIST - body.ELBOW)
ARM_L = np.linalg.norm(body.WRIST - body.ELBOW)
CUFF = (3.6, ARM_L - 1.6)     # how far down the forearm the bracer begins and ends


def bracers():
    lo, hi = (18, -9, 86), (42, 14, 124)
    f = Field(lo, hi, .2)
    body.arm(f)
    x, y, z = f.points()
    t = (x - body.ELBOW[0]) * ARM[0] + (y - body.ELBOW[1]) * ARM[1] + (z - body.ELBOW[2]) * ARM[2]
    a = np.arctan2(y - 3, x - 28)
    u = (t - CUFF[0]) / (CUFF[1] - CUFF[0])
    thick = .62 + .28 * smooth(np.abs(u - .075), .085, .07) + .24 * smooth(np.abs(u - .955), .055, .042) + .3 * smooth(u, .12, 0)
    thick = thick + .1 * np.sin(t * 1.3 + 2 * np.sin(a)) * smooth(np.abs(u - .5), .4, .3)
    skin = f.v.copy()
    f.v = np.maximum(f.v - thick, np.maximum(CUFF[0] - t, t - CUFF[1]))
    f.v = np.maximum(f.v, np.where((t < CUFF[0] + 1.6) | (t > CUFF[1] - .9), .22 - skin, -9)).astype(np.float32)
    return f


# ---- pieces laid out point by point: each returns (points, polygons, picture coordinates in cm) ----
class Piece:
    def __init__(self):
        self.p, self.f, self.uv = [], [], []

    def add(self, p, faces, uv):
        n = sum(len(q) for q in self.p)
        self.p.append(np.asarray(p, float))
        self.f += [tuple(int(i) + n for i in q) for q in faces]
        self.uv.append(np.asarray(uv, float))

    def done(self):
        return np.concatenate(self.p), self.f, np.concatenate(self.uv)


def sheet_faces(nu, nv, flip=False, ring=False):
    out = []
    for i in range(nu - (0 if ring else 1)):
        for j in range(nv - 1):
            a, b = i * nv + j, ((i + 1) % nu) * nv + j
            q = (a, b, b + 1, a + 1)
            out.append(q[::-1] if flip else q)
    return out


def tube(piece, path, radius, sides=6, uv0=(0, 0), caps=True):
    """A cord along a path."""
    path = np.asarray(path, float)
    n = len(path)
    r = np.broadcast_to(radius, n)
    d = np.gradient(path, axis=0)
    d /= np.linalg.norm(d, axis=1, keepdims=True)
    w = np.cross(d[0], (0, 0, 1) if abs(d[0][2]) < .9 else (0, 1, 0))
    w /= np.linalg.norm(w)
    run = np.r_[0, np.cumsum(np.linalg.norm(np.diff(path, axis=0), axis=1))]
    p, uv = [], []
    for i in range(n):
        w = w - d[i] * (w @ d[i])
        w /= np.linalg.norm(w)
        q = np.cross(d[i], w)
        for k in range(sides + 1):
            a = 2 * np.pi * k / sides
            p.append(path[i] + r[i] * (np.cos(a) * w + np.sin(a) * q))
            uv.append((uv0[0] + run[i], uv0[1] + a * r.max()))
    m = sides + 1
    f = [(i * m + k, i * m + k + 1, (i + 1) * m + k + 1, (i + 1) * m + k) for i in range(n - 1) for k in range(sides)]
    f = [q[::-1] for q in f]
    if caps:
        f += [tuple(range(sides)), tuple(range((n - 1) * m, (n - 1) * m + sides))[::-1]]
        f[-2] = f[-2][::1]
    piece.add(p, f, uv)


def bead(piece, c, r, axis=(0, 0, 1), long=1.0, nu=9, nv=6):
    axis = np.array(axis, float) / np.linalg.norm(axis)
    w = np.cross(axis, (0, 1, 0) if abs(axis[1]) < .9 else (1, 0, 0))
    w /= np.linalg.norm(w)
    q = np.cross(axis, w)
    p, uv = [], []
    for i in range(nu + 1):
        a = 2 * np.pi * i / nu
        for j in range(nv + 1):
            e = np.pi * (j / nv - .5)
            p.append(np.array(c) + r * (np.cos(e) * (np.cos(a) * w + np.sin(a) * q) + np.sin(e) * long * axis))
            uv.append((a * r, e * r))
    piece.add(p, sheet_faces(nu + 1, nv + 1), uv)


# the shape the skirt hangs in: half width, front and back at each height
SKIRT = PchipInterpolator([60, 74, 84, 92, 100, 106, 109, 112.8], [(22.0, -16.6, 13.4), (21.6, -16.4, 13.0), (20.9, -16.2, 13.0), (19.6, -16.0, 12.7), (17.4, -15.5, 11.0), (15.1, -14.9, 8.9),
                                                                      (14.3, -14.5, 8.2), (13.6, -13.9, 7.6)])


def round_hips(phi, z, out=0.0):
    """A point on the skirt: phi is 0 in front and grows towards her left."""
    phi, z = np.broadcast_arrays(np.asarray(phi, float), np.asarray(z, float))
    s = SKIRT(z)
    hw, yf, yb = s[..., 0], s[..., 1], s[..., 2]
    cy, hb = (yf + yb) / 2, (yb - yf) / 2
    c, n = np.cos(phi), np.sin(phi)
    k = (np.abs(c) ** 2.25 + np.abs(n) ** 2.25) ** (-1 / 2.25)
    ripple = .35 * np.sin(phi * 7 + .4) * smooth(z, 100, 78)
    return np.stack([(hw * k + ripple + out) * n, cy - (hb * k + ripple + out) * c, z], -1)


D = np.pi / 180


def hem(phi):
    x = 21.6 * np.sin(phi)
    front = 71.0 + (x + 8.0) * .565
    back = 71.4 + (x + 16.8) * .40
    return front + (back - front) * smooth(phi, 80 * D, 100 * D)


def cloth_panel(start, end, low, out, nu, nv, top=110.5, thick=.32):
    """One wrapped piece of the skirt with a front, a lining and an edge."""
    piece = Piece()
    v = np.linspace(0, 1, nv)
    sides = []
    for t in (0.0, -thick):
        p, uv = [], []
        for i in range(nu):
            u = i / (nu - 1)
            phi = np.array([start(w) + (end(w) - start(w)) * u for w in v])
            z = top + (low(phi, u) - top) * v
            q = round_hips(phi, z, out + t)
            p.append(q)
            uv.append(np.stack([phi * 18.5, z], -1))
        sides.append((np.concatenate(p), np.concatenate(uv)))
    piece.add(sides[0][0], sheet_faces(nu, nv, flip=True), sides[0][1])
    piece.add(sides[1][0], sheet_faces(nu, nv), sides[1][1] + (0, -70))
    n = nu * nv
    ring = [i * nv for i in range(nu)] + [(nu - 1) * nv + j for j in range(1, nv)] + [i * nv + nv - 1 for i in range(nu - 2, -1, -1)] + [j for j in range(nv - 2, 0, -1)]
    a = sides[0][0][ring]
    b = sides[1][0][ring]
    m = len(ring)
    run = np.r_[0, np.cumsum(np.linalg.norm(np.diff(a[list(range(m)) + [0]], axis=0), axis=1))]
    a, b = np.concatenate([a, a[:1]]), np.concatenate([b, b[:1]])
    for k, i in enumerate(range(0, m, 20)):     # (in short lengths, which fit the picture better than one long one)
        j = min(i + 20, m) + 1
        l = j - i
        uv = [np.stack([run[i:j] - run[i], np.full(l, 150.0 + k * 2 + h)], 1) for h in (0, thick)]
        piece.add(np.concatenate([a[i:j], b[i:j]]), [(q, q + 1, l + 1 + q, l + q)[::-1] for q in range(l - 1)], np.concatenate(uv))
    return piece.done()


START = lambda v: (-58 + 36 * v) * D
END = lambda v: (252 - 20 * v) * D


def outer_skirt():
    return cloth_panel(START, END, lambda phi, u: hem(phi), .55, 73, 13)


def under_skirt():
    ragged = np.random.default_rng(3).uniform(-.7, .6, 400)
    return cloth_panel(lambda v: -142 * D, lambda v: -12 * D, lambda phi, u: 82.0 + 1.2 * np.sin(phi * 3) + ragged[int(round(u * 60))], 0.0, 61, 9)


def fringe():
    piece = Piece()
    rng = np.random.default_rng(5)
    s = np.linspace(START(1) + .012, END(1) - .012, 900)
    p = round_hips(s, hem(s), .4)
    run = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]
    n = int(run[-1] / 1.12)
    for i in range(n):
        phi = np.interp((i + .5) / n * run[-1], run, s)
        at = round_hips(phi, hem(phi) + .5, .38)
        side = round_hips(phi + .01, hem(phi) + .5, .38) - at
        side[2] = 0
        side /= np.linalg.norm(side)
        out = np.array([side[1], -side[0], 0])
        out *= np.sign(out @ (at * (1, 1, 0) - (0, -1.5, 0)))
        long, sway = rng.uniform(5.2, 6.4), rng.normal(0, .16)
        q, uv = [], []
        for j, w in ((0, .34), (.5, .3), (1, .23)):
            c = at + side * sway * j * j * 2 + out * (.12 * j) - np.array([0, 0, long * j])
            for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1), (-1, -1)):
                q.append(c + side * w * a + out * .11 * b)
            uv += [(k, -long * j) for k in (0, .68, .9, 1.58, 1.8)]
        f = [(j * 5 + k, j * 5 + k + 1, j * 5 + 6 + k, j * 5 + 5 + k) for j in range(2) for k in range(4)]
        f.append((13, 12, 11, 10))
        n_ = np.cross(q[1] - q[0], q[5] - q[0])
        if n_ @ -out < 0:
            f = [g[::-1] for g in f]
        piece.add(q, f, np.array(uv) + (i * 2.2, 0))
    return piece.done()


def band(profile, nu=56, tilt=0.0):
    """A closed strap round the waist: profile is a list of (height, how far out)."""
    piece = Piece()
    p, uv = [], []
    long = np.r_[0, np.cumsum(np.linalg.norm(np.diff(np.array(profile, float), axis=0), axis=1))]
    for i in range(nu + 1):
        phi = 2 * np.pi * i / nu
        for (z, o), l in zip(profile, long):
            q = round_hips(phi, z, o)
            q[2] += tilt * np.sin(phi * 2 + .4)
            p.append(q)
            uv.append((phi * 14, l))
    m = len(profile)
    for k in range(4):                          # (four lengths, so its flat picture is not one long strip)
        i, j = k * nu // 4, (k + 1) * nu // 4 + 1
        piece.add(p[i * m:j * m], sheet_faces(j - i, m, flip=True), np.array(uv[i * m:j * m]) + (0, k * 12))
    return piece.done()


def waist_fold():
    return band([(106.0, .55), (108.0, .75), (110.2, 1.05), (112.0, 1.0), (112.9, .45), (112.6, -.3), (110.5, -.6)], tilt=.35)


def belt():
    return band([(108.6, .7), (108.7, 1.35), (107.4, 1.5), (104.6, 1.5), (104.3, 1.3), (104.4, .4)])


def belt_string():
    """Beads of shell on a cord round the belt, with turned wood between, and three strings that hang in front."""
    shell, wood, cord = Piece(), Piece(), Piece()
    phi = np.linspace(0, 2 * np.pi, 61)
    line = lambda a: round_hips(a, 106.1, 1.95) + np.array([0, 0, .25 * np.sin(a * 2 + .4)])
    tube(cord, [line(a) for a in phi], .3, 5, caps=False)
    rng = np.random.default_rng(11)
    n = 21
    for i in range(n):
        a = 2 * np.pi * (i + .15) / n
        ax = line(a + .01) - line(a - .01)
        bead(shell, line(a), rng.uniform(.78, .92), ax, .9)
        if i % 5 == 2:
            bead(shell, line(a + .115), .74, ax, .9)
        b0, b1 = a + (.17 if i % 5 == 2 else .075), a + 2 * np.pi / n - .07
        tube(wood, [line(b0 + (b1 - b0) * t) for t in (0, .5, 1)], .52, 6)
    for x, stops in ((.6, (99.7, 96.0, 93.3)), (4.3, (99.7, 96.0, 93.3)), (2.45, (98.3, 90.6))):
        def at(z, x=x):
            s = np.arcsin(np.clip(x / float(SKIRT(z)[0]), -1, 1))
            return round_hips(s, z, 1.35)
        zs = np.linspace(105.0, stops[-1], 6)
        tube(cord, [at(z) for z in zs], .24, 5)
        for z in stops:
            bead(shell, at(z), .88)
    tube(cord, [at(90.0), at(88.7), at(88.0)], [.55, .4, .1], 6)
    return shell.done(), wood.done(), cord.done()


def rounded_box(piece, size, r, turn, at, seg=4, bend=None, uv0=(0, 0)):
    """A soft-edged box, as six little sheets that meet at the edges."""
    size = np.array(size, float) / 2
    g = np.linspace(-1, 1, seg + 3)
    for ax in range(3):
        for sgn in (1, -1):
            b, c = (ax + 1) % 3, (ax + 2) % 3
            p, uv = [], []
            for s in g:
                for t in g:
                    q = np.zeros(3)
                    q[ax], q[b], q[c] = sgn, s, t
                    q = q * size
                    core = np.clip(q, -(size - r), size - r)
                    n = q - core
                    l = np.linalg.norm(n)
                    q = core + (n / l * r if l > 0 else 0)
                    if bend:
                        q = bend(q)
                    p.append(turn @ q + at)
                    uv.append((s * size[b] + uv0[0] + ax * 30, t * size[c] + uv0[1] + sgn * 30))
            piece.add(p, sheet_faces(len(g), len(g), flip=sgn < 0), uv)


POUCH_PHI = 47 * D


def pouch():
    piece, brass = Piece(), Piece()
    out = np.array([np.sin(POUCH_PHI), -np.cos(POUCH_PHI), 0])
    side = np.array([np.cos(POUCH_PHI), np.sin(POUCH_PHI), 0])
    R = np.stack([side, -out, (0, 0, 1)], 1)       # local x along her, local y towards her, local z up
    c = round_hips(POUCH_PHI, 97.5, 0) + out * 3.3

    def bag(q):
        w = 1 + .07 * smooth(q[2], 4, -6)
        return np.array([q[0] * w, q[1] * (1 + .12 * smooth(q[2], 5, -5)), q[2]])
    rounded_box(piece, (9.6, 3.9, 13.6), 1.25, R, c, 5, bag)

    def flap(q):
        low = 1 - .30 * smooth(q[2], -.6, -3.1) * (abs(q[0]) / 5.2) ** 2
        z = q[2] * low if q[2] < 0 else q[2]
        return np.array([q[0], q[1] + .35 * smooth(q[2], 1.6, 3.2), z + .0])
    rounded_box(piece, (10.2, .75, 6.4), .36, R, c + out * 2.2 + np.array([0, 0, 3.9]), 6, flap, (0, 80))
    rounded_box(piece, (10.0, 4.5, .8), .38, R, c + out * .1 + np.array([0, 0, 6.8]), 5, None, (0, 160))
    rounded_box(piece, (1.3, .5, 2.6), .24, R, c + out * 2.62 + np.array([0, 0, .2]), 2, None, (90, 0))
    for s in (-3.2, 3.2):
        rounded_box(piece, (1.35, .5, 5.2), .24, R, c + side * s - out * .3 + np.array([0, 0, 8.6]), 2, None, (90 + s * 4, 60))
    bead(brass, c + out * 2.95 + np.array([0, 0, 1.0]), .42, out, .6)
    return piece.done(), brass.done()


def lace(field, axis, low, high, turns, start, hand, radius=.2, steps=22, lift=.12):
    """A cord wound round a leg or an arm; it lies on whatever it finds there."""
    out = []
    n = int(steps * turns)
    for i in range(n + 1):
        t = i / n
        c, w, q = axis(low + (high - low) * t)
        a = start + hand * 2 * np.pi * turns * t
        d = np.cos(a) * w + np.sin(a) * q
        r = np.linspace(1, 13, 121)
        v = field.at(c + r[:, None] * d)
        k = np.argmax(v > 0) or 60
        out.append(c + d * (r[k] - .05 + lift))
    out = np.array(out)
    # (a cord is taut: it bridges the dips)
    for _ in range(2):
        out[1:-1] = out[1:-1] * .5 + (out[:-2] + out[2:]) * .25
    for _ in range(2):
        out += field.slope(out) * np.maximum(lift - field.at(out), 0)[:, None]
    return out


def laces(boot, bracer):
    piece = Piece()
    rows = PchipInterpolator([r[0] for r in BOOT_ROWS], [(r[1], (r[3] + r[4]) / 2) for r in BOOT_ROWS])

    def shin(z):
        x, y = rows(z)
        return np.array([x, y, z]), np.array([1.0, 0, 0]), np.array([0, 1.0, 0])

    def fore(t):
        w = np.cross(ARM, (0, 1, 0))
        w /= np.linalg.norm(w)
        return body.ELBOW + ARM * t, -w, np.cross(ARM, -w) * -1
    front = -np.pi / 2
    for hand in (1, -1):
        tube(piece, lace(boot, shin, 39.0, 11.8, 1.9, front + hand * 2.1, hand, .21), .21, 5)
        tube(piece, lace(bracer, fore, CUFF[0] + 4.0, CUFF[1] - 2.0, 1.55, front + hand * 2.2, hand, .17), .17, 5)
    tube(piece, lace(boot, shin, 39.2, 39.3, 1.0, front, 1), .2, 5)
    tube(piece, lace(bracer, fore, CUFF[0] + 3.9, CUFF[0] + 4.0, 1.0, front, 1), .16, 5)

    def instep(y0, y1, up):
        """Across the top of the foot, from the outside of the sole to the inside."""
        pts = []
        for a in np.linspace(-1.15, 1.15, 21):
            c = np.array([17.1, y0 + (y1 - y0) * (a / 2.5 + .5), 3.0])
            d = np.array([np.sin(a), -up * np.cos(a) * .2, np.cos(a)])
            d /= np.linalg.norm(d)
            r = np.linspace(1, 14, 131)
            v = boot.at(c + r[:, None] * d)
            pts.append(c + d * (r[np.argmax(v > 0)] + .12))
        pts = np.array(pts)
        for _ in range(3):
            pts += boot.slope(pts) * np.maximum(.1 - boot.at(pts), 0)[:, None]
        return pts
    for y0, y1 in ((-5.0, -9.6), (-9.6, -5.0), (-3.4, -4.4)):
        tube(piece, instep(y0, y1, 1), .2, 5)
    return piece.done()


# ---- hair ----
HAIR = PchipInterpolator([152, 154.5, 157.5, 160.5, 163.5, 166.5, 169.5, 172.5, 175.5, 177.2, 178.3],
                         [(0, 6.6, -5, 7.4), (0, 7.8, -7, 8.7), (0, 9.2, -8.4, 10.4), (-.2, 10.4, -9.4, 12.5), (0, 10.8, -9.9, 13.5), (-.2, 10.5, -10.1, 13.4), (-.4, 9.7, -10.3, 12.7),
                          (-.4, 8.7, -10.1, 11.3), (-.2, 6.6, -8.6, 8.9), (0, 4.3, -5.6, 6.1), (0, 1.2, -1.8, 2.4)])


def round_head(a, z, scale=1.0):
    """A point on the outline of the hair: a is 0 in front and grows towards her left."""
    cx, hw, yf, yb = HAIR(z)
    cy, hb = (yf + yb) / 2, (yb - yf) / 2
    return np.array([cx + hw * scale * np.sin(a), cy - hb * scale * np.cos(a), z])


def part(t):
    """The parting: from her forehead, left of the middle, back to the crown."""
    p = np.array([(3.0, -8.1, 173.3), (3.6, -6.4, 175.0), (3.4, -1.9, 177.4), (2.5, 2.2, 177.6), (1.4, 5.0, 176.8)])
    return np.array([np.interp(t, np.linspace(0, 1, 5), p[:, k]) for k in range(3)])


FRINGE = (-10, 43, 11, 4)       # how much nearer the middle of her face the front locks fall: end and start on her left, end and start on her right (degrees)

# The rows of locks, from under all the others to on top of them, the way tiles lie on a roof: (where along the way from the
# parting to the ends a lock begins and stops, how many there are, half as wide, which painted locks they wear). The first row
# only fills up what is under her fringe.
ROWS = ((.00, .85, 30, 2.0, (2, 3)), (.00, .97, 48, 2.0, (0, 1)), (.34, 1.03, 46, 1.35, (1, 3)), (.20, .93, 46, 1.35, (2, 4)), (.06, .80, 44, 1.35, (3, 6)), (.00, .64, 40, 1.30, (4, 7)), (.00, .47, 26, 1.05, (5, 7)))


def hair(head):
    """Rows of locks, each shaped like a leaf: narrow where it begins, widest before its middle, bending to a point."""
    piece = Piece()
    rng = np.random.default_rng(29)
    seg, across = 13, 5
    t = np.linspace(0, 1, seg)
    leaf = np.interp(t, (0, .12, .35, .55, .75, .9, 1), (.42, .70, 1, .97, .70, .36, .05))

    def way(left, v, s, turn):
        """A point on the way hair falls: from the parting over the head to the ends. turn: degrees off that way."""
        near = smooth(v, .3, 0)
        close = smooth(v, .26, 0)           # what falls around her face lies close to it
        if left:
            a1, a0 = 76 + 112 * v - FRINGE[0] * near, 32 + 158 * v - FRINGE[1] * near
        else:
            a1, a0 = -(66 + 115 * v - FRINGE[2] * near), 10 - 186 * v + FRINGE[3] * near
        root = part(.02 + .98 * v) + np.array([-.25 if left else .25, 0, .1])
        low = 158.0 - 1.2 * np.abs(np.sin(a1 * D)) + 1.6 * close
        top = min(root[2] + 2.6, 178.4)       # (it rises a little from the parting before it falls)
        z = top + (low - top) * s ** 1.45
        q = round_head((a0 + (a1 - a0) * smooth(s, -.05, .95) + turn) * D, z, 1 - .15 * close * smooth(s, .3, .8))
        return root + (q - root) * smooth(s, -.16, .34)

    for row, (s0, s1, n, width, shades) in enumerate(ROWS):
        tier = max(row - 1, 0)
        for i in range(n):
            u = (i + .5 + rng.uniform(-.2, .2)) / n
            if row == 0:
                u = .42 + .26 * (i + .5) / n
            left = u < .42
            v = u / .42 if left else ((u - .42) / .58) ** 1.4        # (closer together where they sweep over her forehead)
            front = smooth(v, .30, .08)
            end = min(s1 + rng.normal(0, .05), 1.05)
            begin = s0 + rng.normal(0, .03) if s0 > .1 or s0 and v > .2 else 0
            bend, drift, phase = rng.normal(0, 4.2) * (1 - front), rng.normal(0, 9) * (1 - front), rng.uniform(0, 6.28)
            path = np.array([way(left, v, begin + (end - begin) * k, bend * np.sin(k * 4.4 + phase) + drift * k ** 2) for k in t])
            for _ in range(3):
                path[1:-1] = path[1:-1] * .5 + (path[:-2] + path[2:]) * .25
            # each row lies over the one before, and every other lock of a row over its neighbours; the tips stand off a little
            lift = .30 * tier - .12 * (row == 0) + .15 * (i % 2) + rng.uniform(0, .10) * (1 - front) + (.15 + rng.uniform(0, .75)) * (1 - .22 * tier) * t ** 3 * (1 - .7 * front) - (.20 * smooth(t, .25, 0) if begin else 0)
            for _ in range(5):
                path += head.slope(path) * np.maximum(.42 + lift - head.at(path), 0)[:, None] * .8
                path[1:-1] = path[1:-1] * .5 + (path[:-2] + path[2:]) * .25
            along = np.gradient(path, axis=0)
            along /= np.linalg.norm(along, axis=1, keepdims=True)
            up = path - np.array([0, 1.9, 165.0])
            up /= np.linalg.norm(up, axis=1, keepdims=True)
            w = np.cross(along, up)
            for _ in range(4):      # (a lock does not twist sharply)
                w[1:-1] = w[1:-1] * .5 + (w[:-2] + w[2:]) * .25
                w[0], w[-1] = w[1], w[-2]
            w -= along * (w * along).sum(1, keepdims=True)
            w /= np.linalg.norm(w, axis=1, keepdims=True)
            up = np.cross(w, along)
            path += up * ((lift - 1.0) * (1 - .6 * front) * (smooth(t, -.1, .25) if not begin else 1))[:, None]
            half = width * rng.uniform(.62 + .3 * front, 1.18) * (1 - .25 * front) * leaf
            if not begin:       # (at the parting they stand side by side and fill it)
                half = half * np.interp(t, (0, .2), (1.35, 1))
            c = np.linspace(-1, 1, across)
            p = path[:, None] + w[:, None] * (half[:, None] * c)[..., None] - up[:, None] * (half[:, None] ** 2 * c ** 2 * .10 + .02)[..., None]
            p = p.reshape(-1, 3)
            for _ in range(3):      # (nor may its edges cut into her forehead)
                p += head.slope(p) * np.maximum(.36 + .13 * tier - head.at(p), 0)[:, None] * .8
            shade, flip = int(rng.integers(shades[0], shades[1] + 1)), rng.choice([-1, 1])
            uv = [((shade + .5 + flip * e * .485) / 8, 1 - k) for k in t for e in c]
            f = sheet_faces(seg, across)
            m = seg // 2 * across
            if np.cross(p[m + across] - p[m], p[m + 1] - p[m]) @ up[seg // 2] < 0:
                f = [g[::-1] for g in f]
            piece.add(list(p), f, uv)
    return piece.done()


def hair_normals(p):
    """Hair takes the light as one round shape: single strips would flicker between bright and black."""
    n = (p - np.array([0, 1.5, 164.5])) / np.array([1.0, 1.1, 1.25])
    return n / np.linalg.norm(n, axis=1, keepdims=True)


def earring(head):
    """A thin gold hoop in her left ear."""
    xs = np.arange(5, 9, .02)
    lobe = xs[np.nonzero(head.at(np.stack([xs, 0 * xs + 1.75, 0 * xs + 162.5], 1)) < 0)[0].max()]
    piece = Piece()
    a = np.linspace(0, 2 * np.pi, 19)
    tube(piece, np.stack([lobe - .10 + .12 * np.cos(a), 1.75 + .78 * np.sin(a), 161.7 + .78 * np.cos(a)], 1), .075, 5, caps=False)
    return piece.done()


def lashes():
    """Her upper lashes, one by one: from the side they are what shades the eye."""
    piece = Piece()
    rng = np.random.default_rng(5)
    wide, high, low, slant = body.EYE_SLOT
    for sx in (1, -1):
        for e in np.linspace(-.80, 1.0, 22):
            e = np.clip(e + rng.normal(0, .015), -.85, 1.0)
            d = np.array([wide * e, 0, slant * e + high * np.sqrt(max(1 - abs(e) ** 2.2, 0))])
            d[1] = -np.sqrt((body.EYE_R + .06) ** 2 - d[0] ** 2 - d[2] ** 2)
            out = d / np.linalg.norm(d) + np.array([.30 * e, -.10, -.02])
            t = np.linspace(0, 1, 4)[:, None]
            long = (.26 + .12 * (e + .8) / 1.8) * rng.uniform(.88, 1.1)
            path = body.EYE + d + out * long * t + np.array([.05 * e, 0, .20]) * long / .3 * t ** 2 * .8
            tube(piece, path * [sx, 1, 1], np.array([.042, .034, .022, .006]), 3, caps=False)
    return piece.done()
