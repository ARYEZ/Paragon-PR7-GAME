# Paints the Wayfarer: for every dot of every picture it knows which point of her it covers, and works out the colour,
# the fine relief and the shine there. Skin and face come from the design sheet, seen from its four sides; cloth, leather,
# beads and hair are drawn by rule, finer than the sheet shows them. Writes <set>_Color.jpg, _Normal.png and _ORM.jpg
# (red: hollows, green: roughness, blue: metal). The green of the normals points down, as Unreal wants it.
import os

import bpy
import numpy as np
from PIL import Image
from scipy import ndimage as nd

import body
import outfit

ART = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), 'Art', 'Characters', 'Wayfarer')
rgb = lambda r, g, b: np.array([r, g, b]) / 255.0
smooth = outfit.smooth
_rng = np.random.default_rng(41)
_BOX = _rng.random((48, 48, 48)).astype(np.float32)


def noise(p, size, octaves=3, stretch=(1, 1, 1)):
    """Soft randomness in space, -1 to 1; size is that of its largest blots in cm."""
    out, amp, tot = 0, 1.0, 0
    q = np.asarray(p) / (np.array(stretch) * size)
    for o in range(octaves):
        out = out + amp * nd.map_coordinates(_BOX, (q * 2 ** o + 7.3 * o).T, order=1, mode='grid-wrap')
        tot += amp
        amp *= .55
    return (out / tot - .5) * 2.6


def mix(a, b, t):
    t = np.asarray(t)
    return a + (b - a) * (t[..., None] if np.ndim(a) > np.ndim(t) or np.ndim(b) > np.ndim(t) else t)


# ---- normals, tangents and hollows of the parts ----
def dress(parts):
    """Gives every part its smooth normals and tangents (as Unreal will work them out) and how hidden each point is."""
    from mathutils import Vector
    from mathutils.bvhtree import BVHTree
    allp, allt, base = [], [], 0
    for q in parts:
        m = bpy.data.meshes.new('t')
        m.from_pydata(q['p'].tolist(), [], q['t'].tolist())
        m.uv_layers.new(name='UVMap').data.foreach_set('uv', q['uv'].ravel())
        m.shade_smooth()
        m.calc_tangents()
        n = len(m.loops)
        for key, attr, w in (('n', 'normal', 3), ('tan', 'tangent', 3), ('sign', 'bitangent_sign', 1)):
            a = np.empty(n * w)
            m.loops.foreach_get(attr, a)
            q[key] = a.reshape((-1, 3, 3) if w == 3 else (-1, 3))
        if len(m.polygons) != len(q['t']):
            raise RuntimeError(q['name'] + ' has doubled triangles')
        bpy.data.meshes.remove(m)
        allp.append(q['p'])
        allt.append(q['t'] + base)
        base += len(q['p'])
    tree = BVHTree.FromPolygons(np.concatenate(allp).tolist(), np.concatenate(allt).tolist())
    g = (1 + 5 ** .5) / 2
    k = np.arange(28)
    e = np.arcsin(np.sqrt((k + .5) / 28))
    local = np.stack([np.sin(e) * np.cos(2 * np.pi * k / g), np.sin(e) * np.sin(2 * np.pi * k / g), np.cos(e)], 1)
    for q in parts:
        vn = np.zeros_like(q['p'])
        np.add.at(vn, q['t'].ravel(), q['n'].reshape(-1, 3))
        vn /= np.maximum(np.linalg.norm(vn, axis=1, keepdims=True), 1e-9)
        w = np.cross(vn, np.where(np.abs(vn[:, 2:]) < .9, [[0, 0, 1.0]], [[0, 1.0, 0]]))
        w /= np.maximum(np.linalg.norm(w, axis=1, keepdims=True), 1e-9)
        b = np.cross(vn, w)
        open_ = np.zeros(len(vn))
        start = q['p'] + vn * .18
        for d in local:
            r = w * d[0] + b * d[1] + vn * d[2]
            for i in range(len(vn)):
                hit = tree.ray_cast(Vector(start[i]), Vector(r[i]), 11.0)[3]
                open_[i] += 1 if hit is None else (hit / 11.0) ** .8
        q['ao'] = (open_ / len(local))[q['t']]


