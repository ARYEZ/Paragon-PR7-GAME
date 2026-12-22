# The Wayfarer's body and face, sculpted from the measurements of the design sheet (4 pixels of it are 1 cm).
import numpy as np
from field import Field, ball, limb, loft, muscle

STEP = 0.2
EYE = np.array([3.25, -6.52, 166.62])   # middle of her left eyeball
EYE_R = 1.4
EYE_SLOT = (1.42, .42, .33, .11)         # the opening between the lids: half its width, how far up, how far down, its slant


def mouth_line(ax):
    """How high her lips meet, away from the middle: the corners turn down."""
    return 160.62 - .52 * (np.minimum(ax, 2.6) / 2.5) ** 1.6

# Joints of her left arm and hand, in the pose of the sheet.
SHOULDER = np.array([16.8, 3.2, 141.5])
ELBOW = np.array([24.6, 5.0, 118.2])
WRIST = np.array([33.7, 0.6, 93.2])
FINGERS = {     # knuckle, two joints, tip, and how thick at each
    'index': [(37.0, -3.3, 86.4), (37.0, -3.7, 82.3), (35.9, -3.8, 79.9), (34.6, -3.8, 78.0), (.88, .80, .72, .62)],
    'middle': [(37.7, -1.0, 86.0), (37.5, -1.3, 81.4), (36.2, -1.4, 78.8), (34.6, -1.4, 76.8), (.90, .82, .74, .64)],
    'ring': [(37.6, 1.2, 86.3), (37.1, 1.1, 82.1), (35.6, 1.0, 79.6), (34.0, 1.0, 77.8), (.85, .77, .70, .60)],
    'pinky': [(36.9, 3.2, 87.2), (36.1, 3.3, 84.0), (34.8, 3.2, 82.0), (33.5, 3.1, 80.5), (.76, .68, .62, .54)],
}
THUMB = [(33.4, -2.2, 91.2), (32.6, -4.6, 88.2), (32.0, -5.7, 85.6), (31.6, -6.2, 83.2), (1.25, 1.02, .88, .72)]


def torso(f, plain=False):
    """The trunk. plain leaves out the small forms, as cloth lying over it does."""
    f.put(loft([(82, 0, 15.6, -10.2, 9.0), (88, 0, 17.6, -10.8, 9.8), (94, 0, 17.3, -11.3, 9.0), (100, 0, 15.6, -11.8, 7.7),
                (106, 0, 13.7, -12.2, 6.6), (112, 0, 11.7, -12.2, 5.7), (117, 0, 11.3, -12.2, 5.7), (122, 0, 12.0, -12.2, 6.7),
                (128, 0, 13.2, -11.8, 8.2), (134, 0, 14.0, -10.8, 9.2), (139, 0, 13.6, -8.6, 9.6), (143, 0, 11.6, -6.4, 9.2),
                (146.5, 0, 8.4, -4.9, 8.4), (149, 0, 5.5, -3.2, 7.4)], 2.35), 0.5)
    f.put(limb((3, 4.2, 150.5), (15.5, 4.2, 144.2), 2.6, 3.2), 4.0)                     # the slope of the shoulders
    f.put(muscle((6, 7.2, 143), (11, 7.2, 127), 5.0, 1.5, (0, 1, 0)), 3.0)               # shoulder blades
    f.put(muscle((12.6, 3.0, 137), (10.6, 3.5, 118), 3.6, 2.0, (0, 1, 0)), 2.5)          # sides of the back
    f.put(ball((6.7, 4.6, 87.5), (7.8, 6.2, 8.4)), 4.0)                                  # seat
    f.put(ball((6.3, -8.9, 131.8), (5.9, 5.3, 5.7)), 4.0 if not plain else 6.0)          # chest
    f.put(muscle((3, -7.2, 138), (14.5, -2.0, 138.5), 4.0, 1.9, (0, 1, 0)), 3.0)
    f.put(limb((1.6, -5.0, 145.2), (14.0, -.9, 146.2), .6, .7), 2.4)                  # collar bones
    if plain:
        return
    f.put(limb((0, -13.6, 124), (0, -13.4, 103), .55, .4), 1.3, cut=True)                # the line down the belly
    for z, w in ((122.6, 2.6), (118.1, 2.6), (113.4, 2.55)):
        f.put(ball((2.8, -11.5, z), (w, 1.35, 2.5)), 1.4)
    f.put(muscle((10.1, -7.2, 121), (8.4, -8.6, 106), 2.4, 1.6, (0, 1, 0)), 1.8)
    f.put(ball((0, -13.1, 110.4), (.38, 1.2, .55)), .5, cut=True)                        # navel
    f.put(limb((0, 9.6, 142), (0, 7.3, 108), .9, .8), 2.6, cut=True)                     # the groove of the spine
    f.put(muscle((2.7, 5.9, 122), (2.9, 6.0, 102), 1.9, 1.3, (0, 1, 0)), 2.6)


