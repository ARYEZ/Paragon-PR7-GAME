# Turns the sculpt into the mesh the game draws: thins it out, leaves away the skin nobody can see under the clothes,
# and lays every part out flat for its picture. The result is a list of parts, each a dict of plain arrays.
from concurrent.futures import ThreadPoolExecutor

import bpy
import numpy as np
import body
import outfit

SETS = ('Head', 'Body', 'Outfit', 'Hair', 'Eye')      # one material and one set of pictures each


def to_object(name, p, faces):
    m = bpy.data.meshes.new(name)
    m.from_pydata(np.asarray(p, float).tolist(), [], [tuple(map(int, f)) for f in faces])
    o = bpy.data.objects.new(name, m)
    bpy.context.scene.collection.objects.link(o)
    return o


def only(o):
    bpy.ops.object.select_all(action='DESELECT')
    o.select_set(True)
    bpy.context.view_layer.objects.active = o


def arrays(o):
    m = o.data
    p = np.empty(len(m.vertices) * 3)
    m.vertices.foreach_get('co', p)
    return p.reshape(-1, 3), [tuple(f.vertices) for f in m.polygons]


def thin(p, t, count):
    """Fewest triangles where the surface is flat, most where it turns."""
    o = to_object('thin', p, t)
    only(o)
    d = o.modifiers.new('d', 'DECIMATE')
    d.ratio = min(1.0, count / len(t))
    d.use_collapse_triangulate = True
    bpy.ops.object.modifier_apply(modifier='d')
    q, f = arrays(o)
    bpy.data.objects.remove(o)
    return q, np.array(f)


def drop(p, t, gone):
    """Leaves out the triangles whose corners are all gone, and the points nobody uses any more."""
    t = t[~gone[t].all(1)]
    use = np.unique(t)
    new = np.full(len(p), -1)
    new[use] = np.arange(len(use))
    return p[use], new[t]


def tidy(ids, t):
    """Charts without crumbs: a triangle takes the chart most of its neighbours have."""
    e = np.sort(np.concatenate([t[:, :2], t[:, 1:], t[:, ::2]]), 1)
    own = np.tile(np.arange(len(t)), 3)
    k = np.lexsort((e[:, 1], e[:, 0]))
    e, own = e[k], own[k]
    same = (e[1:] == e[:-1]).all(1)
    a, b = own[:-1][same], own[1:][same]
    n = int(ids.max()) + 1
    for _ in range(12):
        votes = np.zeros((len(t), n))
        votes[np.arange(len(t)), ids] = 1.2
        np.add.at(votes, (a, ids[b]), 1)
        np.add.at(votes, (b, ids[a]), 1)
        ids = votes.argmax(1)
    return ids


def islands(t, ids):
    from scipy.sparse import coo_matrix
    from scipy.sparse.csgraph import connected_components
    key = np.unique(np.stack([t.ravel(), np.repeat(ids, 3)], 1), axis=0, return_inverse=True)[1].reshape(-1, 3)
    n = key.max() + 1
    a, b = np.concatenate([key[:, 0], key[:, 1]]), np.concatenate([key[:, 1], key[:, 2]])
    lab = connected_components(coo_matrix((np.ones(len(a)), (a, b)), (n, n)), directed=False)[1][key[:, 0]]
    return [np.where(lab == i)[0] for i in range(lab.max() + 1)]