def raster(parts, size):
    """Which point each dot of a picture covers."""
    keys = {'pos': 3, 'n': 3, 'tan': 3, 'sign': 1, 'cm': 2, 'ao': 1}
    out = {k: np.zeros((size, size, w), np.float32) for k, w in keys.items()}
    out['id'] = np.full((size, size), -1, np.int16)
    out['cmpt'] = np.ones((size, size), np.float32)
    for pi, q in enumerate(parts):
        corner = {'pos': q['p'][q['t']], 'n': q['n'], 'tan': q['tan'], 'sign': q['sign'][..., None], 'cm': q['cm'], 'ao': q['ao'][..., None]}
        uv = np.stack([q['uv'][..., 0] * size - .5, (1 - q['uv'][..., 1]) * size - .5], -1)
        stack = np.concatenate([corner[k] for k in keys], -1)
        lo = np.maximum(np.floor(uv.min(1)).astype(int) - 1, 0)
        hi = np.minimum(np.ceil(uv.max(1)).astype(int) + 2, size)
        for i in range(len(uv)):
            a, b, c = uv[i]
            det = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
            if abs(det) < 1e-9:
                continue
            xs = np.arange(lo[i, 0], hi[i, 0])
            ys = np.arange(lo[i, 1], hi[i, 1])[:, None]
            w1 = ((xs - a[0]) * (c[1] - a[1]) - (ys - a[1]) * (c[0] - a[0])) / det
            w2 = ((b[0] - a[0]) * (ys - a[1]) - (b[1] - a[1]) * (xs - a[0])) / det
            w0 = 1 - w1 - w2
            grow = .75 * max(abs(b - a).max(), abs(c - a).max(), abs(c - b).max()) / abs(det)      # a touch over the edge
            on = (w0 >= -grow) & (w1 >= -grow) & (w2 >= -grow)
            if not on.any():
                continue
            y, x = np.nonzero(on)
            w = np.stack([w0[y, x], w1[y, x], w2[y, x]], 1)
            strict = (w >= -1e-6).all(1)
            y, x = y + lo[i, 1], x + lo[i, 0]
            free = strict | (out['id'][y, x] < 0)
            y, x, w = y[free], x[free], np.clip(w[free], 0, 1)
            v = (w / w.sum(1, keepdims=True)) @ stack[i]
            k0 = 0
            for k, n in keys.items():
                out[k][y, x] = v[:, k0:k0 + n]
                k0 += n
            out['id'][y, x] = pi
            p3 = q['p'][q['t'][i]]
            out['cmpt'][y, x] = np.sqrt(np.linalg.norm(np.cross(p3[1] - p3[0], p3[2] - p3[0])) / abs(det))
    return out


# ---- the design sheet ----
def sheet():
    return np.asarray(Image.open(os.path.join(ART, 'design_sheet.webp')).convert('RGB')).astype(np.float32) / 255


def spread(img, good):
    """Fills what must not be used (hair, cloth, background) with the nearest skin, blurred."""
    idx = nd.distance_transform_edt(~good, return_distances=False, return_indices=True)
    fill = img[idx[0], idx[1]]
    soft = nd.gaussian_filter(fill, (5, 5, 0))
    w = nd.gaussian_filter(good.astype(np.float32), 1.2)
    w = np.clip(w * 2 - 1, 0, 1)[..., None]
    return img * w + soft * (1 - w)


def flatten(img, good, keep):
    """Takes most of the light and shade out of a view, since the game brings its own light; keep says how much stays."""
    lum = img.mean(2)
    w = good.astype(np.float32)
    blur = nd.gaussian_filter(lum * w, 9) / np.maximum(nd.gaussian_filter(w, 9), 1e-3)
    mid = np.median(lum[good])
    blur = np.where(blur > .05, blur, mid)
    return img * ((blur / mid) ** (keep - 1))[..., None]


def poly_mask(shape, pts):
    from PIL import ImageDraw
    m = Image.new('L', (shape[1], shape[0]))
    ImageDraw.Draw(m).polygon([tuple(p) for p in pts], fill=1)
    return np.asarray(m).astype(bool)


HEAD_CX = 266.0
BODY_CX = 264.0


def views():
    a = sheet()
    H, W = a.shape[:2]
    py, px = np.mgrid[0:H, 0:W].astype(np.float32)
    ink = a.min(2) < .90
    red = (a[..., 0] - np.maximum(a[..., 1], a[..., 2]) > .24) & (a[..., 0] < .80) & (a[..., 1] < .42)
    red = nd.binary_dilation(red, iterations=3)
    out = {}
    for name, top, flip in (('front', 0, 1), ('back', 767, -1)):
        x, z = (px - (BODY_CX if flip > 0 else 264.5)) / 4 * flip, (730 - (py - top)) / 4
        up, lo = outfit.top_edges(x, np.full_like(x, -12.0 * flip))
        bad = (z < up + 1.6) & (z > lo - 1.8) & (np.abs(x) < 14.6)
        bad |= (x > 6.0) & (x < 13.5) & (z > 138) & (z < 154)
        t = (np.abs(x) - body.ELBOW[0]) * outfit.ARM[0] / (1 - outfit.ARM[1] ** 2) + (z - body.ELBOW[2]) * outfit.ARM[2] / (1 - outfit.ARM[1] ** 2)
        bad |= (np.abs(x) > 20) & (t > outfit.CUFF[0] - 2.6) & (t < outfit.CUFF[1] + 4.0)
        bad |= (np.abs(x) < 24.5) & (z < 115) & (z > 65)
        bad |= z < 46
        good = nd.binary_erosion(ink & ~red, iterations=3) & ~bad & (z < 152.5) & (z > 0)
        good &= (py >= top) & (py < top + 760) & (px > 60) & (px < 470)
        out[name] = (a, good)
    # the face, from the front and from her left; hair lies over some of it
    f = [(283, 38), (291, 60), (292.5, 77), (290, 92), (286.5, 101), (278, 107), (260, 107), (248, 101), (243.5, 90), (242, 80), (244, 68), (250, 57), (262, 45), (272, 38)]
    good = poly_mask((H, W), f)
    good |= poly_mask((H, W), [(249, 106), (284, 106), (286, 118), (286, 133), (243, 133), (246, 118)])
    trim = nd.binary_erosion(good, iterations=3)      # (beside her jaw the paper shows between the tips of her hair)
    out['face'] = (a, np.where(py > 86, trim, nd.binary_erosion(good, iterations=1)))
    s = [(731, 38), (738, 44), (744, 55), (750, 68), (752, 80), (752, 92), (757, 104), (772, 110), (778, 118), (780, 128), (745, 132), (742, 118), (737, 106), (724, 105), (718, 100), (716, 90), (714, 78), (720, 66), (721, 52), (726, 42)]
    good = poly_mask((H, W), s) & ink
    out['side'] = (a, np.where(py > 94, nd.binary_erosion(good, iterations=4), nd.binary_erosion(good, iterations=2)))
    done = {}
    for k, (img, good) in out.items():
        flat = flatten(img, good, .45 if k in ('front', 'back') else .92)
        done[k] = spread(flat, good), good
    return done


