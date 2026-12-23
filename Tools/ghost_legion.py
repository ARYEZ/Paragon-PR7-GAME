# The Ghost Legion: five Paragon characters in the skins the owner picked, recoloured to the company's matte black with
# one yellow accent. Plain Python, no Unreal:
#   python -I Tools/ghost_legion.py          -> Saved/FirstNation/shots_ghost.txt and .sheets, the look studio's job list
#   python -I Tools/ghost_legion.py ini      -> writes their +VillainLooks lines into Config/DefaultGame.ini
# Change the colours and animations here, not in the ini.
import os
import sys

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SAVED = os.path.join(HERE, 'Saved', 'FirstNation')

BLACK = (0.025, 0.025, 0.028)
COAL = (0.05, 0.05, 0.055)
STEEL = (0.11, 0.11, 0.12)
YELLOW = (0.98, 0.52, 0.08)        # the cloth yellow of the staff fighter's own skin
GLOW = (16.0, 11.4, 0.0)           # and its lights


def glow(scale):
    return tuple(round(c * scale / 16.0, 2) for c in GLOW)


def hero(pack, name):
    return '/Game/Paragon%s/Characters/Heroes/%s/' % (pack, name)


def anims(root, idle, move, attacks, deaths, hits, stun, knock, emotes=()):
    a = lambda n: '"%sAnimations/%s.%s"' % (root, n, n)
    many = lambda names: '(' + ','.join(a(n) for n in names) + ')'
    return (('IdleEmotes=%s,' % many(emotes) if emotes else '') + 'IdleAnim=%s,MoveAnim=%s,AttackAnim=%s,DeathAnim=%s,AttackAnims=%s,HitAnims=%s,DeathAnims=%s,StunAnim=%s,KnockAnim=%s'
            % (a(idle), a(move), a(attacks[0]), a(deaths[0]), many(attacks), many(hits), many(deaths), a(stun), a(knock)))


