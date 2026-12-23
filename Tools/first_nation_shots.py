# Writes the look studio's job lists for the First Nation work (see Source/ParagonWorld/Test/PWLookStudio.h), from the
# inventory Tools/n5_inventory.py made. Plain Python, no Unreal:
#   python -I Tools/first_nation_shots.py discover      -> Saved/FirstNation/shots_discover.txt (+ .sheets: what goes on which contact sheet)
import json
import os
import sys

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SAVED = os.path.join(HERE, 'Saved', 'FirstNation')
INV = json.load(open(os.path.join(SAVED, 'inventory_raw.json'), encoding='utf-8'))
FN = '/Game/ParagonWorld/Factions/FirstNation'
F = '/Game/QuangPhan/N5_FemaleWildlandVanguard'
M = '/Game/QuangPhan/N5_MWV'
C = '/Game/QuangPhan/Common'


def P(name, under='/Game/QuangPhan', cls=None):
    """The object path of the asset of that name under a folder."""
    found = [a['path'] for a in INV['assets'] if a['name'] == name and a['path'].startswith(under) and (cls is None or a['class'] == cls)]
    if len(found) != 1:
        raise KeyError('%s under %s: %d found' % (name, under, len(found)))
    return found[0]


def V(mesh, parts=(), cloth=None, held=(), mats=(), colors=(), scalars=(), morphs=(), idle=None, extra=''):
    """A character as DefaultGame.ini writes it. parts: names; cloth: {part name: cloth asset name};
    held: (mesh, bone, (x,y,z), (pitch,yaw,roll), scale[, its own looped animation, its own animation during an attack]); mats: (slot, material path)."""
    cloth = cloth or {}
    bits = ['Mesh="%s"' % mesh, 'YawOffset=-90']
    if parts:
        made = []
        for part in parts:
            text = 'Mesh="%s"' % part
            if part in cloth:
                text += ',Cloth="%s"' % cloth[part]
            made.append('(' + text + ')')
        bits.append('Parts=(' + ','.join(made) + ')')
    if held:
        bits.append('Attachments=(' + ','.join(
            '(Mesh="%s",Bone="%s",Offset=(X=%s,Y=%s,Z=%s),Turn=(Pitch=%s,Yaw=%s,Roll=%s),Scale=%s%s)' % ((h[0], h[1]) + tuple(h[2]) + tuple(h[3]) + (h[4],) + (
                ''.join(',%s="%s"' % (key, path) for key, path in zip(('Anim', 'ActionAnim'), h[5:]) if path),)) for h in held) + ')')
    if mats:
        bits.append('Materials=(' + ','.join('(Part="%s",Material="%s")' % m for m in mats) + ')')
    if colors:
        bits.append('Colors=(' + ','.join('(Parameter="%s",Color=(R=%s,G=%s,B=%s,A=%s),Part="%s")' % ((c[0],) + tuple(c[1]) + (c[2],)) for c in colors) + ')')
    if scalars:
        bits.append('Scalars=(' + ','.join('(Parameter="%s",Value=%s,Part="%s")' % s for s in scalars) + ')')
    if morphs:
        bits.append('Morphs=(' + ','.join('(Name="%s",Value=%s)' % m for m in morphs) + ')')
    if idle:
        bits.append('IdleAnim="%s"' % idle)
    if extra:
        bits.append(extra)
    return '(' + ','.join(bits) + ')'


JOBS = []
SHEETS = {}


def shot(sheet, name, label, view, visual, anim=''):
    JOBS.append('\t'.join(['shot', name, view, anim, visual]))
    SHEETS.setdefault(sheet, []).append((name, label))


def setting(key, value):
    JOBS.append('\t'.join(['set', key, str(value)]))


IDLE_F = P('Anim_MFIdle')
IDLE_M = P('Anim_MM_Idle')
# The bare bodies everything is tried on.
BASE_F = dict(head=P('SK_LinhiHead'), upper=P('SK_UpperBody_A'), bottom=P('SK_BottomBody_A'), hands=P('SK_Hands'), feet=P('SK_Feet'))
BASE_M = dict(head=P('SK_KasqirHead'), upper=P('SK_MUpperBody_A'), bottom=P('SK_MBottomBody_A'), hands=P('SK_MHands'), feet=P('SK_MFeet'))


