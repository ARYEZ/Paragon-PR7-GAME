# Measures how the finished face still differs in light and colour from the design sheet, and writes the correction paint.py
# uses (face_match.png, see paint.match). It renders the head from the front and from her left in a soft, even light, at the
# sheet's own sharpness, compares the two dot by dot, corrects, and looks again. Run it after a change to the face, before
# build.py, which must have run once (it uses the hair's pictures). It needs the same packages and the sheet in the same place:
#   python Tools/Wayfarer/match.py              (three rounds from the correction there is: under two minutes)
import math
import os
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import bpy
import numpy as np
import scipy.ndimage as nd
from PIL import Image

import body
import outfit
import paint
from field import whole

OUT = os.path.join(HERE, 'face_match.png')
ROUNDS = 3


def linear(v):
    return np.where(v <= .04045, v / 12.92, ((v + .055) / 1.055) ** 2.4)


def material(name, colour=(.5, .5, .5, 1), rough=.6):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    b = m.node_tree.nodes['Principled BSDF']
    b.inputs['Base Color'].default_value = colour
    b.inputs['Roughness'].default_value = rough
    return m, m.node_tree, b


def add(name, p, faces, mat):
    g = bpy.data.meshes.new(name)
    g.from_pydata(np.asarray(p).tolist(), [], [list(map(int, f)) for f in faces])
    g.shade_smooth()
    g.materials.append(mat)
    o = bpy.data.objects.new(name, g)
    bpy.context.scene.collection.objects.link(o)
    return o


def set_up(f, p, tri, rough):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    s = bpy.context.scene
    s.render.engine = 'CYCLES'
    s.cycles.samples = 28
    s.cycles.use_denoising = False
    s.cycles.max_bounces = 5
    s.cycles.transparent_max_bounces = 512
    s.view_settings.view_transform = 'Standard'
    s.world = bpy.data.worlds.new('even')
    s.world.use_nodes = True
    s.world.node_tree.nodes['Background'].inputs[0].default_value = (.62, .62, .64, 1)
    for power, turn in ((1.45, (48, 0, 18)), (.5, (60, 0, -50))):
        d = bpy.data.lights.new('sun', 'SUN')
        d.energy, d.angle = power, math.radians(60)
        o = bpy.data.objects.new('sun', d)
        o.rotation_euler = [math.radians(a) for a in turn]
        s.collection.objects.link(o)

    m, nt, b = material('skin')
    head = add('head', p, tri, m)
    for name, kind, socket, out in (('c', 'FLOAT_COLOR', 'Base Color', 'Color'), ('r', 'FLOAT', 'Roughness', 'Fac')):
        head.data.attributes.new(name, kind, 'POINT')
        a = nt.nodes.new('ShaderNodeAttribute')
        a.attribute_name = name
        nt.links.new(a.outputs[out], b.inputs[socket])
    head.data.attributes['r'].data.foreach_set('value', np.asarray(rough, np.float32))
    q, faces, _ = outfit.lashes()
    add('lashes', q, faces, material('lashes', (.016, .008, .006, 1), .8)[0])
    for sx in (1, -1):
        e = outfit.Piece()
        outfit.bead(e, body.EYE * [sx, 1, 1], body.EYE_R, (0, 1, 0), 1.0, 40, 28)
        q, faces = e.done()[:2]
        add('eye', q, faces, material('eye', (.1, .05, .03, 1), .2)[0])

    # her hair is there for the shadow it throws, but out of the picture; it does not shade what it lies right on
    m, nt, b = material('hair')
    mask, look, path, clear, mix = (nt.nodes.new('ShaderNode' + n) for n in ('TexImage', 'SeparateColor', 'LightPath', 'BsdfTransparent', 'MixShader'))
    mask.image = bpy.data.images.load(os.path.join(paint.ART, 'Hair_ORM.jpg'))
    mask.image.colorspace_settings.name = 'Non-Color'
    cut, far, both = (nt.nodes.new('ShaderNodeMath') for _ in range(3))
    cut.operation, far.operation, both.operation = 'GREATER_THAN', 'GREATER_THAN', 'MULTIPLY'
    cut.inputs[1].default_value, far.inputs[1].default_value = .35, 1.5
    for a, c in ((mask.outputs[0], look.inputs[0]), (look.outputs[2], cut.inputs[0]), (path.outputs['Ray Length'], far.inputs[0]), (cut.outputs[0], both.inputs[0]), (far.outputs[0], both.inputs[1]),
                 (both.outputs[0], mix.inputs[0]), (clear.outputs[0], mix.inputs[1]), (b.outputs[0], mix.inputs[2]), (mix.outputs[0], nt.nodes['Material Output'].inputs[0])):
        nt.links.new(a, c)
    q, faces, uv = outfit.hair(f)
    hair = add('hair', q, faces, m)
    vi = np.empty(len(hair.data.loops), int)
    hair.data.loops.foreach_get('vertex_index', vi)
    hair.data.uv_layers.new(name='UVMap').data.foreach_set('uv', np.asarray(uv)[vi].ravel())
    hair.visible_camera = False
    return head