W, K, G, M, B = hero('SunWukong', 'Wukong'), hero('Kallari', 'Kallari'), hero('Wraith', 'Wraith'), hero('Murdock', 'Murdock'), hero('LtBelica', 'Belica')
HITS = ('HitReact_Front', 'HitReact_Back', 'HitReact_Left', 'HitReact_Right')
ROSTER = [
    dict(Tag='striker', Name='Ghost Legion Striker', Kind='GhostLegionMelee', Health=1.0, Speed=1.0, Scale=1.0, Mesh=W + 'Skins/FutureKing/Meshes/Wukong_FutureKing', Colours=[],
         Anims=anims(W, 'Idle', 'Jog_Fwd', ('Primary_Melee_A_Slow', 'Primary_Melee_B_Slow', 'Primary_Melee_C_Slow'), ('Death',), HITS, 'Stun_Loop', 'Knockback', ('Emote_StaffSpin', 'Emote_ComeHere'))),
    # (The one a hunt in their district is after: the staff fighter's build, a head taller. A stand-in until the company has a leader of its own.)
    dict(Tag='commander', Name='', Kind='GhostLegionBoss', Health=1.0, Speed=1.0, Scale=1.22, HalfHeight=108, Mesh=W + 'Skins/FutureKing/Meshes/Wukong_FutureKing', Colours=[],
         Anims=anims(W, 'Idle', 'Jog_Fwd', ('Primary_Melee_C_Slow', 'Primary_Melee_D_Slow', 'Primary_Melee_E_Slow'), ('Death',), HITS, 'Stun_Loop', 'Knockback', ('Emote_MonkeyTaunt',))),
    dict(Tag='shade', Name='Ghost Legion Shade', Kind='GhostLegionMelee', Health=0.85, Speed=1.15, Scale=1.0, Mesh=K + 'Skins/Rogue/Meshes/Kallari_Rogue', Colours=[
        ('Armor_Color', BLACK), ('Silver_Color', STEEL), ('LightSilverColor', STEEL), ('FaceArmorTint', STEEL), ('MetalTint', STEEL), ('Latex_Dirty', COAL), ('Latex_color', BLACK), ('Latex_color_secondary', COAL),
        ('Plastic_Lighten_Color', COAL), ('Cloak_MainColor', BLACK), ('DefaultColor', BLACK), ('Fabric_color', BLACK), ('UNderbodyColor', BLACK), ('ChiffonEdgeTint_1', BLACK), ('Vest Wool Fresnel Color', COAL),
        ('ChiffonEdgeTint_Lighten', YELLOW), ('GoldTint', YELLOW), ('Decal_Color', YELLOW), ('HeadDetail', YELLOW), ('Glass_Color', glow(6)), ('EyeColor', (1.0, 0.7, 0.0)), ('Eye_GlowColor', (1.0, 0.7, 0.0))],
         Anims=anims(K, 'Idle', 'Jog_Fwd', ('Attack_Melee_A', 'Attack_Melee_B', 'Attack_Melee_C'), ('Death_A', 'Death_B'), HITS, 'Stun_Idle', 'Knock_Back', ('Emote_Taunt_Shhh_T1', 'Emote_Master_DaggerFlourish_T3'))),
    dict(Tag='marksman', Name='Ghost Legion Marksman', Kind='GhostLegionRanged', Health=0.9, Speed=1.0, Scale=1.0, Mesh=G + 'Skins/ODGreen/Meshes/Wraith_ODGreen', Colours=[
        ('PrimaryArmorColor', BLACK), ('Dark metal', COAL), ('Dark metal2', COAL), ('PlasticGrime', STEEL), ('PlasticScratch', STEEL), ('grime color_1', (0.3, 0.3, 0.3)),
        ('uppergunmetal', (0.3, 0.3, 0.3)), ('Wukong_PrimaryMetal_Tint', STEEL), ('LowContsMet', STEEL), ('LowContsMetG', STEEL), ('Copper Tint', STEEL), ('Light Metal', BLACK),
        ('sign', YELLOW), ('DeepEmissiveColor', glow(15)), ('GunEmissiveColor', glow(50))],
         Anims=anims(G, 'Idle_NonCombat', 'Jog_Fwd', ('Fire_A_Slow', 'Fire_Snipe_A_Slow'), ('Death_Forward', 'Death_Backward'), HITS, 'Stun_Loop', 'Knockback_Bwd', ('Emote_DoIt', 'Emote_ThumbsDown'))),
    dict(Tag='trooper', Name='Ghost Legion Trooper', Kind='GhostLegionRanged', Health=1.1, Speed=0.95, Scale=0.93, Mesh=M + 'Skins/Tier2/Merc/Meshes/Murdock_Merc', Colours=[
        ('PrimerColor', BLACK), ('CamoColor', COAL), ('NylonTint', COAL), ('SteelColor', (0.2, 0.2, 0.21)), ('ChromeColor', STEEL), ('GlossyColor', BLACK), ('Param', BLACK),
        ('RubberHoseColor', YELLOW), ('GlassColor2', (0.5, 0.33, 0.0))],
         Anims=anims(M, 'Idle', 'Jog_Fwd', ('Fire_Fast',), ('Death_Fwd', 'Death_Bwd'), ('HitReact_Fwd', 'HitReact_Bwd', 'HitReact_Left', 'HitReact_Right'), 'Stunned_Loop', 'Knockback_Bwd',
                     ('Emote_Taunt_LeanOnGun_T2', 'Emote_Taunt_WatchingYou_T1', 'Idle_Long_A'))),
    dict(Tag='officer', Name='Ghost Legion Officer', Kind='GhostLegionLieutenant', Health=1.0, Speed=1.0, Scale=1.08, Mesh=B + 'Skins/HeavyArmor/Meshes/Belica_HeavyArmor', Colours=[
        ('METAL MAIN COLOR', (0.035, 0.035, 0.04)), ('METAL TRIM COLOR', STEEL), ('Base Color', COAL), ('PLASTIC TINT', COAL), ('LEATHER TINT', YELLOW), ('LeatherScratchTint', (0.6, 0.35, 0.08)),
        ('PrimaryArmorColor', BLACK), ('FACE MASK TINT', glow(1.6)), ('SHEILD MASK TINT', glow(1.6)), ('ShallowEmissiveColor', glow(1)), ('DeepEmissiveColor', glow(1.5))],
         Anims=anims(B, 'Idle_Relaxed', 'Jog_Fwd', ('Primary_Fire_Med', 'Primary_Fire_Fast'), ('Death_A', 'Death_B'), HITS, 'Stun_Loop', 'KnockBack_Front', ('Emote_Browsing_M1',))),
]