def body(base, idle, **swap):
    """A bare body with some of its pieces swapped (upper=..., add=[...] for extras)."""
    pieces = dict(base)
    add = swap.pop('add', [])
    kw = {k: swap.pop(k) for k in ('mats', 'held', 'colors', 'scalars', 'morphs', 'cloth') if k in swap}
    pieces.update(swap)
    parts = [pieces[k] for k in ('upper', 'bottom', 'hands', 'feet') if pieces.get(k)] + list(add)
    return V(pieces['head'], parts=parts, idle=idle, **kw)


def discover():
    setting('cloth', 0)
    # 1. The originals as the packs ship them, whole, from four sides.
    for name, idle in (('SK_Linhi_B', IDLE_F), ('SK_Linhi_C', IDLE_F), ('SK_Kasqir_B', IDLE_M), ('SK_Kasqir_C', IDLE_M), ('SK_Kasqir_D', IDLE_M)):
        for view, yaw in (('front', 0), ('threeq', 40), ('side', 90), ('back', 180)):
            shot('originals_' + name[3:8].strip('_').lower(), 'orig_%s_%s' % (name, view), '%s %s' % (name, view), 'body:%d' % yaw, V(P(name), idle=idle))
        shot('faces', 'face_%s' % name, name, 'face:15', V(P(name), idle=idle))
    # 2. Every piece, on the bare body of its own pack.
    for letter, base, idle, pieces in (
        ('F', BASE_F, IDLE_F, [('upper', n) for n in ('SK_UpperBody_A', 'SK_UpperBody_B', 'SK_UpperBody_C', 'SK_UpperBody_D', 'SK_UpperBody_E')]
            + [('bottom', n) for n in ('SK_BottomBody_A', 'SK_BottomBody_B')] + [('feet', 'SK_Boots')]
            + [('add', n) for n in ('SK_Bracelets', 'SK_Necklace', 'SK_NomadicBraids', 'SK_StormwingCrown_A', 'SK_StormwingCrown_B')]),
        ('M', BASE_M, IDLE_M, [('upper', n) for n in ('SK_MUpperBody_A', 'SK_MUpperBody_B', 'SK_MUpperBody_C', 'SK_MUpperBody_D')]
            + [('bottom', n) for n in ('SK_MBottomBody_A', 'SK_MBottomBody_B')] + [('feet', n) for n in ('SK_MBoots_A', 'SK_MBoots_B')]
            + [('hands', n) for n in ('SK_MGauntletsA', 'SK_MGauntletsB')]
            + [('add', n) for n in ('SK_MGauntletsA', 'SK_MBeltProp', 'SK_SideBraidWolfCut', 'SK_MStormwingCrown_A', 'SK_MStormwingCrown_B')]),
    ):
        for slot, name in pieces:
            swap = {'add': [P(name)]} if slot == 'add' else {slot: P(name)}
            label = name + (' (added)' if slot == 'add' else ' (as %s)' % slot)
            for view, yaw in (('f', 20), ('b', 200)):
                shot('pieces_%s_%s' % (letter, view), 'piece_%s_%s_%s_%s' % (letter, slot, name, view), label, 'body:%d' % yaw, body(base, idle, **swap))
    # 3. Hair and headwear close up.
    for letter, base, idle, names in (('F', BASE_F, IDLE_F, ('SK_NomadicBraids', 'SK_StormwingCrown_A', 'SK_StormwingCrown_B')), ('M', BASE_M, IDLE_M, ('SK_SideBraidWolfCut', 'SK_MStormwingCrown_A', 'SK_MStormwingCrown_B'))):
        shot('hair', 'hair_%s_none' % letter, 'no hair (%s)' % letter, 'upper:25', body(base, idle))
        for name in names:
            for view, yaw in (('f', 25), ('b', 205)):
                shot('hair', 'hair_%s_%s_%s' % (letter, name, view), '%s %s' % (name, 'front' if view == 'f' else 'back'), 'upper:%d' % yaw, body(base, idle, add=[P(name)]))
    # 4. The weapons, alone.
    for name in ('SK_FWVBow', 'SK_FWVArrow', 'SK_FWVQuiver', 'SK_FWVSpear', 'SK_MAxe', 'SK_MRifle'):
        shot('weapons', 'weapon_%s' % name, name, 'body:60', V(P(name)), 'none')
    # 5. Does one pack's piece fit the other's body, and do the older packs' pieces fit at all?
    cross = [
        ('M body, F upper C + bottom B', body(BASE_M, IDLE_M, upper=P('SK_UpperBody_C'), bottom=P('SK_BottomBody_B'))),
        ('M body, F boots + bracelets + necklace', body(BASE_M, IDLE_M, feet=P('SK_Boots'), add=[P('SK_Bracelets'), P('SK_Necklace')])),
        ('M head, F braids', body(BASE_M, IDLE_M, add=[P('SK_NomadicBraids')])),
        ('M head, F crown B', body(BASE_M, IDLE_M, add=[P('SK_StormwingCrown_B')])),
        ('F body, M upper C + bottom B', body(BASE_F, IDLE_F, upper=P('SK_MUpperBody_C'), bottom=P('SK_MBottomBody_B'))),
        ('F body, M boots A + gauntlets A + belt', body(BASE_F, IDLE_F, feet=P('SK_MBoots_A'), hands=P('SK_MGauntletsA'), add=[P('SK_MBeltProp')])),
        ('F head, M wolf cut', body(BASE_F, IDLE_F, add=[P('SK_SideBraidWolfCut')])),
        ('F head, M crown B', body(BASE_F, IDLE_F, add=[P('SK_MStormwingCrown_B')])),
        ('F head on M body', body(dict(BASE_M, head=P('SK_LinhiHead')), IDLE_M)),
        ('M head on F body', body(dict(BASE_F, head=P('SK_KasqirHead')), IDLE_F)),
        ('F body, older Linhi hair A', body(BASE_F, IDLE_F, add=[P('SK_HairA', '/Game/Linhi')])),
        ('F body, older Linhi top C', body(BASE_F, IDLE_F, add=[P('SK_TopBodyC', '/Game/Linhi')])),
    ]
    for i, (label, visual) in enumerate(cross):
        shot('cross_fit', 'cross_%02d_f' % i, label, 'body:20', visual)
        shot('cross_fit_back', 'cross_%02d_b' % i, label + ' (back)', 'body:200', visual)
    # 6. What the packs' example materials do.
    full_f = body(BASE_F, IDLE_F, upper=P('SK_UpperBody_B'), bottom=P('SK_BottomBody_B'), feet=P('SK_Boots'), add=[P('SK_Bracelets'), P('SK_Necklace'), P('SK_NomadicBraids')])
    full_m = body(BASE_M, IDLE_M, upper=P('SK_MUpperBody_D'), bottom=P('SK_MBottomBody_B'), feet=P('SK_MBoots_B'), hands=P('SK_MGauntletsA'), add=[P('SK_MBeltProp'), P('SK_SideBraidWolfCut')])
    shot('materials', 'mat_F_stock', 'F stock', 'body:20', full_f)
    shot('materials', 'mat_M_stock', 'M stock', 'body:20', full_m)
    for n in ('MI_FWV1', 'MI_FWV2', 'MI_FWV3'):
        shot('materials', 'mat_F_%s' % n, 'outfit ' + n, 'body:20', full_f.replace(',IdleAnim', ',Materials=((Part="MI_FWV",Material="%s")),IdleAnim' % P(n)))
    for n in ('MI_MWV1', 'MI_MWV2', 'MI_MWV3'):
        shot('materials', 'mat_M_%s' % n, 'outfit ' + n, 'body:20', full_m.replace(',IdleAnim', ',Materials=((Part="MI_MWV",Material="%s")),IdleAnim' % P(n)))
    for n in ('MI_BlendColorSkin', 'MI_DirtSkin', 'MI_MakeUpSkin'):
        shot('materials_face', 'skin_F_%s' % n, 'F skin ' + n, 'upper:20', full_f.replace(',IdleAnim', ',Materials=((Part="MI_LinhiSkin",Material="%s")),IdleAnim' % P(n, F)))
        shot('materials_face', 'skin_M_%s' % n, 'M skin ' + n, 'upper:20', full_m.replace(',IdleAnim', ',Materials=((Part="MI_KasqirSkin",Material="%s")),IdleAnim' % P(n, M)))
    for n in ('MI_Hair05White', 'MI_Hair05_Blode', 'MI_Hair05_Highlight', 'MI_Hair05Dyeing_A', 'MI_Hair05Dyeing_B'):
        shot('materials_face', 'hair_F_%s' % n, 'F hair ' + n, 'upper:20', full_f.replace(',IdleAnim', ',Materials=((Part="MI_Hair05",Material="%s")),IdleAnim' % P(n)))
    for n in ('MI_N5EyesBlendColor', 'MI_N5Eyes_Blue', 'MI_N5EyesEmissiveBoost'):
        shot('materials_face', 'eyes_F_%s' % n, 'F eyes ' + n, 'face:10', full_f.replace(',IdleAnim', ',Materials=((Part="MI_N5Eyes",Material="%s")),IdleAnim' % P(n)))
    # 7. The fitted animations, a few moments of each.
    A = FN + '/Animations'
    for letter, full in (('F', full_f), ('M', full_m)):
        for anim, times in (('Anim_FN_BowShot', (0.0, 0.35, 0.7, 1.0)), ('Anim_FN_BowAim', (0.5,)), ('Anim_OH_BowShot', (0.7,)), ('Anim_DAxe_Idle', (0.0,)), ('Anim_DAxe_Attack1', (0.3, 0.6, 0.9)),
                            ('Anim_DAxe_Attack3', (0.5, 1.0)), ('Anim_DAxe_Dame1', (0.4,)), ('Anim_SpearDeath', (1.0, 3.0)), ('Anim_DP_Death', (1.0, 3.0)), ('Anim_Spear_Attack1', (0.8,)), ('Anim_DAxe_Run', (0.2,))):
            for t in times:
                path = '%s/%s/%s_%s.%s_%s' % (A, letter, anim, letter, anim, letter)
                shot('animations_' + letter, 'anim_%s_%s_%03d' % (letter, anim, int(t * 100)), '%s @%.2fs' % (anim[5:], t), 'body:35', full, '%s@%s' % (path, t))
    for n in ('Anim_FWV_Pose_01', 'Anim_FWV_Pose_02'):
        shot('animations_F', 'pose_%s' % n, n, 'body:35', full_f, '%s@0.2' % P(n))


