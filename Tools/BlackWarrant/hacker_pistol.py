# 08 HACKER: her slim lit pistol. On the owner's concept sheet it is only 62 dots long and turned in her hand, so that its
# top and its right side both show, with a bright edge between them: 40 degrees over and 12 towards us. What shows was
# measured and turned back square: the slide's length, width and height, the bright edge, the lights, both sights, the
# nose and the guard's hooked front. Her hand hides the grip, the trigger and most of the guard, which are our own.
# Centimetres throughout (59.4 dots of the levelled picture each, from her height of 175); 0,0,0 is the palm.
import math

from kit import bar, box, cut, lathe, loft, ring, screw, slab

LIGHTER = (.60, .46, .36)
TOP, SEAM, LOW = 6.6, 4.55, 3.0     # the slide's top, where it meets the frame, and the frame's underside
BORE = 5.35


def sides(make):
    for s in (1, -1):
        make(s)


def section(half, low, high, top, foot=.08):
    """The slide's section: cut corners along the top, which is the bright edge."""
    return [(-half + foot, low), (half - foot, low), (half, low + foot), (half, high - top), (half - top, high), (-half + top, high), (-half, high - top), (-half, low + foot)]


def build():
    along = (1, 0, 0)
    # ---- the slide, which runs back when it fires ----
    slide = bar(section(1.55, SEAM, TOP, .34), -3.5, 16.55, 'Gun', .05, bone='Slide', name='slide')
    tools = [box((1.0, -.72, 6.2), (4.0, .95, 7.2), 'Gun', 0)]                      # the port, in the top
    for s in (1, -1):
        for k in range(6):                                                        # finger cuts at the back, leaning forward
            x = -2.95 + k * .46
            tools.append(slab([(x, 4.75), (x + .2, 4.75), (x + .62, 6.1), (x + .42, 6.1)], .3, 'Gun', 0, s * 1.55))
        tools.append(slab([(9.4, 4.98), (15.5, 4.98), (15.7, 5.1), (15.5, 5.22), (9.4, 5.22), (9.2, 5.1)], .24, 'Gun', 0, s * 1.55))     # the long groove
    cut(slide, *tools)
    box((.95, -.78, 6.05), (4.05, .98, 6.22), 'Bore', 0, bone='Slide', name='portfloor')
    bar([(-.62, 6.15), (.86, 6.15), (.86, 6.4), (.6, 6.54), (-.4, 6.54), (-.62, 6.4)], 1.12, 3.9, 'Gun', .05, bone='Slide', name='hood')
    box((1.12, .3, 6.5), (2.1, .5, 6.57), 'Black', .02, bone='Slide', name='claw')
    # the bright worn edge itself, laid along both cut corners
    for s in (1, -1):
        bar([(s * 1.565, TOP - .46), (s * 1.565, TOP - .30), (s * 1.25, TOP + .015), (s * 1.12, TOP + .015), (s * 1.12, TOP - .03), (s * 1.52, TOP - .46)][::s], -3.42, 16.5, 'Plate', 0, bone='Slide', name='edge')
    # a shallow raised panel along the top, ahead of the port
    slab([(4.6, 6.58), (14.4, 6.58), (14.2, 6.68), (4.8, 6.68)], 1.5, 'Black', .04, bone='Slide', name='spine')
    # ---- the lights: a lit cell, a broken row of small ones ahead of it, a pink line on to the nose ----
    sides(lambda s: slab([(.75, 4.78), (3.95, 4.78), (4.2, 5.0), (4.2, 5.9), (4.0, 6.1), (.95, 6.1), (.75, 5.9)], .12, 'Black', .04, s * 1.56, bone='Slide', name='cellbed'))
    sides(lambda s: slab([(1.06, 5.0), (3.7, 5.0), (3.86, 5.14), (3.86, 5.74), (3.7, 5.88), (1.2, 5.88), (1.06, 5.74)], .1, 'Lamp', .03, s * 1.61, bone='Slide', name='cell'))
    for x in (1.95, 2.9):
        sides(lambda s: box((x, s * 1.655 - .02, 5.0), (x + .06, s * 1.655 + .02, 5.88), 'Black', 0, bone='Slide', name='cellbar'))
    sides(lambda s: slab([(5.75, 4.82), (8.85, 4.82), (8.95, 4.92), (8.95, 5.88), (8.85, 5.98), (5.75, 5.98), (5.65, 5.88), (5.65, 4.92)], .1, 'Black', .04, s * 1.56, bone='Slide', name='chip'))
    for a, b, lo, hi in ((5.95, 6.35, 5.5, 5.78), (6.5, 6.7, 5.5, 5.78), (6.85, 8.0, 5.5, 5.62), (7.3, 8.1, 5.12, 5.4), (8.25, 8.65, 5.12, 5.78), (5.95, 7.1, 5.02, 5.14)):
        sides(lambda s: box((a, s * 1.63 - .04, lo), (b, s * 1.63 + .04, hi), 'Lamp' if a in (7.3, 8.25) else 'Cord', 0, bone='Slide', name='glyph'))
    sides(lambda s: box((9.35, s * 1.50 - .04, 5.05), (15.5, s * 1.50 + .04, 5.15), 'Cord', 0, bone='Slide', name='line'))
    # ---- the sights: a squat hood at the back, a bead at the front ----
    back = slab([(-1.55, 6.55), (.65, 6.55), (.6, 7.3), (.3, 7.62), (-1.1, 7.62), (-1.45, 7.1)], 2.0, 'Black', .08, bone='Slide', name='backsight', steps=2)
    cut(back, box((-2, -.34, 7.12), (1, .34, 8), 'Black', 0))
    sides(lambda s: lathe([(0, .11), (.03, .11), (.03, 0)], (-1.30, s * .62, 7.34), (-1, 0, .25), 'Mark', 12, bone='Slide', name='backdot'))
    sides(lambda s: lathe([(-.05, .2), (.05, .2), (.09, .15), (.0, .1), (0, 0)], (-.4, s * 1.0, 6.95), (0, s, 0), 'Steel', 14, bone='Slide', name='sightpin'))
    slab([(15.2, 6.55), (16.3, 6.55), (16.25, 6.95), (15.95, 7.02), (15.35, 6.7)], .5, 'Black', .05, bone='Slide', name='foresight')
    lathe([(0, .16), (.04, .16), (.04, 0)], (15.62, 0, 6.86), (-.45, 0, 1), 'Mark', 14, bone='Slide', name='bead')
    # ---- the barrel inside, and the dark nose it ends in ----
    lathe([(0, .62), (14.4, .62), (14.4, 0)], (2.5, 0, BORE), along, 'Steel', 24, name='barrel')
    bar(section(1.68, LOW - .1, TOP + .06, .42, .4), 16.6, 17.05, 'Black', .07, name='collar', steps=2)
    rings = []
    for x, k in ((17.02, .93), (17.3, .90), (17.6, .78), (17.75, .62)):
        rings.append([(x, y * k, 4.95 + (z - 4.95) * k) for y, z in section(1.6, LOW, TOP, .42, .4)])
    nose = loft(rings, 'Can', name='nose', bevel=.06)
    cut_nose = lathe([(0, .5), (1.2, .5)], (17.2, 0, BORE), along, 'Black', 24)
    cut(nose, cut_nose)
    lathe([(0, .74), (.1, .82), (.3, .82), (.36, .74), (.36, .5), (-.6, .46), (-.6, 0)], (17.6, 0, BORE), along, 'Steel', 20, name='muzzle')
    lathe([(0, .455), (.02, .455), (.02, 0)], (17.02, 0, BORE), along, 'Bore', 20, name='bore')
    # ---- the frame under the slide: pale, with two long steps, and a notched rail in front ----
    frame = slab([(-3.3, SEAM - .06), (16.5, SEAM - .06), (16.5, 3.2), (16.3, LOW), (9.6, LOW), (9.2, 2.8), (2.4, 2.8), (-2.6, 2.8), (-3.3, 3.5)], 2.8, 'Frame', .09, name='frame', steps=2)
    cut(frame, *[box((10.6 + k * 1.3, -2, 2.5), (11.15 + k * 1.3, 2, 3.28), 'Frame', 0) for k in range(4)])
    sides(lambda s: slab([(4.6, 4.2), (16.2, 4.2), (16.2, 3.85), (5.0, 3.85)], .14, 'Slotted', .05, s * 1.42, name='step'))
    sides(lambda s: slab([(9.9, 3.62), (16.2, 3.62), (16.2, 3.4), (10.1, 3.4)], .1, 'Black', .03, s * 1.41, name='stepline'))
    box((-3.2, -1.42, SEAM - .1), (16.5, 1.42, SEAM + .03), 'Bore', 0, name='seam')
    slab([(-3.3, 4.45), (-3.3, 3.5), (-3.9, 3.35), (-4.55, 3.3), (-4.6, 3.55), (-4.0, 3.95), (-3.55, 4.5)], 2.2, 'Black', .12, name='tang', steps=2)
    slab([(-3.62, 4.72), (-3.46, 4.62), (-3.46, 6.3), (-3.62, 6.15)], 2.2, 'Black', .05, bone='Slide', name='backplate')
    for x, z, r in ((-1.9, 3.75, .17), (1.6, 3.55, .2), (4.0, 3.3, .17), (9.3, 3.3, .17)):
        sides(lambda s: screw((x, s * 1.4, z), (0, s, 0), r))
    sides(lambda s: slab([(-1.3, 4.25), (1.0, 4.25), (1.1, 4.0), (.3, 3.92), (-1.3, 3.98)], .24, 'Black', .06, s * 1.46, name='catch'))
    sides(lambda s: slab([(2.4, 4.28), (3.5, 4.28), (3.5, 3.95), (2.4, 3.95)], .2, 'Black', .05, s * 1.44, name='takedown'))
    # ---- hidden by her hand: the guard (its hooked front shows), the trigger, the grip ----
    ring([(9.0, 2.95), (9.05, 2.0), (9.25, .95), (9.0, .45), (8.4, .3), (6.0, .2), (3.6, .2), (2.6, .6), (2.1, 1.4), (1.9, 2.4)], 1.1, .34, 'Frame', .08, name='guard')
    slab([(8.75, .95), (9.15, .95), (9.7, .3), (9.55, .1), (8.7, .15)], 1.1, 'Black', .08, name='hook')
    slab([(4.5, 3.0), (5.3, 3.0), (5.22, 2.3), (4.95, 1.65), (5.05, 1.05), (4.7, .95), (4.45, 1.6), (4.5, 2.3)], .7, 'Black', .08, bone='Trigger', name='trigger', steps=2)
    rings = []
    for z, back_, front, half in ((3.0, -2.95, 2.35, 1.25), (2.4, -3.05, 2.2, 1.36), (1.2, -3.15, 1.9, 1.45), (-.4, -3.0, 1.75, 1.5), (-2.0, -3.4, 1.25, 1.5), (-3.6, -3.95, .8, 1.48), (-4.8, -4.3, .6, 1.5), (-5.3, -4.4, .55, 1.44)):
        c, a = (front + back_) / 2, (front - back_) / 2
        rings.append([(c + math.copysign(abs(math.cos(u)) ** .66, math.cos(u)) * a, math.copysign(abs(math.sin(u)) ** .66, math.sin(u)) * half, z) for u in [math.tau * k / 28 for k in range(28)]])
    loft(rings[::-1], 'Stock', name='grip', bevel=.05)
    sides(lambda s: slab([(-2.1, 1.6), (.9, 1.6), (1.05, 1.4), (.55, -1.8), (.0, -4.3), (-.2, -4.5), (-3.1, -4.5), (-3.25, -4.3), (-2.5, -1.8), (-2.3, 1.3)], .2, 'Grip', .07, s * 1.47, name='gripplate'))
    slab([(-4.5, -5.25), (.62, -5.25), (.85, -5.6), (.7, -5.95), (-4.55, -5.95), (-4.7, -5.6)], 2.7, 'Black', .12, bone='Magazine', name='magfoot', steps=2)
    # the magazine itself, inside the grip until she reloads, and the dark well it leaves
    slab([(-3.75, -5.4), (-2.6, -1.6), (-2.3, 2.2), (.9, 2.6), (.7, -1.6), (.0, -5.4)], 1.8, 'Slotted', .1, bone='Magazine', name='mag')
    slab([(-2.15, 2.3), (.75, 2.62), (.95, 2.9), (.6, 3.05), (-2.15, 2.75)], .95, 'Brass', .12, bone='Magazine', name='round')
    slab([(-4.05, -5.29), (.2, -5.29), (.2, -5.325), (-4.05, -5.325)], 2.1, 'Bore', 0, name='well')
    sides(lambda s: lathe([(0, .28), (.12, .28), (.16, .22), (.16, 0)], (2.0, s * 1.22, 2.55), (0, s, 0), 'Black', 18, name='magcatch'))


# Where things are, for the game: bones the pieces turn about or slide on, and points it asks for.
BONES = {
    'Slide': (0, 0, BORE),
    'Trigger': (4.9, 0, 3.0),
    'Magazine': (-.6, 0, 2.6),
    'Muzzle': (18.0, 0, BORE),
    'Shell': (2.5, 0, 6.7),
}
