# First Nation: what the installed character packs hold

Made by `Tools/first_nation_docs.py` from the Asset Registry (`Tools/n5_inventory.py`). Paths are exact Unreal paths. The packs themselves are bought content and stay off GitHub.

## Counts

| Pack | Assets | Of which |
|---|---|---|
| N5 Linhi (female) | 107 | 31 SkeletalMesh, 25 Texture2D, 14 MaterialInstanceConstant, 11 Blueprint, 8 ChaosClothAsset, 6 PhysicsAsset, 5 AnimSequence, 2 MapBuildDataRegistry, 2 Skeleton, 2 World, 1 LevelSequence |
| N5 Kasqir (male) | 105 | 34 SkeletalMesh, 25 Texture2D, 13 MaterialInstanceConstant, 12 ChaosClothAsset, 9 Blueprint, 3 PhysicsAsset, 2 AnimSequence, 2 MapBuildDataRegistry, 2 Skeleton, 2 World, 1 LevelSequence |
| N5 shared | 139 | 67 Texture2D, 34 MaterialInstanceConstant, 14 Material, 8 MaterialFunction, 4 StaticMesh, 3 ControlRigBlueprint, 2 PaperSprite, 2 SkeletalMesh, 1 IKRetargeter, 1 IKRigDefinition, 1 PhysicsAsset, 1 Skeleton, 1 SubsurfaceProfile |
| N5 demo | 18 | 10 AnimSequence, 5 AnimBlueprint, 2 BlendSpace1D, 1 TextureCube |
| Older Linhi | 365 | 122 AnimSequence, 111 Texture2D, 45 MaterialInstanceConstant, 32 SkeletalMesh, 14 Blueprint, 12 PhysicsAsset, 11 Material, 4 Skeleton, 3 MaterialFunction, 3 PaperSprite, 2 StaticMesh, 1 AnimBlueprint, 1 BlendSpace1D, 1 MapBuildDataRegistry, 1 SubsurfaceProfile, 1 TextureCube, 1 World |
| Ariana | 493 | 208 Texture2D, 114 AnimSequence, 75 MaterialInstanceConstant, 39 SkeletalMesh, 14 Blueprint, 13 Material, 9 PhysicsAsset, 5 Skeleton, 4 StaticMesh, 3 MaterialFunction, 2 AnimBlueprint, 2 ParticleSystem, 1 BlendSpace1D, 1 MapBuildDataRegistry, 1 SubsurfaceProfile, 1 TextureCube, 1 World |
| PP801 | 388 | 158 Texture2D, 83 SkeletalMesh, 81 MaterialInstanceConstant, 26 AnimSequence, 11 Blueprint, 10 Material, 4 PaperSprite, 4 PhysicsAsset, 2 MaterialFunction, 2 Skeleton, 1 AnimBlueprint, 1 BlendSpace1D, 1 MapBuildDataRegistry, 1 StaticMesh, 1 SubsurfaceProfile, 1 TextureCube, 1 World |

## N5 Linhi (female)

### Skeletal meshes

| Name | What it is | Vertices | Sections | Detail levels | Face shapes | Skeleton | Path |
|---|---|---|---|---|---|---|---|
| SK_Boots | boots (replace the feet) | 4481 | 1 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/Separates/SK_Boots.SK_Boots` |
| SK_BottomBody_A | lower body (skin and clothes in one piece) | 1917 | 2 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/Separates/SK_BottomBody_A.SK_BottomBody_A` |
| SK_BottomBody_B | lower body (skin and clothes in one piece) | 12251 | 2 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/Separates/SK_BottomBody_B.SK_BottomBody_B` |
| SK_Bracelet_L | skeletal mesh | 5170 | 3 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/Separates/SK_Bracelet_L.SK_Bracelet_L` |
| SK_Bracelet_R | skeletal mesh | 5170 | 3 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/Separates/SK_Bracelet_R.SK_Bracelet_R` |
| SK_Bracelets | bracers (worn over the hands piece) | 10340 | 3 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/Separates/SK_Bracelets.SK_Bracelets` |
| SK_FWVArrow | weapon: arrow | 279 | 2 | 1 |  | SK_FWVSpear_Skeleton | `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/Weapons/SK_FWVArrow.SK_FWVArrow` |
| SK_FWVBow | weapon: bow | 1206 | 1 | 1 |  | SK_FWVBow_Skeleton | `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/Weapons/SK_FWVBow.SK_FWVBow` |
| SK_FWVQuiver | weapon: quiver | 900 | 1 | 1 |  | SK_FWVSpear_Skeleton | `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/Weapons/SK_FWVQuiver.SK_FWVQuiver` |
| SK_FWVSpear | weapon: spear | 1115 | 2 | 1 |  | SK_FWVSpear_Skeleton | `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/Weapons/SK_FWVSpear.SK_FWVSpear` |
| SK_FWVSpear_proxy | weapon: spear | 136 | 1 | 1 |  | SK_FWVSpear_Skeleton | `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/ProxyMeshes/SK_FWVSpear_proxy.SK_FWVSpear_proxy` |
| SK_Feet | bare feet | 1045 | 1 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/Separates/SK_Feet.SK_Feet` |
| SK_Hand_L | skeletal mesh | 870 | 1 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/Separates/SK_Hand_L.SK_Hand_L` |
| SK_Hand_R | skeletal mesh | 870 | 1 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/Separates/SK_Hand_R.SK_Hand_R` |
| SK_Hands | hands | 1740 | 1 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/Separates/SK_Hands.SK_Hands` |
| SK_LinhiB_Proxy | invisible stand-in the pack uses to drive cloth | 1429 | 1 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/ProxyMeshes/SK_LinhiB_Proxy.SK_LinhiB_Proxy` |
| SK_LinhiHead | head and face | 6983 | 4 | 1 | 78 | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/Separates/SK_LinhiHead.SK_LinhiHead` |
| SK_Linhi_A | whole character in one piece | 14532 | 5 | 1 | 78 | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/Combines/SK_Linhi_A.SK_Linhi_A` |
| SK_Linhi_B | whole character in one piece | 58479 | 7 | 1 | 78 | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/Combines/SK_Linhi_B.SK_Linhi_B` |
| SK_Linhi_C | whole character in one piece | 50720 | 6 | 1 | 78 | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/Combines/SK_Linhi_C.SK_Linhi_C` |
| SK_Necklace | necklace | 13043 | 1 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/Separates/SK_Necklace.SK_Necklace` |
| SK_NomadicBraids | hairstyle | 20120 | 1 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/Separates/SK_NomadicBraids.SK_NomadicBraids` |
| SK_NomadicBraids_Proxy | hairstyle | 391 | 1 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/ProxyMeshes/SK_NomadicBraids_Proxy.SK_NomadicBraids_Proxy` |
| SK_StormwingCrown_A | feathered headdress (ceremonial: not used on our warriors) | 24396 | 3 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/Separates/SK_StormwingCrown_A.SK_StormwingCrown_A` |
| SK_StormwingCrown_B | feathered headdress (ceremonial: not used on our warriors) | 12682 | 2 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/Separates/SK_StormwingCrown_B.SK_StormwingCrown_B` |
| SK_StormwingCrown_Proxy | feathered headdress (ceremonial: not used on our warriors) | 831 | 1 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/ProxyMeshes/SK_StormwingCrown_Proxy.SK_StormwingCrown_Proxy` |
| SK_UpperBody_A | upper body (skin and clothes in one piece) | 2847 | 2 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/Separates/SK_UpperBody_A.SK_UpperBody_A` |
| SK_UpperBody_B | upper body (skin and clothes in one piece) | 24424 | 4 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/Separates/SK_UpperBody_B.SK_UpperBody_B` |
| SK_UpperBody_C | upper body (skin and clothes in one piece) | 16665 | 2 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/Separates/SK_UpperBody_C.SK_UpperBody_C` |
| SK_UpperBody_D | upper body (skin and clothes in one piece) | 11381 | 4 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/Separates/SK_UpperBody_D.SK_UpperBody_D` |
| SK_UpperBody_E | upper body (skin and clothes in one piece) | 3622 | 2 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/Separates/SK_UpperBody_E.SK_UpperBody_E` |

### Cloth simulations (8)

- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/Separates/CA_Boots.CA_Boots`
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/Separates/CA_BottomBody_B.CA_BottomBody_B`
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/Weapons/CA_FWVSpear.CA_FWVSpear`
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/Combines/CA_Linhi_B.CA_Linhi_B`
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/Combines/CA_Linhi_C.CA_Linhi_C`
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/Separates/CA_NomadicBraids.CA_NomadicBraids`
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/Separates/CA_StormwingCrown_A.CA_StormwingCrown_A`
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/Separates/CA_StormwingCrown_B.CA_StormwingCrown_B`

### Animations (5)

- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Animations/Bow/Anim_BowAim.Anim_BowAim` (0.67 s)
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Animations/Bow/Anim_BowAttack.Anim_BowAttack` (0.67 s)
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Animations/Bow/Anim_BowIdle.Anim_BowIdle` (0.67 s)
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Animations/Poses/Anim_FWV_Pose_01.Anim_FWV_Pose_01` (0.42 s)
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Animations/Poses/Anim_FWV_Pose_02.Anim_FWV_Pose_02` (1.25 s)

### Skeletons (2)

- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/Weapons/SK_FWVBow_Skeleton.SK_FWVBow_Skeleton` (10 bones)
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/Weapons/SK_FWVSpear_Skeleton.SK_FWVSpear_Skeleton` (1 bones)

### Physics assets (6)

- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/Weapons/PHYS_FWVArrow.PHYS_FWVArrow`
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/Weapons/PHYS_FWVBow.PHYS_FWVBow`
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/Weapons/PHYS_FWVQuiver.PHYS_FWVQuiver`
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/Weapons/PHYS_FWVSpear.PHYS_FWVSpear`
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/Combines/Physic4Cloth/PHYS_LinhiB_Cloth.PHYS_LinhiB_Cloth`
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/Combines/Physic4Cloth/PHYS_StormwingCrownA_Cloth.PHYS_StormwingCrownA_Cloth`

### Blueprints (11)

- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Blueprints/Combines/BP_Linhi_A.BP_Linhi_A`
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Blueprints/Combines/BP_Linhi_A_Bow.BP_Linhi_A_Bow`
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Blueprints/Combines/BP_Linhi_A_Weapon.BP_Linhi_A_Weapon`
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Blueprints/Combines/BP_Linhi_B.BP_Linhi_B`
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Blueprints/Combines/BP_Linhi_C.BP_Linhi_C`
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Blueprints/Combines/BP_N5Combine.BP_N5Combine`
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Blueprints/Combines/BP_N5HumanMaster.BP_N5HumanMaster`
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Blueprints/BP_N5Human_GameMode.BP_N5Human_GameMode`
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Blueprints/Separates/BP_N5Seperate.BP_N5Seperate`
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Blueprints/Separates/BP_SP_Linhi_A.BP_SP_Linhi_A`
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Blueprints/Separates/BP_SP_Linhi_B.BP_SP_Linhi_B`

### Levels (2)

- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Maps/LightingMap.LightingMap`
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Maps/Overview.Overview`

### Material instances (14)

- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Materials/Skins/SkinExamples/MI_BlendColorSkin.MI_BlendColorSkin` (of MI_LinhiSkin)
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Materials/Skins/SkinExamples/MI_DirtSkin.MI_DirtSkin` (of MI_LinhiSkin)
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Materials/Clothes/MI_FWV.MI_FWV` (of M_ColorOpacityMasterVT_V2)
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Materials/Clothes/Examples/MI_FWV1.MI_FWV1` (of M_ColorOpacityMasterVT_V2)
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Materials/Clothes/Examples/MI_FWV2.MI_FWV2` (of M_ColorOpacityMasterVT_V2)
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Materials/Clothes/Examples/MI_FWV3.MI_FWV3` (of M_ColorOpacityMasterVT_V2)
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Materials/Clothes/MI_FWVWeapons.MI_FWVWeapons` (of M_ColorOpacityMasterVT_V2)
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Materials/Clothes/MI_FWVWeapons_Torn.MI_FWVWeapons_Torn` (of M_ColorOpacityMasterVT_V2)
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Materials/Clothes/MI_Feathers.MI_Feathers` (of MI_Hair05Master)
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Materials/Clothes/MI_FeathersColor.MI_FeathersColor` (of MI_Feathers)
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Materials/Clothes/MI_FeathersWhite.MI_FeathersWhite` (of MI_Feathers)
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Materials/Skins/MI_LinhiSkin.MI_LinhiSkin` (of MI_SkinMaster)
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Materials/Skins/SkinExamples/MI_MakeUpSkin.MI_MakeUpSkin` (of MI_LinhiSkin)
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Materials/Skins/MI_SkinMaster.MI_SkinMaster` (of M_SkinMasterVT_V2)

### Textures (25)

- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Textures/Clothes/T_FWVWeapons_BC.T_FWVWeapons_BC` (4096x4096)
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Textures/Clothes/T_FWVWeapons_Dirt.T_FWVWeapons_Dirt` (4096x4096)
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Textures/Clothes/T_FWVWeapons_M.T_FWVWeapons_M` (4096x4096)
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Textures/Clothes/T_FWVWeapons_N.T_FWVWeapons_N` (4096x4096)
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Textures/Clothes/T_FWVWeapons_ORM.T_FWVWeapons_ORM` (4096x4096)
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Textures/Clothes/T_FWV_BC.T_FWV_BC` (4096x4096)
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Textures/Clothes/T_FWV_Dirt.T_FWV_Dirt` (4096x4096)
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Textures/Clothes/T_FWV_M.T_FWV_M` (4096x4096)
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Textures/Clothes/T_FWV_N.T_FWV_N` (4096x4096)
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Textures/Clothes/T_FWV_ORM.T_FWV_ORM` (4096x4096)
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Textures/Feathes/T_FeatherWhite_BC.T_FeatherWhite_BC` (4096x4096)
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Textures/Feathes/T_Feathers_AO.T_Feathers_AO` (4096x4096)
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Textures/Feathes/T_Feathers_Alpha.T_Feathers_Alpha` (4096x4096)
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Textures/Feathes/T_Feathers_BC.T_Feathers_BC` (4096x4096)
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Textures/Feathes/T_Feathers_D.T_Feathers_D` (4096x4096)
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Textures/Feathes/T_Feathers_DyeMask.T_Feathers_DyeMask` (4096x4096)
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Textures/Feathes/T_Feathers_Flow.T_Feathers_Flow` (256x256)
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Textures/Feathes/T_Feathers_ID.T_Feathers_ID` (4096x4096)
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Textures/Feathes/T_Feathers_N.T_Feathers_N` (4096x4096)
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Textures/Feathes/T_Feathers_Root.T_Feathers_Root` (4096x4096)
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Textures/Skins/T_LinhiSkin_BC.T_LinhiSkin_BC` (4096x4096)
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Textures/Skins/T_LinhiSkin_Dirt.T_LinhiSkin_Dirt` (4096x4096)
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Textures/Skins/T_LinhiSkin_N.T_LinhiSkin_N` (4096x4096)
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Textures/Skins/T_LinhiSkin_ORM.T_LinhiSkin_ORM` (4096x4096)
- `/Game/QuangPhan/N5_FemaleWildlandVanguard/Textures/Skins/T_LinhiSkin_TattooMask.T_LinhiSkin_TattooMask` (4096x4096)

## N5 Kasqir (male)

### Skeletal meshes

| Name | What it is | Vertices | Sections | Detail levels | Face shapes | Skeleton | Path |
|---|---|---|---|---|---|---|---|
| SK_KasqirHead | head and face | 7049 | 4 | 1 | 75 | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_MWV/Meshes/Separates/SK_KasqirHead.SK_KasqirHead` |
| SK_Kasqir_A | whole character in one piece | 13400 | 5 | 1 | 75 | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_MWV/Meshes/Combines/SK_Kasqir_A.SK_Kasqir_A` |
| SK_Kasqir_B | whole character in one piece | 44244 | 6 | 1 | 75 | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_MWV/Meshes/Combines/SK_Kasqir_B.SK_Kasqir_B` |
| SK_Kasqir_C | whole character in one piece | 33827 | 6 | 1 | 75 | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_MWV/Meshes/Combines/SK_Kasqir_C.SK_Kasqir_C` |
| SK_Kasqir_D | whole character in one piece | 23079 | 5 | 1 | 75 | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_MWV/Meshes/Combines/SK_Kasqir_D.SK_Kasqir_D` |
| SK_MAxe | weapon: axe | 2158 | 2 | 1 |  | SK_MAxe_Skeleton | `/Game/QuangPhan/N5_MWV/Meshes/Weapons/SK_MAxe.SK_MAxe` |
| SK_MAxe_proxy | weapon: axe | 99 | 1 | 1 |  | SK_MAxe_Skeleton | `/Game/QuangPhan/N5_MWV/Meshes/Proxymeshes/SK_MAxe_proxy.SK_MAxe_proxy` |
| SK_MBeltProp | belt pouch and horn | 1376 | 1 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_MWV/Meshes/Separates/SK_MBeltProp.SK_MBeltProp` |
| SK_MBoots_A | boots (replace the feet) | 2115 | 1 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_MWV/Meshes/Separates/SK_MBoots_A.SK_MBoots_A` |
| SK_MBoots_B | boots (replace the feet) | 2997 | 1 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_MWV/Meshes/Separates/SK_MBoots_B.SK_MBoots_B` |
| SK_MBottomBody_A | lower body (skin and clothes in one piece) | 2100 | 2 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_MWV/Meshes/Separates/SK_MBottomBody_A.SK_MBottomBody_A` |
| SK_MBottomBody_B | lower body (skin and clothes in one piece) | 4137 | 2 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_MWV/Meshes/Separates/SK_MBottomBody_B.SK_MBottomBody_B` |
| SK_MFeet | bare feet | 988 | 1 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_MWV/Meshes/Separates/SK_MFeet.SK_MFeet` |
| SK_MGauntletA_L | skeletal mesh | 4106 | 2 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_MWV/Meshes/Separates/SK_MGauntletA_L.SK_MGauntletA_L` |
| SK_MGauntletA_R | skeletal mesh | 3985 | 2 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_MWV/Meshes/Separates/SK_MGauntletA_R.SK_MGauntletA_R` |
| SK_MGauntletB_L | skeletal mesh | 2947 | 2 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_MWV/Meshes/Separates/SK_MGauntletB_L.SK_MGauntletB_L` |
| SK_MGauntletB_R | skeletal mesh | 2947 | 2 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_MWV/Meshes/Separates/SK_MGauntletB_R.SK_MGauntletB_R` |
| SK_MGauntletsA | gauntlets (replace the hands) | 8091 | 2 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_MWV/Meshes/Separates/SK_MGauntletsA.SK_MGauntletsA` |
| SK_MGauntletsB | gauntlets (replace the hands) | 5897 | 2 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_MWV/Meshes/Separates/SK_MGauntletsB.SK_MGauntletsB` |
| SK_MHand_L | skeletal mesh | 788 | 1 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_MWV/Meshes/Separates/SK_MHand_L.SK_MHand_L` |
| SK_MHand_R | skeletal mesh | 788 | 1 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_MWV/Meshes/Separates/SK_MHand_R.SK_MHand_R` |
| SK_MHands | hands | 1576 | 1 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_MWV/Meshes/Separates/SK_MHands.SK_MHands` |
| SK_MRifle | weapon: rifle | 4899 | 2 | 1 |  | SK_MRifle_Skeleton | `/Game/QuangPhan/N5_MWV/Meshes/Weapons/SK_MRifle.SK_MRifle` |
| SK_MRifle_proxy | weapon: rifle | 60 | 1 | 1 |  | SK_MRifle_Skeleton | `/Game/QuangPhan/N5_MWV/Meshes/Proxymeshes/SK_MRifle_proxy.SK_MRifle_proxy` |
| SK_MSCProxy | invisible stand-in the pack uses to drive cloth | 831 | 1 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_MWV/Meshes/Proxymeshes/SK_MSCProxy.SK_MSCProxy` |
| SK_MStormwingCrown_A | feathered headdress (ceremonial: not used on our warriors) | 24424 | 3 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_MWV/Meshes/Separates/SK_MStormwingCrown_A.SK_MStormwingCrown_A` |
| SK_MStormwingCrown_B | feathered headdress (ceremonial: not used on our warriors) | 12682 | 2 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_MWV/Meshes/Separates/SK_MStormwingCrown_B.SK_MStormwingCrown_B` |
| SK_MUpperBody_A | upper body (skin and clothes in one piece) | 1687 | 1 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_MWV/Meshes/Separates/SK_MUpperBody_A.SK_MUpperBody_A` |
| SK_MUpperBody_B | upper body (skin and clothes in one piece) | 6332 | 2 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_MWV/Meshes/Separates/SK_MUpperBody_B.SK_MUpperBody_B` |
| SK_MUpperBody_C | upper body (skin and clothes in one piece) | 12435 | 3 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_MWV/Meshes/Separates/SK_MUpperBody_C.SK_MUpperBody_C` |
| SK_MUpperBody_D | upper body (skin and clothes in one piece) | 25049 | 3 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_MWV/Meshes/Separates/SK_MUpperBody_D.SK_MUpperBody_D` |
| SK_MWVProxy | invisible stand-in the pack uses to drive cloth | 2034 | 1 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_MWV/Meshes/Proxymeshes/SK_MWVProxy.SK_MWVProxy` |
| SK_SBWCProxy | invisible stand-in the pack uses to drive cloth | 586 | 1 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_MWV/Meshes/Proxymeshes/SK_SBWCProxy.SK_SBWCProxy` |
| SK_SideBraidWolfCut | hairstyle | 24409 | 1 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/N5_MWV/Meshes/Separates/SK_SideBraidWolfCut.SK_SideBraidWolfCut` |

### Cloth simulations (12)

- `/Game/QuangPhan/N5_MWV/Meshes/Combines/CA_Kasqir_B.CA_Kasqir_B`
- `/Game/QuangPhan/N5_MWV/Meshes/Combines/CA_Kasqir_C.CA_Kasqir_C`
- `/Game/QuangPhan/N5_MWV/Meshes/Combines/CA_Kasqir_D.CA_Kasqir_D`
- `/Game/QuangPhan/N5_MWV/Meshes/Weapons/CA_MAxe.CA_MAxe`
- `/Game/QuangPhan/N5_MWV/Meshes/Separates/CA_MBoots_B.CA_MBoots_B`
- `/Game/QuangPhan/N5_MWV/Meshes/Separates/CA_MBottomBody_B.CA_MBottomBody_B`
- `/Game/QuangPhan/N5_MWV/Meshes/Weapons/CA_MRifle.CA_MRifle`
- `/Game/QuangPhan/N5_MWV/Meshes/Separates/CA_MStormwingCrown_A.CA_MStormwingCrown_A`
- `/Game/QuangPhan/N5_MWV/Meshes/Separates/CA_MStormwingCrown_B.CA_MStormwingCrown_B`
- `/Game/QuangPhan/N5_MWV/Meshes/Separates/CA_MUpperBody_C.CA_MUpperBody_C`
- `/Game/QuangPhan/N5_MWV/Meshes/Separates/CA_MUpperBody_D.CA_MUpperBody_D`
- `/Game/QuangPhan/N5_MWV/Meshes/Separates/CA_SideBraidWolfCut.CA_SideBraidWolfCut`

### Animations (2)

- `/Game/QuangPhan/N5_MWV/Animations/Anim_MRifleArming.Anim_MRifleArming` (0.42 s)
- `/Game/QuangPhan/N5_MWV/Animations/Anim_MRifleShooting.Anim_MRifleShooting` (0.42 s)

### Skeletons (2)

- `/Game/QuangPhan/N5_MWV/Meshes/Weapons/SK_MAxe_Skeleton.SK_MAxe_Skeleton` (1 bones)
- `/Game/QuangPhan/N5_MWV/Meshes/Weapons/SK_MRifle_Skeleton.SK_MRifle_Skeleton` (4 bones)

### Physics assets (3)

- `/Game/QuangPhan/N5_MWV/Meshes/Weapons/PHYS_MAxe.PHYS_MAxe`
- `/Game/QuangPhan/N5_MWV/Meshes/Weapons/PHYS_MRifle.PHYS_MRifle`
- `/Game/QuangPhan/N5_MWV/Meshes/Combines/Physic4Cloth/PHYS_MWV.PHYS_MWV`

### Blueprints (9)

- `/Game/QuangPhan/N5_MWV/Blueprints/Combines/BP_Kasqir_A.BP_Kasqir_A`
- `/Game/QuangPhan/N5_MWV/Blueprints/Combines/BP_Kasqir_B.BP_Kasqir_B`
- `/Game/QuangPhan/N5_MWV/Blueprints/Combines/BP_Kasqir_Weapon.BP_Kasqir_Weapon`
- `/Game/QuangPhan/N5_MWV/Blueprints/Combines/BP_N5Combine.BP_N5Combine`
- `/Game/QuangPhan/N5_MWV/Blueprints/Combines/BP_N5HumanMaster.BP_N5HumanMaster`
- `/Game/QuangPhan/N5_MWV/Blueprints/BP_N5Human_GameMode.BP_N5Human_GameMode`
- `/Game/QuangPhan/N5_MWV/Blueprints/Separates/BP_N5Seperate.BP_N5Seperate`
- `/Game/QuangPhan/N5_MWV/Blueprints/Separates/BP_SP_Kasqir_A.BP_SP_Kasqir_A`
- `/Game/QuangPhan/N5_MWV/Blueprints/Separates/BP_SP_Kasqir_B.BP_SP_Kasqir_B`

### Levels (2)

- `/Game/QuangPhan/N5_MWV/Maps/LightingMap.LightingMap`
- `/Game/QuangPhan/N5_MWV/Maps/Overview.Overview`

### Material instances (13)

