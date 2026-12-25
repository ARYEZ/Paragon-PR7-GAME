# What the Black Warrant weapons are made with: solid shapes with cut edges, and one set of paints baked to pictures.
# Shapes are drawn in centimetres: x along the barrel to the muzzle, y across, z up, with 0,0,0 where the palm holds it.
import math

import bpy
import bmesh
from mathutils import Matrix, Vector

PARTS = []      # (every piece made so far, each wearing one paint and moved by one bone)


def add(name, bm, paint, bone='Root', bevel=0.0, steps=2, smooth=False):
    """Makes a piece of a bmesh. bevel cuts its hard edges, which is what catches the light."""
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-4)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    obj['paint'], obj['bone'], obj['bevel'], obj['steps'] = paint, bone, bevel, steps
    for p in mesh.polygons:
        p.use_smooth = True
    PARTS.append(obj)
    return obj


def slab(outline, wide, paint, bevel=0.06, y=0.0, bone='Root', name='slab', steps=1, holes=()):
    """An outline seen from the side (x, z), so wide from left to right."""
    bm = bmesh.new()
    left = [bm.verts.new((x, y + wide / 2, z)) for x, z in outline]
    right = [bm.verts.new((x, y - wide / 2, z)) for x, z in outline]
    n = len(outline)
    bm.faces.new(left)
    bm.faces.new(right[::-1])
    for i in range(n):
        bm.faces.new((left[i], left[(i + 1) % n], right[(i + 1) % n], right[i]))
    return add(name, bm, paint, bone, bevel, steps)


def bar(section, x0, x1, paint, bevel=0.06, bone='Root', name='bar', steps=1):
    """A section seen from the front (y, z), running from x0 to x1."""
    bm = bmesh.new()
    a = [bm.verts.new((x0, y, z)) for y, z in section]
    b = [bm.verts.new((x1, y, z)) for y, z in section]
    n = len(section)
    bm.faces.new(a)
    bm.faces.new(b[::-1])
    for i in range(n):
        bm.faces.new((a[i], a[(i + 1) % n], b[(i + 1) % n], b[i]))
    return add(name, bm, paint, bone, bevel, steps)


def box(lo, hi, paint, bevel=0.06, bone='Root', name='box', steps=1):
    return slab([(lo[0], lo[2]), (hi[0], lo[2]), (hi[0], hi[2]), (lo[0], hi[2])], hi[1] - lo[1], paint, bevel, (lo[1] + hi[1]) / 2, bone, name, steps)


def lathe(profile, at, along, paint, sides=32, bevel=0.0, bone='Root', name='lathe', steps=1):
    """A round thing: profile is (how far along, radius) from one end to the other. It may turn back into itself, for a bore."""
    turn = Vector((0, 0, 1)).rotation_difference(Vector(along)).to_matrix()
    bm = bmesh.new()
    rings = []
    for d, r in profile:
        if r <= 1e-5:
            rings.append([bm.verts.new(Vector(at) + turn @ Vector((0, 0, d)))])
        else:
            rings.append([bm.verts.new(Vector(at) + turn @ Vector((math.cos(math.tau * k / sides) * r, math.sin(math.tau * k / sides) * r, d))) for k in range(sides)])
    for p, q in zip(rings, rings[1:]):
        for k in range(sides):
            j = (k + 1) % sides
            f = [p[k % len(p)], p[j % len(p)], q[j % len(q)], q[k % len(q)]]
            f = [v for i, v in enumerate(f) if v not in f[:i]]
            if len(f) > 2:
                bm.faces.new(f)
    for r in (rings[0], rings[-1]):
        if len(r) > 2:
            bm.faces.new(r)
    return add(name, bm, paint, bone, bevel, steps)