def look(img, px, py):
    q = np.stack([py, px])
    return np.stack([nd.map_coordinates(img[..., c], q, order=3, mode='nearest', prefilter=True) for c in range(3)], 1)


SKIN = rgb(206, 147, 104)


def around(x, y):
    """How far round the side of her head a spot is: 0 where the front view shows it best, 1 where the side view does."""
    return smooth(np.degrees(np.arctan2(np.abs(x), -1.0 - y)), 28, 72) * smooth(np.abs(x), 1.6, 3.2)


def match(col, p, n):
    """The last step towards the sheet: how much lighter, darker or warmer each spot of her face has to be for the finished
    head to come out as the sheet has it. Measured by comparing the two, four dots to a centimetre from z 173.5 down: the
    first 72 columns from the front (x -9 to 9), the other 48 from her left (y -12 to 0). Mid grey is no change, white four
    times as light."""
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'face_match.png')
    if not os.path.exists(path):
        return col
    m = np.asarray(Image.open(path).convert('RGB')).astype(np.float32) / 255
    x, y, z = p.T
    look_up = lambda part, u: np.stack([nd.map_coordinates(part[..., c], [(173.5 - z) * 4 - .5, u * 4 - .5], order=1, mode='nearest') for c in range(3)], 1)
    side = around(x, y)
    gain = 2 * mix(look_up(m[:, :72], x + 9), look_up(m[:, 72:], y + 12), side) - 1
    gain = np.maximum(gain, -.9 + .85 * smooth(z, 158.6, 157.0)[:, None] * smooth(np.abs(x) - y * .35, 2.6, 4.2)[:, None])        # (no painted shadow under her jaw: the game throws its own)
    return np.clip(col, 0, 1) * 4 ** (gain * (smooth(y, -.5, -3.0) * smooth(z, 154.8, 156.4) * smooth(-n[:, 2], .85, .45))[:, None] / 2.2)


