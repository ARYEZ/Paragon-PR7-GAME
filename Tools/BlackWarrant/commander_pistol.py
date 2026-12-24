# 13 TACTICAL COMMANDER: his big pale pistol with its brass fittings. On the owner's concept sheet it hangs from his hand,
# turned so that its right side and its top both show: 42 degrees over and 14 towards us. The numbers given to S (on the
# side) and T (on the top) are dots of that picture turned level (24 to one of the sheet's own, 69.5 to a centimetre, from
# a height of 190 cm); they are turned back square here. His hand hides the grip, the trigger and the back of the guard,
# and the left side does not show: those are our own. Centimetres; 0,0,0 is the palm.
import math

from kit import bar, box, cut, lathe, loft, ring, screw, slab

LIGHTER = (.60, .46, .37)
YAW, ROLL, DOT = math.radians(14), math.radians(42), 69.5
WIDE = 1.5                              # half the slide's width
TOP, SEAM, LOW = 8.85, 5.25, 2.2        # the slide's top, where it meets the frame, and the frame's underside
BORE = 6.6


def S(px, py, y=-WIDE):
    """Where a dot of the picture falls on the side: (x, z)."""
    v = 5.57 - (py - 1000) / DOT
    z = (v - y * math.sin(ROLL)) / math.cos(ROLL)
    return ((px - 880) / DOT - math.sin(YAW) * (math.cos(ROLL) * y - math.sin(ROLL) * z)) / math.cos(YAW), z


def T(px, py, z=TOP):
    """Where it falls on the top: (x, y)."""
    v = 5.57 - (py - 1000) / DOT
    y = (v - z * math.cos(ROLL)) / math.sin(ROLL)
    return ((px - 880) / DOT - math.sin(YAW) * (math.cos(ROLL) * y - math.sin(ROLL) * z)) / math.cos(YAW), y


def sides(make):
    for s in (1, -1):
        make(s)


def spot(px, py, wide, high, lean=0.0):
    """A small mark on the side, centred on a dot of the picture."""
    x, z = S(px, py)
    return [(x - wide - lean, z - high), (x + wide - lean, z - high), (x + wide + lean, z + high), (x - wide + lean, z + high)]


