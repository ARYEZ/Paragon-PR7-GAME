# First Nation, phase 1: handoff

Two working enemy prototypes built from the N5 Wildland Vanguard character packs (N5 Linhi and N5 Kasqir), and the
system the other 22 warriors will be made with. Written for Codex and the owner. Everything here was done on the
owner's PC with Unreal Engine 5.8.

The First Nation is a made-up faction. Its warriors carry role names of our own (Ridgewatch Archer, Ironroot Breaker),
the packs' ceremonial feather headdresses are left off on purpose, and no real people, nation or sacred symbol is meant
or used.

## Where things are

| What | Where |
|---|---|
| Everything in the packs, with exact Unreal paths | `Docs/FirstNation/FIRST_NATION_ASSET_INVENTORY.md` and `.json` |
| What fits what | `Docs/FirstNation/FIRST_NATION_COMPATIBILITY_MATRIX.csv` |
| The two warriors (parts, colours, grips, animations) | `Tools/first_nation_shots.py`, functions `archer()` and `breaker()` |
| Their lines in the game's settings (made by the script) | `Config/DefaultGame.ini`, between the two `First Nation` comment lines |
| Animations refitted to the N5 skeleton | made by `Tools/make_first_nation.py` into `/Game/ParagonWorld/Factions/FirstNation/Animations/F` and `/M` (not on GitHub) |
| The code that assembles a body from pieces | `Source/ParagonWorld/Core/PWLook.cpp` (`Assemble`, `Tint`), settings in `Core/PWAssetSettings.h` |
| The faction, its two ranks and their powers | `Characters/PWEnemyCharacter.cpp` (`bNation`), `GAS/PWEnemyPowers` (`UPWAbility_NationArrow`, `UPWAbility_NationAxe`) |
| The photo and measuring studio | `Source/ParagonWorld/Test/PWLookStudio.cpp` |
| The test fight | `Game/PWGameMode.cpp` (`SpawnNationPair`, `-PWNationFight`), `Test/PWSelfTestSubsystem.cpp` (`AddNationFightSteps`, `-PWNationProbe`) |
| Pictures (on the owner's PC only) | `Saved/FirstNation/Sheets/` (labelled contact sheets) and `Saved/FirstNation/Shots/` (full-size 1920x1080) |

Contact sheets made, all from real Unreal renders: `discover/originals_linhi`, `originals_kasqi`, `faces`, `pieces_F_f`,
`pieces_F_b`, `pieces_M_f`, `pieces_M_b`, `hair`, `weapons`, `cross_fit`, `cross_fit_back`, `materials`,
`materials_face`, `animations_F`, `animations_M`; `cal/cal_bow`, `cal_axe`, `cal_quiver` (grips);
`proto/proto_ranged`, `proto_melee` (the two warriors from every side, face, gear, attack, hit, fall);
`perf/perf_views` (crowds); `game/game_fight` (the fight in the city).

## What the packs are (verified)

- Both characters share **one skeleton**, `SK_N5Human_Skeleton` (91 bones, named like Unreal's own mannequin). Every
  piece of both characters is a separate skeletal mesh on it.
- A character is a **head** plus an **upper body**, a **lower body**, **hands** and **feet** (or boots, or gauntlets),
  plus hair and extras. The upper and lower body pieces carry the skin of that part: you choose one of each rather
  than putting clothes over a body.
- Female: 5 upper bodies, 2 lower bodies, boots, bracers, necklace, one hairstyle (braids), 2 headdresses, bow, arrow,
  quiver, spear. Male: 4 upper bodies, 2 lower bodies, 2 boots, 2 gauntlets, belt pouch, one hairstyle (side braid
  wolf cut), 2 headdresses, axe, rifle.
- **No piece has lower-detail versions** (one level of detail each) and **there are no sockets**. A dressed warrior
  is about 75,000 vertices in 16 material sections.
- 20 Chaos cloth assets (skirts, tunics, hair, boots, headdresses, whole characters).
- The packs' own animations are idle, walk, run, jump, fall, land and two poses. **No attacks, flinches or deaths.**
- Faces: 75 to 78 shapes each, all speech and expression. **No shapes that change who the person is.**
- Half of the textures are virtual textures; virtual texture support was already on in the project.

## What can be changed per warrior (verified by render)

- Outfit: three separately coloured regions per outfit, plus dirt, on the packs' own material. No new material asset.
- Skin: tone, colour of the painted markings (or none), make-up, dirt.
- Hair: root and tip colour; the pack's dyed, white, fair and streaked variants.
- Eyes: iris colour and the pack's variants.
- Resting expression from the face shapes (a frown, narrowed eyes).
- Hair crosses between the two heads. Boots, bracers, necklace, gauntlets and belt cross between the bodies with a
  slightly loose or tight fit.
- **Body pieces and heads do not cross** between male and female, and nothing from the older Linhi, Ariana or PP801
  packs fits (different skeleton). Their **animations** do fit after retargeting.

## How a warrior is built (the system)

A warrior is one entry in `VillainLooks` (`Config/DefaultGame.ini`), the same data the other gangs use, with new
fields: `Parts` (meshes that follow the head), `Attachments` (mesh, bone, offset, turn, scale), `Colors`, `Scalars`,
`Materials`, `Morphs`, `ShotMesh` (what its shots fly as), and on the look itself `Health`, `Speed`, `HalfHeight`.
`Kind` is the faction plus the role (`FirstNationRanged`, `FirstNationMelee`). The pack's assets are only pointed at,
never copied or changed.

To add a warrior: add a function like `archer()` to `Tools/first_nation_shots.py`, add it to `roster()`, run
`python -I Tools/first_nation_shots.py proto` and the studio to see it, then `python -I Tools/first_nation_shots.py ini`
to write it into the settings. No C++ is needed for a new warrior of an existing role.

**Hands and weapons are the pack maker's, not ours.** His blueprints hang a weapon on the bone `ik_hand_gun` turned
(roll -90), and two poses of his carry that bone to a closed hand: `Anim_FWV_Pose_02` (bow drawn: bow in the **right**
hand, left hand on the string) and `Anim_FWV_Pose_01` (spear stood in the right hand). No pose holds Kasqir's axe; his
blueprint only slings the rifle on `spine_03`. `Tools/make_first_nation.py` measures where those poses put the weapon
in the hand (the `HOLD` lines of its report) and copies their finger bones into a `_Grip` copy of every animation a
warrior uses; resting hands take the pack's idle. His bow hold is `hand_r` at (1.52, 5.20, 0.38) turned
(pitch 2.14, yaw 96.25, roll 0.22). The archer moves by the Mixamo longbow set, which holds the bow in the **left**
hand, so she uses his hold and his two hands swapped over: bow on `hand_l` at (-1.52, -5.20, -0.38) turned
(pitch 2.14, yaw -83.75, roll 0.22), chosen from close-ups of the seven possible mirror turns (`HOLDL` lines). Axe on `hand_r` at (-9.42, 3.26, -6) turned (0,0,-90): the spear's place in the
palm, slid along the handle onto its wrap, which is our choice. Quiver (ours, by eye) on `spine_05` at (-24,-15,8)
turned (-90,0,0), scale 0.8. Animations fitted from the older packs arrive with broken fingers: never use them
without the `_Grip` copy. The studio can stand up a pack blueprint untouched (give its class path as the visual) and
has a hand close-up view (`at-hand_r`).

## The two prototypes

| | Ridgewatch Archer | Ironroot Breaker |
|---|---|---|
| Base | N5 Linhi | N5 Kasqir |
| Pieces | head, upper body C, lower body B, hands, boots, bracers, braids | head, upper body D (the heavy tunic), lower body B, gauntlets A, boots B, belt pouch, side braid wolf cut |
| Gear | bow in hand, quiver on the back, arrows as her shots | axe in hand |
| Colours | dusk blue cloth, ochre sash, ochre markings | dark red tunic, charcoal trousers, bone trim, charcoal markings |
| Role | stands off at 15 m and shoots (9 damage, every 2.8 s) | closes in and chops (11 damage, knocks back) |
| Health at level 1 | 55 | 98 |
| Animations | Mixamo "Pro Longbow Pack" fitted to her body (`Tools/import_mixamo.py`, target `N5F`): bow idle, run, draw then release as one 1.73 s attack, two flinches, two falls; fingers are the maker's | Mixamo "Pro Melee Axe Pack" fitted to his body (target `N5M`): idle, run, five swings each cut so its blow lands 0.5 s in (the game's `HitDelay`), four flinches; the two falls are still the older pack's; fingers are the maker's |

"Heavier armor" for the male is the heaviest thing the pack has (a layered tunic with a bone chest piece and
gauntlets): the packs contain no plate or hide armour for him.

## A third warrior: the Thornwind Huntress

Paragon's Sparrow in her "Zechin Huntress" skin (`Content/ParagonSparrow/`, off GitHub) is a `FirstNationRanged`
look beside the archer: one whole body, nothing put in her hands, her own idle (bow down), sprint, falls, stun and
knock. Her shot (`Anim_FN_HuntressShot`) is her `RMB_Drawback` (0.55-1.75 s) and `RMB_Fire` (0-0.8 s) joined by
`Tools/make_first_nation.py -FNOnly=huntress`; the arrow leaves 1.25 s in (`ShotDelay` on her villain look). Her
own flinches are additive and show a bare pose alone, so four short ones are cut from her stagger and landings.
Seen in the studio only; her other seven skins do not suit the faction.

## Tested in the game

`-PWSelfTest -PWNationProbe` (run twice, 11 of 11 checks both times): both spawn in their piece-built bodies, are of
the First Nation and hostile, the archer holds about 15 m and 4 arrows flew in 13 seconds, the axe walked to within
1.7 m, the hero lost 77 to 78 health, both flinch and both fall when defeated. Targeting, name plates, health bars and
combat log lines work as for any villain.

**The opponent was the game's own hero, not AJAX.** AJAX is not in the main project: she exists only on Codex's
unmerged branch (pull request 31), and merging that needs the owner's say-so.

## Performance (measured)

Look studio, 1920x1080 window, every warrior on screen and running, RTX 5060 Ti 8 GB:

| Warriors | Frames per second | Frame | Graphics card | Game thread, no cloth | Game thread, cloth on | Draw calls | Triangles |
|---|---|---|---|---|---|---|---|
| 1 | 141 to 155 | 6.4 to 7.1 ms | 6.0 to 6.6 ms | 1.3 ms | 1.5 ms | 150 | 0.2 million |
| 6 | 128 to 131 | 7.7 ms | 7.3 ms | 1.8 ms | 2.4 to 2.7 ms | 680 | 1.3 million |
| 12 | 104 to 107 | 9.4 to 9.6 ms | 9.0 ms | 2.4 ms | 3.3 to 4.4 ms | 1,320 | 2.6 million |
| 24 | 74 to 77 | 13.0 to 13.6 ms | 12.5 to 13.1 ms | 3.3 to 3.5 ms | 5.7 to 9.0 ms | 2,580 | 5.1 million |

- The cost is the graphics card drawing full-detail models: each warrior adds about 0.28 ms, 108 draw calls and
  215,000 triangles (shadows included) at any distance, because the pack has no lower-detail versions.
- Cloth costs processor time only (up to 5.5 ms more at 24 for the male, who has three cloth pieces); it did not
  change the frame rate here because the graphics card was the limit.
- Texture memory stayed at 420 to 590 MB of the card's 7.9 GB.
- This is an empty room. In the city the same warriors come on top of the city's own cost: not measured yet.

## Not done, or not verified

- Cloth is **off in the game** (the settings are written without it). It works in the studio; it has not been
  watched in a fight.
- The archer's draw and release are real motion now (Mixamo), and the arrow leaves when the draw ends
  (`LooseDelay` 1.03 s in `UPWAbility_NationArrow`). The bowstring and an arrow in her fingers move with the shot: animations of the bow and the arrow themselves, made from her shot by `Tools/make_first_nation.py` (`make_bow_parts`) and played by `Core/PWHeldMesh` (`ActionAnim` of an attachment). The Mixamo files are licensed downloads kept in `MixamoDownloads/` and
  `Content/Mixamo/`, both off GitHub; without them her animations are simply not made.
- His two falls still come from the older packs (the Mixamo axe set has none).
- The pack's own animation blueprints, IK rigs and control rigs are not used (the game plays single animations).
  Nothing from the vendor's demo input setup was imported.
- Lower-detail versions were not made.
- The spear and rifle were photographed but not given grips.
- The faction's colour on the HUD falls back to the scrap gangs' red: that is a meaning colour and the owner's call.
- Only the two-warrior test fight uses the faction. No street spawn, mission or zone sends it out.
- Nothing was found of an approved First Nation roster or reference art, so the two roles and names are placeholders.

## Recommended way to make all 24

1. **Variety from what is owned**: 5 x 2 female and 4 x 2 male body combinations, boots or bare feet, gauntlets or
   bracers, hair swapped across heads and recoloured, three colour regions per outfit, skin tone and markings. That
   gives 24 clearly different warriors on two faces. The faces are the limit: 12 women share one face and 12 men the
   other, told apart only by hair, paint, skin tone and expression.
2. **Make lower-detail versions before fielding more than about a dozen at once** (Unreal's own mesh reduction on
   copies under `/Game/ParagonWorld/Factions/FirstNation/`, leaving the pack untouched), or cap the faction's group size.
3. **Cloth for lieutenants and bosses only**, plain pieces for the rank and file.
4. Roles to add next with what is owned: a spear thrower (the older pack's throw animations are already refitted) and
   a rifleman (needs a rifle grip and a firing animation).

## Worth buying or finding (nothing was bought)

- **More hairstyles** on the N5 head: one per gender is thin for 24 people.
- **More heads or a face-shape add-on** from the same maker, if 12 people sharing a face is not acceptable.
- Reserved, not used here: the NIGHTSTALKER V2 compound bow, kept for Hunter of BLACK WARRANT.