# ---------------------------------------------------------------------------------------------------------------
# The warriors themselves. One entry is one enemy: the same text makes its studio pictures and its line in
# Config/DefaultGame.ini, so what is photographed is what the game spawns.
# ---------------------------------------------------------------------------------------------------------------
def anim(letter, name):
    """One of our fitted animations, in the copy whose hands are closed round what they hold (Tools/make_first_nation.py)."""
    name += '_Grip'
    return '%s/Animations/%s/%s_%s.%s_%s' % (FN, letter, name, letter, name, letter)


def anims(key, letter, names):
    return '%s=(%s)' % (key, ','.join('"%s"' % anim(letter, n) for n in names))


def outfit(slot, main, second, third, dirt=0.0):
    """The three recolourable regions of a pack's clothes (its mask's red, green and blue)."""
    return ([('Color Blend 1', main + (1,), slot), ('Color Blend 2', second + (1,), slot), ('Color Blend 3', third + (1,), slot)],
            [('Blend Color Power 01', 1, slot), ('Blend Color Power 02', 1, slot), ('Blend Color Power 03', 1, slot), ('Dirt Boost', dirt, slot)])


# Where the pack's maker holds a weapon, measured from his own poses by Tools/make_first_nation.py (the HOLD lines of
# its report): his blueprints hang the weapon on ik_hand_gun turned a quarter, and this is that, seen from the hand.
# He holds the bow in the right hand; the archer moves by the Mixamo longbow set, which holds it in the left, so hers
# is his hold swapped to the other hand (the HOLDL line "yaw-before", chosen from close-ups of all seven).
# The axe has no pose of his: it sits in the palm where he puts the spear's shaft, turned as he turns it, and only
# slid along its handle so that the hand is on the wrap.
BOW_GRIP = ('hand_l', (-1.52, -5.20, -0.38), (2.14, -83.75, 0.22), 1)
AXE_GRIP = ('hand_r', (-9.42, 3.26, -6), (0, 0, -90), 1)
HELD = lambda name: '%s/Animations/Held/%s.%s' % (FN, name, name)
QUIVER_BACK = ('spine_05', (-24, -15, 8), (-90, 0, 0), 0.8)


