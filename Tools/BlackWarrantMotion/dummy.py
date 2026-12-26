# A plain jointed figure on the skeleton, our own work: the body the movements are made and checked on, and the one Unreal
# copies them from. It is never seen in the game. Each piece belongs to one bone.
import math

import numpy as np

import rig

N = 14


def tube(path, name):
    """A skin over ovals: [(middle, half width, half depth)]; the ends are rounded off. Width runs across, depth to the front."""
    path = [(np.asarray(c, float), w, d) for c, w, d in path]
    way = rig.unit(path[-1][0] - path[0][0])
    front = np.array([0, -1.0, 0]) if abs(way[1]) < .8 else np.array([0, 0, 1.0])
    front = rig.unit(front - way * (front @ way))
    side = np.cross(front, way)
    a, z = path[0], path[-1]
    rows = [(a[0] - way * min(a[1], a[2]) * .45, a[1] * .55, a[2] * .55)] + path + [(z[0] + way * min(z[1], z[2]) * .45, z[1] * .55, z[2] * .55)]
    v, f = [], []
    for c, w, d in rows:
        for k in range(N):
            t = math.tau * k / N
            v.append(c + side * math.cos(t) * w + front * math.sin(t) * d)
    for r in range(len(rows) - 1):
        for k in range(N):
            f.append((r * N + k, r * N + (k + 1) % N, (r + 1) * N + (k + 1) % N, (r + 1) * N + k))
    f += [tuple(range(N))[::-1], tuple(range((len(rows) - 1) * N, len(rows) * N))]
    return name, v, f


def pieces():
    """[(bone, points, faces, 0 dark or 1 pale)]"""
    out = []

    def add(bone, paint, *path):
        _, v, f = tube(path, bone)
        out.append((bone, np.array(v), f, paint))
    add('pelvis', 0, ((0, .5, 88), 13, 9.5), ((0, .3, 95), 16.5, 11.5), ((0, 0, 101), 15, 10.5))
    add('spine_01', 1, ((0, -.3, 102), 14, 9.6), ((0, -.5, 109), 13.6, 9.6))
    add('spine_02', 0, ((0, -.5, 110), 13.5, 9.6), ((0, -.4, 117), 14.2, 10.2))
    add('spine_03', 1, ((0, -.4, 118), 14.6, 10.6), ((0, .4, 126), 16, 11.6))
    add('spine_04', 1, ((0, .6, 127), 16.4, 11.9), ((0, 1.2, 136), 17.6, 12.2))
    add('spine_05', 1, ((0, 1.4, 137), 17.4, 12.0), ((0, 2, 145), 16, 10.8), ((0, 2.4, 150), 9, 7.5))
    add('neck_01', 0, ((0, 2.4, 150), 6, 6), ((0, 1.6, 157), 5.6, 5.8))
    add('neck_02', 0, ((0, 1.5, 157), 5.6, 5.8), ((0, .8, 162), 5.6, 6))
    add('head', 1, ((0, -2.6, 161), 5.4, 6.4), ((0, -1.6, 166), 7.2, 9), ((0, -.4, 172), 7.8, 9.8), ((0, .2, 178), 6.8, 8.6))
    add('head', 0, ((-5.2, -8.6, 171), 1.5, 1.8), ((5.2, -8.6, 171), 1.5, 1.8))        # (a dark band where the eyes are)
    for s, m in (('l', 1), ('r', -1)):
        M = np.array([m, 1, 1.0])
        p = lambda q: np.asarray(q, float) * M
        mix = lambda a, b, t: a + (b - a) * t
        S, E, W = rig.S, rig.E, rig.W
        H, K, A, L = rig.HIP, rig.KNEE, rig.ANKLE, rig.BALL
        add('clavicle_' + s, 0, (p((7, 1, 147)), 5.2, 5.6), (p((15, 1.6, 147)), 5.8, 6.4))
        add('upperarm_' + s, 1, (p(S), 6.6, 6.8), (p(mix(S, E, .35)), 5.6, 6.0), (p(mix(S, E, .88)), 4.4, 4.8))
        add('upperarm_' + s, 0, (p(mix(S, E, .93)), 4.1, 4.4), (p(mix(S, E, 1.0)), 4.2, 4.5))
        add('lowerarm_' + s, 1, (p(mix(E, W, .08)), 4.3, 4.6), (p(mix(E, W, .35)), 4.4, 4.7), (p(mix(E, W, .92)), 3.0, 3.4))
        w = rig.W
        a, t = rig.ALONG, rig.THUMBWARD
        # the hand is flat: made by hand, not as a tube
        v, f = [], []
        for along, half, thick in ((-.5, 2.8, 2.0), (3, 3.9, 1.7), (7, 4.4, 1.6), (10, 4.2, 1.3)):
            for k in range(N):
                u = math.tau * k / N
                v.append((w + a * along + t * math.cos(u) * half + rig.INTO * math.sin(u) * thick) * M)
        for r in range(3):
            for k in range(N):
                f.append((r * N + k, r * N + (k + 1) % N, (r + 1) * N + (k + 1) % N, (r + 1) * N + k))
        f += [tuple(range(N))[::-1], tuple(range(3 * N, 4 * N))]
        out.append(('hand_' + s, np.array(v), f, 0))
        for name, parent, head, tail in rig.BONES:
            if name.endswith('_' + s) and name[:4] in ('inde', 'midd', 'ring', 'pink', 'thum'):
                r = (1.05 if name[:4] != 'thum' else 1.25) - .09 * int(name[-3])
                add(name, 0, (np.array(head), r, r), (np.array(tail), r * .92, r * .92))
        add('thigh_' + s, 1, (p(mix(H, K, .04)), 8.6, 9.2), (p(mix(H, K, .4)), 7.8, 8.4), (p(mix(H, K, .88)), 5.8, 6.4))
        add('thigh_' + s, 0, (p(mix(H, K, .93)), 5.4, 6.0), (p(K), 5.4, 6.0))
        add('calf_' + s, 1, (p(mix(K, A, .08)), 5.4, 5.8), (p(mix(K, A, .32)), 5.7, 6.2), (p(mix(K, A, .92)), 3.8, 4.2))
        add('foot_' + s, 0, (p(A + [0, 6.0, -5.6]), 3.6, 3.6), (p(A + [.2, -2, -4.6]), 4.2, 4.4), (p(L + [0, 0, .6]), 4.8, 3.0))
        add('ball_' + s, 0, (p(L + [0, -1.0, .5]), 4.7, 2.9), (p(L + [0, -6.5, .1]), 3.9, 2.4))
    return out