def paint_skin(p, n, v, head):
    x, y, z = p.T
    tone = lambda view: SKIN / np.median(v[view][0][v[view][1]], axis=0)
    wf = np.clip(-n[:, 1] + .12, 0, 1) ** 2 + 1e-4
    wb = np.clip(n[:, 1] + .12, 0, 1) ** 2 + 1e-4
    col = (look(v['front'][0], BODY_CX + x * 4, 730 - z * 4) * tone('front') * wf[:, None] + look(v['back'][0], 264.5 - x * 4, 767 + 730 - z * 4) * tone('back') * wb[:, None]) / (wf + wb)[:, None]
    rough = .50 + .05 * noise(p, 6)
    h = .010 * noise(p, .30, 2) + .012 * noise(p, 1.1, 2)
    if not head:
        # two painted bands on each arm
        ax = np.abs(x)
        u = (body.ELBOW - body.SHOULDER) / np.linalg.norm(body.ELBOW - body.SHOULDER)
        t = (np.stack([ax, y, z], 1) - body.SHOULDER) @ u + .06 * noise(p, 2.5, 2)
        arm = (ax > 14.5) & (t > 2)
        band = np.maximum(smooth(np.abs(t - 8.35), 1.0, .88), smooth(np.abs(t - 11.95), 1.0, .88)) * arm
        wear = np.clip(.97 - .30 * smooth(noise(p, 1.0, 4), .45, .95), 0, 1)
        col = mix(col, rgb(140, 44, 42) * (1 + .10 * noise(p, 2.0, 3))[:, None], band * wear)
        rough = rough + .14 * band
        knuckle = np.zeros(len(p))
        for f in body.FINGERS.values():
            for j, r in ((0, 1.0), (1, .75), (2, .6)):
                d = np.linalg.norm(np.stack([ax, y, z], 1) - np.array(f[j]) - (.7, 0, .2), axis=1)
                knuckle = np.maximum(knuckle, smooth(d, r * 1.4, r * .4))
            tip, prev = np.array(f[3]), np.array(f[2])
            out = np.array([.93, 0, .36])
            d = np.stack([ax, y, z], 1) - (tip + (prev - tip) * .12)
            along = d @ ((tip - prev) / np.linalg.norm(tip - prev))
            nail = smooth(np.abs(along), .56, .46) * smooth(np.abs(d[:, 1]), .47, .38) * smooth(d @ out, .22, .34)
            col = mix(col, rgb(226, 178, 152), nail * .8)
            rough = rough - .2 * nail
            h = h + .03 * nail
        col = mix(col, rgb(190, 120, 90), knuckle * .35)
    face = smooth(z, 153.2, 156.0)
    if head:
        # (hair covers part of one side of her face in the sheet: the other side stands in for it, mirrored)
        good = nd.gaussian_filter(nd.binary_erosion(v['face'][1], iterations=2).astype(np.float32), 2.2)
        px, qx, py = HEAD_CX + x * 4, HEAD_CX - x * 4, 730 - z * 4
        a = nd.map_coordinates(good, np.stack([py, px]), order=1) ** 2 + 1e-3
        b = (nd.map_coordinates(good, np.stack([py, qx]), order=1) ** 2) * (1 - .98 * smooth(a, .15, .85)) + 1e-3
        fc = (look(v['face'][0], px, py) * a[:, None] + look(v['face'][0], qx, py) * b[:, None]) / (a + b)[:, None] * tone('face')
        sc = look(v['side'][0], 757 + 4 * (-9.03 + (y + 9.1) / .925), 730 - 4 * (166.89 + (z - 166.56) / .925)) * tone('side')      # (drawn a little larger than the front: see body.PROFILE)
        ws = around(x, y) + 1e-3        # (from one picture to the other gradually, going round her head)
        wf = 1.002 - ws
        fc = (fc * wf[:, None] + sc * ws[:, None]) / (wf + ws)[:, None]
        behind = smooth(y, -3.0, 1.0) * (1 - smooth(-n[:, 1], .3, .7))
        fc = mix(fc, SKIN, .95 * smooth(np.maximum(np.abs(x) - np.interp(z, [165, 168, 170.5], [5.0, 4.2, 2.9]), z - 170.8), 0, .9))      # (there the sheet shows the shadow of her hair)
        fc = mix(fc, SKIN * np.array([.97, .95, .94]), behind)
        col = mix(col, fc, face)
        chin = np.linalg.norm(np.stack([x, (z - 157.9) * 1.2], 1), axis=1)
        col = mix(col, SKIN, .25 * smooth(chin, 2.6, .8) * face)      # (the sheet's light on her chin)
        col = mix(col, SKIN * .90, .85 * smooth(-n[:, 2], .10, .5) * smooth(z, 160.5, 159) * (y < 3))      # (and the shadow under her jaw)
        ax = np.abs(x)
        front = smooth(y, -5.0, -6.5)
        # warmth: cheeks, nose, ears
        for c, r, amt in (((4.3, -7.4, 163.3), 2.4, .20), ((0, -10.6, 163.7), 1.3, .22), ((7.0, 1.6, 164), 2.4, .30)):
            d = np.linalg.norm(np.stack([ax, y, z], 1) - c, axis=1)
            col = mix(col, rgb(198, 112, 84), amt * smooth(d, r, r * .2))
        # brows, hair by hair: soft where they begin, thin where they end
        bz = np.interp(ax, [1.1, 2.2, 3.3, 4.0, 4.7, 5.2], [168.14, 168.33, 168.56, 168.62, 168.48, 168.20])
        bw = np.interp(ax, [1.0, 1.5, 3.3, 4.4, 5.2], [.16, .26, .24, .17, .05])
        lean = np.sin((ax * 1.0 + (z - bz) * -1.3) * 17 + 3 * noise(p, .5, 2)) * .5 + .5
        brow = smooth(np.abs(z - bz) / bw, 1.45, .35) * smooth(ax, .95, 2.1) * smooth(ax, 5.35, 5.0) * front
        col = mix(col, rgb(60, 36, 25), brow * (.62 + .30 * lean))
        # lids: a dark line of lashes above that runs out past the corner, a soft one below, and a shade in the fold
        wide, high, low, slant = body.EYE_SLOT
        e = (ax - body.EYE[0]) / wide
        arch = np.sqrt(np.maximum(1 - np.abs(e) ** 2.2, 0))
        up, lo = body.EYE[2] + slant * e + high * arch, body.EYE[2] + slant * e - low * arch
        near = smooth(e, -1.12, -1.0) * smooth(e, 1.20, 1.02) * front
        col = mix(col, rgb(112, 68, 48), near * smooth(z - up, 1.0, .15) * (z > up - .2) * .34)
        col = mix(col, rgb(56, 30, 20), near * smooth(z - up, .56 - .13 * (1 - np.clip(e, -1, 1)) - .25 * np.clip(e - .9, 0, .4) / .4, .10) * (z > up - .35) * smooth(z - up, -.16, -.08) ** (e > 1) * .92)
        col = mix(col, rgb(110, 66, 48), near * smooth(lo - z, .22, .02) * (z < lo + .3) * .55)
        rough = mix(rough, .85, np.maximum(brow, near * smooth(z - up, .6, .3) * (z > up - .35)))      # (hair does not shine like skin)
        # lips
        line = body.mouth_line(ax)
        m = np.clip(1 - (ax / 2.5) ** 2, 0, 1)
        top = line + .10 + .46 * m ** .9 - .14 * smooth(ax, .45, 0)
        low_ = line - .06 - .76 * np.clip(1 - (ax / 1.95) ** 2, 0, 1) ** .9
        upper = smooth(z, top + .10, top - .08) * (z >= line) * (ax < 2.5) * front * (y < -8.4)
        lower = smooth(z, low_ - .16, low_ + .14) * (z < line) * (ax < 1.95) * front * (y < -8.4)
        lip = np.maximum(upper, lower)
        col = mix(col, rgb(122, 58, 44), upper * .78)
        col = mix(col, rgb(222, 142, 125), lower * .78)
        col = mix(col, rgb(92, 46, 36), smooth(np.abs(z - line), .12, .03) * smooth(ax, 2.5, 1.7) * front * .75)
        rough = rough - .06 * face - .12 * lip
        col = mix(col, rgb(70, 36, 28), smooth(np.linalg.norm(np.stack([(ax - .68) * .85, (y + 10.3) * .5, z - 163.0], 1), axis=1), .42, .10) * .42)
        fk = noise(p, .42, 1)
        col = mix(col, rgb(150, 92, 64), smooth(fk, .72, .95) * .10 * smooth(np.abs(z - 163.8), 2.6, .8) * front)
        # under the hair
        edge = np.maximum(z - (173.9 - .75 * np.maximum(ax - 2, 0)), np.minimum(y + 1.6 + .30 * (z - 164), z - 158.5 + .5 * np.maximum(3 - y, 0)))
        ear = np.linalg.norm(np.stack([ax - 7.0, (y - 1.6) * .8, (z - 164.2) * .55], 1), axis=1) < 1.5
        scalp = smooth(edge + .5 * noise(p, .8, 2), -.3, .7) * ~ear
        col = mix(col, rgb(112, 101, 104) * (1 + .3 * noise(p, .5, 2, (1, 1, 4)))[:, None], scalp)
        rough = mix(rough, .75, scalp)
    if head:
        col = match(col, p, n)
    fine = 1 + .035 * noise(p, .5, 3) + .03 * noise(p, 5, 2)
    return np.clip(col * fine[:, None], 0, 1), h, np.clip(rough, .2, 1), np.zeros(len(p))