- `/Game/QuangPhan/N5_MWV/Materials/Skins/SkinExamples/MI_BlendColorSkin.MI_BlendColorSkin` (of MI_KasqirSkin)
- `/Game/QuangPhan/N5_MWV/Materials/Skins/SkinExamples/MI_DirtSkin.MI_DirtSkin` (of MI_KasqirSkin)
- `/Game/QuangPhan/N5_MWV/Materials/Clothes/MI_Feathers.MI_Feathers` (of MI_Hair05Master)
- `/Game/QuangPhan/N5_MWV/Materials/Clothes/Examples/MI_Feathers1.MI_Feathers1` (of MI_Hair05Master)
- `/Game/QuangPhan/N5_MWV/Materials/Clothes/MI_FeathersWhite.MI_FeathersWhite` (of MI_Feathers)
- `/Game/QuangPhan/N5_MWV/Materials/Skins/MI_KasqirSkin.MI_KasqirSkin` (of MI_SkinMaster)
- `/Game/QuangPhan/N5_MWV/Materials/Clothes/MI_MWV.MI_MWV` (of M_ColorOpacityMasterVT_V2)
- `/Game/QuangPhan/N5_MWV/Materials/Clothes/Examples/MI_MWV1.MI_MWV1` (of M_ColorOpacityMasterVT_V2)
- `/Game/QuangPhan/N5_MWV/Materials/Clothes/Examples/MI_MWV2.MI_MWV2` (of M_ColorOpacityMasterVT_V2)
- `/Game/QuangPhan/N5_MWV/Materials/Clothes/Examples/MI_MWV3.MI_MWV3` (of M_ColorOpacityMasterVT_V2)
- `/Game/QuangPhan/N5_MWV/Materials/Clothes/MI_MWVWeapons.MI_MWVWeapons` (of M_ColorMasterVT_V2)
- `/Game/QuangPhan/N5_MWV/Materials/Skins/SkinExamples/MI_MakeUpSkin.MI_MakeUpSkin` (of MI_KasqirSkin)
- `/Game/QuangPhan/N5_MWV/Materials/Skins/MI_SkinMaster.MI_SkinMaster` (of M_SkinMasterVT_V2)

### Textures (25)

- `/Game/QuangPhan/N5_MWV/Textures/Feathes/T_FeatherWhite_BC.T_FeatherWhite_BC` (4096x4096)
- `/Game/QuangPhan/N5_MWV/Textures/Feathes/T_Feathers_AO.T_Feathers_AO` (4096x4096)
- `/Game/QuangPhan/N5_MWV/Textures/Feathes/T_Feathers_Alpha.T_Feathers_Alpha` (4096x4096)
- `/Game/QuangPhan/N5_MWV/Textures/Feathes/T_Feathers_BC.T_Feathers_BC` (4096x4096)
- `/Game/QuangPhan/N5_MWV/Textures/Feathes/T_Feathers_D.T_Feathers_D` (4096x4096)
- `/Game/QuangPhan/N5_MWV/Textures/Feathes/T_Feathers_DyeMask.T_Feathers_DyeMask` (4096x4096)
- `/Game/QuangPhan/N5_MWV/Textures/Feathes/T_Feathers_Flow.T_Feathers_Flow` (256x256)
- `/Game/QuangPhan/N5_MWV/Textures/Feathes/T_Feathers_ID.T_Feathers_ID` (4096x4096)
- `/Game/QuangPhan/N5_MWV/Textures/Feathes/T_Feathers_N.T_Feathers_N` (4096x4096)
- `/Game/QuangPhan/N5_MWV/Textures/Feathes/T_Feathers_Root.T_Feathers_Root` (4096x4096)
- `/Game/QuangPhan/N5_MWV/Textures/Skins/T_KasqirSkin_BC.T_KasqirSkin_BC` (4096x4096)
- `/Game/QuangPhan/N5_MWV/Textures/Skins/T_KasqirSkin_Dirt.T_KasqirSkin_Dirt` (4096x4096)
- `/Game/QuangPhan/N5_MWV/Textures/Skins/T_KasqirSkin_N.T_KasqirSkin_N` (4096x4096)
- `/Game/QuangPhan/N5_MWV/Textures/Skins/T_KasqirSkin_ORM.T_KasqirSkin_ORM` (4096x4096)
- `/Game/QuangPhan/N5_MWV/Textures/Skins/T_KasqirSkin_TattooMask.T_KasqirSkin_TattooMask` (4096x4096)
- `/Game/QuangPhan/N5_MWV/Textures/Clothes/T_MWVWeapons_BC.T_MWVWeapons_BC` (4096x4096)
- `/Game/QuangPhan/N5_MWV/Textures/Clothes/T_MWVWeapons_Dirt.T_MWVWeapons_Dirt` (4096x4096)
- `/Game/QuangPhan/N5_MWV/Textures/Clothes/T_MWVWeapons_M.T_MWVWeapons_M` (4096x4096)
- `/Game/QuangPhan/N5_MWV/Textures/Clothes/T_MWVWeapons_N.T_MWVWeapons_N` (4096x4096)
- `/Game/QuangPhan/N5_MWV/Textures/Clothes/T_MWVWeapons_ORM.T_MWVWeapons_ORM` (4096x4096)
- `/Game/QuangPhan/N5_MWV/Textures/Clothes/T_MWV_BC.T_MWV_BC` (4096x4096)
- `/Game/QuangPhan/N5_MWV/Textures/Clothes/T_MWV_Dirt.T_MWV_Dirt` (4096x4096)
- `/Game/QuangPhan/N5_MWV/Textures/Clothes/T_MWV_M.T_MWV_M` (4096x4096)
- `/Game/QuangPhan/N5_MWV/Textures/Clothes/T_MWV_N.T_MWV_N` (4096x4096)
- `/Game/QuangPhan/N5_MWV/Textures/Clothes/T_MWV_ORM.T_MWV_ORM` (4096x4096)

## N5 shared

### Skeletal meshes

| Name | What it is | Vertices | Sections | Detail levels | Face shapes | Skeleton | Path |
|---|---|---|---|---|---|---|---|
| SK_N5Female | skeletal mesh | 14778 | 5 | 1 | 78 | SK_N5Human_Skeleton | `/Game/QuangPhan/Common/Meshes/SK_N5Female.SK_N5Female` |
| SK_N5ProxyMesh | invisible stand-in the pack uses to drive cloth | 1045 | 1 | 1 |  | SK_N5Human_Skeleton | `/Game/QuangPhan/Common/Meshes/SK_N5ProxyMesh.SK_N5ProxyMesh` |

### Skeletons (1)

- `/Game/QuangPhan/Common/Meshes/SK_N5Human_Skeleton.SK_N5Human_Skeleton` (91 bones)

### Physics assets (1)

- `/Game/QuangPhan/Common/Meshes/PHYS_N5Human.PHYS_N5Human`

### IK rigs (1)

- `/Game/QuangPhan/Common/Rigs/IK_N5Human.IK_N5Human`

### Retargeters (1)

- `/Game/QuangPhan/Common/Rigs/RTG_N5Human.RTG_N5Human`

### Static meshes (4)

- `/Game/QuangPhan/Common/Props/Floors/SM_HalfSphere.SM_HalfSphere`
- `/Game/QuangPhan/Common/Props/Floors/SM_N5BevelBox.SM_N5BevelBox`
- `/Game/QuangPhan/Common/Props/Floors/SM_N5Floor_mid.SM_N5Floor_mid`
- `/Game/QuangPhan/Common/Props/Floors/SM_N5Floor_side.SM_N5Floor_side`

### Materials (14)

- `/Game/QuangPhan/Common/Materials/MaterialMasters/Clothing/M_ColorMasterVT_V2.M_ColorMasterVT_V2`
- `/Game/QuangPhan/Common/Materials/MaterialMasters/Clothing/M_ColorOpacityMasterVT_V2.M_ColorOpacityMasterVT_V2`
- `/Game/QuangPhan/Common/Materials/MaterialMasters/Clothing/M_ColorTranslucentMasterVT_V2.M_ColorTranslucentMasterVT_V2`
- `/Game/QuangPhan/Common/Props/Materials/Floors/M_Emissive_Master.M_Emissive_Master`
- `/Game/QuangPhan/Common/Materials/MaterialMasters/Effects/M_Energy_V2.M_Energy_V2`
- `/Game/QuangPhan/Common/Materials/MaterialMasters/Eyes/M_EyeMaster_V2.M_EyeMaster_V2`
- `/Game/QuangPhan/Common/Materials/MaterialMasters/Hair/M_Eyelash_V2.M_Eyelash_V2`
- `/Game/QuangPhan/Common/Props/Materials/Floors/M_FloorColorMaster.M_FloorColorMaster`
- `/Game/QuangPhan/Common/Materials/MaterialMasters/Eyes/M_GlassMaster_V2.M_GlassMaster_V2`
- `/Game/QuangPhan/Common/Materials/MaterialMasters/Hair/M_HairMaster_V2.M_HairMaster_V2`
- `/Game/QuangPhan/Common/Props/Materials/Floors/M_Opacity_Master.M_Opacity_Master`
- `/Game/QuangPhan/Common/Props/Materials/Floors/M_ProcGrid.M_ProcGrid`
- `/Game/QuangPhan/Common/Materials/MaterialMasters/Skin/M_SkinMasterVT_V2.M_SkinMasterVT_V2`
- `/Game/QuangPhan/Common/Props/Materials/Floors/M_WF_Master.M_WF_Master`

### Material instances (34)

- `/Game/QuangPhan/Common/Materials/CommonMaterials/MI_EnergyA.MI_EnergyA` (of M_Energy_V2)
- `/Game/QuangPhan/Common/Materials/CommonMaterials/MI_EnergyB.MI_EnergyB` (of MI_EnergyA)
- `/Game/QuangPhan/Common/Materials/CommonMaterials/MI_EnergyC.MI_EnergyC` (of MI_EnergyA)
- `/Game/QuangPhan/Common/Materials/CommonMaterials/MI_GlassDirt_VT.MI_GlassDirt_VT` (of M_ColorTranslucentMasterVT_V2)
- `/Game/QuangPhan/Common/Materials/CommonMaterials/MI_Glass_VT.MI_Glass_VT` (of M_GlassMaster_V2)
- `/Game/QuangPhan/Common/Materials/CommonMaterials/MI_Hair05.MI_Hair05` (of MI_Hair05Master)
- `/Game/QuangPhan/Common/Materials/CommonMaterials/MI_Hair05Dyeing_A.MI_Hair05Dyeing_A` (of MI_Hair05Dyeing_Master)
- `/Game/QuangPhan/Common/Materials/CommonMaterials/MI_Hair05Dyeing_B.MI_Hair05Dyeing_B` (of MI_Hair05Dyeing_A)
- `/Game/QuangPhan/Common/Materials/CommonMaterials/MI_Hair05Dyeing_Master.MI_Hair05Dyeing_Master` (of MI_Hair05Master)
- `/Game/QuangPhan/Common/Materials/CommonMaterials/MI_Hair05Master.MI_Hair05Master` (of M_HairMaster_V2)
- `/Game/QuangPhan/Common/Materials/CommonMaterials/MI_Hair05White.MI_Hair05White` (of MI_Hair05)
- `/Game/QuangPhan/Common/Materials/CommonMaterials/MI_Hair05_Blode.MI_Hair05_Blode` (of MI_Hair05)
- `/Game/QuangPhan/Common/Materials/CommonMaterials/MI_Hair05_Highlight.MI_Hair05_Highlight` (of MI_Hair05Master)
- `/Game/QuangPhan/Common/Materials/CommonMaterials/MI_N5Bikini_VT.MI_N5Bikini_VT` (of M_ColorMasterVT_V2)
- `/Game/QuangPhan/Common/Props/Materials/Floors/MI_N5DarkColor.MI_N5DarkColor` (of M_FloorColorMaster)
- `/Game/QuangPhan/Common/Props/Materials/Floors/MI_N5DarkGrayColor.MI_N5DarkGrayColor` (of M_FloorColorMaster)
- `/Game/QuangPhan/Common/Materials/CommonMaterials/MI_N5Eyes.MI_N5Eyes` (of M_EyeMaster_V2)
- `/Game/QuangPhan/Common/Materials/CommonMaterials/MI_N5EyesBlendColor.MI_N5EyesBlendColor` (of MI_N5Eyes)
- `/Game/QuangPhan/Common/Materials/CommonMaterials/MI_N5EyesDemon.MI_N5EyesDemon` (of MI_N5Eyes)
- `/Game/QuangPhan/Common/Materials/CommonMaterials/MI_N5EyesEmissiveBoost.MI_N5EyesEmissiveBoost` (of MI_N5Eyes)
- `/Game/QuangPhan/Common/Materials/CommonMaterials/MI_N5Eyes_Blue.MI_N5Eyes_Blue` (of M_EyeMaster_V2)
- `/Game/QuangPhan/Common/Materials/CommonMaterials/MI_N5Eyeslash.MI_N5Eyeslash` (of M_Eyelash_V2)
- `/Game/QuangPhan/Common/Materials/CommonMaterials/MI_N5Eyeslash_02.MI_N5Eyeslash_02` (of M_Eyelash_V2)
- `/Game/QuangPhan/Common/Props/Materials/Floors/MI_N5GrayColor.MI_N5GrayColor` (of M_FloorColorMaster)
- `/Game/QuangPhan/Common/Materials/CommonMaterials/MI_N5Teeth.MI_N5Teeth` (of M_ColorMasterVT_V2)
- `/Game/QuangPhan/Common/Materials/CommonMaterials/MI_N5Underwear_VT.MI_N5Underwear_VT` (of M_ColorMasterVT_V2)
- `/Game/QuangPhan/Common/Props/Materials/Floors/MI_Opacity0.MI_Opacity0` (of M_Opacity_Master)
- `/Game/QuangPhan/Common/Props/Materials/Floors/MI_ProcGrid_Gray.MI_ProcGrid_Gray` (of M_ProcGrid)
- `/Game/QuangPhan/Common/Props/Materials/Floors/MI_ProcGrid_GrayBlack.MI_ProcGrid_GrayBlack` (of M_ProcGrid)
- `/Game/QuangPhan/Common/Props/Materials/Floors/MI_ProcGrid_GrayDark.MI_ProcGrid_GrayDark` (of M_ProcGrid)
- `/Game/QuangPhan/Common/Props/Materials/Floors/MI_RedColor.MI_RedColor` (of M_FloorColorMaster)
- `/Game/QuangPhan/Common/Props/Materials/Floors/MI_WhiteColor.MI_WhiteColor` (of M_FloorColorMaster)
- `/Game/QuangPhan/Common/Props/Materials/Floors/MI_Wireframe.MI_Wireframe` (of M_WF_Master)
- `/Game/QuangPhan/Common/Props/Materials/Floors/M_Emissive.M_Emissive` (of M_Emissive_Master)