def unwrap(p, t, ids):
    """Lays the charts flat; returns picture coordinates (in cm, about) for every triangle corner."""
    o = to_object('uv', p, t)
    m = o.data
    ed = {}
    for i, f in enumerate(t):
        for a, b in ((f[0], f[1]), (f[1], f[2]), (f[2], f[0])):
            ed.setdefault((min(a, b), max(a, b)), []).append(i)
    for e in m.edges:
        fs = ed[tuple(sorted(e.vertices))]
        e.use_seam = bool(len(fs) != 2 or ids[fs[0]] != ids[fs[1]])
    m.uv_layers.new(name='UVMap')
    only(o)
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.select_all(action='SELECT')
    bpy.ops.uv.unwrap(method='MINIMUM_STRETCH', fill_holes=True, margin=0.0)
    bpy.ops.uv.average_islands_scale()
    bpy.ops.object.mode_set(mode='OBJECT')
    uv = np.empty(len(m.loops) * 2)
    m.uv_layers[0].data.foreach_get('uv', uv)
    uv = uv.reshape(-1, 3, 2)
    bpy.data.objects.remove(o)
    q = p[t]
    real = np.linalg.norm(np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0]), axis=1).sum()
    # a chart that would not lie flat (a crumb, a closed bag) is simply seen from its own side
    n = np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0])
    d1, d2 = uv[:, 1] - uv[:, 0], uv[:, 2] - uv[:, 0]
    area = np.abs(d1[:, 0] * d2[:, 1] - d1[:, 1] * d2[:, 0])
    for k, tris in enumerate(islands(t, ids)):
        if area[tris].sum() < 1e-9:
            w = n[tris].sum(0)
            w = w / np.linalg.norm(w) if np.linalg.norm(w) > 1e-6 else np.array([0, -1.0, 0])
            a = np.cross((0, 0, 1) if abs(w[2]) < .9 else (0, 1, 0), w)
            a /= np.linalg.norm(a)
            g = np.sqrt(area.sum() / max(np.linalg.norm(n, axis=1).sum(), 1e-9))
            uv[tris] = np.stack([q[tris] @ a, q[tris] @ np.cross(w, a)], -1) * g + (50 + k * 3, 0)
            print('  chart of %d triangles seen flat, %.1f cm2' % (len(tris), np.linalg.norm(n[tris], axis=1).sum() / 2))
    d1, d2 = uv[:, 1] - uv[:, 0], uv[:, 2] - uv[:, 0]
    flat = np.abs(d1[:, 0] * d2[:, 1] - d1[:, 1] * d2[:, 0]).sum()
    return uv * np.sqrt(real / max(flat, 1e-12))


def skin_charts(p, t):
    c = p[t].mean(1)
    side = (c[:, 0] < 0).astype(int)
    x = np.abs(c[:, 0])
    q = np.stack([x, c[:, 1], c[:, 2]], 1)
    u = (body.ELBOW - body.SHOULDER)
    out = (q - body.SHOULDER) @ (u / np.linalg.norm(u))
    ids = (c[:, 1] > 1.5).astype(int)                                                   # trunk: front, back
    legs = c[:, 2] < 90
    ids[legs] = 2 + side[legs] * 2 + (c[legs, 1] > -.8)
    arm = ((out > -1.5) & (x > 14.2) & (c[:, 2] > 96)) | ((x > 20) & (c[:, 2] > 96))
    ids[arm] = 6 + side[arm] * 2 + (c[arm, 1] > np.interp(c[arm, 2], [93, 118, 141], [.6, 5.0, 3.2]))
    hand = (x > 25) & (c[:, 2] <= 96)
    best, near = np.full(len(c), 9e9), np.zeros((len(c), 3))
    bones = [(body.WRIST, body.FINGERS['middle'][0])] + [(f[i], f[i + 1]) for f in body.FINGERS.values() for i in range(3)] + [(body.THUMB[i], body.THUMB[i + 1]) for i in range(3)]
    for a, b in bones:
        a, b = np.array(a, float), np.array(b, float)
        h = np.clip((q - a) @ (b - a) / ((b - a) @ (b - a)), 0, 1)
        n = a + h[:, None] * (b - a)
        d = np.linalg.norm(q - n, axis=1)
        near[d < best] = n[d < best]
        best = np.minimum(best, d)
    ids[hand] = 10 + side[hand] * 2 + (((q - near) @ np.array([.95, 0, .3])) > 0)[hand]
    return tidy(ids, t)


def pack(parts, margin):
    """All the flat pieces of one picture, side by side in it."""
    # (corners that share a point and a place in the picture are one corner: that is what holds an island together)
    pts, tri, base = [], [], 0
    for q in parts:
        key = np.concatenate([q['t'].reshape(-1, 1), np.round(q['uv'].reshape(-1, 2) * 1e4)], 1)
        u, first, inv = np.unique(key, axis=0, return_index=True, return_inverse=True)
        pts.append(q['p'][u[:, 0].astype(int)])
        tri.append(inv.reshape(-1, 3) + base)
        base += len(u)
    o = to_object('pack', np.concatenate(pts), np.concatenate(tri))
    m = o.data
    m.uv_layers.new(name='UVMap')
    uv = np.concatenate([q['uv'].reshape(-1, 2) * q.get('grow', 1.0) for q in parts])
    m.uv_layers[0].data.foreach_set('uv', uv.ravel())
    only(o)
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True, scale=True, margin_method='FRACTION', margin=margin, shape_method='CONCAVE')
    bpy.ops.object.mode_set(mode='OBJECT')
    out = np.empty(len(m.loops) * 2)
    m.uv_layers[0].data.foreach_get('uv', out)
    n = len(m.polygons)
    if n != sum(len(q['t']) for q in parts):
        raise RuntimeError('packing lost triangles')
    out = out.reshape(-1, 3, 2)
    k = 0
    for q in parts:
        q['uv'] = out[k:k + len(q['t'])]
        k += len(q['t'])
    bpy.data.objects.remove(o)


