# Writes the First Nation inventory documents from what Tools/n5_inventory.py found in the installed packs:
#   python -I Tools/first_nation_docs.py
#     -> Docs/FirstNation/FIRST_NATION_ASSET_INVENTORY.md, .json and FIRST_NATION_COMPATIBILITY_MATRIX.csv
# Only names, paths and counts are written: nothing of the packs themselves.
import csv
import json
import os

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RAW = json.load(open(os.path.join(HERE, 'Saved', 'FirstNation', 'inventory_raw.json'), encoding='utf-8'))
OUT = os.path.join(HERE, 'Docs', 'FirstNation')
os.makedirs(OUT, exist_ok=True)
ASSETS = RAW['assets']
PACKS = [('N5 Linhi (female)', '/Game/QuangPhan/N5_FemaleWildlandVanguard'), ('N5 Kasqir (male)', '/Game/QuangPhan/N5_MWV'), ('N5 shared', '/Game/QuangPhan/Common'),
         ('N5 demo', '/Game/QuangPhan/Demo'), ('N5 other', '/Game/QuangPhan'), ('Older Linhi', '/Game/Linhi'), ('Ariana', '/Game/ArianaCharacter'), ('PP801', '/Game/PP801Character_P1')]


def pack_of(path):
    for name, root in PACKS:
        if path.startswith(root + '/'):
            return name
    return 'other'


def role(asset):
    """What a piece is for, from its name (checked against the studio pictures)."""
    n, c = asset['name'], asset['class']
    low = n.lower()
    if c == 'SkeletalMesh':
        for word, what in (('head', 'head and face'), ('upperbody', 'upper body (skin and clothes in one piece)'), ('bottombody', 'lower body (skin and clothes in one piece)'),
                           ('hands', 'hands'), ('feet', 'bare feet'), ('boots', 'boots (replace the feet)'), ('gauntlets', 'gauntlets (replace the hands)'),
                           ('bracelets', 'bracers (worn over the hands piece)'), ('necklace', 'necklace'), ('beltprop', 'belt pouch and horn'),
                           ('braids', 'hairstyle'), ('wolfcut', 'hairstyle'), ('crown', 'feathered headdress (ceremonial: not used on our warriors)'),
                           ('bow', 'weapon: bow'), ('arrow', 'weapon: arrow'), ('quiver', 'weapon: quiver'), ('spear', 'weapon: spear'), ('axe', 'weapon: axe'), ('rifle', 'weapon: rifle'),
                           ('proxy', 'invisible stand-in the pack uses to drive cloth'), ('hair', 'hairstyle'), ('eye', 'eyes'), ('teeth', 'teeth')):
            if word in low:
                return what
        return 'whole character in one piece' if ('linhi' in low or 'kasqir' in low) else 'skeletal mesh'
    return {'ChaosClothAsset': 'cloth simulation of the piece of the same name', 'MaterialInstanceConstant': 'material instance', 'Material': 'material',
            'Texture2D': 'texture', 'AnimSequence': 'animation', 'AnimBlueprint': 'animation blueprint', 'Skeleton': 'skeleton', 'PhysicsAsset': 'physics asset',
            'Blueprint': 'blueprint', 'World': 'level', 'StaticMesh': 'static mesh', 'IKRigDefinition': 'IK rig', 'IKRetargeter': 'retargeter'}.get(c, c)


rows = []
for a in ASSETS:
    row = dict(pack=pack_of(a['path']), name=a['name'], kind=a['class'], role=role(a), path=a['path'])
    for key in ('skeleton', 'physics_asset', 'lods', 'lod_verts', 'lod_sections', 'morph_targets', 'sockets', 'materials', 'parent', 'size', 'virtual', 'length', 'bones', 'components'):
        if key in a and a[key] not in (None, [], {}):
            row[key] = a[key]
    rows.append(row)
rows.sort(key=lambda r: (r['pack'], r['kind'], r['name']))
json.dump(dict(made_by='Tools/first_nation_docs.py', plugins=RAW.get('plugins'), assets=rows), open(os.path.join(OUT, 'FIRST_NATION_ASSET_INVENTORY.json'), 'w', encoding='utf-8'), indent=1)

lines = ['# First Nation: what the installed character packs hold', '',
         'Made by `Tools/first_nation_docs.py` from the Asset Registry (`Tools/n5_inventory.py`). Paths are exact Unreal paths. The packs themselves are bought content and stay off GitHub.', '']
counts = {}
for r in rows:
    counts.setdefault(r['pack'], {}).setdefault(r['kind'], 0)
    counts[r['pack']][r['kind']] += 1
lines += ['## Counts', '', '| Pack | Assets | Of which |', '|---|---|---|']
for pack, _ in PACKS:
    if pack in counts:
        lines.append('| %s | %d | %s |' % (pack, sum(counts[pack].values()), ', '.join('%d %s' % (v, k) for k, v in sorted(counts[pack].items(), key=lambda kv: -kv[1]))))