### Textures (67)

- `/Game/QuangPhan/Common/Textures/Utility/T_Black_BC.T_Black_BC` (1024x1024)
- `/Game/QuangPhan/Common/Textures/Utility/T_CloudPattern_BC.T_CloudPattern_BC` (2048x2048)
- `/Game/QuangPhan/Common/Textures/Utility/T_Cyber_Head_AMS_VT.T_Cyber_Head_AMS_VT` (2048x2048)
- `/Game/QuangPhan/Common/Textures/Eyes/T_EyeMidPlaneDisp_Ex_M.T_EyeMidPlaneDisp_Ex_M` (1024x1024)
- `/Game/QuangPhan/Common/Textures/Eyes/T_EyeSclera_BC.T_EyeSclera_BC` (2048x2048)
- `/Game/QuangPhan/Common/Textures/Eyes/T_Eye_Wet_N.T_Eye_Wet_N` (1024x1024)
- `/Game/QuangPhan/Common/Textures/Eyes/T_EyesIris_M.T_EyesIris_M` (1024x1024)
- `/Game/QuangPhan/Common/Textures/Skin/T_Female_BC.T_Female_BC` (2048x2048)
- `/Game/QuangPhan/Common/Textures/Skin/T_Female_Dirt.T_Female_Dirt` (2048x2048)
- `/Game/QuangPhan/Common/Textures/Skin/T_Female_M.T_Female_M` (2048x2048)
- `/Game/QuangPhan/Common/Textures/Skin/T_Female_N.T_Female_N` (2048x2048)
- `/Game/QuangPhan/Common/Textures/Skin/T_Female_ORM.T_Female_ORM` (2048x2048)
- `/Game/QuangPhan/Common/Textures/Skin/T_Female_TattooMask.T_Female_TattooMask` (2048x2048)
- `/Game/QuangPhan/Common/Textures/Utility/T_GridChecker_A.T_GridChecker_A` (512x512)
- `/Game/QuangPhan/Common/Textures/Hair05/T_Hair05White_BC.T_Hair05White_BC` (4096x4096)
- `/Game/QuangPhan/Common/Textures/Hair05/T_Hair05_AO.T_Hair05_AO` (4096x4096)
- `/Game/QuangPhan/Common/Textures/Hair05/T_Hair05_Alpha.T_Hair05_Alpha` (4096x4096)
- `/Game/QuangPhan/Common/Textures/Hair05/T_Hair05_BC.T_Hair05_BC` (4096x4096)
- `/Game/QuangPhan/Common/Textures/Hair05/T_Hair05_D.T_Hair05_D` (4096x4096)
- `/Game/QuangPhan/Common/Textures/Hair05/T_Hair05_DyeMask.T_Hair05_DyeMask` (4096x4096)
- `/Game/QuangPhan/Common/Textures/Hair05/T_Hair05_Flow.T_Hair05_Flow` (256x256)
- `/Game/QuangPhan/Common/Textures/Hair05/T_Hair05_ID.T_Hair05_ID` (4096x4096)
- `/Game/QuangPhan/Common/Textures/Hair05/T_Hair05_N.T_Hair05_N` (4096x4096)
- `/Game/QuangPhan/Common/Textures/Hair05/T_Hair05_Root.T_Hair05_Root` (4096x4096)
- `/Game/QuangPhan/Common/Textures/Skin/T_HumanSkinPores_N.T_HumanSkinPores_N` (2048x2048)
- `/Game/QuangPhan/Common/Textures/Skin/T_HumanSkinPores_S.T_HumanSkinPores_S` (2048x2048)
- `/Game/QuangPhan/Common/Textures/Eyes/T_Iris2_N.T_Iris2_N` (1024x1024)
- `/Game/QuangPhan/Common/Textures/Eyes/T_IrisBlue_BC.T_IrisBlue_BC` (2048x2048)
- `/Game/QuangPhan/Common/Textures/Eyes/T_Iris_BC.T_Iris_BC` (2048x2048)
- `/Game/QuangPhan/Common/Textures/Eyes/T_Iris_N.T_Iris_N` (512x512)
- `/Game/QuangPhan/Common/Textures/Skin/T_Male_M.T_Male_M` (2048x2048)
- `/Game/QuangPhan/Common/Textures/UnderWear/T_N5Bikini_BC.T_N5Bikini_BC` (2048x2048)
- `/Game/QuangPhan/Common/Textures/UnderWear/T_N5Bikini_Dirt.T_N5Bikini_Dirt` (2048x2048)
- `/Game/QuangPhan/Common/Textures/UnderWear/T_N5Bikini_M.T_N5Bikini_M` (2048x2048)
- `/Game/QuangPhan/Common/Textures/UnderWear/T_N5Bikini_N.T_N5Bikini_N` (2048x2048)
- `/Game/QuangPhan/Common/Textures/UnderWear/T_N5Bikini_ORM.T_N5Bikini_ORM` (2048x2048)
- `/Game/QuangPhan/Common/Textures/N5Eyelashes/T_N5Eyeslash02_BC.T_N5Eyeslash02_BC` (2048x2048)
- `/Game/QuangPhan/Common/Textures/N5Eyelashes/T_N5Eyeslash_BC.T_N5Eyeslash_BC` (2048x2048)
- `/Game/QuangPhan/Common/Textures/N5Eyelashes/T_N5Eyeslash_M.T_N5Eyeslash_M` (2048x2048)
- `/Game/QuangPhan/Common/Textures/N5Eyelashes/T_N5Eyeslash_N.T_N5Eyeslash_N` (2048x2048)
- `/Game/QuangPhan/Common/Textures/N5Eyelashes/T_N5Eyeslash_ORM.T_N5Eyeslash_ORM` (2048x2048)
- `/Game/QuangPhan/Common/Textures/Teeth/T_N5Teeth_BC.T_N5Teeth_BC` (2048x2048)
- `/Game/QuangPhan/Common/Textures/Teeth/T_N5Teeth_Dirt.T_N5Teeth_Dirt` (2048x2048)
- `/Game/QuangPhan/Common/Textures/Teeth/T_N5Teeth_M.T_N5Teeth_M` (2048x2048)
- `/Game/QuangPhan/Common/Textures/Teeth/T_N5Teeth_N.T_N5Teeth_N` (2048x2048)
- `/Game/QuangPhan/Common/Textures/Teeth/T_N5Teeth_ORM.T_N5Teeth_ORM` (2048x2048)
- `/Game/QuangPhan/Common/Textures/Teeth/T_N5Teeth_SSSMask.T_N5Teeth_SSSMask` (2048x2048)
- `/Game/QuangPhan/Common/Props/Textures/Tutorials/T_N5Tutorial_01.T_N5Tutorial_01` (1920x1080)
- `/Game/QuangPhan/Common/Props/Textures/Tutorials/T_N5Tutorial_02.T_N5Tutorial_02` (1920x1080)
- `/Game/QuangPhan/Common/Textures/UnderWear/T_N5Underwear_BC.T_N5Underwear_BC` (2048x2048)
- `/Game/QuangPhan/Common/Textures/UnderWear/T_N5Underwear_Dirt.T_N5Underwear_Dirt` (2048x2048)
- `/Game/QuangPhan/Common/Textures/UnderWear/T_N5Underwear_M.T_N5Underwear_M` (2048x2048)
- `/Game/QuangPhan/Common/Textures/UnderWear/T_N5Underwear_N.T_N5Underwear_N` (2048x2048)
- `/Game/QuangPhan/Common/Textures/UnderWear/T_N5Underwear_ORM.T_N5Underwear_ORM` (2048x2048)
- `/Game/QuangPhan/Common/Textures/Utility/T_Noise_BC.T_Noise_BC` (2048x2048)
- `/Game/QuangPhan/Common/Textures/Eyes/T_Noise_N.T_Noise_N` (1024x1024)
- `/Game/QuangPhan/Common/Textures/Utility/T_OxideScale_Mask.T_OxideScale_Mask` (1024x1024)
- `/Game/QuangPhan/Common/Textures/Utility/T_PatternA_BC.T_PatternA_BC` (2048x2048)
- `/Game/QuangPhan/Common/Textures/Skin/T_RoughnessMod_R.T_RoughnessMod_R` (2048x2048)
- `/Game/QuangPhan/Common/Textures/Utility/T_SymbolAtlas_BC.T_SymbolAtlas_BC` (2048x2048)
- `/Game/QuangPhan/Common/Textures/Utility/T_TextureSample1_BC.T_TextureSample1_BC` (2048x2048)
- `/Game/QuangPhan/Common/Textures/Utility/T_TextureSample2_BC.T_TextureSample2_BC` (2048x2048)
- `/Game/QuangPhan/Common/Textures/Utility/T_TextureSample3_BC.T_TextureSample3_BC` (2048x2048)
- `/Game/QuangPhan/Common/Textures/Utility/T_TextureSample4_BC.T_TextureSample4_BC` (2048x2048)
- `/Game/QuangPhan/Common/Textures/Utility/T_TextureSample5_BC.T_TextureSample5_BC` (1024x1024)
- `/Game/QuangPhan/Common/Textures/Utility/T_TextureSample6_BC.T_TextureSample6_BC` (1024x1024)
- `/Game/QuangPhan/Common/Textures/Utility/T_White_BC.T_White_BC` (1024x1024)

## N5 demo

### Animations (10)

- `/Game/QuangPhan/Demo/RetargetedFromUE5Mannequin/Anim_MFIdle.Anim_MFIdle` (4.33 s)
- `/Game/QuangPhan/Demo/RetargetedFromUE5Mannequin/Anim_MF_RunFwd.Anim_MF_RunFwd` (1.77 s)
- `/Game/QuangPhan/Demo/RetargetedFromUE5Mannequin/Anim_MF_WalkFwd.Anim_MF_WalkFwd` (1.87 s)
- `/Game/QuangPhan/Demo/RetargetedFromUE5Mannequin/Anim_MM_FallLoop.Anim_MM_FallLoop` (3.00 s)
- `/Game/QuangPhan/Demo/RetargetedFromUE5Mannequin/Anim_MM_Idle.Anim_MM_Idle` (7.57 s)
- `/Game/QuangPhan/Demo/RetargetedFromUE5Mannequin/Anim_MM_Jump.Anim_MM_Jump` (0.87 s)
- `/Game/QuangPhan/Demo/RetargetedFromUE5Mannequin/Anim_MM_Land.Anim_MM_Land` (0.87 s)
- `/Game/QuangPhan/Demo/RetargetedFromUE5Mannequin/Anim_MM_RunFwd.Anim_MM_RunFwd` (1.90 s)
- `/Game/QuangPhan/Demo/RetargetedFromUE5Mannequin/Anim_MM_WalkFwd.Anim_MM_WalkFwd` (2.73 s)
- `/Game/QuangPhan/Demo/RetargetedFromUE5Mannequin/Anim_MM_WalkInPlace.Anim_MM_WalkInPlace` (2.73 s)

### Animation blueprints (5)

- `/Game/QuangPhan/Demo/RetargetedFromUE5Mannequin/ABP_N5Female.ABP_N5Female`
- `/Game/QuangPhan/Demo/RetargetedFromUE5Mannequin/ABP_N5Female_HighHeel.ABP_N5Female_HighHeel`
- `/Game/QuangPhan/Demo/RetargetedFromUE5Mannequin/ABP_N5Female_Shoes.ABP_N5Female_Shoes`
- `/Game/QuangPhan/Demo/RetargetedFromUE5Mannequin/ABP_N5Male.ABP_N5Male`
- `/Game/QuangPhan/Demo/RetargetedFromUE5Mannequin/ABP_N5MaleShoes.ABP_N5MaleShoes`

## Older Linhi (looked at for reuse)

### Skeletal meshes (32)