def suede(p, base, deep=1.0):
    blot, fibre = noise(p, 7, 3), noise(p, .22, 2)
    vein = 1 - np.abs(noise(p, 2.6, 4))
    vein = smooth(vein, .80, 1.0)
    col = base * (1 + .05 * blot + .085 * fibre - .028 * vein * deep)[:, None]
    col = mix(col, base * np.array([.90, .84, .78]), .30 * smooth(noise(p + 31, 11, 3), .25, .9))
    return col, .014 * fibre - .010 * vein * deep + .02 * noise(p, 1.2, 2), .90 + .04 * fibre


def stitches(col, h, dist, run, at=.75, thread=rgb(120, 86, 56), long=1.05, on=.6):
    """A seam at some way from an edge: a pressed line and the thread that goes in and out of it."""
    line = smooth(np.abs(dist - at), .16, .06)
    dash = smooth(np.abs((run / long) % 1 - .5), on / 2 + .05, on / 2 - .05)
    col = mix(col, col * .80, line * (1 - dash) * .8)
    col = mix(col, thread, line * dash * .85)
    col = mix(col, col * 1.10, smooth(dist, .5, .05))
    return col, h + .045 * line * dash - .035 * smooth(np.abs(dist - at), .4, .1)


def leather(p, base=rgb(74, 51, 42), worn=None):
    blot = noise(p, 5, 4)
    grain = noise(p, .28, 2)
    crack = smooth(1 - np.abs(noise(p, 1.5, 4)), .88, 1.0)
    col = base * (1 + .15 * blot + .08 * grain - .09 * crack)[:, None]
    col = mix(col, rgb(116, 78, 58), .34 * smooth(noise(p + 9, 3.2, 4), .35, .95))
    if worn is not None:
        col = mix(col, rgb(138, 94, 66), np.clip(worn, 0, 1) * .55)
    return col, .018 * grain - .013 * crack, np.clip(.50 + .10 * blot + .05 * grain, .3, .8)


TAN = rgb(196, 160, 124)


def turn(field, p, e=.35):
    """How much the surface bends outwards at each point: edges get worn there."""
    c = field.at(p)
    return np.clip((sum(field.at(p + d) + field.at(p - d) for d in np.eye(3) * e) - 6 * c) / e * .8, -1, 1)