def legs(f):
    f.put(loft([(41, 14.7, 5.6, -4.2, 7.7), (43.5, 14.5, 5.9, -4.6, 8.3), (46.5, 14.1, 5.85, -5.0, 8.4), (49.5, 13.8, 5.7, -5.4, 7.9),
                (52.5, 13.2, 5.5, -6.0, 7.0), (55.5, 12.4, 5.6, -7.0, 5.9), (58.5, 12.0, 5.95, -8.0, 5.5), (61.5, 11.75, 6.2, -8.7, 5.3),
                (64.5, 11.7, 6.6, -9.2, 5.5), (67.5, 11.5, 7.1, -9.7, 5.9), (70.5, 11.1, 7.75, -10.1, 6.5), (75, 10.5, 8.5, -10.5, 7.6),
                (80, 9.9, 9.0, -10.6, 8.8), (86, 9.4, 8.2, -9.9, 8.8), (92, 9.0, 5.5, -7, 6)], 2.1), 3.0)
    f.put(muscle((15.0, -5.2, 78), (15.4, -4.6, 57), 3.0, 2.6), 2.2)                     # outer thigh
    f.put(muscle((9.0, -5.2, 66), (9.6, -4.4, 54.5), 2.2, 2.3), 1.8)                     # the drop above the knee
    f.put(muscle((12.0, -7.3, 78), (12.6, -6.2, 58), 2.8, 2.1), 2.0)
    f.put(ball((13.4, -4.8, 52.4), (2.5, 2.1, 2.7)), 1.6)                                # knee cap
    f.put(ball((13.8, -4.0, 47.6), (1.7, 1.4, 1.8)), 1.8)
    f.put(muscle((11.2, 4.4, 50), (12.2, 4.6, 40), 2.6, 2.6), 1.6)
    f.put(muscle((16.4, 4.2, 50), (16.6, 4.4, 40), 2.6, 2.6), 1.6)


def arm(f):
    f.put(limb(SHOULDER, ELBOW, 4.3, 3.5), 2.4)
    f.put(ball((17.8, 3.2, 139.6), (5.3, 5.7, 6.6), along_arm()), 2.6)                   # shoulder cap
    f.put(muscle((19.3, .9, 135), (24.0, 2.4, 119.5), 3.0, 2.9), 2.0)                    # biceps
    f.put(muscle((18.9, 6.6, 136.5), (23.2, 7.0, 121.5), 3.1, 2.6), 2.0)                 # triceps
    f.put(limb(ELBOW, WRIST, 3.5, 2.25), 1.6)
    f.put(muscle((24.6, 3.0, 122), (30.0, 2.3, 105), 3.6, 3.3), 2.0)                     # forearm
    f.put(muscle((23.9, 4.8, 117), (29.4, 3.3, 103), 3.0, 2.8), 2.0)
    f.put(ball(ELBOW + (.4, 2.5, .1), (1.4, 1.3, 1.6)), 1.4)


def along_arm():
    from field import along
    return along(SHOULDER, ELBOW)[[2, 1, 0]]


def hand(f):
    w = WRIST
    f.put(loft([(83.6, 37.2, .9, -3.6, 3.2), (85.4, 37.1, 1.25, -4.1, 3.9), (88, 36.4, 1.45, -4.0, 4.0), (91, 35.1, 1.6, -3.1, 3.7), (93.6, 33.8, 1.85, -2.0, 3.2)], 2.4), 1.0)
    f.put(muscle((33.6, -1.4, 92), (34.2, -3.4, 87.0), 1.9, 1.5), 1.2)                   # ball of the thumb
    f.put(muscle((35.0, 3.2, 92), (35.8, 3.1, 87.2), 1.2, 1.3), 1.0)
    for name, (a, b, c, d, r) in FINGERS.items():
        a, b, c, d = map(np.array, (a, b, c, d))
        f.put(limb(w + (a - w) * .45, a, .7, r[0] * .92), .9)
        f.put(limb(a, b, r[0], r[1]), .45)
        f.put(limb(b, c, r[1], r[2]), .3)
        f.put(limb(c, d, r[2], r[3]), .3)
        f.put(ball(a + (.35, 0, .1), .82 * r[0] / .88), .6)
        f.put(ball(b + (.12, 0, 0), r[1] * 1.03), .35)
    a, b, c, d, r = THUMB
    f.put(limb(a, b, r[0], r[1]), 1.1)
    f.put(limb(b, c, r[1], r[2]), .4)
    f.put(limb(c, d, r[2], r[3]), .4)