- `/Game/Linhi/Meshes/Weapons/SK_Axe.SK_Axe`
- `/Game/Linhi/Meshes/LinhiCharacters/Separates/Shoes/SK_Boots.SK_Boots`
- `/Game/Linhi/Meshes/LinhiCharacters/Separates/BotBodies/SK_BotBodyA.SK_BotBodyA`
- `/Game/Linhi/Meshes/LinhiCharacters/Separates/BotBodies/SK_BotBodyB.SK_BotBodyB`
- `/Game/Linhi/Meshes/LinhiCharacters/Separates/BotBodies/SK_BotBodyB1.SK_BotBodyB1`
- `/Game/Linhi/Meshes/LinhiCharacters/Separates/BotBodies/SK_BotBodyB2.SK_BotBodyB2`
- `/Game/Linhi/Meshes/LinhiCharacters/Separates/BotBodies/SK_BotBodyC.SK_BotBodyC`
- `/Game/Linhi/Meshes/LinhiCharacters/Separates/Shoes/SK_Feet.SK_Feet`
- `/Game/Linhi/Meshes/LinhiCharacters/Separates/Hands/SK_Gauntlet_L.SK_Gauntlet_L`
- `/Game/Linhi/Meshes/LinhiCharacters/Separates/Hands/SK_Gauntlet_R.SK_Gauntlet_R`
- `/Game/Linhi/Meshes/LinhiCharacters/Separates/Hairs/SK_Hair4HatA.SK_Hair4HatA`
- `/Game/Linhi/Meshes/LinhiCharacters/Separates/Hairs/SK_HairA.SK_HairA`
- `/Game/Linhi/Meshes/LinhiCharacters/Separates/Hands/SK_Hand_L.SK_Hand_L`
- `/Game/Linhi/Meshes/LinhiCharacters/Separates/Hands/SK_Hand_R.SK_Hand_R`
- `/Game/Linhi/Meshes/LinhiCharacters/Separates/Heads/SK_HeadA.SK_HeadA`
- `/Game/Linhi/Meshes/LinhiCharacters/Separates/Heads/SK_HeadA1.SK_HeadA1`
- `/Game/Linhi/Meshes/LinhiCharacters/Separates/Heads/SK_HeadA2.SK_HeadA2`
- `/Game/Linhi/Meshes/LinhiCharacters/Combines/SK_LinhiA.SK_LinhiA`
- `/Game/Linhi/Meshes/LinhiCharacters/Combines/SK_LinhiB.SK_LinhiB`
- `/Game/Linhi/Meshes/LinhiCharacters/Combines/SK_LinhiB_Dirt.SK_LinhiB_Dirt`
- `/Game/Linhi/Meshes/LinhiCharacters/Combines/SK_LinhiC.SK_LinhiC`
- `/Game/Linhi/Meshes/LinhiCharacters/Separates/Acessories/SK_PelvisBelt.SK_PelvisBelt`
- `/Game/Linhi/Meshes/LinhiCharacters/Separates/Acessories/SK_PelvisBelt_Dirt.SK_PelvisBelt_Dirt`
- `/Game/Linhi/Meshes/LinhiCharacters/Separates/Hats/SK_SmallHat.SK_SmallHat`
- `/Game/Linhi/Meshes/Weapons/SK_Spear.SK_Spear`
- `/Game/Linhi/Meshes/LinhiCharacters/Separates/TopBodies/SK_TopBodyA.SK_TopBodyA`
- `/Game/Linhi/Meshes/LinhiCharacters/Separates/TopBodies/SK_TopBodyB.SK_TopBodyB`
- `/Game/Linhi/Meshes/LinhiCharacters/Separates/TopBodies/SK_TopBodyB1.SK_TopBodyB1`
- `/Game/Linhi/Meshes/LinhiCharacters/Separates/TopBodies/SK_TopBodyB2.SK_TopBodyB2`
- `/Game/Linhi/Meshes/LinhiCharacters/Separates/TopBodies/SK_TopBodyC.SK_TopBodyC`
- `/Game/Linhi/Meshes/LinhiCharacters/Separates/Hats/SK_WarBonnet.SK_WarBonnet`
- `/Game/Linhi/Meshes/LinhiCharacters/Separates/Hats/SK_WarBonnet_Dirt.SK_WarBonnet_Dirt`

### Skeletons (4)

- `/Game/Linhi/Meshes/Weapons/SK_Axe_Skeleton.SK_Axe_Skeleton` (1 bones)
- `/Game/Linhi/Meshes/LinhiCharacters/Combines/SK_Linhi_Skeleton.SK_Linhi_Skeleton` (97 bones)
- `/Game/Linhi/Meshes/LinhiCharacters/Separates/Hats/SK_SmallHat_Skeleton.SK_SmallHat_Skeleton` (1 bones)
- `/Game/Linhi/Meshes/LinhiCharacters/Separates/Hats/SK_WarBonnet_Skeleton.SK_WarBonnet_Skeleton` (4 bones)

### Animations (122)

- `/Game/Linhi/Animations/RootMotion/DualAxe/Anim_DAxeJump_End.Anim_DAxeJump_End`
- `/Game/Linhi/Animations/RootMotion/DualAxe/Anim_DAxeJump_Loop.Anim_DAxeJump_Loop`
- `/Game/Linhi/Animations/RootMotion/DualAxe/Anim_DAxeJump_Start.Anim_DAxeJump_Start`
- `/Game/Linhi/Animations/RootMotion/DualAxe/Anim_DAxeRoll_Bwd.Anim_DAxeRoll_Bwd`
- `/Game/Linhi/Animations/RootMotion/DualAxe/Anim_DAxeRoll_Fwd.Anim_DAxeRoll_Fwd`
- `/Game/Linhi/Animations/RootMotion/DualAxe/Anim_DAxeRoll_Lt.Anim_DAxeRoll_Lt`
- `/Game/Linhi/Animations/RootMotion/DualAxe/Anim_DAxeRoll_Rt.Anim_DAxeRoll_Rt`
- `/Game/Linhi/Animations/RootMotion/DualAxe/Anim_DAxeStrafe_Bwd.Anim_DAxeStrafe_Bwd`
- `/Game/Linhi/Animations/RootMotion/DualAxe/Anim_DAxeStrafe_Fwd.Anim_DAxeStrafe_Fwd`
- `/Game/Linhi/Animations/RootMotion/DualAxe/Anim_DAxeStrafe_Lt.Anim_DAxeStrafe_Lt`
- `/Game/Linhi/Animations/RootMotion/DualAxe/Anim_DAxeStrafe_Lt135.Anim_DAxeStrafe_Lt135`
- `/Game/Linhi/Animations/RootMotion/DualAxe/Anim_DAxeStrafe_Lt45.Anim_DAxeStrafe_Lt45`
- `/Game/Linhi/Animations/RootMotion/DualAxe/Anim_DAxeStrafe_Rt.Anim_DAxeStrafe_Rt`
- `/Game/Linhi/Animations/RootMotion/DualAxe/Anim_DAxeStrafe_Rt135.Anim_DAxeStrafe_Rt135`
- `/Game/Linhi/Animations/RootMotion/DualAxe/Anim_DAxeStrafe_Rt45.Anim_DAxeStrafe_Rt45`
- `/Game/Linhi/Animations/RootMotion/DualAxe/Anim_DAxeWalk_Bwd.Anim_DAxeWalk_Bwd`
- `/Game/Linhi/Animations/RootMotion/DualAxe/Anim_DAxeWalk_Fwd1.Anim_DAxeWalk_Fwd1`
- `/Game/Linhi/Animations/RootMotion/DualAxe/Anim_DAxeWalk_Fwd2.Anim_DAxeWalk_Fwd2`
- `/Game/Linhi/Animations/RootMotion/DualAxe/Anim_DAxe_Attack1.Anim_DAxe_Attack1`
- `/Game/Linhi/Animations/RootMotion/DualAxe/Anim_DAxe_Attack2.Anim_DAxe_Attack2`
- `/Game/Linhi/Animations/RootMotion/DualAxe/Anim_DAxe_Attack3.Anim_DAxe_Attack3`
- `/Game/Linhi/Animations/RootMotion/DualAxe/Anim_DAxe_Attack4.Anim_DAxe_Attack4`
- `/Game/Linhi/Animations/RootMotion/DualAxe/Anim_DAxe_Attack5.Anim_DAxe_Attack5`
- `/Game/Linhi/Animations/RootMotion/DualAxe/Anim_DAxe_Block.Anim_DAxe_Block`
- `/Game/Linhi/Animations/RootMotion/DualAxe/Anim_DAxe_BlockAim.Anim_DAxe_BlockAim`
- `/Game/Linhi/Animations/RootMotion/DualAxe/Anim_DAxe_Dame1.Anim_DAxe_Dame1`
- `/Game/Linhi/Animations/RootMotion/DualAxe/Anim_DAxe_Dame2.Anim_DAxe_Dame2`
- `/Game/Linhi/Animations/RootMotion/DualAxe/Anim_DAxe_Equip.Anim_DAxe_Equip`
- `/Game/Linhi/Animations/RootMotion/DualAxe/Anim_DAxe_Idle.Anim_DAxe_Idle`
- `/Game/Linhi/Animations/RootMotion/DualAxe/Anim_DAxe_Run.Anim_DAxe_Run`
- `/Game/Linhi/Animations/RootMotion/DualAxe/Anim_DAxe_ShortAttack1.Anim_DAxe_ShortAttack1`
- `/Game/Linhi/Animations/RootMotion/DualAxe/Anim_DAxe_ShortAttack2.Anim_DAxe_ShortAttack2`
- `/Game/Linhi/Animations/RootMotion/DualAxe/Anim_DAxe_ShortAttack3.Anim_DAxe_ShortAttack3`
- `/Game/Linhi/Animations/RootMotion/DualAxe/Anim_DAxe_ShortAttack4.Anim_DAxe_ShortAttack4`
- `/Game/Linhi/Animations/RootMotion/DualAxe/Anim_DAxe_ShortAttack5.Anim_DAxe_ShortAttack5`
- `/Game/Linhi/Animations/RootMotion/DualAxe/Anim_DAxe_UnEquip.Anim_DAxe_UnEquip`
- `/Game/Linhi/Animations/In-Place/Expression/Anim_Epression_Angry.Anim_Epression_Angry`
- `/Game/Linhi/Animations/In-Place/Expression/Anim_Epression_Blink.Anim_Epression_Blink`
- `/Game/Linhi/Animations/In-Place/Expression/Anim_Epression_BrownCenter_Dn.Anim_Epression_BrownCenter_Dn`
- `/Game/Linhi/Animations/In-Place/Expression/Anim_Epression_BrownCenter_Up.Anim_Epression_BrownCenter_Up`
- `/Game/Linhi/Animations/In-Place/Expression/Anim_Epression_BrownOutter_Dn.Anim_Epression_BrownOutter_Dn`
- `/Game/Linhi/Animations/In-Place/Expression/Anim_Epression_BrownOutter_Up.Anim_Epression_BrownOutter_Up`
- `/Game/Linhi/Animations/In-Place/Expression/Anim_Epression_SayLarge.Anim_Epression_SayLarge`
- `/Game/Linhi/Animations/In-Place/Expression/Anim_Epression_SayMedium.Anim_Epression_SayMedium`
- `/Game/Linhi/Animations/In-Place/Expression/Anim_Epression_SaySmall.Anim_Epression_SaySmall`
- `/Game/Linhi/Animations/In-Place/Expression/Anim_Epression_Smile.Anim_Epression_Smile`
- `/Game/Linhi/Animations/In-Place/Expression/Anim_Epression_Surprise.Anim_Epression_Surprise`
- `/Game/Linhi/Animations/In-Place/Expression/Anim_Epression_Zero.Anim_Epression_Zero`
- `/Game/Linhi/Animations/In-Place/MoveBasic/Anim_Idle.Anim_Idle`
- `/Game/Linhi/Animations/RootMotion/Swimming/Anim_Idle2Swim.Anim_Idle2Swim`
- `/Game/Linhi/Animations/In-Place/MoveBasic/Anim_Jump_End.Anim_Jump_End`
- `/Game/Linhi/Animations/In-Place/MoveBasic/Anim_Jump_Loop.Anim_Jump_Loop`
- `/Game/Linhi/Animations/In-Place/MoveBasic/Anim_Jump_Start.Anim_Jump_Start`
- `/Game/Linhi/Animations/In-Place/Lipsync/Anim_Lipsync_AI.Anim_Lipsync_AI`
- `/Game/Linhi/Animations/In-Place/Lipsync/Anim_LipSync_CDGK.Anim_Lipsync_CDGK`
- `/Game/Linhi/Animations/In-Place/Lipsync/Anim_LipSync_E.Anim_Lipsync_E`
- `/Game/Linhi/Animations/In-Place/Lipsync/Anim_LipSync_FV.Anim_Lipsync_FV`
- `/Game/Linhi/Animations/In-Place/Lipsync/Anim_LipSync_L.Anim_Lipsync_L`
- `/Game/Linhi/Animations/In-Place/Lipsync/Anim_LipSync_MBP.Anim_Lipsync_MBP`
- `/Game/Linhi/Animations/In-Place/Lipsync/Anim_LipSync_O.Anim_Lipsync_O`
- `/Game/Linhi/Animations/In-Place/Lipsync/Anim_LipSync_U.Anim_Lipsync_U`
- `/Game/Linhi/Animations/In-Place/Lipsync/Anim_LipSync_W.Anim_Lipsync_W`
- `/Game/Linhi/Animations/In-Place/OnHorse/Anim_OH_BowAim.Anim_OH_BowAim`
- `/Game/Linhi/Animations/In-Place/OnHorse/Anim_OH_BowShot.Anim_OH_BowShot`
- `/Game/Linhi/Animations/In-Place/OnHorse/Anim_OH_Death.Anim_OH_Death`
- `/Game/Linhi/Animations/In-Place/OnHorse/Anim_OH_Idle.Anim_OH_Idle`
- `/Game/Linhi/Animations/In-Place/OnHorse/Anim_OH_JumpEnd.Anim_OH_JumpEnd`
- `/Game/Linhi/Animations/In-Place/OnHorse/Anim_OH_JumpLoop.Anim_OH_JumpLoop`
- `/Game/Linhi/Animations/In-Place/OnHorse/Anim_OH_JumpStart.Anim_OH_JumpStart`
- `/Game/Linhi/Animations/In-Place/OnHorse/Anim_OH_Mounting.Anim_OH_Mounting`
- `/Game/Linhi/Animations/In-Place/OnHorse/Anim_OH_Rear.Anim_OH_Rear`
- `/Game/Linhi/Animations/In-Place/OnHorse/Anim_OH_Run.Anim_OH_Run`
- `/Game/Linhi/Animations/In-Place/OnHorse/Anim_OH_RunTurnL.Anim_OH_RunTurnL`
- `/Game/Linhi/Animations/In-Place/OnHorse/Anim_OH_RunTurnR.Anim_OH_RunTurnR`
- `/Game/Linhi/Animations/In-Place/OnHorse/Anim_OH_Trot.Anim_OH_Trot`
- `/Game/Linhi/Animations/In-Place/OnHorse/Anim_OH_UnMounting.Anim_OH_UnMounting`
- `/Game/Linhi/Animations/In-Place/OnHorse/Anim_OH_WalkFwd.Anim_OH_WalkFwd`
- `/Game/Linhi/Animations/In-Place/OnHorse/Anim_OH_WalkTurnL.Anim_OH_WalkTurnL`
- `/Game/Linhi/Animations/In-Place/OnHorse/Anim_OH_WalkTurnR.Anim_OH_WalkTurnR`
- `/Game/Linhi/Animations/In-Place/MoveBasic/Anim_Run.Anim_Run`
- `/Game/Linhi/Animations/RootMotion/Spears/Anim_SpearBlock.Anim_SpearBlock`
- `/Game/Linhi/Animations/RootMotion/Spears/Anim_SpearBlock_Aim.Anim_SpearBlock_Aim`
- `/Game/Linhi/Animations/RootMotion/Spears/Anim_SpearDame_01.Anim_SpearDame_01`
- `/Game/Linhi/Animations/RootMotion/Spears/Anim_SpearDame_02.Anim_SpearDame_02`
- `/Game/Linhi/Animations/RootMotion/Spears/Anim_SpearDeath.Anim_SpearDeath`
- `/Game/Linhi/Animations/RootMotion/Spears/Anim_SpearEquip.Anim_SpearEquip`
- `/Game/Linhi/Animations/RootMotion/Spears/Anim_SpearRoll_Bwd.Anim_SpearRoll_Bwd`
- `/Game/Linhi/Animations/RootMotion/Spears/Anim_SpearRoll_Fwd.Anim_SpearRoll_Fwd`
- `/Game/Linhi/Animations/RootMotion/Spears/Anim_SpearRoll_L.Anim_SpearRoll_L`
- `/Game/Linhi/Animations/RootMotion/Spears/Anim_SpearRoll_R.Anim_SpearRoll_R`
- `/Game/Linhi/Animations/RootMotion/Spears/Anim_SpearStrafe_Bwd.Anim_SpearStrafe_Bwd`
- `/Game/Linhi/Animations/RootMotion/Spears/Anim_SpearStrafe_Fwd.Anim_SpearStrafe_Fwd`
- `/Game/Linhi/Animations/RootMotion/Spears/Anim_SpearStrafe_L135.Anim_SpearStrafe_L135`
- `/Game/Linhi/Animations/RootMotion/Spears/Anim_SpearStrafe_L45.Anim_SpearStrafe_L45`
- `/Game/Linhi/Animations/RootMotion/Spears/Anim_SpearStrafe_Lt.Anim_SpearStrafe_Lt`
- `/Game/Linhi/Animations/RootMotion/Spears/Anim_SpearStrafe_R135.Anim_SpearStrafe_R135`
- `/Game/Linhi/Animations/RootMotion/Spears/Anim_SpearStrafe_R45.Anim_SpearStrafe_R45`
- `/Game/Linhi/Animations/RootMotion/Spears/Anim_SpearStrafe_Rt.Anim_SpearStrafe_Rt`
- `/Game/Linhi/Animations/RootMotion/Spears/Anim_SpearTaunt.Anim_SpearTaunt`
- `/Game/Linhi/Animations/RootMotion/Spears/Anim_SpearUnEquip.Anim_SpearUnEquip`
- `/Game/Linhi/Animations/RootMotion/Spears/Anim_Spear_Attack1.Anim_Spear_Attack1`
- `/Game/Linhi/Animations/RootMotion/Spears/Anim_Spear_Attack2.Anim_Spear_Attack2`
- `/Game/Linhi/Animations/RootMotion/Spears/Anim_Spear_Attack3.Anim_Spear_Attack3`
- `/Game/Linhi/Animations/RootMotion/Spears/Anim_Spear_Attack4.Anim_Spear_Attack4`
- `/Game/Linhi/Animations/RootMotion/Spears/Anim_Spear_QuickThrow.Anim_Spear_QuickThrow`
- `/Game/Linhi/Animations/RootMotion/Spears/Anim_Spear_Ready2Attack.Anim_Spear_Ready2Attack`
- `/Game/Linhi/Animations/RootMotion/Spears/Anim_Spear_ShortAttack1.Anim_Spear_ShortAttack1`
- `/Game/Linhi/Animations/RootMotion/Spears/Anim_Spear_ShortAttack2.Anim_Spear_ShortAttack2`
- `/Game/Linhi/Animations/RootMotion/Spears/Anim_Spear_ShortAttack3.Anim_Spear_ShortAttack3`
- `/Game/Linhi/Animations/RootMotion/Spears/Anim_Spear_ShortAttack4.Anim_Spear_ShortAttack4`
- `/Game/Linhi/Animations/RootMotion/Spears/Anim_Spear_Throw.Anim_Spear_Throw`
- `/Game/Linhi/Animations/RootMotion/Spears/Anim_Spear_ThrowAim.Anim_Spear_ThrowAim`
- `/Game/Linhi/Animations/RootMotion/Swimming/Anim_Swim2Idle.Anim_Swim2Idle`
- `/Game/Linhi/Animations/RootMotion/Swimming/Anim_SwimJump_End.Anim_SwimJump_End`
- `/Game/Linhi/Animations/RootMotion/Swimming/Anim_SwimJump_Loop.Anim_SwimJump_Loop`
- `/Game/Linhi/Animations/RootMotion/Swimming/Anim_SwimJump_Start.Anim_SwimJump_Start`
- `/Game/Linhi/Animations/RootMotion/Swimming/Anim_Swim_Death.Anim_Swim_Death`
- `/Game/Linhi/Animations/RootMotion/Swimming/Anim_Swim_Idle.Anim_Swim_Idle`
- `/Game/Linhi/Animations/RootMotion/Swimming/Anim_Swim_Loop.Anim_Swim_Loop`
- `/Game/Linhi/Animations/RootMotion/Swimming/Anim_Swim_Loop2.Anim_Swim_Loop2`
- `/Game/Linhi/Animations/In-Place/MoveBasic/Anim_Walk.Anim_Walk`
- `/Game/Linhi/Animations/In-Place/T_pose.T_pose`