def mesh(arm=None, name='SK_BW_Dummy'):
    """The whole figure as one mesh, each point on its bone."""
    import bpy
    verts, faces, paint, groups = [], [], [], {}
    for bone, v, f, c in pieces():
        k = len(verts)
        verts += [tuple(p) for p in v]
        faces += [tuple(i + k for i in q) for q in f]
        paint += [c] * len(f)
        groups.setdefault(bone, []).extend(range(k, len(verts)))
    m = bpy.data.meshes.new(name)
    m.from_pydata(verts, [], faces)
    import bmesh
    bm = bmesh.new()
    bm.from_mesh(m)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(m)
    bm.free()
    o = bpy.data.objects.new(name, m)
    bpy.context.scene.collection.objects.link(o)
    for label, colour in (('Dummy_Dark', (.03, .03, .035, 1)), ('Dummy_Pale', (.42, .41, .43, 1))):
        mat = bpy.data.materials.new(label)
        mat.use_nodes = True
        b = mat.node_tree.nodes['Principled BSDF']
        b.inputs['Base Color'].default_value = colour
        b.inputs['Roughness'].default_value = .55
        m.materials.append(mat)
    for q, c in zip(m.polygons, paint):
        q.material_index = c
        q.use_smooth = len(q.vertices) == 4
    for bone, ids in groups.items():
        o.vertex_groups.new(name=bone).add(ids, 1.0, 'REPLACE')
    uv = m.uv_layers.new(name='UVMap')
    for loop in m.loops:
        co = m.vertices[loop.vertex_index].co
        uv.data[loop.index].uv = (co.x / 200 + .5, co.z / 200)
    if arm:
        o.parent = arm
        o.modifiers.new('Armature', 'ARMATURE').object = arm
    return o