def archer():
    colors, scalars = outfit('MI_FWV', (0.008, 0.02, 0.065), (0.30, 0.13, 0.012), (0.006, 0.01, 0.03), 0.3)
    colors += [('Skin Tatto Color', (0.45, 0.2, 0.03, 1), 'Skin'), ('TipColor', (0.05, 0.03, 0.02, 1), 'Hair')]
    look = body(BASE_F, None, upper=P('SK_UpperBody_C'), bottom=P('SK_BottomBody_B'), feet=P('SK_Boots'),
                add=[P('SK_Bracelets'), P('SK_NomadicBraids')],
                cloth={P('SK_BottomBody_B'): P('CA_BottomBody_B'), P('SK_NomadicBraids'): P('CA_NomadicBraids')} if 'cloth' in sys.argv else None,
                # (The bow's string and the arrow in her fingers move by animations of their own, made to fit her shot by
                #  Tools/make_first_nation.py; the arrow is too small to see except while she draws.)
                held=[(P('SK_FWVBow'),) + BOW_GRIP + (None, HELD('Anim_FN_BowString')), (P('SK_FWVQuiver'),) + QUIVER_BACK,
                      (P('SK_FWVArrow'), 'hand_r', (0, 0, 0), (0, 0, 0), 1, HELD('Anim_FN_ArrowAway'), HELD('Anim_FN_ArrowDrawn'))],
                colors=colors, scalars=scalars, morphs=[('browDownLeft', 0.35), ('browDownRight', 0.35), ('eyeSquintLeft', 0.3), ('eyeSquintRight', 0.3)])
    extra = ','.join([
        'IdleAnim="%s"' % anim('F', 'Anim_FN_Idle'), 'MoveAnim="%s"' % anim('F', 'Anim_FN_Run'),
        'AttackAnim="%s"' % anim('F', 'Anim_FN_BowShot'),
        anims('HitAnims', 'F', ['Anim_FN_BowHit1', 'Anim_FN_BowHit2', 'Anim_DAxe_Dame1', 'Anim_DAxe_Dame2']),
        anims('DeathAnims', 'F', ['Anim_FN_BowFall1', 'Anim_FN_BowFall2']),
        'DeathAnim="%s"' % anim('F', 'Anim_FN_BowFall1'),
        'ShotMesh="%s"' % P('SK_FWVArrow')])
    return dict(Name='Ridgewatch Archer', Kind='FirstNationRanged', HalfHeight=90, Health=1.0, Speed=1.0, Visual=look[:-1] + ',' + extra + ')')