(Its materials and textures are listed in the JSON file.)

## Ariana (looked at for reuse)

### Skeletal meshes (39)

- `/Game/ArianaCharacter/Meshes/Weapons/SK_AHandGun.SK_AHandGun`
- `/Game/ArianaCharacter/Meshes/Weapons/SK_ASniper.SK_ASniper`
- `/Game/ArianaCharacter/Meshes/Weapons/SK_ASword.SK_ASword`
- `/Game/ArianaCharacter/Meshes/Characters/Combines/SK_Ariana_A.SK_Ariana_A`
- `/Game/ArianaCharacter/Meshes/Characters/Combines/SK_Ariana_B.SK_Ariana_B`
- `/Game/ArianaCharacter/Meshes/Characters/Combines/SK_Ariana_C.SK_Ariana_C`
- `/Game/ArianaCharacter/Meshes/Characters/Combines/SK_Ariana_D.SK_Ariana_D`
- `/Game/ArianaCharacter/Meshes/Characters/Seperates/Acessories/SK_BackPack.SK_BackPack`
- `/Game/ArianaCharacter/Meshes/Characters/Seperates/Acessories/SK_BackPack1.SK_BackPack1`
- `/Game/ArianaCharacter/Meshes/Characters/Seperates/BotBodies/SK_BotBody_A.SK_BotBody_A`
- `/Game/ArianaCharacter/Meshes/Characters/Seperates/BotBodies/SK_BotBody_B.SK_BotBody_B`
- `/Game/ArianaCharacter/Meshes/Characters/Seperates/BotBodies/SK_BotBody_C.SK_BotBody_C`
- `/Game/ArianaCharacter/Meshes/Characters/Seperates/BotBodies/SK_BotBody_D.SK_BotBody_D`
- `/Game/ArianaCharacter/Meshes/Characters/Seperates/Acessories/SK_BunnyMask.SK_BunnyMask`
- `/Game/ArianaCharacter/Meshes/Characters/Seperates/Shoes/SK_FabricShoes_A.SK_FabricShoes_A`
- `/Game/ArianaCharacter/Meshes/Characters/Seperates/Shoes/SK_FabricShoes_B.SK_FabricShoes_B`
- `/Game/ArianaCharacter/Meshes/Characters/Seperates/Shoes/SK_Feet.SK_Feet`
- `/Game/ArianaCharacter/Meshes/Characters/Seperates/Hands/SK_GLover_R.SK_GLover_R`
- `/Game/ArianaCharacter/Meshes/Characters/Seperates/Acessories/SK_GasMask.SK_GasMask`
- `/Game/ArianaCharacter/Meshes/Characters/Seperates/Hands/SK_Glover_L.SK_Glover_L`
- `/Game/ArianaCharacter/Meshes/Characters/Seperates/Hairs/SK_Hair_1.SK_Hair_1`
- `/Game/ArianaCharacter/Meshes/Characters/Seperates/Hairs/SK_Hair_2.SK_Hair_2`
- `/Game/ArianaCharacter/Meshes/Characters/Seperates/Hairs/SK_Hair_3.SK_Hair_3`
- `/Game/ArianaCharacter/Meshes/Characters/Seperates/Hairs/SK_Hair_4.SK_Hair_4`
- `/Game/ArianaCharacter/Meshes/Characters/Seperates/Hairs/SK_Hair_5.SK_Hair_5`
- `/Game/ArianaCharacter/Meshes/Characters/Seperates/Hairs/SK_Hair_6.SK_Hair_6`
- `/Game/ArianaCharacter/Meshes/Characters/Seperates/Hands/SK_Hand_L.SK_Hand_L`
- `/Game/ArianaCharacter/Meshes/Characters/Seperates/Hands/SK_Hand_R.SK_Hand_R`
- `/Game/ArianaCharacter/Meshes/Characters/Seperates/Head/SK_Head.SK_Head`
- `/Game/ArianaCharacter/Meshes/Characters/Seperates/Head/SK_Head_MU.SK_Head_MU`
- `/Game/ArianaCharacter/Meshes/Characters/Seperates/Shoes/SK_LeatherShoes.SK_LeatherShoes`
- `/Game/ArianaCharacter/Meshes/Characters/Seperates/Acessories/SK_PBelt.SK_PBelt`
- `/Game/ArianaCharacter/Meshes/Characters/Seperates/Acessories/SK_SpineBelt.SK_SpineBelt`
- `/Game/ArianaCharacter/Meshes/Characters/Seperates/TopBodies/SK_TopBody_A.SK_TopBody_A`
- `/Game/ArianaCharacter/Meshes/Characters/Seperates/TopBodies/SK_TopBody_B1.SK_TopBody_B1`
- `/Game/ArianaCharacter/Meshes/Characters/Seperates/TopBodies/SK_TopBody_B2.SK_TopBody_B2`
- `/Game/ArianaCharacter/Meshes/Characters/Seperates/TopBodies/SK_TopBody_C.SK_TopBody_C`
- `/Game/ArianaCharacter/Meshes/Characters/Seperates/TopBodies/SK_TopBody_D1.SK_TopBody_D1`
- `/Game/ArianaCharacter/Meshes/Characters/Seperates/TopBodies/SK_TopBody_D2.SK_TopBody_D2`

### Skeletons (5)

- `/Game/ArianaCharacter/Meshes/Weapons/SK_ASniper_Skeleton.SK_ASniper_Skeleton` (1 bones)
- `/Game/ArianaCharacter/Meshes/Characters/Combines/SK_Ariana_Skeleton.SK_Ariana_Skeleton` (97 bones)
- `/Game/ArianaCharacter/Meshes/Characters/Seperates/Acessories/SK_BunnyMask_Skeleton.SK_BunnyMask_Skeleton` (11 bones)
- `/Game/ArianaCharacter/Meshes/Characters/Seperates/Hairs/SK_Hair_4_Skeleton.SK_Hair_4_Skeleton` (1 bones)
- `/Game/ArianaCharacter/Meshes/Characters/Seperates/Hairs/SK_Hair_6_Skeleton.SK_Hair_6_Skeleton` (2 bones)

### Animations (114)

