# 24 THE DIRECTOR: the inner two of the four shards that float at her shoulders: an upper crystal with a bar of light, a
# gold joint, and a lower spike that can turn on it. See director_shard.py for the outer two, and how both were traced.
import kit
from director_shard import X, Z, clasp, fin, hull, light
from kit import cut, lathe, slab

SIZE = 1024
LIGHTER = (.66, .52, .42)
kit.WEAR = .13
JOINT = (512, 462)


def shape(points):
    return [(X(x), Z(z)) for x, z in points]


def build():
    # ---- the upper crystal and the bar of light along its ridge ----
    top = hull([(572, 320, 460, 564, 1.0, .44), (700, 304, 462, 572, 1.12, .44), (866, 374, 471, 583, 1.0, .34), (1138, 495, 498, 502, .05, .01)], 'Gun', name='upper crystal')
    for s in (1, -1):
        cut(top, slab(shape([(560, 436), (820, 444), (850, 466), (820, 488), (560, 486)]), .5, 'Slotted', 0, s * 1.16))
        slab(shape([(574, 434), (820, 440), (855, 466), (820, 492), (574, 490)]), .10, 'Bore', 0, s * .84, name='slot floor')
        light(s, 582, 838, 460, 466, .40, .34, .90, .9)
    fin([(872, 471, 1.05), (1040, 488, .42), (1132, 497, .10)], .07, 'Pale', name='ridge line')
    fin([(700, 303, .10), (866, 373, .10), (1120, 488, .08)], .06, 'Pale')
    # ---- the dark shell round the joint, and the joint itself: a gold ball in a dark gold ring ----
    slab(shape([(362, 402), (470, 322), (600, 312), (610, 420), (600, 566), (430, 580), (362, 520)]), 1.5, 'Black', .20, name='shell', steps=2)
    hub = lathe([(-1.12, 0), (-1.12, 1.22), (-1.0, 1.36), (1.0, 1.36), (1.12, 1.22), (1.12, 0)], (X(JOINT[0]), 0, Z(JOINT[1])), (0, 1, 0), 'Umber', 36, .04, name='hub')
    for s in (1, -1):
        cut(hub, lathe([(.92, .92), (2, .92)], (X(JOINT[0]), 0, Z(JOINT[1])), (0, s, 0), 'Bore', 32))
        lathe([(.86, .60), (1.0, .60), (1.12, .52), (1.22, .36), (1.27, .16), (1.28, 0)], (X(JOINT[0]), 0, Z(JOINT[1])), (0, s, 0), 'Straw', 28, name='ball')
        lathe([(.90, .90), (.94, .90), (.94, 0)], (X(JOINT[0]), 0, Z(JOINT[1])), (0, s, 0), 'Bore', 32, name='cup')
    clasp(408, 600, 588, 574)
    # ---- the lower spike ----
    hull([(62, 497, 499, 502, .05, .01), (330, 425, 476, 560, .62, .12), (420, 415, 470, 566, .68, .20)], 'Gun', bone='Spike', name='spike')
    fin([(70, 498, .09), (330, 475, .67)], .05, 'Pale', 'Spike', 'ridge line')


# Where things are, for the game: the joint the lower spike turns on, and the tip a beam would leave from.
BONES = {
    'Spike': (X(JOINT[0]), 0, Z(JOINT[1])),
    'Tip': (X(1138), 0, Z(498)),
}