def paint_part(kind, p, n, cm, fields, v):
    x, y, z = p.T
    u, w = cm.T
    metal = np.zeros(len(p))
    if kind == 'top':
        col, h, r = suede(p, TAN)
        rim = -fields['rim'].at(p)
        up, lo = outfit.top_edges(x, y)
        run = np.where(np.abs(y + 1.5) > 7, x * 1.05, y) + .3 * z
        col, h = stitches(col, h, rim, run, .85)
        trim = np.maximum(smooth(up - z, 1.25, 1.1) * (x < 7.4), smooth(np.minimum(z - 143.2, 3.5 - y), -.1, .1) * (x > 5.5))
        trim = np.maximum(trim, smooth(rim, .55, .45) * (x > 8) * (z > lo + 2))
        lc, lh, lr = leather(p)
        return mix(col, lc, trim), h * (1 - trim) + (lh - .06) * trim, r * (1 - trim) + lr * trim, metal
    if kind == 'shorts':
        col, h, r = suede(p, rgb(154, 122, 90), .4)
        col, h = stitches(col, h, z - 73.0, np.arctan2(y + 1, np.abs(x) - 10.5) * 9, 1.35, rgb(196, 160, 118), .7)
        for at in (np.abs(np.abs(x) - 14.2) + 9 * (y > -1), np.abs(y + 1.2) + 9 * (np.abs(x) < 12)):
            line = smooth(at, .16, .05)
            col, h = mix(col, col * .72, line), h - .05 * line
            thread = smooth(np.abs(at - .42), .10, .04) * smooth(np.abs((z / .6) % 1 - .5), .34, .26)
            col, h = mix(col, rgb(196, 160, 118), thread * .8), h + .03 * thread
        weave = np.sin((x + y) * 42) * np.sin(z * 42)
        return col * (1 + .04 * weave)[:, None], h + .008 * weave, r, metal
    if kind in ('skirt', 'underskirt'):
        col, h, r = suede(p, TAN if kind == 'skirt' else TAN * .93)
        phi = u / 18.5
        lining = w < 45
        z_ = np.where(lining, w + 70, w)
        t = np.clip((110.5 - z_) / 39.0, 0, 1)
        if kind == 'skirt':
            low = (z_ - outfit.hem(phi)) * .88
            side = np.minimum(phi - outfit.START((110.5 - z_) / np.maximum(110.5 - outfit.hem(phi), 1)), outfit.END((110.5 - z_) / np.maximum(110.5 - outfit.hem(phi), 1)) - phi) * 21
            use = side < low
            d = np.where(use, side, low)
            col, h = stitches(col, h, d, np.where(use, z_, u * 1.1), .95)
            near = smooth(low, 2.2, 0)
            col = mix(col, col * np.array([.92, .88, .84]), near * .6)
        else:
            low = z_ - 82.0
            col = mix(col, rgb(214, 184, 146), smooth(low + .8 * noise(p, .8, 3), 1.6, .2) * .7)
        edge = w > 149
        col = np.where(edge[:, None], TAN * .72 * (1 + .1 * noise(p, .5, 2))[:, None], col)
        h = np.where(edge, 0, h)
        col = np.where((lining & ~edge)[:, None], col * .66, col)
        # long soft folds
        return col * (1 + .05 * np.sin(phi * 7 + .4) * smooth(z, 104, 84))[:, None], h, r, metal
    if kind == 'fold':
        col, h, r = suede(p, TAN * .97)
        crease = smooth(1 - np.abs(noise(p, 6, 2, (2.4, 2.4, .35))), .75, 1)
        return col * (1 - .16 * crease)[:, None], h - .07 * crease, r, metal
    if kind == 'fringe':
        col, h, r = suede(p, TAN * .96, .3)
        strand = _rng.random(200)[(u / 2.2).astype(int) % 200]
        return np.clip(col * (.82 + .30 * strand)[:, None] * (1 - .20 * smooth(-w, 3, 6))[:, None], 0, 1), h, r, metal
    if kind == 'boot':
        f = fields['boot']
        worn = np.maximum(turn(f, p) * 1.1, .9 * smooth(y, -11.5, -17) * smooth(z, 1.4, 2.2) * (.6 + .4 * noise(p, 2, 3)))
        col, h, r = leather(p, worn=worn)
        toe = smooth(y, -10.5, -15.5) * smooth(z, 1.4, 1.9)
        col = mix(col, rgb(122, 78, 54), toe * (.55 + .25 * noise(p, 1.6, 3)))
        sole = smooth(z, 1.41, 1.33)
        sc = rgb(158, 118, 82) * (1 + .10 * noise(p, 3, 3) + .05 * np.sin(z * 14))[:, None]
        sc = mix(sc, rgb(92, 66, 48), smooth(z, .55, .1) * .7)
        col, h, r = mix(col, sc, sole), h * (1 - sole), mix(r, .82, sole)
        t = np.abs(z - 39.55)
        col, h = mix(col, col * .5, smooth(t, .22, .06)), h - .06 * smooth(t, .3, .05)
        inside = smooth(z, 42.4, 42.9) * (np.hypot(x - 14.4, y - 2) < 6.6) * (n[:, 2] > -.2) * (z < 43.8)
        return mix(col, col * .45, inside), h, r, metal
    if kind == 'bracer':
        f = fields['bracer']
        col, h, r = leather(p, worn=turn(f, p) * 1.1)
        t = (p - body.ELBOW) @ outfit.ARM
        k = (t - outfit.CUFF[0]) / (outfit.CUFF[1] - outfit.CUFF[0])
        for at in (.165, .905):
            d = np.abs(k - at) * 22
            col, h = mix(col, col * .5, smooth(d, .22, .06)), h - .06 * smooth(d, .3, .05)
        return col, h, r, metal
    if kind == 'pouch':
        col, h, r = leather(p, rgb(68, 47, 40))
        return col, h, r + .02, metal
    if kind == 'belt':
        col, h, r = leather(p, rgb(66, 45, 37))
        return col, h + .03 * np.sin(u * 3.1) * smooth(noise(p, 4, 2), 0, .8), r, metal
    if kind == 'shell':
        col = rgb(226, 212, 188) * (1 + .07 * noise(p, 1.0, 3) - .10 * smooth(1 - np.abs(noise(p, .9, 3)), .9, 1))[:, None]
        return col, .012 * noise(p, .5, 2), .38 + .08 * noise(p, 1, 2), metal
    if kind == 'wood':
        ring = np.sin(u * 5 + noise(p, 1, 2) * 1.5)
        return rgb(142, 92, 58) * (1 + .22 * ring + .08 * noise(p, .5, 2))[:, None], .02 * ring, np.full(len(p), .6), metal
    if kind == 'lace':
        twist = np.sin(u * 9 + w * 6)
        return rgb(232, 186, 122) * (1 + .13 * twist + .08 * noise(p, 1.5, 3))[:, None], .02 * twist, np.full(len(p), .72), metal
    if kind == 'cord':
        return leather(p, rgb(84, 56, 42)) + (metal,)
    if kind in ('brass', 'earring'):
        return rgb(196, 146, 74) * (1 + .10 * noise(p, .4, 2))[:, None], .01 * noise(p, .3, 2), np.full(len(p), .36), metal + 1
    if kind == 'lash':
        return np.broadcast_to(rgb(34, 22, 18), (len(p), 3)), np.zeros(len(p)), np.full(len(p), .8), metal
    raise KeyError(kind)