def loft(rings, paint, bone='Root', name='loft', bevel=0.0):
    """A skin over rings of points, closed at both ends."""
    bm = bmesh.new()
    vs = [[bm.verts.new(p) for p in ring] for ring in rings]
    n = len(vs[0])
    for a, b in zip(vs, vs[1:]):
        for k in range(n):
            bm.faces.new((a[k], a[(k + 1) % n], b[(k + 1) % n], b[k]))
    bm.faces.new(vs[0][::-1])
    bm.faces.new(vs[-1])
    return add(name, bm, paint, bone, bevel)


def ring(path, wide, thick, paint, bevel=0.05, bone='Root', name='strap'):
    """A strap bent along a path seen from the side (a trigger guard)."""
    out, inn = [], []
    for i, p in enumerate(path):
        a, b = Vector(path[max(i - 1, 0)]), Vector(path[min(i + 1, len(path) - 1)])
        d = (b - a).normalized()
        n = Vector((-d.y, d.x)) * thick / 2
        out.append(tuple(Vector(p) + n))
        inn.append(tuple(Vector(p) - n))
    bm = bmesh.new()
    rows = [[bm.verts.new((x, y, z)) for (x, z), y in ((o, wide / 2), (o, -wide / 2), (i, -wide / 2), (i, wide / 2))] for o, i in zip(out, inn)]
    for a, b in zip(rows, rows[1:]):
        for k in range(4):
            bm.faces.new((a[k], a[(k + 1) % 4], b[(k + 1) % 4], b[k]))
    bm.faces.new(rows[0])
    bm.faces.new(rows[-1][::-1])
    return add(name, bm, paint, bone, bevel)


def cut(obj, *tools):
    """Takes the tools' shapes out of a piece. The tools are used up."""
    for t in tools:
        m = obj.modifiers.new('cut', 'BOOLEAN')
        m.operation, m.solver, m.object = 'DIFFERENCE', 'EXACT', t
        bpy.context.view_layer.objects.active = obj
        bpy.ops.object.modifier_apply(modifier=m.name)
        PARTS.remove(t)
        bpy.data.objects.remove(t)
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=2e-3)
    bmesh.ops.dissolve_limit(bm, angle_limit=0.01, verts=bm.verts, edges=bm.edges)
    bm.to_mesh(obj.data)
    bm.free()
    for p in obj.data.polygons:
        p.use_smooth = True
    return obj


def screw(at, along, r, paint='Black', slot=True, bone='Root'):
    """A pin or bolt head, lying just proud of a surface, with a socket in it."""
    if slot:
        lathe([(-.12, r), (.045, r), (.075, r * .86), (.075, r * .5), (-.02, r * .42), (-.02, 0)], at, along, paint, 16, name='screw', bone=bone)
    else:
        lathe([(-.12, r), (.03, r), (.06, r * .8), (.06, 0)], at, along, paint, 16, name='pin', bone=bone)


def eight(wide, low, high, corner, mid=0.0):
    """A box's section seen from the front with its corners cut off."""
    w, c = wide / 2, corner
    return [(-w + c, low), (w - c, low), (w, low + c), (w, high - c), (w - c, high), (-w + c, high), (-w, high - c), (-w, low + c)]


def rail(x0, x1, z, paint='Black', pitch=1.0, tooth=.55):
    """A sight rail from x0 to x1 with the top of its teeth at z: a tooth and a gap to the centimetre."""
    bar([(-.72, z - 1.0), (.72, z - 1.0), (.78, z - .55), (-.78, z - .55)], x0, x1, paint, .03, name='rail')
    n = int((x1 - x0 - tooth) / pitch)
    for i in range(n + 1):
        x = x0 + .02 + i * pitch
        bar([(-.80, z - .72), (.80, z - .72), (1.06, z - .5), (1.06, z - .22), (.86, z), (-.86, z), (-1.06, z - .22), (-1.06, z - .5)], x, x + tooth, paint, 0, name='tooth')