def build():
    along = (1, 0, 0)
    # ---- the slide, which runs back when it fires: a black core that shows along the top, pale plates on its sides ----
    core = slab([(-6.0, SEAM), (23.0, SEAM), (23.0, TOP), (-3.0, TOP), (-5.55, 7.45), (-5.95, 7.0)], 2.76, 'Dull', .08, bone='Slide', name='slide', steps=2)
    tools = [box((4.95, -.95, TOP - .75), (8.75, .95, TOP + 1), 'Black', 0)]         # the port, in the top
    for k in range(5):                                                              # ridges across the sloping back
        x = -5.3 + k * .5
        z = 7.45 + (x + 5.55) * .549
        tools.append(slab([(x, z - .16), (x + .22, z - .04), (x + .10, z + .5), (x - .12, z + .4)], 4, 'Black', 0))
    cut(core, *tools)
    plate = [(-5.98, SEAM + .02), (22.98, SEAM + .02), (22.98, TOP - .14), (22.86, TOP - .02), (-3.02, TOP - .02), (-5.5, 7.42), (-5.98, 6.95)]
    for s in (1, -1):
        p = slab(plate, .22, 'Pale', .07, s * (WIDE - .11), bone='Slide', name='side', steps=2)
        marks = [slab([(-7, 6.05), (-2.25, 6.05), (-2.0, 6.25), (-2.0, 6.85), (-2.2, 7.02), (-7, 7.02)], .5, 'Frame', 0, s * WIDE)]        # the long slot at its back
        for px, py, w, h, lean in ((728, 1032, .13, .2, .06), (790, 1046, .13, .2, .06), (875, 1044, .16, .24, .08), (985, 1044, .13, .22, .06), (1212, 1090, .30, .16, .0), (1306, 1082, .13, .32, -.16), (1490, 1074, .20, .10, .0)):
            marks.append(slab(spot(px, py, w, h, lean), .5, 'Frame', 0, s * WIDE))
        cut(p, *marks)
        x, z = S(1800, 1082)
        screw((x, s * WIDE, z), (0, s, 0), .2, 'Black', bone='Slide')
        x, z = S(2242, 1112)
        screw((x, s * WIDE, z), (0, s, 0), .34, 'Slotted', bone='Slide')
        # a pale worn edge along the top of the plate
        bar([(s * 1.52, TOP - .26), (s * 1.52, TOP - .10), (s * 1.42, TOP + .012), (s * 1.30, TOP + .012), (s * 1.30, TOP - .04), (s * 1.46, TOP - .26)][::s], -2.9, 22.9, 'Plate', 0, bone='Slide', name='edge')
    # ---- the barrel's lump in the port, on a raised black section ----
    for s in (1, -1):
        slab([(4.3, TOP - .05), (9.4, TOP - .05), (9.15, TOP + .32), (4.3, TOP + .32)], .42, 'Can', .06, s * 1.17, bone='Slide', name='portwall', steps=2)
    slab([(8.75, TOP - .05), (9.4, TOP - .05), (9.15, TOP + .32), (8.75, TOP + .32)], 2.2, 'Can', .06, bone='Slide', name='portend')
    box((4.9, -.97, TOP - .78), (8.8, .97, TOP - .70), 'Bore', 0, bone='Slide', name='portfloor')
    bar([(-.8, TOP - .75), (.8, TOP - .75), (.8, TOP - .2), (.5, TOP + .08), (-.5, TOP + .08), (-.8, TOP - .2)], 5.05, 8.55, 'Gun', .05, name='hood')
    for x, y in ((5.6, -.35), (6.3, .3), (7.7, -.3)):
        lathe([(0, .16), (.05, .16), (.05, 0)], (x, y, TOP + .06), (0, 0, 1), 'Steel', 12, name='hoodpin')
    box((6.7, -.82, TOP + .04), (6.95, .82, TOP + .12), 'Black', .02, name='hoodbar')
    # ---- the back sight: a tall black housing, open on top, its near lip and front wall brass ----
    H = TOP + 1.42
    house = slab([(-2.05, TOP - .05), (4.32, TOP - .05), (4.32, H - .35), (4.0, H), (-1.35, H), (-2.05, H - .8)], 2.62, 'Black', .10, bone='Slide', name='backsight', steps=2)
    cut(house, box((-.75, -.98, TOP + .55), (3.35, .98, H + 1), 'Black', 0), box((-3, -.42, H - .42), (0, .42, H + 1), 'Black', 0))
    for s in (1, -1):
        slab([(-.85, H - .34), (3.42, H - .34), (3.42, H + .05), (-.85, H + .05)], .30, 'Brass', .04, s * 1.10, bone='Slide', name='lip')
        slab([(-.55, TOP + .25), (3.2, TOP + .25), (3.35, TOP + .4), (3.35, TOP + .92), (-.7, TOP + .92), (-.7, TOP + .4)], .1, 'Plate', .03, s * 1.33, bone='Slide', name='sightplate')
        screw((3.85, s * 1.31, TOP + .55), (0, s, 0), .2, 'Slotted', bone='Slide')
    slab([(2.75, TOP + .56), (3.4, TOP + .56), (3.4, H + .05), (2.75, H + .05)], 1.92, 'Brass', .05, bone='Slide', name='wall')
    box((-.7, -.96, TOP + .52), (2.8, .96, TOP + .60), 'Bore', 0, bone='Slide', name='sightfloor')
    # ---- the front sight: a lit pink block across the top, hottest along its near side ----
    slab([(20.0, TOP - .04), (22.75, TOP - .04), (22.6, TOP + .14), (20.15, TOP + .14)], 2.5, 'Black', .04, bone='Slide', name='sightbase')
    slab([(20.4, TOP + .10), (22.25, TOP + .10), (22.05, TOP + .50), (20.7, TOP + .50)], 2.1, 'Ember', .08, bone='Slide', name='foresight', steps=2)
    for s in (1, -1):      # (it laps down over the slide's edge, and is hottest there)
        slab([(20.4, TOP - .46), (22.0, TOP - .46), (22.25, TOP - .3), (22.2, TOP + .42), (20.55, TOP + .42), (20.2, TOP - .3)], .5, 'Arc', .08, s * 1.32, bone='Slide', name='sightlap', steps=2)
        slab([(20.65, TOP - .26), (21.75, TOP - .26), (21.9, TOP - .1), (21.75, TOP + .26), (20.75, TOP + .26), (20.5, TOP - .1)], .1, 'Blaze', .05, s * 1.58, bone='Slide', name='sighthot', steps=2)
    slab([(22.28, TOP + .08), (22.62, TOP + .08), (22.55, TOP + .56), (22.2, TOP + .56)], 1.5, 'Black', .05, bone='Slide', name='sightguard')
    # ---- the barrel inside, the black collar round the front and the block that ends it ----
    lathe([(0, .78), (17.4, .78), (17.4, 0)], (6.6, 0, BORE), along, 'Steel', 24, name='barrel')
    bar([(-1.24, 1.75), (1.24, 1.75), (1.66, 2.2), (1.66, 8.5), (1.24, 8.98), (-1.24, 8.98), (-1.66, 8.5), (-1.66, 2.2)], 23.05, 24.0, 'Black', .08, name='collar', steps=2)
    bar([(-.8, 2.05), (.8, 2.05), (1.2, 2.45), (1.2, 4.3), (.9, 4.6), (-.9, 4.6), (-1.2, 4.3), (-1.2, 2.45)], 23.9, 24.12, 'Gun', .04, name='collarface')
    rings = []
    for x, k in ((23.9, .97), (24.2, 1), (25.35, 1), (25.6, .88)):
        a, b = 1.55 * k, 1.0 * k
        rings.append([(x, y, BORE + z) for y, z in ((-b, -a), (b, -a), (a, -b), (a, b), (b, a), (-b, a), (-a, b), (-a, -b))])
    block = loft(rings, 'Can', name='block', bevel=.06)
    cut(block, lathe([(0, .62), (1.5, .62), (1.5, 0)], (24.7, 0, BORE), along, 'Black', 24), *[box((24.45 + k * .42, -.5, BORE + 1.2), (24.68 + k * .42, .5, 9.5), 'Can', 0) for k in range(2)])
    for s in (1, -1):       # the pale corner that catches the light on it
        ends = [[(x, s * y, BORE + z) for y, z in ((1.02, 1.42), (1.42, 1.02), (1.50, 1.10), (1.10, 1.50))][::s] for x in (24.12, 24.98)]
        loft(ends, 'Plate', name='chip')
    lathe([(0, .62), (.06, .74), (.14, .74), (.2, .66), (.2, .52), (-.7, .5), (-.7, 0)], (25.52, 0, BORE), along, 'Steel', 24, name='muzzle')
    lathe([(0, .49), (.02, .49), (.02, 0)], (24.84, 0, BORE), along, 'Bore', 24, name='bore')
    # ---- the frame: dark behind, pale in front, a dark panel let in, and a notched rail along the bottom ----
    slab([(-5.0, SEAM - .06), (23.06, SEAM - .06), (23.06, LOW + .35), (11.0, LOW + .35), (10.6, LOW - .05), (4.4, LOW - .1), (-3.4, LOW - .1), (-4.4, 3.2)], 2.56, 'Black', .08, name='frame', steps=2)
    box((-5.9, -1.33, SEAM - .1), (23.04, 1.33, SEAM + .03), 'Bore', 0, name='seam')
    for s in (1, -1):
        pale = slab([(7.3, SEAM - .16), (15.75, SEAM - .16), (15.95, 4.6), (15.95, 2.75), (15.75, 2.55), (11.2, 2.55), (10.9, 2.3), (8.0, 2.3), (7.3, 3.0)], .2, 'Pale', .07, s * 1.36, name='panel', steps=2)
        cut(pale, *[slab(spot(px, py, w, h), .6, 'Frame', 0, s * WIDE) for px, py, w, h in ((1630, 1240, .28, .28), (1850, 1240, .5, .16))])
        slab([(16.0, SEAM - .2), (20.2, SEAM - .2), (20.2, 2.75), (16.0, 2.75)], .1, 'Gun', .03, s * 1.30, name='inset')
        slab([(20.35, SEAM - .16), (23.0, SEAM - .16), (23.0, 2.85), (20.55, 2.85), (20.35, 3.05)], .2, 'Pale', .07, s * 1.36, name='panel', steps=2)
    rail = slab([(11.3, LOW - .1), (22.9, LOW - .1), (22.9, LOW + .45), (11.3, LOW + .45)], 2.7, 'Slotted', .07, name='rail')
    cut(rail, *[box((12.2 + k * 1.05, -2, LOW - .5), (12.7 + k * 1.05, 2, LOW + .13), 'Slotted', 0) for k in range(10)])
    slab([(-4.6, 4.9), (-5.0, 3.5), (-5.6, 3.0), (-5.75, 2.6), (-5.3, 2.35), (-4.2, 2.6), (-3.0, 2.2), (-3.0, 4.9)], 2.3, 'Black', .16, name='tang', steps=2)
    # the brass lever above his thumb, with a dark plate let into it
    lever = [S(706, 1192), S(858, 1178), S(886, 1292), S(742, 1280)]
    cx, cz = sum(x for x, _ in lever) / 4, sum(z for _, z in lever) / 4
    sides(lambda s: slab(lever[::-1], .3, 'Brass', .07, s * 1.42, name='lever', steps=2))
    sides(lambda s: slab([(cx + (x - cx) * .5, cz + (z - cz) * .5) for x, z in lever][::-1], .08, 'Black', .03, s * 1.58, name='leverplate'))
    for x, z, r in ((2.7, 4.3, .2), (6.4, 4.4, .22), (6.4, 3.0, .18)):
        sides(lambda s: screw((x, s * 1.28, z), (0, s, 0), r))
    sides(lambda s: slab([(3.4, 4.0), (5.6, 4.0), (5.75, 3.75), (5.4, 3.55), (3.4, 3.6)], .22, 'Black', .06, s * 1.36, name='catch'))
    # ---- the guard, whose square front shows ----
    ring([(10.95, 2.4), (11.0, .4), (10.8, -.25), (10.2, -.42), (6.2, -.42), (4.2, -.2), (3.5, .5), (3.3, 1.9)], 1.15, .42, 'Frame', .09, name='guard')
    slab([(6.0, 2.5), (6.9, 2.5), (6.8, 1.7), (6.5, 1.0), (6.62, .35), (6.25, .22), (5.95, .95), (6.0, 1.7)], .75, 'Black', .08, bone='Trigger', name='trigger', steps=2)
    # ---- the grip, under his hand: dark, with a ribbed plate on each side and a brass foot to the magazine ----
    rings = []
    for z, back, front, half in ((2.6, -3.2, 3.5, 1.28), (1.8, -3.0, 3.35, 1.42), (.4, -2.95, 2.9, 1.54), (-1.6, -3.2, 2.35, 1.6), (-3.6, -3.75, 1.75, 1.6), (-5.6, -4.35, 1.25, 1.58), (-7.2, -4.75, .95, 1.6), (-7.8, -4.85, .85, 1.52)):
        c, a = (front + back) / 2, (front - back) / 2
        rings.append([(c + math.copysign(abs(math.cos(u)) ** .66, math.cos(u)) * a, math.copysign(abs(math.sin(u)) ** .66, math.sin(u)) * half, z) for u in [math.tau * k / 28 for k in range(28)]])
    loft(rings[::-1], 'Stock', name='grip', bevel=.05)
    sides(lambda s: slab([(-2.0, 1.1), (1.9, 1.1), (2.0, .9), (1.35, -2.2), (.35, -6.5), (.1, -6.8), (-3.5, -6.8), (-3.7, -6.5), (-2.75, -2.6), (-2.2, .8)], .22, 'Grip', .08, s * 1.57, name='gripplate'))
    for k in range(6):
        z = -.2 - k * 1.05
        x = -.25 - (.6 - z) * .23
        sides(lambda s: slab([(x - 1.35, z), (x + 1.35, z + .3), (x + 1.35, z + .55), (x - 1.35, z + .25)], .1, 'Black', .03, s * 1.69, name='griprib'))
    slab([(-4.95, -7.75), (.92, -7.75), (1.15, -8.1), (1.0, -8.5), (-5.05, -8.5), (-5.15, -8.1)], 2.85, 'Black', .12, bone='Magazine', name='magfoot', steps=2)
    # the magazine itself, inside the grip until he reloads, and the dark well it leaves
    slab([(-4.0, -7.9), (-2.7, -2.4), (-2.1, 1.7), (1.7, 2.1), (1.35, -2.4), (.2, -7.9)], 2.0, 'Slotted', .1, bone='Magazine', name='mag')
    slab([(-1.95, 1.8), (1.5, 2.14), (1.75, 2.4), (1.4, 2.55), (-1.95, 2.25)], 1.05, 'Brass', .12, bone='Magazine', name='round')
    slab([(-4.4, -7.79), (.5, -7.79), (.5, -7.825), (-4.4, -7.825)], 2.3, 'Bore', 0, name='well')
    sides(lambda s: lathe([(0, .3), (.12, .3), (.16, .24), (.16, 0)], (2.75, s * 1.36, 1.6), (0, s, 0), 'Black', 18, name='magcatch'))


# Where things are, for the game: bones the pieces turn about or slide on, and points it asks for.
BONES = {
    'Slide': (0, 0, BORE),
    'Trigger': (6.4, 0, 2.5),
    'Magazine': (-.4, 0, 2.2),
    'Muzzle': (25.8, 0, BORE),
    'Shell': (6.8, 0, 9.1),
}