def visual(who, recoloured=True):
    mesh = who['Mesh']
    bits = ['Mesh="%s.%s"' % (mesh, mesh.rsplit('/', 1)[1]), 'AnimClass=None', 'Scale=%s' % who['Scale'], 'YawOffset=-90.0', 'ZOffset=0.0', 'MuzzleSocket="Muzzle_01"']
    if recoloured and who['Colours']:
        bits.append('Colors=(' + ','.join('(Parameter="%s",Color=(R=%s,G=%s,B=%s,A=1))' % ((p,) + tuple(c)) for p, c in who['Colours']) + ')')
    bits.append(who['Anims'])
    return '(' + ','.join(bits) + ')'


BEGIN, END = '; --- Ghost Legion (made by Tools/ghost_legion.py ini; change the script, not these lines) ---', '; --- end of Ghost Legion ---'


def ini():
    path = os.path.join(HERE, 'Config', 'DefaultGame.ini')
    text = open(path, encoding='utf-8', newline='').read()
    eol = '\r\n' if '\r\n' in text else '\n'
    lines = text.split(eol)
    if BEGIN in lines:
        lines = lines[:lines.index(BEGIN)] + lines[lines.index(END) + 1:]
    last = max(i for i, line in enumerate(lines) if line.startswith('+VillainLooks=') or line.startswith('; --- end of First Nation'))
    made = [BEGIN] + ['+VillainLooks=(Name="%s",Kind="%s",%sHealth=%s,Speed=%s,Visual=%s)' % (who['Name'], who['Kind'], 'HalfHeight=%s,' % who['HalfHeight'] if who.get('HalfHeight') else '', who['Health'], who['Speed'], visual(who)) for who in ROSTER] + [END]
    lines[last + 1:last + 1] = made
    open(path, 'w', encoding='utf-8', newline='').write(eol.join(lines))
    print('%d Ghost Legion looks written to Config/DefaultGame.ini' % len(ROSTER))


def shots():
    # (Dark armour on the studio's white floor: the exposure comes down so black reads as black.)
    jobs, sheets = ['set\tev\t-2.6'], []
    for who in ROSTER:
        for name, label, view, anim, own in (('before', 'as shipped', 'body:20', '', False), ('front', 'front', 'body:20', '', True), ('back', 'back', 'body:200', '', True), ('upper', 'upper body', 'upper:25', '', True),
                                             ('attack', 'attack', 'body:50', 'attack@0.4', True), ('move', 'move', 'body:50', 'move@0.3', True), ('hit', 'hit', 'body:40', 'hit@0.3', True), ('death', 'death', 'body:40', 'death@2.0', True)):
            shot = '%s_%s' % (who['Tag'], name)
            jobs.append('\t'.join(['shot', shot, view, anim, visual(who, own)]))
            sheets.append(('ghost', shot, '%s - %s' % (who['Name'] or who['Tag'], label)))
    os.makedirs(SAVED, exist_ok=True)
    open(os.path.join(SAVED, 'shots_ghost.txt'), 'w', encoding='utf-8').write('\n'.join(jobs) + '\n')
    open(os.path.join(SAVED, 'shots_ghost.sheets'), 'w', encoding='utf-8').write(''.join('%s\t%s\t%s\n' % s for s in sheets))
    print('%d jobs' % (len(jobs) - 1))


if __name__ == '__main__':
    ini() if sys.argv[1:] == ['ini'] else shots()