def rounded(high, low, half, square=.7, n=28):
    """A soft-cornered section (y, z) between two heights, half as wide as half to each side."""
    r = [math.tau * k / n for k in range(n)]
    f = lambda v: math.copysign(abs(v) ** square, v)
    return [(f(math.cos(a)) * half, (high + low) / 2 + f(math.sin(a)) * (high - low) / 2) for a in r]


def curve(points, n):
    """n + 1 points spread along a smooth line through the given ones."""
    out = []
    for k in range(n + 1):
        t = k / n * (len(points) - 1)
        i = min(int(t), len(points) - 2)
        f = t - i
        p = [points[max(0, min(len(points) - 1, i + d))] for d in (-1, 0, 1, 2)]
        out.append(tuple(.5 * (2 * p[1][c] + (p[2][c] - p[0][c]) * f + (2 * p[0][c] - 5 * p[1][c] + 4 * p[2][c] - p[3][c]) * f * f + (3 * p[1][c] - p[0][c] - 3 * p[2][c] + p[3][c]) * f ** 3) for c in range(len(p[0]))))
    return out


def blade(top, bottom, thick, core, edge, upper=.24, lower=.70, bone='Root'):
    """A blade between two lines of (x, z), thickest between upper and lower (shares of the way down) and ground thin to both."""
    def strip(a, b, ya, yb, paint, name):
        rings = []
        for i, (t, l) in enumerate(zip(top, bottom)):
            k = thick * min(1, ((l[0] - t[0]) ** 2 + (l[1] - t[1]) ** 2) ** .5 / 1.6) / 2
            p, q = [(t[0] + (l[0] - t[0]) * u, t[1] + (l[1] - t[1]) * u) for u in (a, b)]
            rings.append([(p[0], k * ya + .008, p[1]), (p[0], -k * ya - .008, p[1]), (q[0], -k * yb - .008, q[1]), (q[0], k * yb + .008, q[1])])
        loft(rings, paint, bone=bone, name=name)
    strip(0, upper, 0, 1, edge, 'edge')
    strip(upper, lower, 1, 1, core, 'core')
    strip(lower, 1, 1, 0, edge, 'edge')


def finish():
    """Cuts the edges, gives every flat its own even light, and joins all into one piece with a slot for each paint."""
    homes = [o.users_collection[0] for o in PARTS]
    for o, home in zip(PARTS, homes):       # (one at a time in the scene: each step slows with all that is in it)
        home.objects.unlink(o)
    for o, home in zip(PARTS, homes):
        home.objects.link(o)
        bpy.context.view_layer.objects.active = o
        if o['bevel'] > 0:
            m = o.modifiers.new('edges', 'BEVEL')
            m.width, m.segments, m.limit_method, m.angle_limit = o['bevel'], o['steps'], 'ANGLE', math.radians(32)
            m.harden_normals, m.use_clamp_overlap, m.miter_outer = False, True, 'MITER_ARC'
            bpy.ops.object.modifier_apply(modifier=m.name)
        bm = bmesh.new()        # (no edges too short to see: they make slivers)
        bm.from_mesh(o.data)
        bmesh.ops.dissolve_degenerate(bm, dist=.004, edges=bm.edges)
        bm.to_mesh(o.data)
        bm.free()
        o.modifiers.new('tri', 'TRIANGULATE')
        bpy.ops.object.modifier_apply(modifier='tri')
        for p in o.data.polygons:
            p.use_smooth = True
        w = o.modifiers.new('light', 'WEIGHTED_NORMAL')
        w.keep_sharp, w.weight = True, 80
        o.data.set_sharp_from_angle(angle=math.radians(50))
        if not o.vertex_groups:     # (a string has its own: its ends stay while its middle is drawn)
            g = o.vertex_groups.new(name=o['bone'])
            g.add(range(len(o.data.vertices)), 1.0, 'REPLACE')
        o.data.materials.clear()
        o.data.materials.append(bpy.data.materials.get(o['paint']) or bpy.data.materials.new(o['paint']))
        bpy.ops.object.modifier_apply(modifier='light')
        home.objects.unlink(o)
    for o, home in zip(PARTS, homes):
        home.objects.link(o)
    bpy.ops.object.select_all(action='DESELECT')
    for o in PARTS:
        o.select_set(True)
    bpy.context.view_layer.objects.active = PARTS[0]
    bpy.ops.object.join()
    return PARTS[0]