def triangles(faces):
    out = []
    for f in faces:
        out += [(f[0], f[i], f[i + 1]) for i in range(1, len(f) - 1)]
    return np.array(out)


def piece(name, made, kind, **more):
    """A part that was laid out by hand: its picture coordinates come with it."""
    p, f, uv = made
    t = triangles(f)
    a = np.linalg.norm(np.cross(p[t[:, 1]] - p[t[:, 0]], p[t[:, 2]] - p[t[:, 0]]), axis=1)
    t = t[a > 1e-6]
    return dict(name=name, p=p, t=t, uv=uv[t].copy(), cm=uv[t].copy(), set='Outfit', kind=kind, **more)


def mirrored(q):
    """The same part on her other side, sharing its place in the picture."""
    r = dict(q)
    r.update(name=q['name'] + '_r', p=q['p'] * [-1, 1, 1], t=q['t'][:, ::-1], uv=q['uv'][:, ::-1], cm=q['cm'][:, ::-1], twin=q['name'])
    return r


def sculpted(name, p, t, count, charts, kind, **more):
    p, t = thin(p, t, count)
    c = p[t].mean(1)
    ids = tidy(charts(c), t)
    uv = unwrap(p, t, ids)
    return dict(name=name, p=p, t=t, uv=uv, cm=np.zeros_like(uv), set='Outfit', kind=kind, **more)


def half(f):
    from skimage.measure import marching_cubes
    p, t, _, _ = marching_cubes(f.v, 0.0)
    return p * f.step + f.lo, t