def breaker():
    colors, scalars = outfit('MI_MWV', (0.06, 0.006, 0.004), (0.010, 0.010, 0.012), (0.28, 0.2, 0.1), 0.3)
    colors += [('Skin Tatto Color', (0.03, 0.03, 0.035, 1), 'Skin'), ('SkinColorMul', (0.74, 0.62, 0.55, 0), 'Skin'),
               ('RootColor', (0.012, 0.01, 0.008, 1), 'Hair'), ('TipColor', (0.03, 0.022, 0.016, 1), 'Hair')]
    look = body(BASE_M, None, upper=P('SK_MUpperBody_D'), bottom=P('SK_MBottomBody_B'), feet=P('SK_MBoots_B'), hands=P('SK_MGauntletsA'),
                add=[P('SK_MBeltProp'), P('SK_SideBraidWolfCut')],
                cloth={P('SK_MUpperBody_D'): P('CA_MUpperBody_D'), P('SK_MBottomBody_B'): P('CA_MBottomBody_B'), P('SK_SideBraidWolfCut'): P('CA_SideBraidWolfCut')} if 'cloth' in sys.argv else None,
                held=[(P('SK_MAxe'),) + AXE_GRIP],
                colors=colors, scalars=scalars, morphs=[('browDownLeft', 0.6), ('browDownRight', 0.6), ('noseSneerLeft', 0.25), ('noseSneerRight', 0.25), ('mouthPressLeft', 0.4), ('mouthPressRight', 0.4)])
    extra = ','.join([
        'Scale=1.06',
        'IdleAnim="%s"' % anim('M', 'Anim_FN_AxeIdle'), 'MoveAnim="%s"' % anim('M', 'Anim_FN_AxeRun'),
        'AttackAnim="%s"' % anim('M', 'Anim_FN_AxeDown'),
        anims('AttackAnims', 'M', ['Anim_FN_AxeDown', 'Anim_FN_AxeSide', 'Anim_FN_AxeBackhand', 'Anim_FN_AxeSpin', 'Anim_FN_AxeCombo3']),
        anims('HitAnims', 'M', ['Anim_FN_AxeHit1', 'Anim_FN_AxeHit2', 'Anim_FN_AxeHit3', 'Anim_FN_AxeHit4']),
        anims('DeathAnims', 'M', ['Anim_SpearDeath', 'Anim_DP_Death']),
        'DeathAnim="%s"' % anim('M', 'Anim_SpearDeath')])
    return dict(Name='Ironroot Breaker', Kind='FirstNationMelee', HalfHeight=96, Health=1.15, Speed=0.95, Visual=look[:-1] + ',' + extra + ')')


