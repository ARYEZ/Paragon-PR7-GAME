# 18 SPECTRE: her silenced pistol, one in each hand. The owner's concept sheet shows the pair from two sides, so the two
# pictures were turned level and read together: the right hand's gives the side, the left hand's the top. One model does
# for both. Her hands hide the grip, the trigger and most of the guard: those are our own. She is taken to be 178 cm tall
# in her boots. Centimetres; 0,0,0 is the palm.
import math

from kit import bar, box, cut, lathe, loft, ring, screw, slab

SIZE = 2048
LIGHTER = (.60, .46, .37)
B = 5.6                         # the height of the barrel
W = 1.28                        # half the slide's width
TOP, HUMP, SEAM = B + 1.75, B + 2.38, B + .30
LOW = B - 2.15                  # the frame's underside


def sides(make):
    for s in (1, -1):
        make(s)


def cross(half, low, high, corner, tuck=0.0):
    """The slide seen from the front: upright sides, drawn in a little below, with its top corners taken off."""
    return [(-half + tuck, low), (half - tuck, low), (half, low + .35), (half, high - corner), (half - corner, high), (-half + corner, high), (-half, high - corner), (-half, low + .35)]


def build():
    along = (1, 0, 0)
    S = 'Slide'
    # ---- the slide: taller at the back, a long low front with a window on each side for the light ----
    front = bar(cross(W, SEAM, TOP, .34, .06), 1.3, 14.35, 'Dull', .07, bone=S, name='slide', steps=2)
    cut(front,
        box((1.75, -.82, TOP - .55), (4.35, .82, TOP + 1), 'Black', 0),                                     # the port, in the top
        *[box((9.15, s * W - .28, B + .42), (13.5, s * W + .28, B + 1.22), 'Black', 0) for s in (1, -1)],    # the lights' windows
        *[slab([(6.1 + k * .55, B + .55), (6.35 + k * .55, B + .55), (6.6 + k * .55, B + 1.3), (6.35 + k * .55, B + 1.3)], .24, 'Black', 0, s * W) for s in (1, -1) for k in range(4)])
    rear = bar(cross(W + .06, SEAM, HUMP, .30, .06), -3.95, 1.32, 'Slotted', .08, bone=S, name='rear', steps=2)
    cut(rear, *[slab([(-3.45 + k * .42, SEAM + .35), (-3.25 + k * .42, SEAM + .35), (-3.10 + k * .42, TOP - .1), (-3.30 + k * .42, TOP - .1)], .22, 'Black', 0, s * (W + .06)) for s in (1, -1) for k in range(4)],
        box((-4.5, -.34, HUMP - .30), (2, .34, HUMP + 1), 'Black', 0))                                       # a channel to sight along
    slab([(-4.12, SEAM + .15), (-3.9, SEAM + .05), (-3.9, HUMP - .25), (-4.05, HUMP - .4)], 1.9, 'Black', .05, bone=S, name='backplate')
    for s in (1, -1):
        y = s * (W + .06)
        screw((-1.35, y, B + 1.55), (0, s, 0), .22, 'Plate', bone=S)
        slab([(-1.6, TOP + .1), (.9, TOP + .1), (.9, TOP + .28), (-1.6, TOP + .28)], .06, 'Black', 0, y, bone=S, name='line')
        # the pale worn edge that runs along the bottom of the slide and up its back
        slab([(-3.85, SEAM + .02), (1.25, SEAM + .02), (1.25, SEAM + .20), (-3.72, SEAM + .20)], .08, 'Plate', .02, y, bone=S, name='edge')
        slab([(-3.93, SEAM + .1), (-3.70, SEAM + .1), (-3.70, HUMP - .5), (-3.93, HUMP - .5)], .08, 'Plate', .02, y, bone=S, name='edge')
        slab([(4.7, SEAM + .06), (8.9, SEAM + .06), (8.9, SEAM + .14), (4.7, SEAM + .14)], .05, 'Slotted', 0, s * W, bone=S, name='edge')
        # the light: a dark window, a magenta bar in it, nearly white along its middle
        slab([(9.2, B + .45), (13.45, B + .45), (13.45, B + 1.19), (9.2, B + 1.19)], .06, 'Bore', 0, s * (W - .25), bone=S, name='window')
        slab([(9.5, B + .54), (13.15, B + .54), (13.3, B + .69), (13.3, B + .95), (13.15, B + 1.10), (9.5, B + 1.10), (9.35, B + .95), (9.35, B + .69)], .26, 'Core', .06, s * (W - .13), bone=S, name='light', steps=2)
        slab([(9.75, B + .72), (12.95, B + .72), (13.05, B + .82), (12.95, B + .92), (9.75, B + .92), (9.65, B + .82)], .06, 'Blaze', .03, s * (W + .01), bone=S, name='lightcore')
    # ---- on top: the pale barrel hood in the port, a low sight behind it, a small one in front ----
    box((1.7, -.80, TOP - .60), (4.4, .80, TOP - .54), 'Bore', 0, bone=S, name='portfloor')
    bar([(-.70, TOP - .56), (.70, TOP - .56), (.70, TOP - .16), (.44, TOP + .02), (-.44, TOP + .02), (-.70, TOP - .16)], 1.85, 3.55, 'Plate', .05, name='hood')
    box((2.4, -.72, TOP - .02), (2.52, .72, TOP + .03), 'Black', 0, name='hoodline')
    sides(lambda s: slab([(-3.6, HUMP - .04), (-2.3, HUMP - .04), (-2.4, HUMP + .30), (-3.45, HUMP + .30)], .55, 'Black', .05, s * .62, bone=S, name='backsight'))
    slab([(4.6, TOP - .04), (6.5, TOP - .04), (6.3, TOP + .42), (4.85, TOP + .42)], 1.5, 'Black', .08, bone=S, name='foresight', steps=2)
    slab([(5.0, TOP + .40), (6.15, TOP + .40), (6.1, TOP + .50), (5.05, TOP + .50)], .30, 'Plate', .02, bone=S, name='sightblade')
    slab([(6.9, TOP - .03), (13.9, TOP - .03), (13.8, TOP + .07), (7.0, TOP + .07)], .8, 'Black', .03, bone=S, name='toprib')
    # ---- the front plate, the threaded neck and the silencer ----
    bar(cross(W + .16, B - 1.50, TOP + .12, .42, .3), 14.40, 15.30, 'Black', .09, name='collar', steps=2)
    sides(lambda s: screw((14.85, s * (W + .16), B - .45), (0, s, 0), .24, 'Slotted'))
    lathe([(0, .78), (11.4, .78), (11.4, 0)], (3.5, 0, B), along, 'Steel', 24, name='barrel')
    neck = [(0, .98)]
    for k in range(3):
        neck += [(.10 + k * .24, .98), (.14 + k * .24, .84), (.22 + k * .24, .84), (.26 + k * .24, .98)]
    lathe(neck + [(1.0, .98), (1.0, 0)], (15.25, 0, B), along, 'Slotted', 24, name='neck')
    can = lathe([(0, .9), (0, 1.62), (.14, 1.82), (10.55, 1.82), (10.55, .9)], (16.10, 0, B), along, 'Can', 40, .05, name='silencer')
    can['bevel'] = .04
    lathe([(0, 1.0), (0, 1.86), (.72, 1.86), (.92, 1.68), (.92, .52), (-.6, .48), (-.6, 0)], (26.62, 0, B), along, 'Black', 40, name='cap')
    lathe([(0, .47), (.02, .47), (.02, 0)], (26.05, 0, B), along, 'Bore', 20, name='bore')
    for k in range(6):      # holes for the wrench that takes the cap off
        a = math.tau * k / 6
        lathe([(0, .13), (.02, .13), (.02, 0)], (27.535, 1.12 * math.cos(a), B + 1.12 * math.sin(a)), along, 'Bore', 10, name='caphole')
    # ---- the frame: a pale upper edge that leans out and catches the light, dark below ----
    slab([(-3.9, SEAM - .08), (14.36, SEAM - .08), (14.36, B - .70), (8.6, B - .70), (8.1, LOW), (3.4, LOW - .05), (-2.9, LOW - .05), (-3.7, B - 1.1)], 2.3, 'Black', .08, name='frame', steps=2)
    box((-3.85, -1.2, SEAM - .1), (14.36, 1.2, SEAM + .06), 'Bore', 0, name='seam')
    for s in (1, -1):
        face = [(s * v, z) for v, z in ((1.05, SEAM - .1), (1.30, SEAM - .1), (1.42, SEAM - .30), (1.24, B - 1.0), (1.05, B - 1.0))]
        lip = bar(face[::s], 1.55, 14.32, 'Veteran', .05, name='lip', steps=2)
        cut(lip, *[lathe([(0, .17), (.6, .17), (.6, 0)], (x, s * 1.1, z), (0, s, 0), 'Black', 12) for x, z in ((5.55, B - .28),)])
        bar([(s * v, z) for v, z in ((1.05, SEAM - .1), (1.26, SEAM - .1), (1.36, SEAM - .30), (1.20, B - .9), (1.05, B - .9))][::s], -3.7, 1.35, 'Slotted', .05, name='lipback', steps=2)
        # the take-down lever, pale, over a dark hollow
        slab([(1.05, B - .62), (2.35, B - .62), (2.5, B - .4), (2.35, SEAM - .2), (1.05, SEAM - .2)], .16, 'Bore', .03, s * 1.36, name='leverhollow')
        slab([(.9, SEAM - .12), (2.55, SEAM - .12), (2.75, SEAM + .1), (2.55, SEAM + .42), (1.15, SEAM + .42), (.9, SEAM + .2)], .22, 'Plate', .06, s * (W + .10), name='lever', steps=2)
        screw((-2.7, s * 1.2, B - 1.4), (0, s, 0), .2, 'Slotted')
        screw((4.6, s * 1.15, B - 1.45), (0, s, 0), .22, 'Slotted')
    slab([(-3.6, B - .1), (-4.2, B - .15), (-4.75, B - .55), (-4.85, B - .95), (-4.3, B - 1.05), (-3.3, B - 1.9), (-2.6, B - 1.9), (-2.6, B - .1)], 1.9, 'Black', .16, name='tang', steps=2)
    # ---- the ribbed rail under the front ----
    slab([(8.75, B - .62), (14.1, B - .62), (14.1, B - 1.45), (8.95, B - 1.45)], 1.7, 'Black', .06, name='railcore')
    for k in range(6):
        x = 9.0 + k * .86
        bar([(-1.0, B - .9), (1.0, B - .9), (1.22, B - 1.2), (1.22, B - 1.7), (.95, B - 1.98), (-.95, B - 1.98), (-1.22, B - 1.7), (-1.22, B - 1.2)], x, x + .5, 'Slotted', .05, name='tooth')
    # ---- the guard and the trigger ----
    ring([(8.05, LOW + .15), (8.0, LOW - 1.6), (7.75, LOW - 2.25), (7.1, LOW - 2.5), (4.4, LOW - 2.5), (3.4, LOW - 2.25), (2.95, LOW - 1.6), (2.85, LOW - .3)], 1.05, .38, 'Frame', .08, name='guard')
    slab([(4.7, LOW + .1), (5.55, LOW + .1), (5.45, LOW - .7), (5.15, LOW - 1.3), (5.25, LOW - 1.9), (4.9, LOW - 2.0), (4.6, LOW - 1.35), (4.7, LOW - .7)], .72, 'Black', .08, bone='Trigger', name='trigger', steps=2)
    # ---- the grip, under her hand ----
    rings = []
    for z, back, face, half in ((LOW + .1, -2.9, 3.0, 1.14), (2.6, -2.75, 2.85, 1.26), (1.2, -2.6, 2.4, 1.36), (-.8, -2.75, 1.95, 1.40), (-2.8, -3.2, 1.45, 1.40), (-4.8, -3.75, .95, 1.38), (-6.2, -4.1, .7, 1.40), (-6.7, -4.2, .6, 1.34)):
        c, a = (face + back) / 2, (face - back) / 2
        rings.append([(c + math.copysign(abs(math.cos(u)) ** .66, math.cos(u)) * a, math.copysign(abs(math.sin(u)) ** .66, math.sin(u)) * half, z) for u in [math.tau * k / 28 for k in range(28)]])
    loft(rings[::-1], 'Stock', name='grip', bevel=.05)
    sides(lambda s: slab([(-1.7, 1.7), (1.6, 1.7), (1.7, 1.5), (1.1, -1.6), (.25, -5.5), (0, -5.8), (-3.0, -5.8), (-3.2, -5.5), (-2.35, -1.8), (-1.9, 1.4)], .20, 'Grip', .08, s * 1.37, name='gripplate'))
    for k in range(6):
        z = .7 - k * 1.0
        x = -.15 - (1.2 - z) * .24
        sides(lambda s: slab([(x - 1.2, z), (x + 1.2, z + .3), (x + 1.2, z + .52), (x - 1.2, z + .22)], .1, 'Black', .03, s * 1.48, name='griprib'))
    sides(lambda s: lathe([(0, .28), (.12, .28), (.16, .22), (.16, 0)], (2.5, s * 1.18, 2.7), (0, s, 0), 'Black', 18, name='magcatch'))
    # ---- the magazine, inside the grip until she reloads, and the dark well it leaves ----
    slab([(-4.3, -6.62), (.68, -6.62), (.9, -6.95), (.75, -7.3), (-4.4, -7.3), (-4.5, -6.95)], 2.5, 'Black', .12, bone='Magazine', name='magfoot', steps=2)
    slab([(-3.5, -6.8), (-2.3, -1.8), (-1.85, 2.3), (1.5, 2.7), (1.1, -1.8), (.1, -6.8)], 1.8, 'Slotted', .1, bone='Magazine', name='mag')
    slab([(-1.7, 2.4), (1.3, 2.74), (1.55, 3.0), (1.2, 3.15), (-1.7, 2.85)], .95, 'Brass', .12, bone='Magazine', name='round')
    slab([(-3.8, -6.69), (.35, -6.69), (.35, -6.725), (-3.8, -6.725)], 2.05, 'Bore', 0, name='well')


# Where things are, for the game: bones the pieces turn about or slide on, and points it asks for.
BONES = {
    'Slide': (0, 0, B),
    'Trigger': (5.1, 0, LOW),
    'Magazine': (-.4, 0, 2.6),
    'Muzzle': (27.7, 0, B),
    'Shell': (3.0, 0, TOP + .3),
}