# ---- the paints ----
# base colour, worn colour, roughness, metal, how much its edges are worn, grain (height in cm, size)
PAINTS = {
    'Alloy': ((.094, .091, .095), (.60, .59, .60), .42, .85, 1.0, (.0010, 60)),      # the worn grey lower body
    'Upper': ((.060, .057, .062), (.50, .49, .50), .40, .85, 1.0, (.0010, 60)),
    'Black': ((.014, .014, .016), (.17, .17, .18), .46, .8, .7, (.0012, 50)),         # rail, sights, small parts
    'Can': ((.017, .016, .018), (.22, .21, .22), .33, .9, .7, (.0008, 70)),           # the suppressor
    'Grip': ((.013, .013, .014), (.045, .045, .047), .78, .0, .5, (.012, 11)),
    'Gun': ((.034, .033, .034), (.36, .35, .36), .46, .8, .9, (.0011, 55)),         # a rifle's dark body
    'Stock': ((.050, .046, .048), (.15, .14, .145), .55, .0, .8, (.0016, 45)),        # moulded plastic
    'Mag': ((.150, .130, .131), (.40, .36, .36), .56, .25, 1.0, (.0016, 40)),         # the pale, much handled magazine
    'Mark': ((.62, .60, .60), (.25, .24, .24), .6, .0, .6, (.0, 10)),                 # the company's white mark
    'Pink': ((.30, .01, .16), (.30, .01, .16), .15, .0, .0, (.0, 10)),                # shines: see GLOW
    'Steel': ((.150, .145, .152), (.55, .54, .55), .34, .9, .8, (.0007, 70)),         # plain grey steel: the drum
    'Plate': ((.120, .115, .120), (.60, .59, .60), .44, .85, 1.0, (.0010, 60)),       # a paler worn plate
    'Slotted': ((.102, .098, .103), (.46, .45, .46), .43, .85, 1.0, (.0011, 55)),     # and one between it and the body
    'Frame': ((.090, .086, .092), (.44, .43, .44), .45, .8, 1.0, (.0011, 55)),       # a long gun's plain grey body, evenly worn
    'Dull': ((.016, .015, .017), (.17, .16, .17), .66, .1, .7, (.0012, 50)),         # black that gives nothing back
    'Slate': ((.066, .050, .064), (.26, .24, .26), .52, .3, .8, (.0012, 55)),        # a dark case, a little warm
    'Pale': ((.175, .165, .175), (.56, .54, .56), .47, .75, 1.0, (.0011, 55)),       # an officer's pistol: bright worn steel
    'White': ((.47, .46, .475), (.17, .165, .17), .47, .0, .75, (.0010, 55)),       # white paint, rubbed grey at its edges
    'Teal': ((.012, .165, .150), (.03, .30, .27), .10, .0, .0, (.0, 10)),             # medicine in glass: see GLOW
    'Gleam': ((.20, .60, .57), (.20, .60, .57), .10, .0, .0, (.0, 10)),              # and the light standing in it
    'Amber': ((.58, .43, .15), (.30, .24, .12), .42, .0, .5, (.0006, 50)),           # a yellow label
    'Hazard': ((.50, .285, .022), (.13, .115, .09), .50, .0, 1.0, (.0008, 50)),      # yellow warning paint, chipped at its edges
    'Rim': ((.42, .018, .13), (.42, .018, .13), .35, .0, .0, (.0, 10)),               # a pink ring that only just shines
    'Blush': ((.12, .02, .06), (.12, .02, .06), .25, .0, .0, (.0, 10)),               # a lit sword from its back to its edge: pink,
    'Glare': ((.13, .05, .09), (.13, .05, .09), .25, .0, .0, (.0, 10)),
    'Bright': ((.40, .37, .41), (.42, .39, .43), .30, .5, .1, (.0003, 90)),           # (the steel beside it, lit by it)
    'Ember': ((.10, .003, .07), (.10, .003, .07), .30, .0, .0, (.0, 10)),             # dim magenta
    'Blaze': ((.14, .06, .14), (.14, .06, .14), .25, .0, .0, (.0, 10)),               # nearly white, in magenta
    'Hot': ((.14, .08, .12), (.14, .08, .12), .25, .0, .0, (.0, 10)),                 # and nearly white where it is hottest
    'Seared': ((.172, .137, .160), (.46, .40, .45), .50, .75, .9, (.0012, 50)),      # a heavy blade, white hot at its edge: see EDGES
    'Veteran': ((.190, .160, .180), (.62, .54, .60), .48, .75, 1.0, (.0012, 50)),    # the plates over it, pale and much used
    'Kindled': ((.017, .011, .016), (.10, .07, .10), .50, .35, .3, (.0004, 80)),       # a blade lit from its edge up: see HEAT
    'Matte': ((.043, .041, .044), (.24, .23, .24), .50, .45, .8, (.0012, 55)),       # a flat dark finish that shows no shine
    'Lacquer': ((.020, .018, .020), (.15, .14, .15), .26, .1, .7, (.0006, 60)),      # a black sheath
    'Cord': ((.42, .018, .13), (.62, .10, .26), .62, .0, .4, (.004, 30)),             # pink binding; it does not shine
    'Core': ((.05, .001, .04), (.05, .001, .04), .30, .0, .0, (.0, 10)),                # the middle of a lit blade: see GLOW
    'Edge': ((.12, .04, .11), (.12, .04, .11), .25, .0, .0, (.0, 10)),                # and its paler edges
    'Keen': ((.34, .33, .35), (.36, .35, .37), .20, 1.0, .2, (.0003, 90)),            # a ground edge
    'Flat': ((.15, .145, .155), (.17, .165, .175), .30, 1.0, .3, (.0004, 90)),        # and the flat of the blade behind it
    'Brass': ((.33, .185, .055), (.85, .62, .28), .30, 1.0, .8, (.0006, 60)),         # cartridges
    'Straw': ((.40, .27, .135), (.88, .74, .50), .32, 1.0, .9, (.0006, 60)),         # paler brass: the great rounds of a minigun
    'Gold': ((.62, .41, .185), (.98, .84, .60), .24, 1.0, .9, (.0006, 60)),          # a polished gold pistol, paler where it is rubbed
    'Umber': ((.095, .055, .024), (.70, .48, .20), .36, 1.0, .9, (.0007, 60)),       # and its darker, browner parts
    'Tan': ((.34, .245, .20), (.66, .55, .49), .42, .3, .9, (.0008, 60)),            # the pale tan runners beside a crossbow's bolt
    'Bore': ((.004, .004, .004), (.01, .01, .01), .8, .3, .0, (.0, 10)),
    'Lamp': ((.10, .004, .04), (.10, .004, .04), .25, .0, .0, (.0, 10)),              # a hot pink light bar
    'Arc': ((.05, .001, .04), (.05, .001, .04), .30, .0, .0, (.0, 10)),                 # lightning
    'Clear': ((.185, .135, .190), (.95, .93, .97), .12, .0, .5, (.0, 10)),            # see-through: a second material in the game
    'Glass': ((.012, .010, .016), (.02, .02, .02), .04, .0, .0, (.0, 10)),
}