def neck(f):
    f.put(limb((0, 2.8, 143), (0, 1.4, 158), 5.4, 4.6), 2.4)
    f.put(limb((1.2, -4.0, 146), (4.3, 2.4, 160.5), .75, .9), 1.8)
    f.put(muscle((2.2, 6.0, 163), (4.6, 5.4, 147), 2.5, 2.4), 3.0)


def head(f):
    f.put(ball((0, 1.9, 168.0), (7.1, 9.3, 8.2)), 2.5)
    f.put(loft([(155.3, 0, 1.4, -7.8, -4.0), (156.0, 0, 3.0, -8.75, -1.8), (156.9, 0, 4.1, -9.15, .3), (158.4, 0, 4.95, -9.3, 2.0), (160.4, 0, 5.75, -9.3, 3.0),
                (162.5, 0, 6.2, -9.1, 3.5), (165, 0, 6.45, -8.75, 4), (167, 0, 6.45, -8.6, 4), (169.5, 0, 6.5, -8.95, 4), (172, 0, 6.0, -8.5, 4),
                (174, 0, 4.4, -6.6, 4), (175, 0, 2.2, -3.5, 3)], 2.12), 1.2)
    f.put(limb((4.9, .4, 160.1), (1.9, -6.8, 157.2), .7, .95), 2.0)                     # jaw
    f.put(ball((0, -8.7, 157.4), (1.8, 1.15, 1.1)), 1.5)                                # chin
    f.put(ball((4.4, -5.7, 163.9), (1.9, 1.75, 1.5)), 2.6)                               # cheek bones
    f.put(muscle((1.2, -8.55, 168.5), (5.2, -6.5, 169.2), .75, .62, (0, 1, 0)), 1.6)     # brow
    # the hollows the eyes sit in
    f.put(ball(EYE + (-.1, -2.15, .15), (2.15, 1.35, 1.05)), 1.5, cut=True)
    f.put(ball((1.55, -9.75, 166.7), (.6, .8, 1.1)), 1.1, cut=True)
    # nose
    f.put(limb((0, -8.55, 167.8), (0, -10.15, 164.0), .58, .68), 1.6)
    f.put(ball((0, -10.4, 163.8), (.80, .74, .66)), .8)
    f.put(ball((1.02, -9.45, 163.2), (.58, .82, .5)), .6)
    # mouth
    f.put(ball((0, -8.65, 160.4), (2.9, 1.2, 1.9)), 1.4)
    f.put(ball((0, -10.65, 161.9), (.3, .45, .6)), .7, cut=True)
    f.put(ball((0, -10.4, 159.05), (1.4, .6, .3)), .9, cut=True)
    # ear
    f.put(ball((6.7, 1.7, 164.2), (.55, 1.45, 2.6), [[.94, .3, 0], [-.3, .94, .15], [0, -.15, .98]]), .7)
    f.put(ball((7.3, 1.5, 164.6), (.35, .8, 1.5)), .4, cut=True)