def gutter(img, on):
    idx = nd.distance_transform_edt(~on, return_distances=False, return_indices=True)
    return img[idx[0], idx[1]]


def save(name, img):
    a = (np.clip(img, 0, 1) * 255 + .5).astype(np.uint8)
    im = Image.fromarray(a)
    path = os.path.join(ART, name)
    im.save(path, quality=93, subsampling=0) if name.endswith('.jpg') else im.save(path, optimize=True)


def paint_set(name, parts, fields, size, v):
    mine = [q for q in parts if q['set'] == name and 'twin' not in q]
    g = raster(mine, size)
    on = g['id'] >= 0
    col, orm, h = np.zeros((size, size, 3), np.float32), np.zeros((size, size, 3), np.float32), np.zeros((size, size), np.float32)
    true = np.zeros((size, size, 3), np.float32)
    for i, q in enumerate(mine):
        s = g['id'] == i
        p, n = g['pos'][s].astype(float), g['n'][s].astype(float)
        n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)
        f = fields.get({'skin': name.lower()}.get(q['kind'], q['kind']))
        if f is not None and q['kind'] != 'rim':      # onto the sculpt itself, for the forms the thinned mesh has lost
            d = np.clip(f.at(p), -.4, .4)
            m = f.slope(p, f.step * 1.2)
            p = p - m * d[:, None]
            m = f.slope(p, f.step * 1.2)
            m = np.where(((m * n).sum(1) > .3)[:, None], m, n)
            n = m
        if q['kind'] == 'skin':
            c, b, r, mt = paint_skin(p, n, v, name == 'Head')
        else:
            c, b, r, mt = paint_part(q['kind'], p, n, g['cm'][s].astype(float), fields, v)
        ao = g['ao'][s][:, 0]
        c = c * (1 - {'skin': .30, 'fold': .22, 'lace': .15}.get(q['kind'], .42) * (1 - ao) ** 1.2)[:, None]
        col[s], h[s], true[s] = c, b, n
        orm[s] = np.stack([ao, r, mt], 1)
    h = gutter(h, on)
    g['cmpt'] = np.maximum(gutter(g['cmpt'], on), 1e-3)
    if size > 2048:
        h = nd.gaussian_filter(h, .7)
    dx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) / 2 / g['cmpt']
    dy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) / 2 / g['cmpt']
    n = g['n'] / np.maximum(np.linalg.norm(g['n'], axis=2, keepdims=True), 1e-9)
    t = g['tan'] - n * (g['tan'] * n).sum(2, keepdims=True)
    t /= np.maximum(np.linalg.norm(t, axis=2, keepdims=True), 1e-9)
    b = np.cross(n, t) * np.where(g['sign'] < 0, -1, 1)
    ts = np.stack([(true * t).sum(2) - np.clip(dx, -1, 1), (true * b).sum(2) + np.clip(dy, -1, 1), np.maximum((true * n).sum(2), .2)], 2)
    ts /= np.linalg.norm(ts, axis=2, keepdims=True)
    ts[..., 1] *= -1
    save(name + '_Color.jpg', gutter(col, on))
    save(name + '_ORM.jpg', gutter(orm, on))
    save(name + '_Normal.png', gutter(ts * .5 + .5, on))