SPARROW = '/Game/ParagonSparrow/Characters/Heroes/Sparrow'


def huntress():
    """Paragon's Sparrow in her hide-and-fur skin: one whole body with a bow and animations of its own, so nothing is
    put in her hands. Her shot is her own draw and release made one by Tools/make_first_nation.py (-FNOnly=huntress)."""
    own = lambda name: '%s/Animations/%s.%s' % (SPARROW, name, name)
    lists = lambda key, names: '%s=(%s)' % (key, ','.join('"%s"' % own(n) for n in names))
    made = lambda name: '%s/Animations/Huntress/%s.%s' % (FN, name, name)
    visual = '(' + ','.join([
        'Mesh="%s/Skins/ZechinHuntress/Meshes/Sparrow_ZechinHuntress.Sparrow_ZechinHuntress"' % SPARROW, 'YawOffset=-90',
        'IdleAnim="%s"' % own('Travel_Mode_Idle_BowDown'), 'MoveAnim="%s"' % own('Sprint_Fwd'),
        'AttackAnim="%s"' % made('Anim_FN_HuntressShot'),
        'HitAnims=(%s)' % ','.join('"%s"' % made('Anim_FN_HuntressHit%d' % n) for n in (1, 2, 3, 4)),
        lists('DeathAnims', ['Death_Fwd', 'Death_Bwd']), 'DeathAnim="%s"' % own('Death_Fwd'),
        'StunAnim="%s"' % own('Stunned_Loop'), 'KnockAnim="%s"' % own('Knock_Bwd'),
        'ShotMesh="%s"' % P('SK_FWVArrow')]) + ')'
    # (Her arrow leaves 1.25 s into the shot: 1.2 s of draw, then the fingers open.)
    return dict(Name='Thornwind Huntress', Kind='FirstNationRanged', Tag='huntress', HalfHeight=90, Health=1.0, Speed=1.05, ShotDelay=1.25, Visual=visual)


def warleader():
    """Who leads a camp: the axe fighter's build a head taller."""
    who = breaker()
    assert 'Scale=1.06' in who['Visual']
    who.update(Name='Ironroot Warleader', Kind='FirstNationLieutenant', Tag='warleader', HalfHeight=106, Health=1.0, Speed=1.0,
               Visual=who['Visual'].replace('Scale=1.06', 'Scale=1.17'))
    return who