CLOUDS = {'Gold': .14, 'Umber': .25, 'Kindled': .15, 'Seared': .22, 'Veteran': .16, 'Slate': .12, 'Dull': .1, 'Pale': .12, 'Gleam': 0, 'White': .07, 'Teal': .12, 'Amber': .12, 'Frame': .13, 'Lamp': 0, 'Arc': 0, 'Clear': .1, 'Keen': .06, 'Flat': .12, 'Lacquer': .1, 'Cord': .2, 'Core': 0, 'Edge': 0, 'Blush': 0, 'Glare': 0, 'Hot': 0, 'Blaze': 0, 'Ember': 0, 'Bright': .05, 'Matte': .16, 'Steel': .14, 'Plate': .24, 'Slotted': .24, 'Brass': .2, 'Stock': .16, 'Mag': .22, 'Gun': .30, 'Mark': .1, 'Pink': 0}      # how patchy a paint is, when not .45
GLOW = {'Kindled': (0, 0, 0), 'Seared': (0, 0, 0), 'Blush': (.150, .032, .080), 'Glare': (.160, .058, .107), 'Hot': (.170, .085, .135), 'Ember': (.040, .002, .026), 'Blaze': (.180, .062, .175), 'Bright': (.034, .026, .034), 'Rim': (.030, .001, .0095), 'Teal': (.0016, .021, .019), 'Gleam': (.022, .085, .080), 'Lamp': (.165, .0055, .058), 'Arc': (.170, .008, .130), 'Pink': (1.0, .035, .52), 'Core': (.100, .0016, .088), 'Edge': (.150, .040, .145)}      # the paints that shine, and in what colour