def render(side, folder):
    """The head at the sheet's sharpness: 72 x 76 dots from the front, 48 x 76 from her left."""
    s = bpy.context.scene
    w = 48 if side else 72
    c = bpy.data.cameras.new('c')
    c.type, c.ortho_scale, c.clip_end = 'ORTHO', 19, 2000
    o = bpy.data.objects.new('c', c)
    s.collection.objects.link(o)
    o.location, o.rotation_euler = ((400, -6, 164), (math.pi / 2, 0, math.pi / 2)) if side else ((0, -400, 164), (math.pi / 2, 0, 0))
    s.camera = o
    s.render.resolution_x, s.render.resolution_y = w * 4, 304
    s.render.filepath = os.path.join(folder, 'look.png')
    bpy.ops.render.render(write_still=True)
    return np.asarray(Image.open(s.render.filepath).convert('RGB').resize((w, 76), Image.BOX)).astype(np.float32) / 255


def targets(v):
    """The sheet's front and side face on the same dots, and which of the dots are skin that both show."""
    sheet = paint.sheet()
    r, c = np.mgrid[0:76, 0:72]
    x, z = (c + .5) / 4 - 9, 173.5 - (r + .5) / 4
    wide, high, low, slant = body.EYE_SLOT
    e = (np.abs(x) - body.EYE[0]) / wide
    arch = np.sqrt(np.clip(1 - np.abs(e) ** 2.2, 0, 1))
    d = z - body.EYE[2] - slant * e
    eye = (np.abs(e) < 1) & (d < high * arch + .05) & (d > -low * arch - .05)
    skin = nd.binary_erosion(v['face'][1][36:112, 230:302]) & ~eye & (z > 156.2) & (z < 171.2) & (np.abs(x) < 5.6)

    r, c = np.mgrid[0:76, 0:48]
    y, z = (c + .5) / 4 - 12, 173.5 - (r + .5) / 4
    q = np.stack([730 - 4 * (166.89 + (z - 166.56) / .925), 757 + 4 * (-9.03 + (y + 9.1) / .925)])       # (the side view is larger: see body.PROFILE)
    side = np.stack([nd.map_coordinates(sheet[..., k], q, order=1) for k in range(3)], -1)
    good = nd.map_coordinates(v['side'][1].astype(np.float32), q, order=1) > .95
    return (sheet[36:112, 230:302], skin), (side, nd.binary_erosion(good) & ~((np.abs(z - 166.6) < .55) & (y < -5.9)) & (z > 156.6) & (y > -9.2))


def main():
    f = body.sculpt(True)
    p, tri = whole(f.v, f.lo, f.step)
    n = f.slope(p, .12)
    n /= np.linalg.norm(n, axis=1, keepdims=True) + 1e-9
    v = paint.views()
    col, _, rough, _ = paint.paint_skin(p, n, v, True)
    head = set_up(f, p, tri, rough)
    want = targets(v)
    gain = [np.zeros((76, 72, 3)), np.zeros((76, 48, 3))]        # (as powers of e)
    if os.path.exists(OUT):
        m = (np.asarray(Image.open(OUT).convert('RGB')) / 255 - .5) * 4 * math.log(2)
        gain = [m[:, :72], m[:, 72:]]
    with tempfile.TemporaryDirectory() as folder:
        for turn in range(ROUNDS + 1):
            head.data.attributes['c'].data.foreach_set('color', np.c_[linear(col), np.ones(len(col))].astype(np.float32).ravel())
            head.data.update()
            have = [render(k, folder) for k in (0, 1)]
            print('round', turn, 'average difference of 255: front %.1f, side %.1f' % tuple(np.abs(h - t)[ok].mean() * 255 for h, (t, ok) in zip(have, want)), flush=True)
            if turn == ROUNDS:
                break
            for k, (h, (t, ok)) in enumerate(zip(have, want)):
                g = np.where(ok[..., None], gain[k] + .85 * np.log(np.clip(linear(t), .004, 1) / np.clip(linear(h), .004, 1)), np.nan)
                if k == 0:          # (her hair hides part of one side: the other stands in for it)
                    g, ok = np.where(np.isnan(g), g[:, ::-1], g), ok | ok[:, ::-1]
                at = nd.distance_transform_edt(np.isnan(g[..., 0]), return_distances=False, return_indices=True)
                g = g[at[0], at[1]]
                g = np.where(ok[..., None], nd.gaussian_filter(g, (.45, .45, 0)), nd.gaussian_filter(g, (2, 2, 0)))
                mean = g.mean(2, keepdims=True)
                gain[k] = np.clip(mean + np.clip(g - mean, -.45, .45), -1.35, 1.35)
            Image.fromarray(((np.concatenate(gain, 1) / math.log(2) / 4 + .5).clip(0, 1) * 255).round().astype(np.uint8)).save(OUT)
            col = paint.paint_skin(p, n, v, True)[0]


if __name__ == '__main__':
    main()
