# 06 SECURITY: the shock baton, traced from the owner's concept sheet turned level: 55 dots to a centimetre, which makes
# him 190 cm tall in his boots and helmet. His hand hides the handle, so that part is our own. The lightning is modelled
# round it on two bones of its own, so the game can turn, shake or shrink away each strand (scale 0 is off).
import math
import random

from mathutils import Vector

from kit import box, lathe, loft

DOT = 55.0
HAND = (640, 915)
SIZE = 1024
LIGHTER = (.60, .88, .88)       # (how much is kept, after coarser has had its turn)
SPARE = ('ArcA', 'ArcB')        # (and only the lightning is thinned then: thinning made the round parts lumpy)


def X(px):
    return (px - HAND[0]) / DOT


def spark(points, thick, bone):
    """A thread of light through the points, four-sided and fine at its ends."""
    rings = []
    for i, p in enumerate(points):
        d = (points[min(i + 1, len(points) - 1)] - points[max(i - 1, 0)]).normalized()
        a = d.cross(Vector((0, .3, 1))).normalized()
        b = d.cross(a)
        r = thick * (.35 if i in (0, len(points) - 1) else 1)
        rings.append([tuple(p + a * r), tuple(p + b * r), tuple(p - a * r), tuple(p - b * r)])
    loft(rings, 'Arc', bone=bone, name='spark')


def build():
    along = (1, 0, 0)
    # ---- the handle, under his glove ----
    lathe([(0, 1.5), (.15, 2.0), (.4, 2.15), (1.5, 2.15), (1.7, 1.95)], (X(320), 0, 0), along, 'Black', 32, name='pommel')
    lathe([(0, .9), (.06, .9), (.06, 0)], (X(320) - .05, 0, 0), along, 'Slotted', 24, name='pommelface')
    ribs = [(0, 1.8)]
    for k in range(9):
        x = .25 + k
        ribs += [(x, 1.8), (x + .12, 1.98), (x + .68, 1.98), (x + .8, 1.8)]
    lathe(ribs + [(9.6, 1.8)], (X(320) + 1.6, 0, 0), along, 'Grip', 32, name='handle')
    # ---- the stepped collar in front of it ----
    a = X(918)
    lathe([(0, 1.9), (.15, 2.3), (.9, 2.4), (1.0, 2.25), (1.2, 2.25), (1.3, 2.5), (4.7, 2.62), (4.8, 2.45), (5.05, 2.45), (5.15, 2.72), (7.0, 2.72), (7.35, 2.5), (7.9, 2.12)], (a, 0, 0), along, 'Gun', 40, name='collar')
    for k in range(6):      # flutes round the wide part
        t = math.tau * (k + .5) / 6
        lathe([(0, 0), (0, .24), (2.6, .24), (2.6, 0)], (a + 1.7, math.cos(t) * 2.47, math.sin(t) * 2.47), along, 'Black', 10, name='flute')
    box((a + 1.9, -.5, 2.3), (a + 3.6, .5, 2.78), 'Black', .08, name='switch')
    box((a + 2.2, -.22, 2.6), (a + 3.3, .22, 2.83), 'Lamp', .04, name='switchlight')
    # ---- the rod, the lit ring near its end and the cap ----
    b = X(1350)
    end = X(3210)
    lathe([(0, 2.0), (end - b - 3.6, 1.95)], (b, 0, 0), along, 'Can', 40, name='rod')
    lathe([(0, 1.9), (.05, 2.02), (.45, 2.02), (.5, 1.9)], (end - 3.6, 0, 0), along, 'Lamp', 40, name='litring')
    lathe([(0, 1.9), (.08, 2.12), (2.7, 2.2), (3.0, 2.1), (3.13, 1.8), (3.13, 1.1), (2.95, 1.0), (2.95, 0)], (end - 3.13, 0, 0), along, 'Black', 40, name='cap')
    lathe([(0, 1.9), (.06, 2.08), (.35, 2.08), (.41, 1.9)], (b + .05, 0, 0), along, 'Plate', 40, name='band')
    # ---- the lightning: strands wound both ways, so that from any side they cross where they cross on the sheet ----
    dice = random.Random(6)
    reach = ((1420, 2.1), (1500, 2.3), (1760, 3.6), (1960, 2.7), (2190, 4.3), (2420, 2.7), (2600, 3.4), (2800, 3.3), (2960, 2.1))
    for bone, turn, way in (('ArcA', 0, 1), ('ArcA', 0, -1), ('ArcB', math.pi, 1), ('ArcB', math.pi, -1)):
        line, px = [], 1420
        while px < 2965:
            i = max(j for j in range(len(reach) - 1) if reach[j][0] <= px)
            (p, r0), (q, r1) = reach[i], reach[i + 1]
            r = r0 + (r1 - r0) * (px - p) / (q - p)
            t = math.pi * (px - 1480) / 470 + turn + dice.uniform(-.17, .17)
            r = max(2.1, r + dice.uniform(-.55, .40))
            line.append(Vector((X(px), math.cos(t) * r, math.sin(t) * r * way)))
            px += dice.uniform(22, 48)
        spark(line, .11, bone)
        for _ in range(2):      # short forks flying off it
            i = dice.randrange(5, len(line) - 5)
            out = Vector((0, line[i].y, line[i].z)).normalized()
            fork = [line[i]]
            for _ in range(4):
                fork.append(fork[-1] + out * dice.uniform(.10, .42) + Vector((dice.uniform(.15, .55), dice.uniform(-.25, .25), dice.uniform(-.25, .25))))
            spark(fork, .075, bone)



def coarser(p, level):
    """From afar: half as many sides to every round part, and in the farthest version no ribs on the handle."""
    r, x = math.hypot(p.y, p.z), p.x
    rubber = x > X(320) + 1.55 and (abs(r - 1.8) < .01 or abs(r - 1.98) < .01)
    each = math.tau / (32 if rubber or x < 0 else 40)
    k = math.atan2(p.y, p.z) / each
    if r < .3 or abs(k - round(k)) > .004:
        return p        # (not a corner of a round part)
    if rubber and level > 2:
        r, first = 1.95, X(320) + 1.6
        x = first + round((x - first) / 2.4) * 2.4
    a = each * 2 * math.floor(round(k) / 2)
    return Vector((x, math.sin(a) * r, math.cos(a) * r))


BONES = {
    'ArcA': (X(2190), 0, 0),
    'ArcB': (X(2190), 0, 0),
    'RodStart': (X(1350), 0, 0),
    'RodEnd': (X(3210), 0, 0),
}