def paragon(root, mesh, scale, idle, move, attacks, hits, deaths, stun, knock, emotes=()):
    """One whole Paragon body with its own animations: nothing is built from pieces or put in its hands."""
    own = lambda name: '%s/Animations/%s.%s' % (root, name, name)
    lists = lambda key, names: '%s=(%s)' % (key, ','.join('"%s"' % own(n) for n in names))
    return '(' + ','.join(['Mesh="%s.%s"' % (mesh, mesh.rsplit('/', 1)[1]), 'Scale=%s' % scale, 'YawOffset=-90'] + ([lists('IdleEmotes', emotes)] if emotes else []) + [
        'IdleAnim="%s"' % own(idle), 'MoveAnim="%s"' % own(move), 'AttackAnim="%s"' % own(attacks[0]), lists('AttackAnims', attacks), lists('HitAnims', hits),
        lists('DeathAnims', deaths), 'DeathAnim="%s"' % own(deaths[0]), 'StunAnim="%s"' % own(stun), 'KnockAnim="%s"' % own(knock)]) + ')'


KHAIMERA = '/Game/ParagonKhaimera/Characters/Heroes/Khaimera'
MORIGESH = '/Game/ParagonMorigesh/Characters/Heroes/Morigesh'


def warchief():
    """Who a hunt in the canyon is after: a brute with an axe in each hand (Paragon's Khaimera), a little over a
    warrior's height rather than a giant. The job gives the name."""
    visual = paragon(KHAIMERA, KHAIMERA + '/Meshes/Khaimera', 1.12, 'Idle', 'Jog_Fwd', ['Melee_A', 'Melee_B', 'Melee_C'], ['HitReact_Front', 'HitReact_Back'],
                     ['Death_A', 'Death_B'], 'Stunned_Loop', 'Knockback_Back', ['Emote_Taunt_Howl_T1'])
    return dict(Name='First Nation War Chief', Kind='FirstNationBoss', Tag='warchief', HalfHeight=106, Health=1.0, Speed=1.0, Visual=visual)


def hexer():
    """A rare camp leader who stands off and hexes (Paragon's Morigesh). Her craft is thorns and bone dust: nothing
    here is meant as any real people's practice."""
    visual = paragon(MORIGESH, MORIGESH + '/Meshes/Morigesh', 1.0, 'Idle', 'Jog_Fwd', ['PrimaryAttack_A_Slow', 'PrimaryAttack_B_Slow', 'PrimaryAttack_C_Slow'],
                     ['HitReact_Front', 'HitReact_Back'], ['Death'], 'Stun_Loop', 'Knock_Back', ['Emote_BlowSmoke'])
    return dict(Name='Thornwind Hexer', Kind='FirstNationLieutenant', Tag='hexer', HalfHeight=92, Health=0.8, Speed=1.0, Weight=0.3, Caster=True, Visual=visual)


def roster():
    return [archer(), breaker(), huntress(), warleader(), warchief(), hexer()]


def proto():
    setting('cloth', 1 if 'cloth' in sys.argv else 0)
    for who in roster():
        tag = who.get('Tag', who['Kind'][11:].lower())
        for view, yaw in (('front', 0), ('threeq', 40), ('side', 90), ('back', 180), ('backq', 220)):
            shot('proto_' + tag, '%s_%s' % (tag, view), '%s %s' % (who['Name'], view), 'body:%d' % yaw, who['Visual'])
        shot('proto_' + tag, '%s_face' % tag, 'face', 'face:15', who['Visual'])
        shot('proto_' + tag, '%s_upper' % tag, 'upper', 'upper:25', who['Visual'])
        shot('proto_' + tag, '%s_upper_back' % tag, 'upper back', 'upper:205', who['Visual'])
        shot('proto_' + tag, '%s_legs' % tag, 'legs', 'legs:25', who['Visual'])
        hand = 'hand_r' if tag == 'melee' else 'hand_l'
        for yaw in (20, 110, 200):
            shot('proto_' + tag, '%s_hand_%d' % (tag, yaw), 'weapon hand, from %d' % yaw, 'at-%s:%d:10' % (hand, yaw), who['Visual'])
        shot('proto_' + tag, '%s_hand_attack' % tag, 'weapon hand in the attack', 'at-%s:60:10' % hand, who['Visual'], 'attack@0.7')
        for t in (0.3, 0.7, 1.0, 1.3):
            shot('proto_' + tag, '%s_attack_%02d' % (tag, t * 10), 'attack @%.1fs' % t, 'body:50', who['Visual'], 'attack@%s' % t)
            shot('proto_' + tag, '%s_attackside_%02d' % (tag, t * 10), 'attack side @%.1fs' % t, 'body:90', who['Visual'], 'attack@%s' % t)
        shot('proto_' + tag, '%s_move' % tag, 'move', 'body:50', who['Visual'], 'move@0.3')
        shot('proto_' + tag, '%s_hit' % tag, 'hit', 'body:40', who['Visual'], 'hit@0.3')
        shot('proto_' + tag, '%s_death' % tag, 'death', 'body:40', who['Visual'], 'death@2.5')


