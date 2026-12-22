# The clay of the Wayfarer sculpt: a block of space that knows, at every point, how far the nearest surface is.
# Shapes are melted into it one after the other. Everything is in centimetres, in Blender's axes: she faces -Y, her
# left is +X, the ground is Z = 0. Only her left half (and a little past the middle) is kept: she is mirrored later.
import numpy as np
from scipy.ndimage import map_coordinates
from skimage.measure import marching_cubes

FAR = 4.0


class Field:
    def __init__(self, lo, hi, step):
        self.lo, self.step = np.array(lo, float), step
        self.n = np.ceil((np.array(hi, float) - self.lo) / step).astype(int) + 1
        self.v = np.full(self.n, FAR, np.float32)

    def _box(self, lo, hi):
        a = np.clip(np.floor((np.array(lo) - self.lo) / self.step).astype(int), 0, self.n)
        b = np.clip(np.ceil((np.array(hi) - self.lo) / self.step).astype(int) + 1, 0, self.n)
        if (b <= a).any():
            return None, None
        s = tuple(slice(i, j) for i, j in zip(a, b))
        axes = [(self.lo[k] + np.arange(a[k], b[k]) * self.step).astype(np.float32) for k in range(3)]
        return s, np.meshgrid(*axes, indexing='ij', sparse=True)

    def put(self, shape, k=1.0, cut=False):
        """Melts a shape in (or carves it out), k centimetres soft; its mirror image on her other side goes in too."""
        fn, lo, hi = shape
        twins = [(1, lo, hi)]
        if lo[0] > -hi[0] + 1e-6 or hi[0] > -lo[0] + 1e-6:
            twins.append((-1, (-hi[0], lo[1], lo[2]), (-lo[0], hi[1], hi[2])))
        for side, l, h in twins:
            pad = k + (0.5 if cut else FAR)
            s, p = self._box([c - pad for c in l], [c + pad for c in h])
            if s is None:
                continue
            d = np.broadcast_to(fn(p[0] * side, p[1], p[2]), self.v[s].shape).astype(np.float32)
            old = self.v[s]
            if cut:
                d = -d
                h_ = np.maximum(k - np.abs(old - d), 0) / k
                self.v[s] = np.maximum(old, d) + h_ * h_ * h_ * k / 6
            else:
                h_ = np.maximum(k - np.abs(old - d), 0) / k
                self.v[s] = np.minimum(old, d) - h_ * h_ * h_ * k / 6

    def at(self, p, order=1):
        """How far each point is from the surface (points may be on either side of her)."""
        q = np.array(p, float)
        q[:, 0] = np.abs(q[:, 0])
        return map_coordinates(self.v, ((q - self.lo) / self.step).T, order=order, mode='nearest')

    def slope(self, p, e=0.12):
        g = np.stack([self.at(p + d) - self.at(p - d) for d in np.eye(3) * e], 1)
        return g / np.maximum(np.linalg.norm(g, axis=1, keepdims=True), 1e-9)

    def points(self):
        s, p = self._box(self.lo, self.lo + (self.n - 1) * self.step)
        return p


def whole(v, lo, step, level=0.0):
    """The surface of a half block as a mesh of both halves: points and triangles, looking outwards."""
    m = int(round(-lo[0] / step))
    full = np.concatenate([v[:m:-1], v[m:]], 0)
    pts, tri, _, _ = marching_cubes(full, level)
    pts = pts * step + np.array([-(v.shape[0] - 1 - m) * step, lo[1], lo[2]])
    return pts, tri


# ---- shapes: each is (distance function, lowest corner, highest corner) ----
def ball(c, r, turn=None):
    """An egg: centre, three radii, and optionally the directions its radii point in (rows)."""
    c, r = np.array(c, float), np.array(r if np.ndim(r) else (r, r, r), float)
    R = np.eye(3) if turn is None else np.array(turn, float)
    ext = np.sqrt(((R * r[:, None]) ** 2).sum(0))

    def fn(x, y, z):
        x, y, z = x - c[0], y - c[1], z - c[2]
        q = [R[i, 0] * x + R[i, 1] * y + R[i, 2] * z for i in range(3)]
        k0 = np.sqrt(sum((q[i] / r[i]) ** 2 for i in range(3)))
        k1 = np.sqrt(sum((q[i] / r[i] ** 2) ** 2 for i in range(3)))
        return k0 * (k0 - 1) / np.maximum(k1, 1e-6)
    return fn, tuple(c - ext), tuple(c + ext)


def along(a, b, side=(0, 1, 0)):
    """Directions for an egg whose first radius runs from a to b."""
    u = np.array(b, float) - a
    u /= np.linalg.norm(u)
    w = np.cross(u, side)
    w /= np.linalg.norm(w)
    return np.array([u, np.cross(w, u), w])


def muscle(a, b, wide, thick, side=(0, 1, 0), longer=1.0):
    a, b = np.array(a, float), np.array(b, float)
    return ball((a + b) / 2, (np.linalg.norm(b - a) / 2 * longer, wide, thick), along(a, b, side))


def limb(a, b, ra, rb):
    """A rounded cone from a to b."""
    a, b = np.array(a, float), np.array(b, float)
    ba = b - a
    l2 = ba @ ba

    def fn(x, y, z):
        h = np.clip(((x - a[0]) * ba[0] + (y - a[1]) * ba[1] + (z - a[2]) * ba[2]) / l2, 0, 1)
        d = np.sqrt((x - a[0] - h * ba[0]) ** 2 + (y - a[1] - h * ba[1]) ** 2 + (z - a[2] - h * ba[2]) ** 2)
        return d - (ra + (rb - ra) * h)
    m = max(ra, rb)
    return fn, tuple(np.minimum(a, b) - m), tuple(np.maximum(a, b) + m)


def loft(rows, power=2.2):
    """A tube through level slices: rows of (z, middle x, half width, front y, back y), smoothly joined."""
    from scipy.interpolate import PchipInterpolator
    t = np.array(sorted(rows), float)
    f = PchipInterpolator(t[:, 0], t[:, 1:])
    z0, z1 = t[0, 0], t[-1, 0]

    def fn(x, y, z):
        zz = np.clip(z, z0, z1)
        s = f(zz.ravel()).astype(np.float32)
        cx, hw, yf, yb = (s[:, i].reshape(zz.shape) for i in range(4))
        cy, hb = (yf + yb) / 2, (yb - yf) / 2
        u, w = np.abs(x - cx) / hw, np.abs(y - cy) / hb
        k = (u ** power + w ** power) ** (1 / power)
        e = np.maximum(k, 1e-4)
        g = np.sqrt(((u / e) ** (power - 1) / hw) ** 2 + ((w / e) ** (power - 1) / hb) ** 2)
        d = (k - 1) / np.maximum(g, 1e-3)
        d = np.maximum(d, -np.minimum(hw, hb))
        out = np.abs(z - zz)
        return np.where(out > 0, np.sqrt(np.maximum(d, 0) ** 2 + out ** 2) + np.minimum(d, 0) * 0, d)
    lo = ((t[:, 1] - t[:, 2]).min(), t[:, 3].min(), z0)
    hi = ((t[:, 1] + t[:, 2]).max(), t[:, 4].max(), z1)
    return fn, lo, hi