def build():
    from field import whole
    fields = {}
    # (each piece is sculpted by itself, so they can be sculpted side by side)
    with ThreadPoolExecutor(4) as pool:
        jobs = [pool.submit(j) for j in (body.skin, outfit.shorts, outfit.boots, outfit.bracers, outfit.top)]
        (p, t, fields['body'], fields['head']), shorts, boot, bracer, (tp, tt, cloth, rim) = [j.result() for j in jobs]
    fields.update(shorts=shorts, boot=boot, bracer=bracer, top=cloth, rim=rim)

    # ---- skin: the head counts for more, so it keeps more of its triangles ----
    grow = lambda z: np.maximum(z - 150, 0)
    q = p.copy()
    k = 1 + np.clip((p[:, 2] - 150) / 6, 0, 1) * 1.1
    q[:, :2] = p[:, :2] * k[:, None]
    q[:, 2] = p[:, 2] + grow(p[:, 2]) * 1.0
    hands = (np.abs(p[:, 0]) > 25) & (p[:, 2] < 96)
    q, t = thin(q, t, 34000)
    z = np.where(q[:, 2] > 150, 150 + (q[:, 2] - 150) / 2, q[:, 2])
    k = 1 + np.clip((z - 150) / 6, 0, 1) * 1.1
    p = np.stack([q[:, 0] / k, q[:, 1] / k, z], 1)
    full = (p.copy(), t.copy())
    # what the clothes cover
    a = np.abs(p) * [1, 0, 0] + p * [0, 1, 1]
    in_top = np.zeros(len(p), bool)
    near = (p[:, 2] > 112) & (p[:, 2] < 153)
    up, lo = outfit.top_edges(p[:, 0], p[:, 1])
    arm = np.linalg.norm(a - body.SHOULDER, axis=1) > 9.2
    in_top[near] = ((p[:, 2] < up - 2.0) & (p[:, 2] > lo + 1.6) & arm & (np.abs(p[:, 0]) < 13.6))[near]
    u = (a - body.ELBOW) @ outfit.ARM
    gone = in_top | ((p[:, 2] > 75.2) & (p[:, 2] < 108.5) & (np.abs(p[:, 0]) < 25) & (u < 0)) | ((p[:, 2] > 75.2) & (p[:, 2] < 108.5) & (np.abs(p[:, 0]) < 20))
    gone |= p[:, 2] < 41.6
    gone |= (np.abs(p[:, 0]) > 22) & (u > outfit.CUFF[0] + 2.2) & (u < outfit.CUFF[1] - 1.4)
    inside = (np.linalg.norm(a - body.EYE, axis=1) < body.EYE_R + .03)
    p, t = drop(p, t, gone | inside)
    parts = []
    face = p[t].mean(1)[:, 2] > body.NECK
    for name, keep in (('Head', face), ('Body', ~face)):
        q, s = drop(p, t[keep], np.zeros(len(p), bool))
        c = q[s].mean(1)
        ids = tidy((c[:, 1] > 3.4).astype(int), s) if name == 'Head' else skin_charts(q, s)
        part = dict(name=name, p=q, t=s, uv=unwrap(q, s, ids), set=name, kind='skin')
        part['cm'] = np.zeros_like(part['uv'])
        if name == 'Head':      # the face gets more of the picture than the back of the head, which is all hair
            back = ids == 1
            part['uv'][back] *= .45
            part['uv'][back] += (300, 0)
        parts.append(part)

    # ---- clothes that fit close ----
    parts.append(sculpted('Top', tp, tt, 4600, lambda c: (c[:, 1] > 1.5).astype(int), 'top'))
    sp, st = whole(shorts.v, shorts.lo, shorts.step)
    sp, st = drop(sp, st, sp[:, 2] > 98)
    parts.append(sculpted('Shorts', sp, st, 1900, lambda c: (c[:, 1] > -.8) * 1 + (c[:, 0] < 0) * 2, 'shorts'))
    bp, bt = half(boot)
    left = sculpted('Boot', bp, bt, 3800, lambda c: np.where(c[:, 2] < .25, 2, np.where((c[:, 2] > 42.6) & (np.hypot(c[:, 0] - 14.4, c[:, 1] - 2) < 6.3), 3, (c[:, 0] > np.interp(c[:, 1], [-20, 8], [17.6, 16.2])) * 1)), 'boot')
    parts += [left, mirrored(left)]
    rp, rt = half(bracer)
    left = sculpted('Bracer', rp, rt, 1500, lambda c: (c[:, 1] > np.interp(c[:, 2], [93, 118], [.6, 5.0])).astype(int), 'bracer')
    parts += [left, mirrored(left)]

    # ---- clothes that hang ----
    parts.append(piece('Skirt', outfit.outer_skirt(), 'skirt'))
    parts.append(piece('UnderSkirt', outfit.under_skirt(), 'underskirt'))
    parts.append(piece('Fringe', outfit.fringe(), 'fringe', grow=.6))
    parts.append(piece('Fold', outfit.waist_fold(), 'fold'))
    parts.append(piece('Belt', outfit.belt(), 'belt'))
    shell, wood, cord = outfit.belt_string()
    parts += [piece('Shell', shell, 'shell', grow=.7), piece('Wood', wood, 'wood', grow=.7), piece('Cord', cord, 'cord', grow=.6)]
    bag, brass = outfit.pouch()
    parts += [piece('Pouch', bag, 'pouch'), piece('Brass', brass, 'brass')]
    left = piece('Lace', outfit.laces(boot, bracer), 'lace', grow=.45)
    parts += [left, mirrored(left)]

    # ---- hair and eyes: their pictures do not depend on where they are ----
    h = piece('Hair', outfit.hair(fields['head']), 'hair')
    h['set'] = 'Hair'
    parts.append(h)
    parts.append(piece('Earring', outfit.earring(fields['head']), 'earring', grow=.7))
    parts.append(piece('Lashes', outfit.lashes(), 'lash', grow=.4))
    e = outfit.Piece()
    outfit.bead(e, body.EYE, body.EYE_R, (0, 1, 0), 1.0, 20, 14)
    left = piece('Eye', e.done(), 'eye')
    c = left['p'][left['t']] - body.EYE
    left['uv'] = np.stack([.5 + c[..., 0] / (2.05 * body.EYE_R), .5 + c[..., 2] / (2.05 * body.EYE_R)], -1)
    keep = left['p'][left['t']].mean(1)[:, 1] < body.EYE[1] - .05
    left['t'], left['uv'], left['cm'], left['set'] = left['t'][keep], left['uv'][keep], left['cm'][keep], 'Eye'
    parts += [left, mirrored(left)]

    for s, margin in (('Head', .004), ('Body', .003), ('Outfit', .0016)):
        mine = [q for q in parts if q['set'] == s and 'twin' not in q]
        pack(mine, margin)
        for q in parts:
            if q.get('twin') in [m['name'] for m in mine]:
                q['uv'] = next(m for m in mine if m['name'] == q['twin'])['uv'][:, ::-1]
    return parts, fields, full