def lids(f):
    """What has to stay sharp after the softening: the eyelids and the slot between them, the nostrils, the line of the mouth."""
    c = EYE
    f.put(muscle((.45, -9.85, 160.98), (2.25, -8.95, 160.25), .30, .42, (0, 1, 0), 1.25), .4)
    f.put(muscle((0, -9.78, 160.08), (1.6, -9.1, 160.08), .52, .6, (0, 1, 0), 1.25), .45)
    f.put(ball((0, -10.55, 161.45), (.28, .3, .35)), .4, cut=True)
    f.put(ball(c, EYE_R + .17), .45)

    wide, high, low, slant = EYE_SLOT

    def fn(x, y, z):
        u = (x - c[0]) / wide
        arch = np.sqrt(np.maximum(1 - np.abs(u) ** 2.2, 0))
        w = z - c[2] - slant * u
        side = np.maximum(w - high * arch, -low * arch - w)
        return np.maximum(np.maximum(side, (np.abs(u) - 1) * wide), EYE_R - .06 - np.sqrt((x - c[0]) ** 2 + (y - c[1]) ** 2 + (z - c[2]) ** 2))
    f.put((fn, (c[0] - 1.6, c[1] - 2.2, c[2] - .8), (c[0] + 1.6, c[1] + .1, c[2] + .8)), .1, cut=True)

    for i in range(8):      # the fold over the lid
        u, v = i / 4 - 1, (i + 1) / 4 - 1
        q = [np.array((t * 1.5, -np.sqrt(max((EYE_R + .2) ** 2 - (t * .95) ** 2 - .75, .1)), .84 - .46 * abs(t) ** 2.2 + slant * t)) for t in (u, v)]
        f.put(limb(c + q[0], c + q[1], .07, .07), .3, cut=True)
    f.put(ball((.5, -10.05, 162.95), (.24, .48, .25)), .25, cut=True)
    line = [np.array((x, y, mouth_line(x))) for x, y in ((0, -10.5), (.9, -10.32), (1.7, -9.85), (2.4, -9.25))]
    for a, b in zip(line, line[1:]):
        f.put(limb(a, b, .09, .08), .25, cut=True)


def soften(f):
    """Skin over muscle: nothing on a body has the hard edge of a shape on a shape. Hands stay as they are."""
    from scipy.ndimage import gaussian_filter
    x, y, z = f.points()
    ramp = lambda t, a, b: np.clip((t - a) / (b - a), 0, 1)
    trunk = (1 - ramp(z, 147, 153)) * (1 - ramp(x, 25, 30) * (1 - ramp(z, 92, 97)))
    face = ramp(z, 147, 153)
    big = gaussian_filter(f.v, .85 / f.step)
    small = gaussian_filter(f.v, .28 / f.step)
    f.v = (f.v * (1 - trunk - face) + big * trunk + small * face).astype(np.float32)


NECK = 153.0    # the head is sculpted finer than the rest, and the two meet on this level


def sculpt(fine=False):
    f = Field((-3, -15, 144), (10, 15, 178), .1) if fine else Field((-3, -15, 38), (41, 15, 178), STEP)
    torso(f)
    legs(f)
    arm(f)
    hand(f)
    head(f)
    neck(f)
    soften(f)
    lids(f)
    return f


def skin():
    """The whole skin as one mesh: (points, triangles, body field, head field)."""
    from field import whole
    body, face = sculpt(), sculpt(True)
    pts, tri, rings, base = [], [], [], 0
    for f, level in ((body, NECK - .2), (face, NECK)):
        k = int(round((level - f.lo[2]) / f.step))
        v, lo = (f.v[:, :, :k + 1], f.lo) if f is body else (f.v[:, :, k:], np.array([f.lo[0], f.lo[1], level]))
        p, t = whole(v, lo, f.step)
        e = np.sort(np.concatenate([t[:, :2], t[:, 1:], t[:, ::2]]), 1)
        u, n = np.unique(e, axis=0, return_counts=True)
        ring = np.unique(u[n == 1])
        ring = ring[np.abs(p[ring, 2] - level) < 1e-3]
        rings.append(ring[np.argsort(np.arctan2(p[ring, 1] - 1.5, p[ring, 0]))] + base)
        pts.append(p)
        tri.append(t + base)
        base += len(p)
    pts = np.concatenate(pts)
    ang = [np.arctan2(pts[r, 1] - 1.5, pts[r, 0]) for r in rings]
    i = j = 0
    strip = []
    a, b = rings
    while i < len(a) or j < len(b):                         # sew the two rings together
        na = ang[0][i + 1] if i + 1 < len(a) else np.pi * 2 * (i >= len(a)) + (ang[0][0] + 2 * np.pi)
        nb = ang[1][j + 1] if j + 1 < len(b) else np.pi * 2 * (j >= len(b)) + (ang[1][0] + 2 * np.pi)
        if na <= nb:
            strip.append((a[i % len(a)], a[(i + 1) % len(a)], b[j % len(b)]))
            i += 1
        else:
            strip.append((a[i % len(a)], b[(j + 1) % len(b)], b[j % len(b)]))
            j += 1
    return pts, np.concatenate(tri + [np.array(strip)]), body, face