- `/Game/ArianaCharacter/Animations/RootMotions/ASwords/Anim_ASJump_End.Anim_ASJump_End`
- `/Game/ArianaCharacter/Animations/RootMotions/ASwords/Anim_ASJump_Loop.Anim_ASJump_Loop`
- `/Game/ArianaCharacter/Animations/RootMotions/ASwords/Anim_ASJump_Start.Anim_ASJump_Start`
- `/Game/ArianaCharacter/Animations/RootMotions/ASwords/Anim_ASWalk_Bwd.Anim_ASWalk_Bwd`
- `/Game/ArianaCharacter/Animations/RootMotions/ASwords/Anim_ASWalk_Fwd1.Anim_ASWalk_Fwd1`
- `/Game/ArianaCharacter/Animations/RootMotions/ASwords/Anim_AS_Attack_1.Anim_AS_Attack_1`
- `/Game/ArianaCharacter/Animations/RootMotions/ASwords/Anim_AS_Attack_2.Anim_AS_Attack_2`
- `/Game/ArianaCharacter/Animations/RootMotions/ASwords/Anim_AS_Attack_3.Anim_AS_Attack_3`
- `/Game/ArianaCharacter/Animations/RootMotions/ASwords/Anim_AS_Attack_4.Anim_AS_Attack_4`
- `/Game/ArianaCharacter/Animations/RootMotions/ASwords/Anim_AS_Attack_5.Anim_AS_Attack_5`
- `/Game/ArianaCharacter/Animations/RootMotions/ASwords/Anim_AS_Attack_6.Anim_AS_Attack_6`
- `/Game/ArianaCharacter/Animations/RootMotions/ASwords/Anim_AS_Attack_7.Anim_AS_Attack_7`
- `/Game/ArianaCharacter/Animations/RootMotions/ASwords/Anim_AS_Attack_8.Anim_AS_Attack_8`
- `/Game/ArianaCharacter/Animations/RootMotions/ASwords/Anim_AS_Dame1.Anim_AS_Dame1`
- `/Game/ArianaCharacter/Animations/RootMotions/ASwords/Anim_AS_Dame2.Anim_AS_Dame2`
- `/Game/ArianaCharacter/Animations/RootMotions/ASwords/Anim_AS_Dame3.Anim_AS_Dame3`
- `/Game/ArianaCharacter/Animations/RootMotions/ASwords/Anim_AS_Equip.Anim_AS_Equip`
- `/Game/ArianaCharacter/Animations/RootMotions/ASwords/Anim_AS_Idle.Anim_AS_Idle`
- `/Game/ArianaCharacter/Animations/RootMotions/ASwords/Anim_AS_Run.Anim_AS_Run`
- `/Game/ArianaCharacter/Animations/RootMotions/ASwords/Anim_AS_ShortAttack_1.Anim_AS_ShortAttack_1`
- `/Game/ArianaCharacter/Animations/RootMotions/ASwords/Anim_AS_ShortAttack_2.Anim_AS_ShortAttack_2`
- `/Game/ArianaCharacter/Animations/RootMotions/ASwords/Anim_AS_ShortAttack_3.Anim_AS_ShortAttack_3`
- `/Game/ArianaCharacter/Animations/RootMotions/ASwords/Anim_AS_ShortAttack_4.Anim_AS_ShortAttack_4`
- `/Game/ArianaCharacter/Animations/RootMotions/ASwords/Anim_AS_ShortAttack_5.Anim_AS_ShortAttack_5`
- `/Game/ArianaCharacter/Animations/RootMotions/ASwords/Anim_AS_ShortAttack_6.Anim_AS_ShortAttack_6`
- `/Game/ArianaCharacter/Animations/RootMotions/ASwords/Anim_AS_ShortAttack_7.Anim_AS_ShortAttack_7`
- `/Game/ArianaCharacter/Animations/RootMotions/ASwords/Anim_AS_ShortAttack_8.Anim_AS_ShortAttack_8`
- `/Game/ArianaCharacter/Animations/RootMotions/ASwords/Anim_AS_UnEquip.Anim_AS_UnEquip`
- `/Game/ArianaCharacter/Animations/RootMotions/ASwords/Anim_AS_WalkFwd2.Anim_AS_WalkFwd2`
- `/Game/ArianaCharacter/Animations/Acessories/Anim_BunnyMask.Anim_BunnyMask`
- `/Game/ArianaCharacter/Animations/RootMotions/DualPistol/Anim_DPRoll_Bwd.Anim_DPRoll_Bwd`
- `/Game/ArianaCharacter/Animations/RootMotions/DualPistol/Anim_DPRoll_Fwd.Anim_DPRoll_Fwd`
- `/Game/ArianaCharacter/Animations/RootMotions/DualPistol/Anim_DPRoll_Lt.Anim_DPRoll_Lt`
- `/Game/ArianaCharacter/Animations/RootMotions/DualPistol/Anim_DPRoll_Rt.Anim_DPRoll_Rt`
- `/Game/ArianaCharacter/Animations/RootMotions/DualPistol/Anim_DPRun_Fwd.Anim_DPRun_Fwd`
- `/Game/ArianaCharacter/Animations/RootMotions/DualPistol/Anim_DPStrafe_Bwd.Anim_DPStrafe_Bwd`
- `/Game/ArianaCharacter/Animations/RootMotions/DualPistol/Anim_DPStrafe_Fwd.Anim_DPStrafe_Fwd`
- `/Game/ArianaCharacter/Animations/RootMotions/DualPistol/Anim_DPStrafe_Lt.Anim_DPStrafe_Lt`
- `/Game/ArianaCharacter/Animations/RootMotions/DualPistol/Anim_DPStrafe_Lt135.Anim_DPStrafe_Lt135`
- `/Game/ArianaCharacter/Animations/RootMotions/DualPistol/Anim_DPStrafe_Lt45.Anim_DPStrafe_Lt45`
- `/Game/ArianaCharacter/Animations/RootMotions/DualPistol/Anim_DPStrafe_Rt.Anim_DPStrafe_Rt`
- `/Game/ArianaCharacter/Animations/RootMotions/DualPistol/Anim_DPStrafe_Rt135.Anim_DPStrafe_Rt135`
- `/Game/ArianaCharacter/Animations/RootMotions/DualPistol/Anim_DPStrafe_Rt45.Anim_DPStrafe_Rt45`
- `/Game/ArianaCharacter/Animations/RootMotions/DualPistol/Anim_DPWalk_Bwd.Anim_DPWalk_Bwd`
- `/Game/ArianaCharacter/Animations/RootMotions/DualPistol/Anim_DPWalk_Fwd.Anim_DPWalk_Fwd`
- `/Game/ArianaCharacter/Animations/RootMotions/DualPistol/Anim_DP_Attack1.Anim_DP_Attack1`
- `/Game/ArianaCharacter/Animations/RootMotions/DualPistol/Anim_DP_Attack2.Anim_DP_Attack2`
- `/Game/ArianaCharacter/Animations/RootMotions/DualPistol/Anim_DP_Attack3.Anim_DP_Attack3`
- `/Game/ArianaCharacter/Animations/RootMotions/DualPistol/Anim_DP_Attack4.Anim_DP_Attack4`
- `/Game/ArianaCharacter/Animations/RootMotions/DualPistol/Anim_DP_Attack5.Anim_DP_Attack5`
- `/Game/ArianaCharacter/Animations/RootMotions/DualPistol/Anim_DP_Block.Anim_DP_Block`
- `/Game/ArianaCharacter/Animations/RootMotions/DualPistol/Anim_DP_BlockAim.Anim_DP_BlockAim`
- `/Game/ArianaCharacter/Animations/RootMotions/DualPistol/Anim_DP_Dame1.Anim_DP_Dame1`
- `/Game/ArianaCharacter/Animations/RootMotions/DualPistol/Anim_DP_Dame2.Anim_DP_Dame2`
- `/Game/ArianaCharacter/Animations/RootMotions/DualPistol/Anim_DP_Death.Anim_DP_Death`
- `/Game/ArianaCharacter/Animations/RootMotions/DualPistol/Anim_DP_Equip.Anim_DP_Equip`
- `/Game/ArianaCharacter/Animations/RootMotions/DualPistol/Anim_DP_Idle.Anim_DP_Idle`
- `/Game/ArianaCharacter/Animations/RootMotions/DualPistol/Anim_DP_UnEquip.Anim_DP_UnEquip`
- `/Game/ArianaCharacter/Animations/InPlace/Expressions/Anim_Epression_Angry.Anim_Epression_Angry`
- `/Game/ArianaCharacter/Animations/InPlace/Expressions/Anim_Epression_Blink.Anim_Epression_Blink`
- `/Game/ArianaCharacter/Animations/InPlace/Expressions/Anim_Epression_BrownCenter_Dn.Anim_Epression_BrownCenter_Dn`
- `/Game/ArianaCharacter/Animations/InPlace/Expressions/Anim_Epression_BrownCenter_Up.Anim_Epression_BrownCenter_Up`
- `/Game/ArianaCharacter/Animations/InPlace/Expressions/Anim_Epression_BrownOutter_Dn.Anim_Epression_BrownOutter_Dn`
- `/Game/ArianaCharacter/Animations/InPlace/Expressions/Anim_Epression_BrownOutter_Up.Anim_Epression_BrownOutter_Up`
- `/Game/ArianaCharacter/Animations/InPlace/Expressions/Anim_Epression_SayLarge.Anim_Epression_SayLarge`
- `/Game/ArianaCharacter/Animations/InPlace/Expressions/Anim_Epression_SayMedium.Anim_Epression_SayMedium`
- `/Game/ArianaCharacter/Animations/InPlace/Expressions/Anim_Epression_SaySmall.Anim_Epression_SaySmall`
- `/Game/ArianaCharacter/Animations/InPlace/Expressions/Anim_Epression_Smile.Anim_Epression_Smile`
- `/Game/ArianaCharacter/Animations/InPlace/Expressions/Anim_Epression_Surprise.Anim_Epression_Surprise`
- `/Game/ArianaCharacter/Animations/InPlace/Expressions/Anim_Epression_Zero.Anim_Epression_Zero`
- `/Game/ArianaCharacter/Animations/InPlace/Locomotions/Basic/Anim_Idle1.Anim_Idle1`
- `/Game/ArianaCharacter/Animations/InPlace/Locomotions/Basic/Anim_Idle2.Anim_Idle2`
- `/Game/ArianaCharacter/Animations/RootMotions/Swimming/Anim_Idle2Swim.Anim_Idle2Swim`
- `/Game/ArianaCharacter/Animations/InPlace/Locomotions/Basic/Anim_Jump_End.Anim_Jump_End`
- `/Game/ArianaCharacter/Animations/InPlace/Locomotions/Basic/Anim_Jump_Loop.Anim_Jump_Loop`
- `/Game/ArianaCharacter/Animations/InPlace/Locomotions/Basic/Anim_Jump_Start.Anim_Jump_Start`
- `/Game/ArianaCharacter/Animations/InPlace/Lipsync/Anim_Lipsync_AI.Anim_Lipsync_AI`
- `/Game/ArianaCharacter/Animations/InPlace/Lipsync/Anim_Lipsync_CDGK.Anim_Lipsync_CDGK`
- `/Game/ArianaCharacter/Animations/InPlace/Lipsync/Anim_Lipsync_E.Anim_Lipsync_E`
- `/Game/ArianaCharacter/Animations/InPlace/Lipsync/Anim_Lipsync_FV.Anim_Lipsync_FV`
- `/Game/ArianaCharacter/Animations/InPlace/Lipsync/Anim_Lipsync_L.Anim_Lipsync_L`
- `/Game/ArianaCharacter/Animations/InPlace/Lipsync/Anim_Lipsync_MBP.Anim_Lipsync_MBP`
- `/Game/ArianaCharacter/Animations/InPlace/Lipsync/Anim_Lipsync_O.Anim_Lipsync_O`
- `/Game/ArianaCharacter/Animations/InPlace/Lipsync/Anim_Lipsync_U.Anim_Lipsync_U`
- `/Game/ArianaCharacter/Animations/InPlace/Lipsync/Anim_Lipsync_W.Anim_Lipsync_W`
- `/Game/ArianaCharacter/Animations/InPlace/Medicine/Anim_MedicineCrouch.Anim_MedicineCrouch`
- `/Game/ArianaCharacter/Animations/InPlace/Medicine/Anim_MedicineGrovel.Anim_MedicineGrovel`
- `/Game/ArianaCharacter/Animations/InPlace/Medicine/Anim_MedicineStand.Anim_MedicineStand`
- `/Game/ArianaCharacter/Animations/InPlace/Parachutes/Movements/Anim_Parachuting_Equip.Anim_Parachuting_Equip`
- `/Game/ArianaCharacter/Animations/InPlace/Parachutes/Movements/Anim_Parachuting_Loop.Anim_Parachuting_Loop`
- `/Game/ArianaCharacter/Animations/InPlace/Parachutes/Movements/Anim_Parachuting_Loop2.Anim_Parachuting_Loop2`
- `/Game/ArianaCharacter/Animations/InPlace/Parachutes/Movements/Anim_Parachuting_noU_Loop.Anim_Parachuting_noU_Loop`
- `/Game/ArianaCharacter/Animations/Acessories/Anim_Rotate1.Anim_Rotate1`
- `/Game/ArianaCharacter/Animations/Acessories/Anim_Rotate2.Anim_Rotate2`
- `/Game/ArianaCharacter/Animations/InPlace/Locomotions/Basic/Anim_Run.Anim_Run`
- `/Game/ArianaCharacter/Animations/InPlace/Locomotions/Basic/Anim_Run_Fast.Anim_Run_Fast`
- `/Game/ArianaCharacter/Animations/RootMotions/Swimming/Anim_Swim2Idle.Anim_Swim2Idle`
- `/Game/ArianaCharacter/Animations/RootMotions/Swimming/Anim_SwimJump_End.Anim_SwimJump_End`
- `/Game/ArianaCharacter/Animations/RootMotions/Swimming/Anim_SwimJump_Loop.Anim_SwimJump_Loop`
- `/Game/ArianaCharacter/Animations/RootMotions/Swimming/Anim_SwimJump_Start.Anim_SwimJump_Start`
- `/Game/ArianaCharacter/Animations/RootMotions/Swimming/Anim_Swim_Death.Anim_Swim_Death`
- `/Game/ArianaCharacter/Animations/RootMotions/Swimming/Anim_Swim_Idle.Anim_Swim_Idle`
- `/Game/ArianaCharacter/Animations/RootMotions/Swimming/Anim_Swim_Loop.Anim_Swim_Loop`
- `/Game/ArianaCharacter/Animations/RootMotions/Swimming/Anim_Swim_Loop2.Anim_Swim_Loop2`
- `/Game/ArianaCharacter/Animations/InPlace/Tpose/Anim_Tpose.Anim_Tpose`
- `/Game/ArianaCharacter/Animations/InPlace/Parachutes/AimOffset/Anim_Umbrella_B.Anim_Umbrella_B`
- `/Game/ArianaCharacter/Animations/InPlace/Parachutes/AimOffset/Anim_Umbrella_F.Anim_Umbrella_F`
- `/Game/ArianaCharacter/Animations/InPlace/Parachutes/AimOffset/Anim_Umbrella_L.Anim_Umbrella_L`
- `/Game/ArianaCharacter/Animations/InPlace/Parachutes/AimOffset/Anim_Umbrella_R.Anim_Umbrella_R`
- `/Game/ArianaCharacter/Animations/InPlace/Locomotions/Basic/Anim_Walk.Anim_Walk`
- `/Game/ArianaCharacter/Animations/InPlace/Parachutes/AimOffset/Anim_noUmbrella_Bwd.Anim_noUmbrella_Bwd`
- `/Game/ArianaCharacter/Animations/InPlace/Parachutes/AimOffset/Anim_noUmbrella_Fwd.Anim_noUmbrella_Fwd`
- `/Game/ArianaCharacter/Animations/InPlace/Parachutes/AimOffset/Anim_noUmbrella_L.Anim_noUmbrella_L`
- `/Game/ArianaCharacter/Animations/InPlace/Parachutes/AimOffset/Anim_noUmbrella_R.Anim_noUmbrella_R`