LOCKS = 8       # so many different locks of hair side by side in the picture, from the darkest to the lightest


def paint_hair(size=2048):
    """Locks of hair, root at the top. The strip that wears one is cut like a leaf, so strands painted straight run together
    towards its tip. Only the very edges are ragged and the end splits into a few points: where there is no hair the blue of
    the ORM picture is black (it is the cut-out, since hair has no metal in it)."""
    rng = np.random.default_rng(3)
    w, high = size // LOCKS, size // 2
    t = np.linspace(0, 1, high)[:, None]
    c = np.linspace(-1.03, 1.03, w)[None]
    look_up = lambda a, s: np.interp(s, np.linspace(-1.3, 1.3, len(a)), a)

    def lanes(n, soft=1.0):
        a = nd.gaussian_filter1d(rng.standard_normal(n), soft)
        return a / a.std()
    out = [np.zeros((high, size, 3)), np.zeros((high, size)), np.zeros((high, size))]
    for k in range(LOCKS):
        s = c - .07 * np.sin(t * 3 + rng.uniform(0, 6)) * t
        fine, mid, wide = look_up(lanes(170), s), look_up(lanes(44), s), look_up(lanes(11), s)
        ends = .985 - .13 * np.abs(s) ** 1.5 + .045 * mid + .05 * wide + .03 * fine
        side = .97 - .03 * np.abs(look_up(lanes(14), t * 2.6 - 1.3))
        on = smooth(np.minimum(ends, .995) - t, -.004, .02) * smooth(np.abs(s) - side, .02, -.03)
        ridge = np.exp(-((s - rng.uniform(-.45, .45)) / .38) ** 2)
        light = .49 + .08 * fine + .11 * mid + .08 * wide + .26 * ridge - .60 * smooth(np.abs(s), .50, 1.0) + .10 * smooth(t, .35, .9) - .40 * smooth(t, .26, .0)
        col = mix(np.broadcast_to(rgb(84, 70, 72), (high, w, 3)), rgb(190, 178, 180), smooth(light, .0, .55))
        col = mix(col, rgb(236, 227, 228), smooth(light, .50, .90))
        at = slice(k * w, (k + 1) * w)
        out[0][:, at] = col * np.interp(k, [0, 3, LOCKS - 1], [.58, .99, 1.07])
        out[1][:, at] = .35 * fine + .6 * mid + .6 * wide - 9 * s ** 2
        out[2][:, at] = on
    col, h, on = out
    save('Hair_Color.jpg', col)
    dx = np.clip((np.roll(h, -1, 1) - np.roll(h, 1, 1)) * .22, -.8, .8)
    n = np.stack([-dx, np.zeros_like(dx), np.ones_like(dx)], 2)
    save('Hair_Normal.png', n / np.linalg.norm(n, axis=2, keepdims=True) * .5 + .5)
    h = np.clip(h, -2, 2)
    save('Hair_ORM.jpg', np.stack([np.clip(.86 + .06 * h, .5, 1), np.clip(.56 + .04 * h, .4, .7), on], 2))


def paint_eye(size=512):
    v, u = np.mgrid[0:size, 0:size] / size
    k = 2.05 * body.EYE_R
    x, y = (u - .5) * k, (.5 - v) * k - .02
    r, a = np.hypot(x, y) / 1.13, np.arctan2(y, x)
    p = np.stack([np.cos(a).ravel() * 3, np.sin(a).ravel() * 3, r.ravel() * .6], 1)
    ray = noise(p, .35, 3).reshape(size, size)
    col = mix(np.broadcast_to(rgb(210, 184, 170), (size, size, 3)), rgb(196, 150, 138), .5 * smooth(np.abs(x), .7, 1.25))
    iris = mix(rgb(92, 48, 22) * (1 + .3 * ray)[..., None], rgb(48, 22, 9), smooth(r, .36, .60))
    col = mix(col, iris, smooth(r, .64, .59))
    col = mix(col, rgb(16, 6, 3), smooth(r, .25, .21))
    col = mix(col, rgb(255, 255, 255), .55 * smooth(np.hypot(x - .17, y - .16), .09, .04))
    col = col * ((1 - .75 * smooth(y, -.06, .40)) * (1 - .65 * smooth(x, .70, 1.15)))[..., None]       # (in the shade of the lid, and at the outer corner)
    save('Eye_Color.jpg', col)
    save('Eye_Normal.png', np.broadcast_to(np.array([.5, .5, 1.0]), (size, size, 3)))
    save('Eye_ORM.jpg', np.broadcast_to(np.array([1.0, .12, 0]), (size, size, 3)))


def paint(parts, fields, sizes):
    from concurrent.futures import ThreadPoolExecutor
    v = views()
    with ThreadPoolExecutor(4) as pool:
        for j in [pool.submit(paint_set, s, parts, fields, n, v) for s, n in sizes.items()] + [pool.submit(paint_hair), pool.submit(paint_eye)]:
            j.result()