lines.append('')


def verts(r):
    v = r.get('lod_verts')
    return v[0] if isinstance(v, list) and v else (v or '')


for pack, root in PACKS[:5]:
    mine = [r for r in rows if r['pack'] == pack]
    if not mine:
        continue
    lines += ['## ' + pack, '']
    meshes = [r for r in mine if r['kind'] == 'SkeletalMesh']
    if meshes:
        lines += ['### Skeletal meshes', '', '| Name | What it is | Vertices | Sections | Detail levels | Face shapes | Skeleton | Path |', '|---|---|---|---|---|---|---|---|']
        for r in meshes:
            sections = r.get('lod_sections')
            lines.append('| %s | %s | %s | %s | %s | %s | %s | `%s` |' % (r['name'], r['role'], verts(r), sections[0] if isinstance(sections, list) and sections else (sections or ''), r.get('lods', ''),
                                                                    len(r.get('morph_targets', [])) or '', str(r.get('skeleton', '')).split('.')[-1], r['path']))
        lines.append('')
    for kind, title in (('ChaosClothAsset', 'Cloth simulations'), ('AnimSequence', 'Animations'), ('Skeleton', 'Skeletons'), ('PhysicsAsset', 'Physics assets'), ('AnimBlueprint', 'Animation blueprints'),
                        ('Blueprint', 'Blueprints'), ('World', 'Levels'), ('IKRigDefinition', 'IK rigs'), ('IKRetargeter', 'Retargeters'), ('StaticMesh', 'Static meshes'),
                        ('Material', 'Materials'), ('MaterialInstanceConstant', 'Material instances'), ('Texture2D', 'Textures')):
        some = [r for r in mine if r['kind'] == kind]
        if not some:
            continue
        lines += ['### %s (%d)' % (title, len(some)), '']
        for r in some:
            extra = ''
            if kind == 'Texture2D' and r.get('size'):
                extra = ' (%s%s)' % ('x'.join(str(x) for x in r['size']) if isinstance(r['size'], list) else r['size'], ', virtual texture' if r.get('virtual') else '')
            if kind == 'MaterialInstanceConstant' and r.get('parent'):
                extra = ' (of %s)' % str(r['parent']).split('.')[-1]
            if kind == 'Skeleton' and r.get('bones'):
                extra = ' (%d bones)' % len(r['bones'])
            if kind == 'AnimSequence' and r.get('length'):
                extra = ' (%.2f s)' % r['length']
            lines.append('- `%s`%s' % (r['path'], extra))
        lines.append('')
for pack, root in PACKS[5:]:
    mine = [r for r in rows if r['pack'] == pack]
    if not mine:
        continue
    lines += ['## %s (looked at for reuse)' % pack, '']
    for kind, title in (('SkeletalMesh', 'Skeletal meshes'), ('Skeleton', 'Skeletons'), ('AnimSequence', 'Animations')):
        some = [r for r in mine if r['kind'] == kind]
        if some:
            lines += ['### %s (%d)' % (title, len(some)), ''] + ['- `%s`%s' % (r['path'], (' (%d bones)' % len(r['bones'])) if kind == 'Skeleton' and r.get('bones') else '') for r in some] + ['']
    lines += ['(Its materials and textures are listed in the JSON file.)', '']
open(os.path.join(OUT, 'FIRST_NATION_ASSET_INVENTORY.md'), 'w', encoding='utf-8', newline='\n').write('\n'.join(lines) + '\n')