BEGIN, END = '; --- First Nation (made by Tools/first_nation_shots.py ini; change the script, not these lines) ---', '; --- end of First Nation ---'


def ini():
    """Puts the warriors' lines into Config/DefaultGame.ini, replacing the ones put there before."""
    path = os.path.join(HERE, 'Config', 'DefaultGame.ini')
    text = open(path, encoding='utf-8', newline='').read()
    eol = '\r\n' if '\r\n' in text else '\n'
    lines = text.split(eol)
    if BEGIN in lines:
        lines = lines[:lines.index(BEGIN)] + lines[lines.index(END) + 1:]
    last = max(i for i, line in enumerate(lines) if line.startswith('+VillainLooks='))
    made = [BEGIN] + ['+VillainLooks=(Name="%(Name)s",Kind="%(Kind)s",HalfHeight=%(HalfHeight)s,Health=%(Health)s,Speed=%(Speed)s,' % who + ('ShotDelay=%s,' % who['ShotDelay'] if who.get('ShotDelay') else '') + ('Weight=%s,' % who['Weight'] if who.get('Weight') else '') + ('bCaster=True,' if who.get('Caster') else '') + 'Visual=%(Visual)s)' % who for who in roster()] + [END]
    lines[last + 1:last + 1] = made
    open(path, 'w', encoding='utf-8', newline='').write(eol.join(lines))
    print('%d warriors written to Config/DefaultGame.ini' % len(roster()))


def perf():
    """How many of them a scene can hold: 1, 6, 12 and 24 of each, moving, with and without cloth (run with the word cloth)."""
    for cloth_on in (1, 0):
        setting('cloth', cloth_on)
        for who in roster():
            tag = who['Kind'][11:].lower()
            for count in (1, 6, 12, 24):
                JOBS.append('\t'.join(['perf', '%s_%s_%02d' % (tag, 'cloth' if cloth_on else 'plain', count), str(count), '8', 'move', who['Visual']]))
    for who in roster():
        tag = who['Kind'][11:].lower()
        shot('proto_cloth', '%s_cloth_front' % tag, who['Name'] + ' cloth', 'body:20', who['Visual'])
        shot('proto_cloth', '%s_cloth_move' % tag, 'cloth, moving', 'body:50', who['Visual'], 'move@0.6')
        shot('proto_cloth', '%s_cloth_attack' % tag, 'cloth, attack', 'body:50', who['Visual'], 'attack@0.7')
        shot('proto_cloth', '%s_cloth_back' % tag, 'cloth, back', 'body:200', who['Visual'])


STAGES = {'discover': discover, 'proto': proto, 'ini': ini, 'perf': perf}
if __name__ == '__main__':
    stage = sys.argv[1] if len(sys.argv) > 1 else 'discover'
    STAGES[stage]()
    if stage == 'ini':
        sys.exit(0)
    with open(os.path.join(SAVED, 'shots_%s.txt' % stage), 'w', encoding='utf-8') as out:
        out.write('\n'.join(JOBS) + '\n')
    with open(os.path.join(SAVED, 'shots_%s.sheets' % stage), 'w', encoding='utf-8') as out:
        for sheet, items in SHEETS.items():
            for name, label in items:
                out.write('%s\t%s\t%s\n' % (sheet, name, label))
    print('%d jobs, %d sheets' % (len(JOBS), len(SHEETS)))