(Its materials and textures are listed in the JSON file.)

## PP801 (looked at for reuse)

### Skeletal meshes (83)

- `/Game/PP801Character_P1/Meshes/Characters/Separates/BotBodies/SK_BotBody.SK_BotBody`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/BotBodies/SK_BotBody_MU.SK_BotBody_MU`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/BotBodies/SK_BotBody_MU_Dirt.SK_BotBody_MU_Dirt`
- `/Game/PP801Character_P1/Meshes/Characters/Acessories/SK_ClothMask.SK_ClothMask`
- `/Game/PP801Character_P1/Meshes/Characters/Acessories/SK_ClothMaskC2.SK_ClothMaskC2`
- `/Game/PP801Character_P1/Meshes/Characters/Acessories/SK_ClothMaskC3.SK_ClothMaskC3`
- `/Game/PP801Character_P1/Meshes/Characters/Acessories/SK_FabricHat.SK_FabricHat`
- `/Game/PP801Character_P1/Meshes/Characters/Acessories/SK_FabricHatC2.SK_FabricHatC2`
- `/Game/PP801Character_P1/Meshes/Characters/Acessories/SK_FabricHatC3.SK_FabricHatC3`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/Shoes/SK_FabricShoes.SK_FabricShoes`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/Shoes/SK_FabricShoesC2.SK_FabricShoesC2`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/Shoes/SK_FabricShoesC3.SK_FabricShoesC3`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/Shoes/SK_FabricShoesC4.SK_FabricShoesC4`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/Shoes/SK_FabricShoesC5.SK_FabricShoesC5`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/Shoes/SK_Feet.SK_Feet`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/Shoes/SK_Feet_MU.SK_Feet_MU`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/Shoes/SK_Feet_MU_Dirt.SK_Feet_MU_Dirt`
- `/Game/PP801Character_P1/Meshes/Characters/Acessories/SK_GasMask.SK_GasMask`
- `/Game/PP801Character_P1/Meshes/Characters/Acessories/SK_GasMaskC2.SK_GasMaskC2`
- `/Game/PP801Character_P1/Meshes/Characters/Acessories/SK_GasMaskC3.SK_GasMaskC3`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/Hairs/SK_Hair_A.SK_Hair_A`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/Hairs/SK_Hair_B.SK_Hair_B`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/Hairs/SK_Hair_BC2.SK_Hair_BC2`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/Hairs/SK_Hair_C.SK_Hair_C`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/Hairs/SK_Hair_CC2.SK_Hair_CC2`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/Hairs/SK_Hair_CC3.SK_Hair_CC3`
- `/Game/PP801Character_P1/Meshes/Characters/Weapons/SK_HandGun.SK_HandGun`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/Hands/SK_Hands.SK_Hands`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/Hands/SK_Hands_JacketA.SK_Hands_JacketA`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/Hands/SK_Hands_MU.SK_Hands_MU`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/Hands/SK_Hands_MU_Dirt.SK_Hands_MU_Dirt`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/Heads/SK_Head.SK_Head`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/Heads/SK_Head_MU.SK_Head_MU`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/Heads/SK_Head_MU_Dirt.SK_Head_MU_Dirt`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/BotBodies/SK_JeanPant_A.SK_JeanPant_A`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/BotBodies/SK_JeanPant_AC2.SK_JeanPant_AC2`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/BotBodies/SK_JeanPant_AC3.SK_JeanPant_AC3`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/BotBodies/SK_JeanPant_AC4.SK_JeanPant_AC4`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/BotBodies/SK_JeanPant_AC4_DirtBoost.SK_JeanPant_AC4_DirtBoost`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/BotBodies/SK_JeanPant_B.SK_JeanPant_B`
- `/Game/PP801Character_P1/Meshes/Characters/Combines/SK_PP801Base.SK_PP801Base`
- `/Game/PP801Character_P1/Meshes/Characters/Combines/SK_PP801_A.SK_PP801_A`
- `/Game/PP801Character_P1/Meshes/Characters/Combines/SK_PP801_B.SK_PP801_B`
- `/Game/PP801Character_P1/Meshes/Characters/Combines/SK_PP801_C.SK_PP801_C`
- `/Game/PP801Character_P1/Meshes/Characters/Combines/SK_PP801_D.SK_PP801_D`
- `/Game/PP801Character_P1/Meshes/Characters/Combines/SK_PP801_E.SK_PP801_E`
- `/Game/PP801Character_P1/Meshes/Characters/Combines/SK_PP801_MU.SK_PP801_MU`
- `/Game/PP801Character_P1/Meshes/Characters/Combines/SK_PP801_MU_DirtBoost.SK_PP801_MU_DirtBoost`
- `/Game/PP801Character_P1/Meshes/Characters/Combines/SK_PP801_Pistol.SK_PP801_Pistol`
- `/Game/PP801Character_P1/Meshes/Characters/Combines/SK_PP801_Sniper.SK_PP801_Sniper`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/BotBodies/SK_PantS2.SK_PantS2`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/BotBodies/SK_PantS2C2.SK_PantS2C2`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/BotBodies/SK_PantS2C3.SK_PantS2C3`
- `/Game/PP801Character_P1/Meshes/Characters/Acessories/SK_PelvisHolster.SK_PelvisHolster`
- `/Game/PP801Character_P1/Meshes/Characters/Acessories/SK_PelvisHolsterC2.SK_PelvisHolsterC2`
- `/Game/PP801Character_P1/Meshes/Characters/Acessories/SK_PelvisHolsterC3.SK_PelvisHolsterC3`
- `/Game/PP801Character_P1/Meshes/Characters/Acessories/SK_PelvisMetalRope.SK_PelvisMetalRope`
- `/Game/PP801Character_P1/Meshes/Characters/Acessories/SK_PelvisMetalRopeC2.SK_PelvisMetalRopeC2`
- `/Game/PP801Character_P1/Meshes/Characters/Weapons/SK_SniperGun.SK_SniperGun`
- `/Game/PP801Character_P1/Meshes/Characters/Weapons/SK_SniperGunC2.SK_SniperGunC2`
- `/Game/PP801Character_P1/Meshes/Characters/Weapons/SK_SniperGunC3.SK_SniperGunC3`
- `/Game/PP801Character_P1/Meshes/Characters/Acessories/SK_SunGlasses.SK_SunGlasses`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/TopBodies/SK_TopBody.SK_TopBody`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/TopBodies/SK_TopBody_A.SK_TopBody_A`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/TopBodies/SK_TopBody_AC2.SK_TopBody_AC2`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/TopBodies/SK_TopBody_AC3.SK_TopBody_AC3`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/TopBodies/SK_TopBody_AC4.SK_TopBody_AC4`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/TopBodies/SK_TopBody_AC5.SK_TopBody_AC5`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/TopBodies/SK_TopBody_B.SK_TopBody_B`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/TopBodies/SK_TopBody_BC2.SK_TopBody_BC2`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/TopBodies/SK_TopBody_BC3.SK_TopBody_BC3`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/TopBodies/SK_TopBody_BC4.SK_TopBody_BC4`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/TopBodies/SK_TopBody_BC5.SK_TopBody_BC5`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/TopBodies/SK_TopBody_C.SK_TopBody_C`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/TopBodies/SK_TopBody_CC2.SK_TopBody_CC2`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/TopBodies/SK_TopBody_CC3.SK_TopBody_CC3`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/TopBodies/SK_TopBody_CC4.SK_TopBody_CC4`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/TopBodies/SK_TopBody_CC5.SK_TopBody_CC5`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/TopBodies/SK_TopBody_MU.SK_TopBody_MU`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/TopBodies/SK_TopBody_MU_Dirt.SK_TopBody_MU_Dirt`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/TopBodies/SK_TopJacket.SK_TopJacket`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/TopBodies/SK_TopJacketC2.SK_TopJacketC2`
- `/Game/PP801Character_P1/Meshes/Characters/Separates/TopBodies/SK_TopJacketC3.SK_TopJacketC3`

### Skeletons (2)

- `/Game/PP801Character_P1/Meshes/Characters/Separates/Hairs/SK_Hair_A_Skeleton.SK_Hair_A_Skeleton` (1 bones)
- `/Game/PP801Character_P1/Meshes/Characters/Combines/SK_PP801Base_Skeleton.SK_PP801Base_Skeleton` (94 bones)

### Animations (26)

- `/Game/PP801Character_P1/Animations/In_Place/Expressions/Anim_Exp_Angry.Anim_Exp_Angry`
- `/Game/PP801Character_P1/Animations/In_Place/Expressions/Anim_Exp_Blink.Anim_Exp_Blink`
- `/Game/PP801Character_P1/Animations/In_Place/Expressions/Anim_Exp_BrownCenter_Dn.Anim_Exp_BrownCenter_Dn`
- `/Game/PP801Character_P1/Animations/In_Place/Expressions/Anim_Exp_BrownCenter_Up.Anim_Exp_BrownCenter_Up`
- `/Game/PP801Character_P1/Animations/In_Place/Expressions/Anim_Exp_BrownOutter_Dn.Anim_Exp_BrownOutter_Dn`
- `/Game/PP801Character_P1/Animations/In_Place/Expressions/Anim_Exp_BrownOutter_Up.Anim_Exp_BrownOutter_Up`
- `/Game/PP801Character_P1/Animations/In_Place/Expressions/Anim_Exp_Say_Large.Anim_Exp_Say_Large`
- `/Game/PP801Character_P1/Animations/In_Place/Expressions/Anim_Exp_Say_Medium.Anim_Exp_Say_Medium`
- `/Game/PP801Character_P1/Animations/In_Place/Expressions/Anim_Exp_Say_Small.Anim_Exp_Say_Small`
- `/Game/PP801Character_P1/Animations/In_Place/Expressions/Anim_Exp_Smile.Anim_Exp_Smile`
- `/Game/PP801Character_P1/Animations/In_Place/MoveBasic/Anim_Idle.Anim_Idle`
- `/Game/PP801Character_P1/Animations/In_Place/MoveBasic/Anim_Jump.Anim_Jump`
- `/Game/PP801Character_P1/Animations/In_Place/MoveBasic/Anim_Jump_Loop.Anim_Jump_Loop`
- `/Game/PP801Character_P1/Animations/In_Place/MoveBasic/Anim_Jump_Start.Anim_Jump_Start`
- `/Game/PP801Character_P1/Animations/In_Place/LipSync/Anim_Lipsync_A.Anim_Lipsync_A`
- `/Game/PP801Character_P1/Animations/In_Place/LipSync/Anim_Lipsync_CDGK.Anim_Lipsync_CDGK`
- `/Game/PP801Character_P1/Animations/In_Place/LipSync/Anim_Lipsync_E.Anim_Lipsync_E`
- `/Game/PP801Character_P1/Animations/In_Place/LipSync/Anim_Lipsync_FV.Anim_Lipsync_FV`
- `/Game/PP801Character_P1/Animations/In_Place/LipSync/Anim_Lipsync_L.Anim_Lipsync_L`
- `/Game/PP801Character_P1/Animations/In_Place/LipSync/Anim_Lipsync_MBP.Anim_Lipsync_MBP`
- `/Game/PP801Character_P1/Animations/In_Place/LipSync/Anim_Lipsync_O.Anim_Lipsync_O`
- `/Game/PP801Character_P1/Animations/In_Place/LipSync/Anim_Lipsync_U.Anim_Lipsync_U`
- `/Game/PP801Character_P1/Animations/In_Place/LipSync/Anim_Lipsync_WQ.Anim_Lipsync_WQ`
- `/Game/PP801Character_P1/Animations/In_Place/MoveBasic/Anim_Run.Anim_Run`
- `/Game/PP801Character_P1/Animations/In_Place/Pose/Anim_T_pose.Anim_T_pose`
- `/Game/PP801Character_P1/Animations/In_Place/MoveBasic/Anim_Walk.Anim_Walk`

(Its materials and textures are listed in the JSON file.)