# The matrix: what was put on what, and what the studio picture showed. "tested" rows were rendered; the rest follow from them.
N5F, N5M = 'N5 Linhi body', 'N5 Kasqir body'
MATRIX = [
    # piece(s), on, result, how known, note
    ('SK_UpperBody_A..E, SK_BottomBody_A..B, SK_Hands, SK_Feet, SK_Boots', N5F, 'works', 'tested', 'Each follows the head piece through the shared skeleton. Upper and lower pieces carry the skin of that part of the body, so one of each is always worn.'),
    ('SK_Bracelets, SK_Necklace, SK_NomadicBraids', N5F, 'works', 'tested', 'Added on top of the body pieces.'),
    ('SK_StormwingCrown_A, SK_StormwingCrown_B', N5F, 'works', 'tested', 'Fits, but is a ceremonial headdress: left off our warriors on purpose.'),
    ('SK_MUpperBody_A..D, SK_MBottomBody_A..B, SK_MHands, SK_MFeet, SK_MBoots_A..B', N5M, 'works', 'tested', 'As for the female body.'),
    ('SK_MGauntletsA, SK_MGauntletsB', N5M, 'works', 'tested', 'Worn in place of SK_MHands (they include the hands).'),
    ('SK_MBeltProp, SK_SideBraidWolfCut', N5M, 'works', 'tested', 'Added on top.'),
    ('SK_MStormwingCrown_A, SK_MStormwingCrown_B', N5M, 'works', 'tested', 'Ceremonial headdress: not used.'),
    ('SK_NomadicBraids (female hair)', 'N5 Kasqir head', 'works', 'tested', 'Sits correctly on the male head.'),
    ('SK_SideBraidWolfCut (male hair)', 'N5 Linhi head', 'works', 'tested', 'Sits correctly on the female head.'),
    ('SK_StormwingCrown_B / SK_MStormwingCrown_B', 'the other head', 'works', 'tested', 'Not used (see above).'),
    ('SK_Boots, SK_Bracelets, SK_Necklace (female)', N5M, 'works with care', 'tested', 'They follow the skeleton and sit in the right place; the necklace hangs wide on the larger chest and the bracers are slim on the forearm.'),
    ('SK_MBoots_A, SK_MGauntletsA, SK_MBeltProp (male)', N5F, 'works with care', 'tested', 'Sit in the right place; a little large on the slimmer limbs.'),
    ('SK_UpperBody_*, SK_BottomBody_* (female)', N5M, 'does not mix', 'tested', 'These pieces are the body: worn on the male they replace his torso or legs with hers, and the neck no longer meets the head.'),
    ('SK_MUpperBody_*, SK_MBottomBody_* (male)', N5F, 'does not mix', 'tested', 'The same, the other way round.'),
    ('SK_LinhiHead on the Kasqir body / SK_KasqirHead on the Linhi body', 'the other body', 'does not mix', 'tested', 'A visible gap at the neck: each head belongs to its own body.'),
    ('Older Linhi hair (SK_HairA)', N5F, 'does not fit', 'tested', 'Different skeleton and head shape: sits inside the skull.'),
    ('Older Linhi clothes (SK_TopBodyC)', N5F, 'does not fit', 'tested', 'Different skeleton: lands at the belly.'),
    ('Older Linhi, Ariana, PP801 clothes and hair in general', 'either N5 body', 'does not fit', 'follows from the two tests above', 'All three older packs share one skeleton layout (68 of the 91 N5 bones in common), not the N5 one.'),
    ('Older Linhi animations (two axes, spear, bow from horseback), Ariana (flinches, fall)', 'either N5 body', 'works after retargeting', 'tested', '80 animations refitted by Tools/make_first_nation.py; photographed on both bodies and used in the game.'),
    ('SK_FWVBow, SK_FWVQuiver, SK_FWVArrow, SK_FWVSpear, SK_MAxe, SK_MRifle', 'either N5 body', 'works', 'tested (bow, quiver, arrow, axe); follows (spear, rifle)', 'Each is its own small skeleton, fixed to a bone with a position and turn. No sockets exist in the pack: the grips are ours.'),
    ('Older packs\' weapons (SK_Axe, SK_Spear, Ariana sword and pistols)', 'either N5 body', 'should work', 'not tested', 'Same method as the N5 weapons; a grip would have to be found for each.'),
    ('Chaos cloth (CA_BottomBody_B, CA_NomadicBraids, CA_MUpperBody_D, CA_MBottomBody_B, CA_SideBraidWolfCut)', 'own body', 'works', 'tested', 'Simulated in the studio at 1 to 24 warriors. Not yet switched on in the game.'),
    ('Chaos cloth of the other pieces (CA_Boots, CA_MBoots_B, CA_MUpperBody_C, crowns, whole-character CA_Linhi_*, CA_Kasqir_*)', 'own body', 'should work', 'not tested', ''),
    ('Outfit colours (Color Blend 1..3 with Blend Color Power 01..03, Dirt Boost)', 'MI_FWV and MI_MWV', 'works', 'tested', 'Three separately coloured regions per outfit, set per warrior with no new material asset.'),
    ('Skin (SkinColorMul, Skin Tatto Color, Skin Blending Color 1..3, Dirt Power)', 'both skins', 'works', 'tested', 'Tone, paint colour, make-up and dirt per warrior.'),
    ('Hair (RootColor, TipColor; dyed variants need the pack\'s dyed material)', 'MI_Hair05', 'works', 'tested', ''),
    ('Eyes (Iris Color and the pack\'s eye variants)', 'MI_N5Eyes', 'works', 'tested with the pack\'s variants', ''),
    ('Face shape (a different person)', 'both heads', 'not available', 'tested', 'The 75 to 78 face shapes are speech and expression only (plus three ear shapes on Linhi). A resting expression can differ per warrior; bone structure cannot.'),
]
with open(os.path.join(OUT, 'FIRST_NATION_COMPATIBILITY_MATRIX.csv'), 'w', encoding='utf-8', newline='') as out:
    w = csv.writer(out)
    w.writerow(['Piece', 'Tried on', 'Result', 'How known', 'Note'])
    w.writerows(MATRIX)
print('%d assets, %d matrix rows -> %s' % (len(rows), len(MATRIX), OUT))