# what a kindled blade shines with, by how hot it is there (its points carry that, 0 to 1, by the name of heat)
HEAT = ((0, (0, 0, 0)), (.18, (.011, .0008, .009)), (.35, (.044, .0018, .031)), (.52, (.083, .008, .068)), (.68, (.110, .022, .096)), (.84, (.160, .050, .152)), (1, (.190, .118, .184)))
EDGES = []          # the hot edges of a seared blade: from (x, z), to (x, z), with the steel on their left
SCRATCHES = []      # lines in a clear pane: from (y, z), to (y, z), half width, how white

WEAR = .09          # how far in from its edges a thing is rubbed bare (a big thing sets more, or it would not show)


def paint(name):
    """One paint, drawn by maths: grime where little light gets in, bare metal on the edges, a fine grain."""
    base, worn, rough, metal, edges, (height, size) = PAINTS[name]
    m = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    nt.nodes.clear()
    N, K = nt.nodes.new, nt.links.new

    def maths(op, a, b=None, clamp=True):
        n = N('ShaderNodeMath')
        n.operation, n.use_clamp = op, clamp
        for i, v in enumerate((a, b)):
            if v is None:
                continue
            if isinstance(v, (int, float)):
                n.inputs[i].default_value = v
            else:
                K(v, n.inputs[i])
        return n.outputs[0]

    def noise(scale, detail=6, stretch=None):
        co = N('ShaderNodeTexCoord').outputs['Object']
        if stretch:
            mp = N('ShaderNodeMapping')
            mp.inputs['Scale'].default_value = stretch
            K(co, mp.inputs[0])
            co = mp.outputs[0]
        n = N('ShaderNodeTexNoise')
        n.inputs['Scale'].default_value, n.inputs['Detail'].default_value = scale, detail
        K(co, n.inputs['Vector'])
        return n.outputs[0]

    def step(v, lo, hi):
        n = N('ShaderNodeMapRange')
        n.interpolation_type = 'SMOOTHSTEP'
        n.inputs[1].default_value, n.inputs[2].default_value = lo, hi
        K(v, n.inputs[0])
        return n.outputs[0]

    def mix(f, a, b):
        n = N('ShaderNodeMix')
        n.data_type = 'RGBA'
        K(f, n.inputs[0])
        for i, v in ((6, a), (7, b)):
            if isinstance(v, tuple):
                n.inputs[i].default_value = (*v, 1)
            else:
                K(v, n.inputs[i])
        return n.outputs[2]

    geo = N('ShaderNodeNewGeometry')
    soft = N('ShaderNodeBevel')
    soft.samples, soft.inputs[0].default_value = 8, WEAR
    dot = N('ShaderNodeVectorMath')
    dot.operation = 'DOT_PRODUCT'
    K(soft.outputs[0], dot.inputs[0])
    K(geo.outputs['Normal'], dot.inputs[1])
    edge = step(maths('SUBTRACT', 1.0, dot.outputs['Value']), .004, .07)
    ao = N('ShaderNodeAmbientOcclusion')
    ao.samples, ao.inputs['Distance'].default_value = 16, 1.1
    dark = ao.outputs['AO']
    open_ = step(dark, .45, .85)            # (hollow corners are not rubbed bare)
    chips = step(noise(2.4, 9), .40, .56)
    wear = maths('MULTIPLY', maths('MULTIPLY', maths('MULTIPLY', edge, chips), open_), edges)
    scratch = maths('MULTIPLY', step(noise(3.0, 3, (.25, 1, 9)), .70, .76), step(noise(.8, 3), .5, .62))
    wear = maths('MAXIMUM', wear, maths('MULTIPLY', scratch, .35 * edges))
    if metal:       # (small chips out in the open, in patches)
        spots = maths('MULTIPLY', step(noise(7.5, 10), .67, .73), step(noise(.6, 2), .50, .64))
        wear = maths('MAXIMUM', wear, maths('MULTIPLY', spots, .28 * edges))
    cloud = noise(.55, 7)
    grime = maths('MULTIPLY', step(maths('SUBTRACT', 1.0, dark), .25, .8), .8)
    patchy = CLOUDS.get(name, .45)
    tone = mix(step(cloud, .3, .7), tuple(c * (1 - patchy) for c in base), tuple(c * (1 + patchy) for c in base))
    colour = mix(wear, mix(grime, tone, (.010, .009, .009)), worn)
    r = maths('ADD', rough - .07, maths('MULTIPLY', cloud, .14))
    r = maths('SUBTRACT', maths('ADD', r, maths('MULTIPLY', grime, .25)), maths('MULTIPLY', wear, .14))
    me = maths('MAXIMUM', maths('SUBTRACT', metal, maths('MULTIPLY', grime, .7)), maths('MULTIPLY', wear, 1.0 if metal else 0.0))
    if name == 'Clear':     # (its metal picture says how solid it is: thin, but whiter where it is scratched)
        co = N('ShaderNodeSeparateXYZ')
        K(N('ShaderNodeTexCoord').outputs['Object'], co.inputs[0])
        for (y0, z0), (y1, z1), wide, white in SCRATCHES:
            long = math.hypot(y1 - y0, z1 - z0)
            c, k = (y1 - y0) / long, (z1 - z0) / long
            y, z = maths('SUBTRACT', co.outputs[1], y0, False), maths('SUBTRACT', co.outputs[2], z0, False)
            on = maths('ADD', maths('MULTIPLY', y, c, False), maths('MULTIPLY', z, k, False), False)
            off = maths('ABSOLUTE', maths('SUBTRACT', maths('MULTIPLY', z, c, False), maths('MULTIPLY', y, k, False), False), None, False)
            middle = maths('ABSOLUTE', maths('SUBTRACT', on, long / 2, False), None, False)
            line = maths('MULTIPLY', step(off, wide, wide * .3), step(middle, long / 2, long * .30))
            wear = maths('MAXIMUM', wear, maths('MULTIPLY', line, white))
        colour = mix(wear, base, worn)
        r = maths('ADD', maths('ADD', rough, maths('MULTIPLY', cloud, .08)), maths('MULTIPLY', wear, .4))
        me = maths('ADD', maths('ADD', .12, maths('MULTIPLY', cloud, .12)), maths('MULTIPLY', wear, .88))
    shine = None
    if name == 'Kindled':
        heat = N('ShaderNodeAttribute')
        heat.attribute_name = 'heat'
        ramp = N('ShaderNodeValToRGB')
        steps = ramp.color_ramp.elements
        while len(steps) < len(HEAT):
            steps.new(.5)
        for e, (at, c) in zip(steps, HEAT):
            e.position, e.color = at, (*c, 1)
        K(heat.outputs['Fac'], ramp.inputs[0])
        shine = ramp.outputs[0]
        lit = step(heat.outputs['Fac'], .15, .55)
        colour = mix(lit, colour, (.12, .03, .10))
        me = maths('MULTIPLY', me, maths('SUBTRACT', 1.0, lit))
    if name == 'Seared':    # (the heat creeps from the edge into the steel like flame: white, then pink, then flecks)
        co = N('ShaderNodeSeparateXYZ')
        K(N('ShaderNodeTexCoord').outputs['Object'], co.inputs[0])
        far = None
        for (x0, z0), (x1, z1) in EDGES:
            long = math.hypot(x1 - x0, z1 - z0)
            nx, nz = -(z1 - z0) / long, (x1 - x0) / long
            d = maths('ADD', maths('MULTIPLY', maths('SUBTRACT', co.outputs[0], x0, False), nx, False), maths('MULTIPLY', maths('SUBTRACT', co.outputs[2], z0, False), nz, False), False)
            far = d if far is None else maths('MINIMUM', far, d, False)
        flame = maths('MULTIPLY', maths('SUBTRACT', noise(.34, 9), .5, False), 8.0, False)
        near = maths('ADD', far, flame, False)
        glow = maths('MULTIPLY', step(near, 5.2, -.8), step(far, 7.0, 1.0))
        flecks = maths('MULTIPLY', maths('MULTIPLY', step(noise(1.1, 9), .52, .72), step(far, 8.5, 1.0)), .34)
        glow = maths('MAXIMUM', glow, flecks)
        white = step(maths('ADD', far, maths('MULTIPLY', flame, .16, False), False), .85, .05)
        shine = mix(white, mix(maths('POWER', glow, 1.9), (0, 0, 0), (.120, .009, .078)), (.190, .100, .180))
        wisps = maths('MULTIPLY', maths('MULTIPLY', step(noise(.7, 14), .50, .74), step(far, 11.0, 3.0)), .62)
        colour = mix(wisps, colour, (.36, .25, .33))
        colour = mix(glow, colour, (.13, .035, .10))
        me = maths('MULTIPLY', me, maths('SUBTRACT', 1.0, glow))
    p = N('ShaderNodeBsdfPrincipled')
    out = N('ShaderNodeOutputMaterial')
    K(p.outputs[0], out.inputs[0])
    K(colour, p.inputs['Base Color'])
    K(r, p.inputs['Roughness'])
    K(me, p.inputs['Metallic'])
    if height:
        bump = N('ShaderNodeBump')
        bump.inputs['Distance'].default_value, bump.inputs['Strength'].default_value = height, 1.0
        if name == 'Grip':      # (a moulded stipple, not a hiss)
            v = N('ShaderNodeTexVoronoi')
            v.inputs['Scale'].default_value = size
            K(N('ShaderNodeTexCoord').outputs['Object'], v.inputs['Vector'])
            K(step(v.outputs['Distance'], .55, .15), bump.inputs['Height'])
        else:
            K(noise(size, 3), bump.inputs['Height'])
        K(bump.outputs[0], p.inputs['Normal'])
    m['out'] = out.name
    lit = N('ShaderNodeRGB')
    lit.outputs[0].default_value = (*GLOW.get(name, (0, 0, 0)), 1)
    data = {'Glow': shine or lit.outputs[0], 'Color': colour, 'Rough': r, 'Metal': me, 'AO': N('ShaderNodeAmbientOcclusion').outputs['AO']}
    data['AO'].node.inputs['Distance'].default_value = 2.5
    data['AO'].node.samples = 16
    for k, socket in data.items():
        e = N('ShaderNodeEmission')
        e.name = 'bake' + k
        K(socket, e.inputs[0])
    return m
