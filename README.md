# Paragon World

A single-player superhero action RPG in Unreal Engine 5.8 with C++ and the Gameplay Ability System.
All gameplay is in C++, with no Blueprint frameworks and no required `.uasset` files: input, abilities,
effects, AI and the HUD are all built in code. Fab assets (Paragon Phase / Minions / Grux /
Lt. Belica / Murdock, Ariana Character, Linhi Character, Infinity Blade: Effects, DownTown) are attached through **Project Settings → Game → Paragon World Assets**, and they are git-ignored.

## Milestone 1 contents

| System | Where |
|---|---|
| GAS core: attribute set (Health, Endurance, Damage/Healing meta), C++ damage/heal effects | `Source/ParagonWorld/GAS/` |
| Endurance cost and cooldowns through the GAS CheckCost/ApplyCost/CheckCooldown/ApplyCooldown hooks | `PWGameplayAbility` |
| **Mind Bolt** (key 1): fast projectile, 5 end, 1 s | `PWPlayerPowers` |
| **Psionic Lance** (key 2): piercing beam, 20 end, 12 s | `PWPlayerPowers` |
| **Kinetic Burst** (key 3): AoE knockback, 15 end, 8 s | `PWPlayerPowers` |
| **Flight** (F): toggle that drains endurance; Space goes up, C/Ctrl goes down | `PWAbility_Flight` |
| Level-up pool (pick with F1/F2): Telekinetic Slam, Psychic Mend, Psychic Scream, Mind Storm (AoE at the crosshair), Psi Barrier (half damage for 12 s), Mind Lock (holds an enemy for 6 s) | `PWPlayerPowers` |
| Status effects: hold/stun and timed damage resistance | `Characters/PWCharacterBase` |
| Saved progress: level, XP and powers are kept between sessions (`Saved/SaveGames/ParagonHero.sav`) | `Game/PWPlayerState`, `Game/PWSaveGame` |
| Enemies: melee minion, ranged minion, boss (melee + ground pound) | `Characters/PWEnemyCharacter`, `GAS/PWEnemyPowers` |
| AI: idle → aggro (sight, damage, or group alert) → chase/attack → leash home. Uses the navmesh when present, otherwise steers directly | `AI/PWEnemyAIController` |
| Spawn groups that aggro together and respawn | `AI/PWEnemySpawnGroup` |
| Contact mission "Defeat the boss in the warehouse" → return to contact → XP reward | `Game/PWGameMode`, `Game/PWContactNPC` |
| XP, levels, stat growth, power choice (kept through respawn) | `Game/PWPlayerState` |
| Target selection (Tab / left click), target window, con colours by level difference | `Characters/PWPlayerCharacter`, `UI/PWHUD` |
| To-hit rolls: heroes 85%, villains 70%, 5% per level of difference, "MISS" floaters | `GAS/PWCombatLibrary` |
| Lieutenant rank ("Scrap Enforcer"); groups spawn at the hero's level and gain a lieutenant from level 3 | `Characters/PWEnemyCharacter`, `AI/PWEnemySpawnGroup` |
| Repeating mission chain: authored boss mission, then alternating street sweeps and generated boss hunts | `Game/PWGameMode` |
| Inspirations (Second Wind, Clear Mind, Surge) dropped by villains into a 4-slot tray (Z X V B) | `Game/PWPlayerState` |
| XP debt on defeat from level 3 (half of earned XP pays it off); Sprint toggle (Shift) | `Game/PWPlayerState`, `Characters/PWPlayerCharacter` |
| Boss ground pound is telegraphed with a warning ring; off-screen objective arrow | `GAS/PWEnemyPowers`, `UI/PWHUD` |
| Power queueing: pressing a recharging power queues it (red ring), press again to cancel | `Characters/PWPlayerCharacter` |
| Rest (R): fast health and endurance recovery while standing still; moving, acting or being hit ends it | `Characters/PWPlayerCharacter` |
| Influence (currency from defeats and missions) and seven badges, both saved | `Game/PWPlayerState` |
| Enhancements (N): spend influence on Damage / Recharge / Endurance upgrades, three slots per power, saved | `Game/PWPlayerState`, `GAS/PWGameplayAbility` |
| Second villain faction, the Gilt Circle (Gilt Blade, Gilt Seer, Gilt Templar whose strike holds the hero); street groups and boss hunts alternate gangs | `Characters/PWEnemyCharacter`, `GAS/PWEnemyPowers`, `AI/PWEnemySpawnGroup` |
| Travel powers: Flight, Super Jump, Super Speed and Teleport (T switches, F toggles; Teleport is not a toggle: F jumps to where the camera points, up to 60 m, 12 endurance a jump), choice saved | `GAS/PWPlayerPowers`, `Characters/PWPlayerCharacter` |
| Combat log (bottom right) | `UI/PWHUD` |
| Break Free (ends a hold, 30 s protection) and Awaken (automatic: get back up where you fell, no debt) inspirations | `Game/PWPlayerState`, `Game/PWGameMode` |
| Bosses below half health call three reinforcements, once; five seconds of protection after respawn | `Characters/PWEnemyCharacter`, `AI/PWEnemySpawnGroup` |
| Radar (top right): villains by con colour, contact, mission objective | `UI/PWHUD` |
| Notoriety (O): four difficulty settings that raise villain level and group size, saved | `Game/PWPlayerState`, `AI/PWEnemySpawnGroup` |
| Hero info screen (P): record, badge list, notoriety | `UI/PWHUD` |
| Smarter villains: badly hurt minions may flee, gunners back away when crowded, idle groups wander their spot | `AI/PWEnemyAIController` |
| Nine pool powers for six hotbar picks (adds Drain Psyche, Dread Wave, Focus), so builds differ; later level-ups grant a free enhancement | `GAS/PWPlayerPowers`, `Game/PWPlayerState` |
| Street events: every couple of minutes a gang is called out on the police band; clear it before the timer ends for bonus XP and influence | `Game/PWGameMode` |
| Giant monster city alert: Cinderback (far tougher than a boss) rampages somewhere with a five-minute timer and a big reward | `Game/PWGameMode`, `Characters/PWEnemyCharacter` |
| Auto-attack (G): power 1 fires by itself at the selected target whenever it is ready | `Characters/PWPlayerCharacter` |
| Psionic Echo (pool power): summons a copy of the hero that follows, attacks your target and fades after 30 s | `Characters/PWAllyCharacter`, `GAS/PWPlayerPowers` |
| Slows: Gilt Seer bolts cut run speed to 60% for 4 s; Break Free clears and blocks them | `Characters/PWCharacterBase`, `Actors/PWProjectile` |
| Inspiration shop: on the enhancement screen (N), Z X V B buy Second Wind, Clear Mind, Surge and Break Free with influence; G and J buy Lucky Break and Iron Hide | `Game/PWPlayerState` |
| Street gangs catch up: idle gangs below the hero's level are replaced at the right level while out of sight | `AI/PWEnemySpawnGroup` |
| Recover missions: glowing crates hidden at gang hideouts; E searches one (1.5 s, interrupted by damage or walking off). Missions rotate sweep, boss hunt, recover | `Actors/PWMissionObject`, `Game/PWGameMode` |
| Ambushes: after some boss hunts and recover missions a four-villain crew spawns a short run away and comes straight for the hero | `Game/PWGameMode` |
| Battle cries: the villain who spots the hero shouts a line (speech bubble and combat log) | `Characters/PWEnemyCharacter`, `UI/PWHUD` |
| City-wide navigation: at startup the level's nav bounds are stretched over every gang, contact and player start and the navmesh rebuilds (runtime generation is Dynamic), so villains path around buildings and fences | `Game/PWGameMode`, `Config/DefaultEngine.ini` |
| Particle effects from the asset packs: bolt cast, trail and impact, beam impact, burst flash, buff and hold effects, villain hits, boss and monster slams. Where a pack effect exists the plain glowing ball is no longer drawn with it (`SpawnEffectOrPulse`); area powers keep their flat disc because it shows the radius. Missing packs fall back to the glows | `Actors/PWPowerVisual` |
| More pack effects: villain muzzle flashes (Spark Gunner, Mortar, Wisp), a bite impact, stars over a held villain, a column of light on level-up, a shield and a heal effect (Psi Barrier, Psychic Mend, Second Wind, Iron Hide, Shield Core, Gilded Mend), an arrival flash for ambushers, rift creatures, the Familiar and Teleport, a dust wave when a boss winds up a Ground Pound, and a burst of scrap when a defeated villain's body is cleared away | `Actors/PWPowerVisual`, `GAS/`, `Characters/PWEnemyCharacter` |
| Villain animation: villains have no Animation Blueprint, so `UPWSimpleAnimInstance` cross-fades their plain sequences (idle and run by speed, then one action on top). Each villain type has several attacks (never the same twice running), flinches from four sides (additive, layered over whatever it is doing; not for poison ticks), a stun loop while held or asleep, a knock-back, and several falls. The giant monster's Ground Pound has its own wind-up. Set per villain in `Config/DefaultGame.ini` (`AttackAnims`, `HitAnims`, `DeathAnims`, `StunAnim`, `KnockAnim`, `HeavyAttackAnim`) | `Animation/PWSimpleAnimInstance`, `Characters/PWCharacterBase`, `Core/PWAssetSettings` |
| Looks gallery (`-PWSelfTest -PWLooksProbe`): a short separate run that lines every villain type up in front of the camera, takes a picture of each animation state, then shows 52 of the packs' effects four at a time. Nothing is checked; it is for choosing by eye (`Saved/SelfTest/a*.png`, `f*.png`) | `Test/PWSelfTestSubsystem` |
| Hero animation: the hero keeps the Phase pack's Animation Blueprint, and the pack's unused plain sequences are played over it in the slot its attack montages use (whole body when standing, upper body when running). 22 powers map to 17 different casts through `HeroAnims` in `Config/DefaultGame.ini`; the same map holds the flinch, stun loop, knock-back, fall, get-up and level-up flourish. The pack's hit reactions are additive and cannot be played this way, so the flinch is a shortened stun-start | `Characters/PWPlayerCharacter`, `Core/PWAssetSettings` |
| Hero gallery (`-PWSelfTest -PWHeroLooksProbe`): plays 39 of the hero pack's animations facing the camera, two pictures each (`Saved/SelfTest/h*.png`), and reports each one's length and whether it can be played | `Test/PWSelfTestSubsystem` |
| Modern lighting: Unreal 5's Lumen (light that bounces off streets and walls, reflections of the whole city), virtual shadow maps (sharp near and far) and hardware ray tracing on cards that have it, switched on under `RendererSettings` in `Config/DefaultEngine.ini`. Measured standing in the city at 1920x1080 on an RTX 5060 Ti (8 GB): 83-88 frames a second, against 73-78 before. The first start after a fresh checkout is slow while the engine prepares it. | `Config/DefaultEngine.ini`, `Actors/PWCityLook.*` |
| City looks (`F8`): the city's lighting and picture grade are set when the game starts, without changing the purchased map. Four looks, each one line under `CityLooks` in `Config/DefaultGame.ini`: **Afternoon** (the default: lower, warmer sun, brighter shadows, more colour and contrast), **Sunset**, **Night** (moonlight, street lamps turned up 40 times) and **As shipped** (the level's lights as the asset pack set them). Each look sets the sun's height, direction, strength and colour, the sky fill light, fog, street lamps, brightness, saturation, contrast, tints, bloom, vignette, contact shadows, sharpening, bounced light (`BounceScale`), how far shade is brightened (`ShadowLift`) and distance haze, which also hides where the city ends (`Haze`). The look you pick is remembered for the next start. | `Actors/PWCityLook.*` |
| Light gallery (`-PWSelfTest -PWLightProbe`): lists what lights the level (sun, sky, fog, lamps, post-process volumes), then takes four pictures in each look from the same spots (`Saved/SelfTest/L*.png`) and reports the frame rate. | `Test/PWSelfTestSubsystem.*` |
| Living city: up to 16 moving cars and 22 people round the hero. **Traffic** keeps to its lanes, stops at the lights, brakes for other cars, people, villains and the hero, turns back when somebody blocks the road for 5 s, and can be stood on (villains pass through moving cars). **People** walk the sidewalks, stop to chat, cross on their signal, turn away from gangs, run from fights, step round the hero, and say a line now and then, including news of the boss you last beat. **Traffic lights** work (20 s green, 3 s of it amber, then 4 s all red), **manholes** steam, and the **rooms behind the windows** are lit at sunset and night (`WindowLight`, and `bDark` for headlights, on each `CityLooks` line). Streets, cars, people and numbers are all on the `CityLife=` line in `Config/DefaultGame.ini`; `MaxCars=0` / `MaxPeople=0` turns them off, `-PWNoCityLife` leaves the whole thing out. The purchased map is not changed: parked cars standing in the driving lanes are only hidden while the game runs. | `Actors/PWCityLife.*`, `Actors/PWCityLook.*` |
| Car paint: the DownTown pack's rigged cars come with paint that does not work on moving models, so `Tools/make_car_materials.py` makes working copies in `Content/CityCars` (git-ignored, like the pack). Run it once on a new computer after adding the pack; until then there is no traffic and the log says why. | `Tools/make_car_materials.py` |
| Weight and impact (for the eye only: damage, timers and the speed of time are untouched). **Moving**: the hero leans into turns and speed, drops faster than she rises on an ordinary jump, and in fast flight stretches out with one arm leading; the camera trails slightly, dips on landings and widens at speed. Sprinting and Super Speed kick up dust, giants shake the street as they walk, and a fall from a great height ends in a crouch, cracked ground and dust. **Hits**: a heavy blow freezes its victim for under a tenth of a second and shakes the camera (never moving the aim); a villain finished by one is thrown, limp where the model has joints. Numbers are on the `Feel=` line of `Config/DefaultGame.ini`: `Shake=0.5` halves the shaking, `Shake=0.0` ends it. The crack picture is our own (`Tools/make_crack_material.py`). | `Core/PWFeel.*`, `Characters/PWCharacterBase.*`, `Characters/PWPlayerCharacter.*` |
| Movement gallery (`-PWSelfTest -PWFeelProbe -PWNoCityLife`): running, flying, landing and every kind of villain being hit and thrown (`Saved/SelfTest/F_*.png`). | `Test/PWSelfTestSubsystem.cpp` |
| Living-city gallery (`-PWSelfTest -PWCityLifeProbe`): pictures of traffic, people, signals and lit windows by day, sunset and night (`Saved/SelfTest/V_*.png`), with the frame rate and what the city was doing at each one. | `Test/PWSelfTestSubsystem.cpp` |
| HUD art: every hero power, inspiration and temporary power has a picture of its own on a glossy button in the power's colour (35 glyphs: a lightning bolt for Mind Bolt, a shield for Psi Barrier, a paw for Summon Familiar, a heart for Second Wind...). The hotbar, the stacked trays, the inspiration tray, the temporary power and the level-up panel all use them. Buttons glow with a rounded frame when active (red), on auto (green) or queued, and turn dull red when there is not the endurance for them. Health, endurance, XP and target bars are glossy with a faint trace of their colour in the empty part. The pictures are drawn in code when the game starts (the asset packs ship no icon art), so there is nothing to import. | `UI/PWHUDArt.*`, `UI/PWHUD.*` |
| Icon gallery (`-PWSelfTest -PWIconProbe`): every HUD picture on one sheet, then the HUD with a full tray (`Saved/SelfTest/i*.png`). | `Test/PWSelfTestSubsystem.*` |
| Characters: the pack's character materials expose their colours (jacket, cloth, hair, lips), so one model is dressed as several people. Three more costumes on `F6` ("Ember", "Frostline", "Verdant": six in all), Agent Veyra Holt and Dr. Maren Okafor with the Lt. Belica pack's models, five citizen looks for the people you rescue (each named citizen always looks the same), and a look per named boss: the scrap gangs' bosses wear the boss pack's five extra skins, the Gilt Circle's wear its sixth in four colourways. Every look is one line under `Costumes`, `Civilians`, `BossLooks`, `GiltBossLooks` or a `Colors=` list in `Config/DefaultGame.ini`. Citizens can have a model of any pack: a look may name its own standing and running animations, extra pieces (`Extras`, e.g. hair) and parts to leave out (`HideBones`, e.g. a gun). Officer Tobias Reyne is the Murdock model without his gun; Mina Calder, Councilwoman Adaeze Roth and Isolde Marrow use the Ariana pack; the other citizens are still the hero pack's model. | `Core/PWLook.*`, `Core/PWAssetSettings.h`, `Actors/PWHostage` |
| Infinity Blade effects: the Cinder set throws real fire (dart, beam and a ground blast), a burning villain is on fire for as long as it burns, Psi Barrier puts a dome round the hero that lasts as long as the protection, and Teleport leaves a column of light. Without the pack these fall back to the hero pack's effects. `-PWSelfTest -PWPackProbe` photographs the packs' models, a selection of effects and these powers. | `Actors/PWPowerVisual`, `GAS/PWPlayerPowers` |
| The display's own lettering: Roboto and Roboto Bold Condensed, which come with the engine, drawn from their outlines at the exact size of the screen, so text is sharp at every resolution. Everything grows with the window (1.4 times at 1080p); `HudSize` on the `Feel=` line makes it all larger or smaller. Rounded panels, key caps, a round radar with north on it, health bars that show what the last blows took, and a rearranged hero screen | `UI/PWHUD`, `UI/PWHUDArt` |
| Display gallery (`-PWSelfTest -PWHudProbe`): every state and screen of the display, one picture each | `Test/PWSelfTestSubsystem.*` |
| More kinds of people: twelve outfits and six skin tones on the sidewalks (blouses, jumpers, dark tights) besides the officer on the beat, and new clothes for three of the citizens you rescue. Dr. Okafor wears a white field suit. All of it is written by `Tools/make_people.py` from short lists of colours | `Tools/make_people.py`, `Config/DefaultGame.ini` (CityLife People, Civilians) |
| Human gang members: the scrap gangs now also have Riflemen, Saboteurs and Redface enforcers, the Gilt Circle has Sentinels and Shoguns, with the gun, flinch and fall animations of their own models. Each villain draws one of the bodies for its kind; health, attacks and rewards are those of the usual one | `Config/DefaultGame.ini` (VillainLooks), `Characters/PWEnemyCharacter` |
| Talking: a contact turns to you and the view cuts to a close-up with a soft light on the face and their words along the bottom. `E`, moving, jumping, a power, a hit or a villain close by ends it, and messages that came up meanwhile are shown afterwards. Villains who are not fighting yet leave a talking hero alone. `bTalkCloseUp` and `TalkLight` are on the `Feel=` line | `Characters/PWPlayerCharacter`, `Game/PWContactNPC`, `UI/PWHUD` |
| Portrait studio (`-PWSelfTest -PWPortraitProbe`, sitters listed in `Saved/Portraits.txt`) and conversation and gang gallery (`-PWSelfTest -PWPeopleProbe`) | `Test/PWSelfTestSubsystem.*` |
| Character gallery (`-PWSelfTest -PWCastProbe`): every costume on the hero, the contacts and citizens in a row, then every boss look (`Saved/SelfTest/c*.png`). `-PWCharProbe` lists each model's parts and the colours they let you change. | `Test/PWSelfTestSubsystem.*` |
| Comic ink (`F7`): a 90s graphic-novel look over whichever city look is showing, off until `F7` is pressed, and the choice is remembered. **Picture:** light falls in a few clean tones instead of shading smoothly, worked out from the light itself so dirt and texture never turn into shadow, and shade keeps its colour instead of going black; black outlines round characters, vehicles and buildings (heavier on what is near, faint on leaves and faces); and a poster palette per city look (teal shadows and warm lights in the afternoon, purple and orange at sunset, deep blue at night). Glowing power effects are drawn on top of the ink. **HUD:** hit numbers and status words in outlined comic lettering that pops in; a big hit (at least 50 damage and 15% of the target's health) gets a sound-effect word in a burst ("WHAM!", "KRAK!") and a split-second of speed lines, at most once every 0.6 s; villain speech in balloons; panels with heavy black edges and hard shadows; the mission tracker as a pearl caption box. Every number is on the `Ink=` line (and `InkShadowTint`/`InkHighlightTint` on each `CityLooks` line) in `Config/DefaultGame.ini`. The two effect files, `Content/PW/Effects/M_PW_Ink` and `M_PW_Print`, are made by `Tools/make_ink_material.py` (the comment at its top says how to run it). Add `-PWInk` to any gallery or self-test run to take its pictures with the ink on. | `Actors/PWCityLook.*`, `UI/PWHUD.*`, `Tools/make_ink_material.py` |
| Gilt Seers heal: Gilded Mend restores 30% health to the most wounded Gilt ally within 11 m every 9 s, so Seers are the priority target | `GAS/PWEnemyPowers`, `AI/PWEnemyAIController` |
| Voice sounds (wordless effort cues from the asset packs): hero cast, pain and defeat; boss and giant monster attack, slam, pain and defeat. Throttled; not yet checked by ear | `Actors/PWPowerVisual` |
| Sound effects: footsteps timed to the feet in the animation, jumps and landings, light to heavy blows, falling bodies, every power, villains' shots, wind at speed, car engines and horns, pick-ups, fanfares and menu clicks. All made from maths by `Tools/make_sounds.py` (no recordings, so they are ours and are kept in git) and brought in by `Tools/import_sounds.py`. Loudness of each group is on the `Sound=` line of `Config/DefaultGame.ini` (1 = as made, 0 = off); each single sound is in the table in `PWSound.cpp` | `Core/PWSound`, `Content/PW/Sounds` |
| Heavier sounds from a bought sound library, for whoever owns one: `Tools/make_licensed_sounds.py "<library folder>"` layers its booms, cracks, whooshes and risers with our own crackle (the recipes are in that script) and `Tools/import_sounds.py` with `PW_SOUNDS=Licensed` brings the mixes in. The game then plays them in place of its own sound of the same name; `bUseLicensed=False` on the `Sound=` line turns that off. The recordings and the mixes are licensed, so git ignores them and the game is whole without them. Arclight's sounds are the first to have recipes | `Tools/make_licensed_sounds.py`, `Core/PWSound`, `Content/PW/SoundsLicensed` (not in git) |
| Sound recordings (`-PWSelfTest -PWSoundProbe`, without `-nosound`): plays short scenes and records what the game really sounds like (`Saved/BouncedWavFiles/*.wav`) | `Test/PWSelfTestSubsystem.*` |
| Scrap Enforcers enrage below 40% health: +50% damage for 12 s, once (the Scrap answer to the Gilt healers) | `Characters/PWEnemyCharacter` |
| Mindfire Aura (pool power, toggle): burns every villain within 4 m once a second while draining endurance | `GAS/PWPlayerPowers` |
| Artillery villains (Scrap Mortar / Gilt Bombard) join street gangs from level 5: slow, long range, shells land 1.5 s after a red warning ring appears | `GAS/PWEnemyPowers`, `AI/PWEnemySpawnGroup` |
| Timed "defuse the bombs" missions (the fifth mission, then every sixth): a clock on the mission panel, and the first mission that can be failed. A failed mission pays nothing and the contact offers a different job | `Game/PWGameMode`, `Actors/PWMissionObject` |
| Turncoat (pool power): the target villain is confused for 15 s and fights its own gang, which fights back; the gang does not notice the hero. Bosses and giant monsters are only dazed | `GAS/PWPlayerPowers`, `Characters/PWEnemyCharacter`, `AI/PWEnemyAIController` |
| Exploration: five hidden places (three on rooftops) marked by pillars of light, chosen the same way every session; finding one pays influence and XP | `Actors/PWExplorationMarker`, `Game/PWGameMode` |
| Five more badges (12 in all): Bomb Squad, Puppet Master, Monster Slayer, Sightseer, Urban Explorer | `Game/PWPlayerState` |
| Villains that snag on street furniture hop over it or step around it, and gather beneath a hero who is in the air instead of walking into walls | `AI/PWEnemyAIController` |
| Temporary powers as mission rewards, on `Q`: Shield Core (3 uses, from recover missions: heal and 60% damage resistance for 15 s) and Blast Charge (3 uses, from bomb scares: a heavy blast with knockback). One is carried at a time; saved with the hero | `Game/PWPlayerState` |
| Hush (pool power): the target and every villain within 6 m fall asleep for 20 s (bosses 5 s); the first hit wakes a sleeper, a hold replaces the sleep | `GAS/PWPlayerPowers`, `Characters/PWCharacterBase` |
| Power trays: a hero can know up to 18 powers (was 9). The number keys drive one tray of nine, `Y` swaps trays, and the other tray stays visible above the hotbar. The enhancement screen lists the active tray | `Characters/PWPlayerCharacter`, `UI/PWHUD` |
| Third villain faction, the Hollow (rift creatures): Hollow Biters poison with their bite, Hollow Wisps drain endurance from range, and a Hollow Brute bursts into poisonous spores when defeated. Poison shows on the HUD and the target window | `Characters/PWEnemyCharacter`, `GAS/PWEnemyPowers`, `Characters/PWCharacterBase` |
| Rescue missions: a gang holds a named citizen at a hideout. Defeat the captors, free the hostage with `E`, and they follow you on foot back to the contact. Offered from the seventh mission on, in place of every other crate hunt. The hostage is a blue placeholder pillar, like the contact | `Actors/PWHostage`, `Game/PWGameMode` |
| Hollow boss hunts: boss hunts now go round all three factions, and the Hollow's is a rift beast ("The Maw" and others) whose claws poison. Purge, a new inspiration dropped mostly by Hollow creatures, cures poison and blocks it for 30 s | `Game/PWGameMode`, `Game/PWPlayerState`, `Characters/PWEnemyCharacter` |
| City map on `M`: gang hangouts coloured by faction (grey when cleared), the contact, exploration places (named once found), street events, the mission objective and the hero's position and facing, north up with a 20 m grid | `UI/PWHUD` |
| Summon Familiar (pool power): a Psi Familiar at the hero's level follows you and blasts villains for 60 s (recharge 90 s). Villains ignore it, it catches up if left behind, only one at a time, and it fades when its time is up | `GAS/PWPlayerPowers`, `Characters/PWEnemyCharacter`, `AI/PWEnemyAIController` |
| Four more badges (16 in all): Rescuer, Guardian Angel, Exterminator and Summoner. Allies show as blue dots on the radar | `Game/PWPlayerState`, `UI/PWHUD` |
| Patrol XP: time away from the game builds a bonus pool (5% of a level per hour, up to one level). While any is left, XP earned is worth half as much again. Shown on the XP bar and the info screen | `Game/PWPlayerState` |
| Second contact: Dr. Maren Okafor, a rift researcher placed by code in a quiet street away from the first contact (a teal placeholder pillar; shown on the map and radar). She only works with heroes of level 4+, and her jobs are all about the Hollow: a beast hunt, then a rescue, in turn. A contact will not sign off another contact's job | `Game/PWGameMode`, `Game/PWContactNPC` |
| Emotes on `J`: four gestures from the hero's asset pack, one after another on each press; walking off ends the gesture | `Characters/PWPlayerCharacter` |
| Mission journal on `L`: the current objective and a saved line for each of the last 14 completed missions (what was done, and for which contact) | `Game/PWPlayerState`, `UI/PWHUD` |
| Titles on `U`: seven titles earned by level (5, 10, 15, 20) or badges (Rescuer, Exterminator, Urban Explorer), worn after the hero's name on the HUD and info screen; saved | `Game/PWPlayerState` |
| Rift events: from level 4, one street event in four is a rift a block or two away. Hollow creatures come through in two waves; defeat both before the clock runs out to close it for XP, influence and a Purge. Shown on the event panel, radar and map | `Game/PWGameMode` |
| Turned villains can be attacked: a villain under Turncoat can be clicked and hit by the hero's single-target powers (area powers and Tab still skip it), and it does not hit back | `GAS/PWCombatLibrary` |
| Villains notice the hero's helpers: a gang that has not seen the hero will go for a Psi Familiar or echo that comes within sight | `AI/PWEnemyAIController` |
| PR7 family look for general UI: panels, frames, titles and labels use the family's onyx, pearl and red-orange accent colours, set in one place at the top of `UI/PWHUD.cpp`. Colours that carry meaning (health, endurance, threat, factions) are separate | `UI/PWHUD` |
| Accuracy enhancement: a fourth enhancement type on `F4` in the enhancement screen, +10% chance to hit per slot for that power (to-hit stays capped at 95%) | `Game/PWPlayerState`, `GAS/PWCombatLibrary` |
| Story arc "The Gilded Ledger": three linked missions from the first contact (recover the ledger pages, rescue the bookkeeper, defeat the Ledgerkeeper), offered from the tenth mission on; finishing it leaves a souvenir in the journal and pays influence plus a free enhancement | `Game/PWGameMode`, `Game/PWPlayerState` |
| Resonance, the hero's inherent power (always on): each attack that lands adds +4% damage, up to five stacks (+20%); the stacks fade after 8 s without a hit and an area power counts once | `Characters/PWCharacterBase`, `GAS/PWCombatLibrary` |
| Respec (`K` twice on the enhancement screen): pay 400 influence per level to take back every power pick and choose again; enhancements in the forgotten powers come back as free ones | `Game/PWPlayerState`, `Characters/PWPlayerCharacter` |
| First-time tips: eight short hints (moving and the contact, targeting, resting, picking a power, inspirations, enhancements, debt, travel powers) that each appear once, when they first apply, in a small panel above the hotbar; saved with the hero | `Characters/PWPlayerCharacter`, `Game/PWPlayerState`, `UI/PWHUD` |
| Archetypes (`I` on the hero info screen): Adept (balanced), Striker (+15% damage, -15% health), Bulwark (+30% health, 15% less damage taken, -15% damage), Warden (powers cost 20% less endurance and recharge 15% faster, -10% damage). Free to change at level 1, the price of a respec after; saved | `Game/PWPlayerState`, `Characters/PWPlayerCharacter` |
| Messages draw on top of open screens (at the top edge), so a "press again to confirm" line is never hidden | `UI/PWHUD` |
| Second story arc, "What the Rift Remembers", from Dr. Maren Okafor (from her third job on): hunt the Burrower, rescue the lost surveyor, defeat the First Hunger. Its own saved progress, journal lines and souvenir; the journal lists both arcs | `Game/PWGameMode`, `Game/PWPlayerState` |
| Third contact: Aiyana Redhorse of the Lamplight Watch, a neighbourhood watch that looks after its own streets. Placed by code in another quiet street, away from the other two; works with heroes from level 2. Her jobs go turn about: someone to bring home, then stolen clinic supplies to fetch back. She has no story arc and leaves the others' arcs alone. Her look is a costume (`WatchContact` in the asset settings: a model plus hair and clothes as pieces) from the Linhi character pack; without the pack she looks like the first contact | `Game/PWGameMode`, `Game/PWContactNPC`, `Core/PWAssetSettings.h` |
| A hero look with a body of its own: "Trailblazer" on `F6` is the Linhi character, another skeleton than the standard hero. A costume may now carry a `Body` (idle, run, strikes, flinches, fall), an `AirAnim` (jump, fall and flight) and an `EmoteAnim`; the hero then moves by `UPWSimpleAnimInstance` instead of the Player's Animation Blueprint, kept over its feet (`bPinToSpot`) since the pack's strikes are made to lunge. Powers, sets and saves are unchanged. `-PWHeroBodyProbe` photographs every pose into `Saved/SelfTest/` | `Characters/PWPlayerCharacter`, `Animation/PWSimpleAnimInstance`, `Core/PWAssetSettings.h` |
| A ninth first-time tip points a level-1 hero at the archetype choice | `Game/PWPlayerState` |
| Archetype signature traits: Striker lands critical hits (10% chance, half as much damage again, "CRITICAL!" floater); Warden's holds, sleeps and confusion last 25% longer; Bulwark makes melee attackers take 20% of their hit back | `GAS/PWCombatLibrary`, `GAS/PWPlayerPowers`, `Game/PWPlayerState` |
| Enhancement drops: a defeated villain sometimes leaves a free enhancement (minions 3%, lieutenants 8%, bosses 30%, giant monsters always) | `Game/PWGameMode` |
| The self-test presses every game key for real (42 checks: W A S D, jump, sprint, travel power, fly down on C and Ctrl, help, emote, inspirations, rest, Tab, left click, powers, talk, the screen keys and F1-F4 on the enhancement screen) so broken bindings are caught | `Test/PWSelfTestSubsystem` |
| Fight probe in the self-test: a bot plays the hero with only the three starting powers and real dice against a street gang at its level, and the report gets a `BALANCE:` line (time to win, health left) | `Test/PWSelfTestSubsystem` |
| Mind Veil (level-up pool toggle): villains notice a veiled hero only from 30% of their normal range; the first hit from the veil is an "AMBUSH!" for 1.5x damage and ends it | `GAS/PWPlayerPowers`, `GAS/PWCombatLibrary`, `AI/PWEnemyAIController` |
| Primary power sets (`F5` on the hero info screen): Psionics (Mind Bolt, Psionic Lance, Kinetic Burst), Cinder (Ember Dart, Searing Lance, Flashfire: less damage up front, villains burn for 3-4 s, no knockback) or Arclight (below). Free at level 1, then the respec price; enhancements in the swapped powers are refunded | `Game/PWPlayerState`, `GAS/PWPlayerPowers` |
| Arclight, the energy blast set: Arc Bolt (quick, sometimes knocks its target over), Arc Cannon (heavy, usually sends it flying) and Starburst (explodes where it lands). Three more are offered at level-ups only to heroes with the set, always first in the list: Arc Wave (a wide cone), Longshot (1.5 s to charge, one very strong beam, 80 m; a stun breaks it off) and, from level 8, Daybreak (everything within 9 m is hit hard and thrown back). Changing to another set hands those three back as new picks | `GAS/PWPlayerPowers`, `Actors/PWProjectile`, `Game/PWPlayerState` |
| Psychic effects for the three starters and fifteen pool powers. In the console, enter `pw.PsiDetail 1` for fewer strokes and no new psychic lights or pose copies, or `pw.PsiDetail 2` for full detail. Applies on the next cast. The self-test checks for visible geometry with collision off and checks veil cleanup. | `Actors/PWPsychicFX`, `GAS/PWPlayerPowers`, `Actors/PWProjectile` |
| The look of the energy powers is our own: eight shapes (comet, ball, ring, cone, tube, winding ribbon, splinter, burst) written by `Tools/make_energy_shapes.py` as ordinary `.obj` models in `Art/Energy`, and two glowing materials. `Tools/import_energy.py` brings them in. **To reshape one in Blender**: File > Import > Wavefront (.obj), change it, export over the same file with the same name, then run the import script (how is at its top). Keep it lying along X and about the same size | `Actors/PWEnergyFX`, `Art/Energy`, `Content/PW/Energy` |
| The energy powers are drawn like a 1990s comic: fourteen heavier shapes made in Blender by `Tools/make_energy_blender.py` (four forks of lightning, two impact stars, two swarms of crackle dots, a torn beam, a shock dome, a ground splash, three chunks of street; run `blender --background --python Tools/make_energy_blender.py`, then `Tools/import_energy.py`), hard-edged "inked" shading with a white heart, a flat colour and a dark rim lightning that jumps about, rubble thrown from the street, and a camera shake on every hit. The inked drawing belongs to the comic look: with the comic ink (`F7`) off, over the realistic city, the same powers are drawn as light (glowing shapes, a white flare and an afterglow instead of the black star and dots); `pw.ArcInk 0` or `1` in the console forces one or the other. Big releases hold the hero for a beat, shove the view back (`PWFeel::Kick`) and, for the heaviest blows, hold the whole world for a few hundredths of a second (`PWFeel::Stop`; the hit pause setting scales it). Beams are drawn the comic way in both looks, as solid bands (`AddBands`: a broad white core, a pale edge and a sheath of the power's colour), and a bolt is such a beam reaching from the hand to wherever the bolt has got to | `Actors/PWEnergyFX.cpp`, `Tools/make_energy_blender.py`, `Tools/import_energy.py` |
| Energy picture gallery (`-PWSelfTest -PWEnergyProbe -UseFixedTimeStep -FPS=60`): every Arclight power, frame by frame | `Test/PWSelfTestSubsystem.*` |
| Ranged villains need a clear line of fire, not just sight: a gunner whose shot is blocked by a car or a corner walks round it instead of standing behind it shooting the car | `AI/PWEnemyAIController` |
| A new hero's first bosses (hero level 4 or lower, lowest notoriety) keep a small crew: two brawlers, no gunners | `AI/PWEnemySpawnGroup` |
| New-player probe (`-PWSelfTest -PWNewPlayerProbe`): a short separate run in which a bot plays a brand-new hero through two street gangs and the first mission's boss gang, and reports a `BALANCE:` line for each | `Test/PWSelfTestSubsystem` |
| Contacts and hostages are characters, not cylinders: the first contact, the rift contact and hostages each take a model from the asset settings (two alternate skins from the hero's pack), with a looping idle; hostages jog while following | `Core/PWAssetSettings`, `Game/PWContactNPC`, `Actors/PWHostage`, `Config/DefaultGame.ini` |
| City probe (`-PWSelfTest -PWCityProbe -PWLiveBehaviours`): a level 10 bot hero fights every street gang three times over, with the factions changing, and reports any fight not finished in 45 s along with what the surviving villains were doing | `Test/PWSelfTestSubsystem` |
| More gangs on the streets: at startup up to four extra hangouts (Salt Row, Foundry Lane, Station Square, Copper Street) are placed by code on open street far from the other gangs and the contacts. A spot must be walkable from the contact and physically open: solid ground, open sky and room to stand all round (this city has hollow buildings and a level hidden under the terrain). Hangouts in the level that share a place name are given names of their own | `Game/PWGameMode`, `AI/PWEnemySpawnGroup` |
| Safety nets for gaps in the level: a hero who ends up below the city or under the terrain is put back on the last solid ground they stood on; a villain that drops below the city goes back to its hangout | `Characters/PWPlayerCharacter`, `AI/PWEnemyAIController` |
| Taunt, the Bulwark's second trait (the City of Heroes tank's job): a Bulwark's hit pulls the villain it lands on and every villain within 8 m that is fighting someone else (the hero's pet, echo or a turned gang-mate), and they stay on the hero for 8 s whoever else hits them ("TAUNTED" floater). Other archetypes' hits only pull the villain they land on, until someone else hits it | `GAS/PWCombatLibrary`, `AI/PWEnemyAIController` |
| Costumes (`F6`, any time; the choice also shows on the hero info screen): the hero can change between the standard look and the extra looks listed under Costumes in the asset settings (two skins from the hero's asset pack, "Night Stray" and "Drifter", and three recolours, "Ember", "Frostline" and "Verdant"). Free, saved with the hero, and a Psionic Echo copies it | `Core/PWAssetSettings`, `Game/PWPlayerState`, `Characters/PWPlayerCharacter` |
| Two defensive inspirations dropped by villains: Lucky Break (villains are 25% less likely to hit you for 30 s) and Iron Hide (25% less damage taken for 30 s; it is kept, not wasted, while a stronger barrier is up). Both show a status line. Not sold in the shop | `Game/PWPlayerState`, `Characters/PWCharacterBase`, `GAS/PWCombatLibrary` |
| Robberies (from level 3, about one street event in four): a crew of four holds up a spot a block or two away. After 40 s, or once he is hurt or his crew is down, the bagman runs for a getaway point 50-80 m off (marked by a gold light) and does not stop to fight; holds still stop him. Drop him before he gets there for XP and double a street event's influence; if he arrives, or 90 s pass, he is gone. The radar marker follows the loot | `Game/PWGameMode`, `AI/PWEnemyAIController` |
| Create your hero: a brand-new hero (no save, level 1) starts with a panel on the left showing archetype (`I`), power set (`F5`) and costume (`F6`) with what each choice does; `Enter` starts the game. The hero stays in view so the costume can be seen | `UI/PWHUD`, `Characters/PWPlayerCharacter`, `Game/PWPlayerState` |
| Unreal's developer key shortcuts are switched off in `Config/DefaultInput.ini` (F1 wireframe, F2 unlit, F4 detail lighting, F5 shader complexity, F9 screenshot, `;` debug camera): the game uses those keys, and F5 was turning the whole picture into debug colours | `Config/DefaultInput.ini` |
| Save probe (`-PWSelfTest -PWSelfTestSave -PWSaveProbe`, run twice; delete `Saved/SaveGames/ParagonHeroSelfTest.sav` first): the first run is a brand-new hero who gets the create-your-hero panel and makes the choices with real key presses; the second checks that archetype, power set, costume and starting powers came back from the save | `Test/PWSelfTestSubsystem` |
| The HUD is laid out for 1280x720 and scales with the window: smaller windows shrink it, larger ones (1080p, 1440p, 4K) draw it 1.4, 1.8 and 2.6 times as large, always with sharp text. The controls panel (`H`) is in two columns so it fits a 16:9 screen | `UI/PWHUD` |
| A seventeenth badge, Heist Breaker, for foiling a robbery (saved). The hero screen lists badges in two columns | `Game/PWPlayerState`, `UI/PWHUD` |
| Police-band jobs: on the journal (`L`), `Enter` takes a small street sweep on the spot - no contact needed, paid when the last villain drops, half a contact mission's reward. Opens after the first mission; not available while on a mission | `Game/PWGameMode`, `UI/PWHUD` |
| Canvas HUD: vitals, XP, hotbar with cost and cooldown sweep, nameplates, mission tracker, messages | `UI/PWHUD` |
| Door missions (missions inside a building): a fourth contact, Captain Oriel Dask of the breach unit, stands apart from the others from hero level 2 and only hands out jobs that happen indoors. She marks a lit door on a building in a nearby street; `E` at the door takes the hero inside, to a place that is loaded for that job alone, and `E` at the lit door inside leads back out. Three kinds in turn: raid (defeat the boss at the far end), evidence (search the cases) and hostage (free them and bring them out; they come through the door with you). Villains wait inside in groups of three, the gang changes from job to job, and the marker and mission text always say where to go next (the door, the target, the way out, the captain). Random street events and ambushes hold off while the hero is inside | `Game/PWGameMode`, `Actors/PWMissionDoor`, `Actors/PWInterior`, `AI/PWEnemySpawnGroup` |
| The insides: each is a map from a bought pack, loaded 120 m under the streets when the job is taken and thrown away when it is handed in or dropped. They are listed on the `Interiors=` lines of `Config/DefaultGame.ini` (name, map, and optionally where the way in is): "the Meridian Annex" (SciFi Rooms & Corridors), "the Undercroft" (Underground SciFi) and "Halcyon Terrace" (Utopian City). While the hero is inside, the city's sun, sky, fog and clouds are switched off and the map's own are used; the maps' lamps are switched from baked to live light, or they would be dark. A place marked `bOpenAir=True` (the terrace) is hung 450 m above the city instead and keeps the city's own sun and sky. The floor that is used is everything the hero can walk to from the way in: where the widest villains can path, plus what lies behind doors and tunnels too tight for them, found by spreading out from the way in one step at a time. The bigger the place the more gangs wait in it (three to seven); a hostage is only ever held where the way back out is wide. The packs are git-ignored; a map that is not on the computer is replaced by three plain rooms built from engine cubes (`-PWBareInteriors` forces that) | `Actors/PWInterior`, `Actors/PWCityLook`, `Core/PWAssetSettings.h` |
| Door gallery (`-PWSelfTest -PWDoorProbe`): only the door-mission checks, about two minutes, with a picture of each street door and each inside. `-PWSelfTest -PWInteriorProbe -PWInterior=N` instead walks the camera round one inside and writes its floor plan to `Saved/SelfTest/interior_floor.csv` | `Test/PWSelfTestSubsystem.cpp` |

## First-time setup

1. Install **Visual Studio 2022** with the *Game development with C++* workload.
2. Right-click `ParagonWorld.uproject` → **Generate Visual Studio project files**, then open the project
   (or build `ParagonWorldEditor | Win64 | Development` in VS).
3. Add the Fab packs to this project from the Epic launcher (Fab library → *Add to project*).
4. In **Project Settings → Game → Paragon World Assets**, set:
   - `Player`: the Phase skeletal mesh and its Anim Blueprint
   - `Melee Minion` / `Ranged Minion`: Paragon Minions meshes and anim BPs
   - `Boss`: the Grux mesh and anim BP
   - `Contact`: any humanoid mesh
   - `Power Montages` (optional): keys `MindBolt`, `PsionicLance`, `KineticBurst`, `TelekineticSlam`,
     `PsychicMend`, `PsychicScream`, `MinionMelee`, `MinionShot`, `BossMelee`, `BossSlam`

   Any slot you leave empty shows as a colored placeholder cylinder, so the game stays playable without assets.
   Paragon meshes usually need Yaw Offset −90 (the default).

## Building the test level (DownTown)

1. Open a DownTown map and **Save As** `Content/Maps/Lvl_City` (your own map is committed; the DownTown pack is not).
2. In World Settings, set **GameMode Override** = `PWGameMode`, or clear it so the project default (`PWGameMode`) is used.
3. Place a **Player Start**.
4. Place a **Nav Mesh Bounds Volume** over the play area and press **P** to check the green navmesh.
5. Place a **PWContactNPC** near the Player Start.
6. Place a few **PWEnemySpawnGroup** actors on the streets for XP (the defaults are fine).
7. In the warehouse, place a **PWEnemySpawnGroup** with:
   `Spawn Boss` ✔, `Is Mission Target` ✔, `Spawn On Mission Start` ✔, `Location Name` = "the warehouse",
   `Group Level` 2–3.
8. Under Project Settings → Maps & Modes, set the Editor Startup and Game Default Map to `Lvl_City`.

If the level has no contact, the mission is handed out automatically after 2 seconds, for quick testing.

## Controls

WASD move · Mouse aim · Space jump / fly up · C or Ctrl fly down · 1–9 powers · F flight ·
Tab next target · Left click target the enemy under the crosshair · Shift sprint on/off ·
Z X V B use an inspiration (buy one on the enhancement screen) · Q temporary power · R rest · G auto-attack · P hero info · O notoriety · T switch travel power · N enhancements · M city map · L mission journal (Enter there takes a police-band job) · U title · K respec (twice, on the enhancement screen) · I archetype (on the hero info screen) · F5 power set and F6 costume (on the hero info screen) · J emote · Y swap power tray · E talk / search a crate · F1/F2/F3 choose a power on level-up · H controls panel ·
F7 turns the comic-book ink on and off · F8 changes the city's look (afternoon, sunset, night, as shipped) · F10 twice erases the saved hero and starts over at level 1

Powers go to your selected target (shown top-centre, name coloured by how dangerous it is). With
nothing selected they go to the enemy under the crosshair, which then becomes your target.

## Arcadia Galleria V9

The V9 preview uses -PWArcadia with -PWPsychicPreview in PWFractureMode. The separate scene archive includes BuildArcadia.py and setup notes. The importer creates two local materials, ten textures and the mall audio under /Game/PW/Arcadia09. Keep the downloaded assets outside Git. The preview reads Saved/Arcadia09/Arcadia.pwf for architecture and collision and Saved/Arcadia09/ArcadiaProps.pw9 for instanced furnishings. Each prop batch contains a triangle list followed by placements in metres, uniform scale and yaw in degrees. Lost in 1987 adds stepped seating, shutters, new props and surface wear. The portal distorts a rendered view of Ground Zero. The second level is never loaded. Escalator motion is visual only. The step colliders stay fixed. Room sounds use distance and obstruction, with recorded reflections in the clips. The additional scene dressing leaves powers, saving and the city renderer alone. Use F for flight or the fixed escalator steps. -PWArcadiaNoMusic isolates the environmental sound and -PWFracturePostcards records nine room views. Use -PWArcadiaLow to reduce shadow and fog cost. Use -PWArcadiaProfile to log visible architectural layers and a frame delta sample every two seconds. Three footstep sounds are selected by zone and escalator position.

## The Fracture V3

The V3 kit bakes reusable Blender meshes into seven new geometry layers and imports the T_Foundry texture masks locally. Static architecture and the ink material are confined to this preview. No F7 toggle is needed.

Capture The Fracture V3.cmd adds -PWFracturePostcards for six timed camera views. This separate session writes to Saved/Screenshots/FractureV3 under a new folder per run and quits. Normal play has no camera automation.

Use Play The Fracture V3.cmd from the private V3 kit. The PWF3 reader requires all 20 scene layers. V1 and V2 use separate data folders. Check The Fracture V3.cmd tests layer registration and the traversal route. The Hollow surrounds the landing, the Spires rise above the crossing, Dead Transit sits at the east relay, Ground Zero surrounds the main gate and the Inversion hangs overhead. Only the three original gates teleport. The smaller tears are scenery.

The private launcher supplies the scene data in Saved/FractureV3/Fracture.pwf and creates M_Fracture in /Game/PW/Fracture03. Use the launcher with the Ajax preview to open /Engine/Maps/Entry?game=/Script/ParagonWorld.PWFractureMode with -game -PWPsychicPreview -PWAjax -PWFracture. Add -PWSelfTest to check the landing, portal and fall recovery. F toggles flight. Walk through the large ring, then the west and east relays to complete the circuit. The city and its mission timers stay outside this exploration mode.

## Psychic preview

The synced Ajax V2 kit uses the local AjaxPreview02 folder. To try Arclight and door missions, add `-PWArcPreview` to `-PWPsychicPreview -PWAjax`. This separate development session starts at level two with the six Arclight powers in slots 1 through 6 and twelve psychic powers. Omit the extra flag for the full psychic trays. Both modes ignore saves and share the endurance and cooldown overrides. F6 cycles through the configured costumes, including Trailblazer when its pack is installed.

For a local Ajax costume, import the private skinned mesh with the same skeleton as the configured player and set PreviewHero in DefaultGame.ini. Leave local assets out of Git. Use -PWPsychicPreview -PWAjax in a development game to start in the last costume slot. F6 wraps to standard Phase. Missing or incompatible meshes fall back to the standard model. The optional material parameter Trailing receives a world-space offset in centimeters. Add -PWSelfTest to check the loaded mesh and the return to Phase.

FX 4 adds per-power lens and sound responses, illustrated impact holds, cast afterimages and ground fragments.
Run the generator again to make eight original accents and a temporary ground mark in the test project.
Use `pw.PsiWeight 0` for FX 3 on new casts, `pw.PsiRecoil 0` for no added lens motion or
`pw.PsiBass 0` to mute the extra accents. Set each to 1 to restore. Add `-PWPsiWeightCheck`
to the brush and volume checks for Burst timing. Verify audio and motion in regular play.

Psychic FX 3 adds branching currents, trails, pose flashes, light and animated shells to the 18 powers.
Run the material generator below again for the new PsiShell03 and PsiLens03 assets.
Use `pw.PsiFX 2` for cinematic (default), `pw.PsiFX 1` for balanced, or `pw.PsiFX 0`
for the previous artwork. Changes apply to new casts at full detail. Recast toggles to compare.
The shimmer remains visible if the renderer disables refraction. The burst dust and fragments
are cosmetic and do not sample or change the environment. Add `-PWPsiVolumeCheck` with
`-PWPsiBrushCheck` to the cinematic preview self-test for the actual Burst dome and
construction checks on all 18 primary styles. The latter do not simulate combat.

For optional animated edges, impact flashes and status symbols on all 18 powers, run
`Tools/build_psychic_brush.py` once with Unreal Editor Python in the test project and restart.
This generates `/Game/PW/Psychic/M_PW_Brush01` locally. At full detail, compare `pw.PsiBrush 0`
and `pw.PsiBrush 1` in the console. Missing material or reduced detail keeps the original strokes.
Add `-PWPsiBrushCheck` to the psychic preview self-test to check slot three and capture a Burst frame.

Launch a development build with `-game -PWPsychicPreview` for a fresh level 1 hero with all 18 psychic powers.
Use 1 through 9 and press Y to change trays. The preview hero has unlimited endurance and no power cooldowns.
Auto-attack keeps its usual rhythm. Targets, range, status effects and enemy cooldowns still apply.
Hero saves are disabled for this session. Omit the flag for normal play.
Combine the flag with `-PWSelfTest` to check the initial grants and take pictures of both trays instead of running the full suite.

## Automated self-test

The game can play itself and check that everything works (close the Unreal editor first):

```powershell
& "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" "C:\Users\ARYEZ\ParagonWorld\ParagonWorld.uproject" -game -windowed -ResX=1280 -ResY=720 -PWSelfTest -PWSelfTestWarmup=25 -nosound
```

It runs for about ten minutes (flight, all three powers, enemy AI, level-up and power choice, the contact
mission, boss, defeat and respawn), then quits. Results land in `Saved/SelfTest/`: `report.txt`
(PASS/FAIL per check) and numbered screenshots. The code is in `Source/ParagonWorld/Test/` and only
activates with the `-PWSelfTest` flag. It never reads or writes your saved hero.

The scripted run switches random world behaviour off (wandering, fleeing dice, random gangs, street
events) so its checks are repeatable. Add `-PWLiveBehaviours` to the same command line to soak-test with
everything on; a couple of scripted checks may then skip themselves.

## Play-test checklist

Press Play in the editor (or Alt+P) on `Lvl_City`, click in the viewport, then:

1. Phase stands in the street, camera behind her, HUD visible (health, endurance, XP, hotbar, mission).
   A brand-new hero also gets a "CREATE YOUR HERO" panel on the left: `I` changes archetype, `F5` power set,
   `F6` costume (move the mouse to look at her), `Enter` starts. `H` shows every control at any time.
2. WASD + mouse to move and look. `F` toggles flight (Space up, C down); endurance drains while flying.
3. Walk towards a group of minions. Put the crosshair on one: `1` Mind Bolt, `2` Psionic Lance, `3` Kinetic Burst.
   Yellow numbers = damage you deal, red numbers + red screen edge = damage you take.
4. Defeating a group levels you up: press `F1` or `F2` to pick a new power (it lands on key `4`).
5. Follow the mission tracker to Agent Veyra Holt, press `E`. The boss group appears; defeat the boss.
6. Return to the agent and press `E` to complete the mission (+400 XP).
7. If you are defeated you respawn after 4 seconds with your level and powers, and five seconds of protection.

Then the City of Heroes-style systems, roughly in the order you will meet them:

8. `Tab` or left click selects a villain. Its name appears top-centre, coloured by level (grey/green/blue =
   easy, white = even, yellow/orange/red/purple = dangerous). Powers now go to that target; some attacks MISS.
9. Press a power while it is recharging: it gets a red "QUEUED" ring and fires by itself when ready.
10. `Shift` toggles sprint. `R` rests (stand still to recover fast). `T` switches the travel power that `F`
    toggles: Flight, Super Jump, Super Speed. A fourth, Teleport, is a single jump per press.
11. Villains drop inspirations into the tray bottom-left; use them with `Z` `X` `V` `B`.
12. After the first mission talk to the agent again: you get street sweeps and boss hunts in turn. Follow the
    yellow arrow / radar square. A boss below half health calls reinforcements.
13. `N` opens Enhancements: number key picks a power, `F1`/`F2`/`F3` buys Damage/Recharge/Endurance with influence.
14. `P` shows your record and badges. `O` raises notoriety (tougher, bigger groups) for groups that spawn afterwards.
15. From level 3, being defeated adds XP debt (shown on the XP bar). Gold-armoured Gilt Circle villains appear
    on the streets; their Templars can hold you for a moment ("HELD").
16. `H` lists every key. `F10` twice starts a new hero.
17. `G` toggles auto-attack: power 1 fires by itself at your selected target (green "AUTO" frame on the hotbar).
18. On the Enhancements screen (`N`), `Z` `X` `V` `B` buy inspirations with influence.
19. The fourth mission (and every third after it) is "Recover the stolen crates": follow the arrow to a glowing
    gold crate, stand next to it and press `E`. Searching takes a moment and stops if you are hit or walk away.
    The fifth mission is a bomb scare: red bombs instead of crates, and a countdown on the mission panel. Defuse
    them all with `E` before it reaches zero, or the mission fails (talk to the agent for another job).
    Handing in a recover mission gives a temporary power, "Shield Core x3", shown next to the inspiration tray:
    press `Q` to use a charge. A bomb scare gives "Blast Charge x3" instead (it replaces the one you carry).
20. Gilt Seers heal their allies (a green beam) and their bolts slow you ("SLOWED"). Take the Seers down first.
    Scrap Enforcers instead get angry when badly hurt ("ENRAGED" in the combat log): finish them quickly.
    From level 5 a gang also brings a Scrap Mortar (or Gilt Bombard). A red ring on the ground means a shell is
    coming: step out of it before it lands.
21. After some missions an "AMBUSH!" message appears and a crew of four charges you from behind.
22. Now and then a "CITY ALERT" street event is a giant monster, Cinderback. It is far tougher than a boss.
23. "Mindfire Aura" from a level-up choice is a toggle: press it once to burn villains around you, again to stop.
    "Turncoat" confuses one villain: it attacks its own gang for 15 seconds and its name turns green. You cannot
    hurt it while it is on your side. Try it on a lieutenant before the gang has seen you.
    "Hush" puts a whole cluster of villains to sleep ("Zzz"). Each one wakes when hit, so pick them off one at
    a time, and keep area powers and the aura away from the sleepers.
    Take "Psionic Echo" from a level-up choice: it summons a copy of the hero that fights beside you for 30 seconds.
    Look for tall pale-blue pillars of light: five hidden places, three of them on rooftops (fly up). Walk into
    a pillar to claim it. `P` lists the badges.
    Once you know a tenth power a second tray appears above the hotbar: `Y` swaps which tray keys 1-9 use.
    Some street gangs are now Hollow creatures. Watch for "POISONED" under your health bar after a bite, your
    endurance dropping when a Wisp looks at you, and step back before a Brute goes down.
    The seventh mission is a rescue: clear the gang around the blue pillar marked "(hostage)", press `E` next
    to it, then walk back to the contact and check that it keeps up (it catches up in one step if you fly off).
    "Summon Familiar" (shown as "Pet") calls a small blue wisp labelled "(your ally)". Check that it shoots
    at villains on its own, follows you when you walk or fly away, and vanishes after a minute.
    From level 4, open the map (`M`) and visit the second contact, Dr. Maren Okafor, for Hollow jobs.
    From level 2, the map (`M`) also shows a third contact, Aiyana Redhorse. Her jobs are rescues and stolen crates, turn about.
    Press `F6` until it says "Costume: Trailblazer" to play as the Linhi character. Run, jump, fly, use powers and get hit: she should move naturally and never slide away from where she stands.
24. Villains shout when they spot you (speech bubble and combat log), and should now walk around fences and
    buildings to reach you instead of getting stuck on them.
25. Watch the villains move (new, and only checked in still pictures): they should ease between standing, running
    and attacking instead of snapping; swing in more than one way; flinch when you hit them; slump under a hold
    with stars overhead; get thrown by Telekinetic Slam and Kinetic Burst; and fall in different ways. A few
    seconds after a villain falls its body should break apart in a burst of scrap. Say if any of it looks wrong,
    too slow, too floaty (the knock-back especially) or too busy.
26. Watch the effects (also new): a muzzle flash when a Spark Gunner fires, a column of light when you level up,
    a flash where ambushers and rift creatures appear, a dust wave when a boss winds up its Ground Pound. The
    first time each effect appears in a session it can be a moment late while Unreal prepares it.
27. Watch the hero (new, and only checked in still pictures): each power should have its own cast, such as arms
    flung wide for Kinetic Burst, hands to the head for Psychic Scream and a pointing throw for Telekinetic
    Slam. Standing still the whole body moves; running, only the upper body. The hero should hunch briefly when
    hit, slump with stars overhead when held, stagger when a boss throws them, fall down when defeated (go limp
    if defeated in the air) and rise from a crouch on returning. Levelling up while standing still plays a
    hand-on-hip pose that ends when you move. Say which casts look wrong for their power.
28. Look at the city (new lighting, only checked in still pictures and only timed standing still): press `F8` to go through Afternoon, Sunset,
    Night and As shipped. Say which you like to start in, whether shadows are too dark to see villains in, whether
    Night is too dark or too blue, whether glow around powers is too strong, and whether anything flickers or
    the frame rate drops in a big fight or when flying fast. Watch windows and wet road for shimmer.
29. Look at the HUD (new, and only checked in still pictures): each power on the hotbar has its own picture. Say
    which pictures do not suit their power, whether any are hard to tell apart at a glance, and whether the key
    number and endurance cost in the corners are easy to read.
30. Look at the people (new, and only checked in still pictures): press `F6` through all six costumes; talk to Agent
    Veyra Holt and compare her with your hero; take a rescue mission and a few boss hunts and see whether each citizen
    and each named boss looks like their own person. Say which colours look wrong. Dr. Imre Solace,
    Professor Wen Halloran and Tomas Edevane still share the hero's model until there is a civilian man to use. Then
    change to the Cinder set (`F5` on the hero info screen) and use all three fire powers, Psi Barrier and Teleport: say
    whether any effect is too big, too bright or hides the fight.
31. Look at the comic look (new, and only checked in still pictures): press `F7` to make the game look like a graphic
    novel. Press `F7` again to turn it off and compare, and try it in each `F8` look. Watch, while moving and turning
    the camera, for: outlines that flicker or crawl; hard edges between light and shade that jump about; dark villains that are
    hard to read in a fight; and patches on the road. In a fight, check the outlined hit numbers, the "WHAM!" bursts and speed lines on big hits (say if they come
    too often or the flash bothers you), and the villains' speech balloons. Say what you want more or less of: line
    thickness, number of tones, depth of shade and palette are each one number on the `Ink=` and `CityLooks` lines in
    `Config/DefaultGame.ini`. The lettering still uses the engine's plain font; a comic typeface needs a font file.
32. Look at the living city (new; checked by script and in still pictures, never watched moving): stand at a junction
    for a minute, then walk about. Say whether cars turn and brake believably, whether people's feet slide, whether
    anybody or any car gets stuck, pops into view or disappears while you look, and whether there is too much or too
    little of either. Stand in front of a car, jump on one, and start a fight near some people. Nearly everybody is a
    recoloured version of one woman's model, plus an armoured officer: more kinds of people need another asset pack.
33. Feel the movement and hits (new; checked by script and in still pictures, never felt in the hand): run, sprint,
    jump, turn hard, fly fast and stop, and step off a roof. Then finish a villain with your strongest power. Is the
    shaking too much or too little? Does the camera trail too far behind? The shaking is one number on the `Feel=` line.
34. Listen (new; measured and recorded by script, never heard by a person): run, jump, drop off a roof, fly fast, fight,
    use every power, stand in front of a car, and open the menus. Say which sounds are too loud, too quiet, too frequent
    or just wrong, the hero's and the boss's voices included. Whole groups are turned up and down on the `Sound=` line.
35. Play the energy blasts (new; checked by script and in still pictures, never seen moving or heard by a person): on
    the hero info screen (`P`) press `F5` until it says Arclight, then fight a gang with 1, 2 and 3. At each level-up the
    next Arclight power is the first choice (`F1`). Say whether the knockback is fun or makes villains hard to reach,
    whether Longshot takes too long to charge, and whether any flash, Daybreak's above all, is too bright.
36. Meet the people (new; checked by script and in still pictures, never seen moving by a person): talk to Agent Holt
    (`E`) and look at the close-up. Is it nice, or in the way after the third time? Then watch people on the sidewalk,
    and fight a scrap gang and a Gilt gang: say whether the human members move and shoot believably.
37. Read the display (new; checked by script and in still pictures): play as usual and say whether any text is still too
    small or in the way. `HudSize=1.15` on the `Feel=` line of `Config/DefaultGame.ini` makes everything 15% larger, up to what fits.
38. Go indoors (new; checked by script and in still pictures, never played by a person): at hero level 2 or more, find
    Captain Oriel Dask (a contact marker a short walk from the others), take her job, follow the marker to the lit yellow
    door and press `E`. Say whether the place is too dark or too bright, whether the fights have enough room, whether you
    ever got stuck or lost, and whether the way out was easy to find. Do three jobs to see both places and all three kinds.

## Git

Purchased content folders (`Content/Paragon*`, `Content/ArianaCharacter`, `Content/InfinityBlade*`, `Content/PolyPixel`, `Content/Fab`, ...), the car paints copied from the city pack (`Content/CityCars`), the city level copied from the DownTown demo map (`Content/Maps/Lvl_City.umap`) and all build
output are ignored in `.gitignore`. If you add maps or other binary assets of your own, consider Git LFS
for `*.uasset` and `*.umap`.

## Mission environment study 01

The standalone Ajax preview accepts -PWSite=1 through -PWSite=20 with -PWPsychicPreview and PWFractureMode. Use the separate Windows environment kit to select a location. The launcher generates the local materials under /Game/PW/Sites01 and deploys only the selected geometry under Saved/Sites01. This leaves the V9 mall available with its existing switches and files. These scenes are free exploration layouts. Mission scripting and encounters are outside this preview.

## Blacksite Omega V2

Use the separate Windows kit with the original UndergroundSciFi and SciFiRoomsCorridors folders installed. The pinned preview passes -PWSite=1 -PWOmegaV2 in psychic preview mode. Eight connected rooms share collision and include local mesh placements loaded from Saved/Sites01/Omega.csv. The launch log reports the mounted placements. Walk the central route, use the stairs to the observation gallery and pass either side of the reactor. Optional -PWFracturePostcards captures 24 viewpoints. This is an exploration build without encounters or objectives.

### Blacksite walkthrough (Windows, isolated preview)

Use Record Blacksite Omega.cmd in the recorder kit. It supplies -PWRecordOmega with a unique -PWTourPipe session, -PWSite=1 -PWOmegaV2 -PWPsychicPreview and a 1280x720 SDR viewport. The recorder requires all 270 component registrations. Each sector has a hidden/visible pair for visual checks, separate from the 3600 visible frames sent to FFmpeg. Audio comes from the timed tour mix. Use -PWSelfTest with the site and preview flags without recording to check the eight layers and component count. These are individual mesh placements in custom rooms, not the two complete demonstration levels.

### Blacksite Omega V3 (optional Windows preview)

Use Play Blacksite Omega V3.cmd with both original indoor packs. Page Down transfers from Intake to Lower Lab, Page Up returns and Home recalls Ajax. The private kit loads the configured first and second Interiors maps directly with PWFractureMode, -PWBlacksiteV3 -PWAjax -PWPsychicPreview. Authored mesh transforms, materials, lamp properties and post-process volumes stay in the level. Static lamps become movable in memory for Lumen. No replacement rooms are generated. Record Blacksite Omega V3.cmd records twelve views per map with the timed stereo mix. The recorder uses separate 1800-frame passes. Add -PWSelfTest to a play run to check the active wing.

### Blacksite Omega V4 modular preview

Run Play Blacksite Omega V4.cmd from the V4 kit. PWFractureMode builds an original eight-sector layout in /Engine/Maps/Entry with -PWPsychicPreview -PWAjax -PWBlacksiteV4. The first two interior settings supply the pack roots. No demonstration levels are opened. The builder reads actual bounds, places native-size meshes, and logs per-module counts. Use Home for the entrance. The recorder follows 24 camera moves in a single 3600-frame pass with the original environmental mix. Use -PWSelfTest on the play launch to check readiness. The optional kit requires installed packs and leaves normal play alone.

### Blacksite Omega V4.1 rendering check

Run Play Blacksite Omega V4.1.cmd with the same original project. This revision uses individual static mesh components with native material slots and logs their paths under Omega41. It lights the lower half of each bay more directly. Check the floor at Security and the tubes in Research and Reactor. If checkerboards remain, use Collect Unreal Errors.cmd from the extracted kit after closing the game. Review the report for local paths before sharing it.

### Blacksite Omega V5 industrial preview

Extract the V5 kit and run Record then Play.cmd with your original project closed. This preview branch uses the existing -PWBlacksiteV4 mode switch to retain Ajax, travel and recording behavior. The launcher checks for V5 assembly in the log. It links the existing local Props directory plus both indoor packs, Phase and Infinity Blade Effects. A three-minute camera pass with a timed stereo mix precedes free exploration. Use Home to return to Security.

Add -PWSelfTest to a play run to check the 11 passage frames, 720 deck and overhead panels, eight ceiling fans, twelve ambient emitters and prop clearances. Check the reactor arch orientation, lighting, steam, cabinet doors and overhead wiring visually in Unreal. Search the log for Omega5 and check Module-report.txt for counts and skips. No pack files need editing.

### Blacksite Omega V5.1 | correction 1

Test the isolated preview with the same V5 arguments. Confirm the V5.1 utilities log line. In the test checkout, link the installed PW/Props subfolder separately alongside the existing packs before launch. Do not link all of PW or overwrite local content. The older V5 launcher pins the previous revision. Use the PR head for this test.

The fitout check now requires 22 pipe runs, 11 cabinets and 11 devices. A missing or rejected utility increments omissions. Compare Research against Security under the shared D finish, inspect Maintenance and Reactor, check floor readability in flight and verify that the city objective stays hidden in this preview. The original V5 assembly marker remains for recorder compatibility.

### Blacksite Omega V6 | full-detail interior layer

Same isolated preview and arguments as V5.1. When the Sicka sci-fi interior kit is installed, a second layer is built over the same eight sectors: duty and processing stations with wall screens, cargo, holographic readouts, three containment cells behind red light grids with steam, service runs and machinery, a surveillance wall, reactor conduits with discharge, and lit exit markings. The laser pack supplies the cell grids and the reactor discharge; without it those are left out and the rest is built. Without the interior kit the V5.1 site is built unchanged. Add `-PWOmegaV51` to switch the layer off for comparison.

New floor pieces are placed by their real bounds and refused if they would stand in a passage lane or in another prop. The beams and projections have no collision. With the layer on, three V5.1 points are corrected: the two housing signs hang on wall bays so they cannot be read from behind, the bench device is scaled to the desk, and the reactor no longer uses the stained stripe panel. A bunk in the containment doorway and a shelf in the evacuation corridor are not placed. With `-PWSelfTest` the report adds one check for the layer; search the log for Omega6 for the counts (105 pieces, 86 projections, 25 beams, nothing left out). Link `PW/Doors` beside `PW/Props` in a test checkout so the utility props find their steel.

### Blacksite Omega V6 | owner review 1

After the owner walked the first pass: nothing stands on the floors (the V5.1 furniture, the passage cabinets, both housings and the new floor pieces are withheld; the posts, the sealed door, wall pieces, overhead runs and projections stay), every lamp runs at half strength, the reactor keeps only its overhead conduits and three wall projections until its core is redesigned, and the cell grids are steady solid lines (thin rods in the kit projection material) instead of the laser pack beams. `-PWOmegaFloorProps` brings the floor pieces back for comparison. The log line now reads 64 pieces, 70 projections, 21 grid lines, and how many floor props were withheld.

### Blacksite Omega V6 | reactor core

When the Modular Sci-Fi Mechanic Base pack is installed the reactor gets a core: a ring platform on the floor, a second under the ceiling with three machine arms reaching in, a steady column of light between them with three projection rings, and two power generators against opposite walls with a pipe above each (9 pieces, logged as `Omega6 reactor core pieces=9`). Without the pack the room keeps its conduits and wall projections and the log says the core was left out.

### Blacksite Omega V6 | owner review 2: one mood

The owner asked for the whole site to be lit the way Maintenance is. With the layer on, every sector uses the Maintenance tint and ceiling fixtures, the layer's own lamps are the same warm yellow, and the projections are dyed to match and glow at 8 instead of 20 (they were colouring the rooms more than the lamps). The containment cells keep their red, a pulsing alarm keeps its colour, and the monitor screens are untouched. Lamp strength is 0.375 of V5.1 (halved at review 1, a further quarter off at review 2).

### Blacksite Omega V6 | two-storey reactor

When the Sci Fi Reactor pack is installed (`/Game/TheReactor`), the reactor room becomes a chamber two storeys tall. The floor drops one storey to a pit; the four doors open onto a railed ring of the original floor panels at door level; two flights of the pack's stairs come down the north-east corner by a landing; and the core (base, six columns, sphere, cap) stands in the pit and rises through the ring. The sphere burns in the site's warm yellow and the pack's lettered band is left out. The fall-out recall is judged 9 m down over the pit instead of 2 m. `-PWOmegaFlatReactor` keeps the single-storey room; without the pack the room is as before. Log: `Omega6 deep reactor pieces=33`; floor panels 701 instead of 720.

### Blacksite Omega V6 | lift and reactor level

When the Sci Fi Reactor pack is installed (`/Game/TheReactor`), the reactor is no longer on the main floor. The sealed door at the end of Emergency Evacuation is a lift: stand at it and press `E` to ride down, and `E` at the same spot below to ride back up (`Home` also returns to the site). Sector 07 on the main floor becomes the single-storey Power Relay room.

The reactor level is the pack's own finished hall, read as a plan from its map and rebuilt from our own actors far away from the site: the entry corridor, the circular hall about 58 m across and several storeys tall, its ring balconies, stairs and core. Its sky, sun, fog, film cameras and doors are left out, as are its steam and spark effects and the band that carries the seller's lettering. The lift lets out in the entry corridor, with the pack's outdoor apron walled off. The pack's lamps are replaced by ours at the same spots and colours, with a grid of soft fills; `-PWReactorLight=2` doubles them.

`-PWOmegaNoReactorLevel` leaves the level and the lift out. `-PWOmegaPitReactor` brings back the two-storey pit in sector 07 described above instead. Without the pack neither exists and the room is the V6 reactor core. The self-test checks that the level loaded and that the lift reaches a floor below and returns.

The reactor level has its own air: a thick red-brown haze in place of the missing sky, red and amber lamps on the apron outside, and a darker picture while the hero is down there (`-PWReactorDim=1.3` is the default, in stops; `-PWReactorFog=0.02` the haze). The main floor is one step darker too (`-PWOmegaDim=0.45`; `0` gives the earlier brightness).

### Blacksite Omega V6 | long corridor and blast door

The pack's own corridor to the hall is four sections long. The entrance building is pushed 30 m further out and the gap is filled with ten more of the pack's 3 m corridor sections (arched side panels, outer skin, floor, ceiling lamps, a rib every fourth section), with an unseen floor and walls behind them so nobody can leave through a panel. The lift now lets out at the far end. Where the corridor meets the hall stands the pack's heavy two-leaf blast door in its own white frame (the plain frame that stood there is left out), shut and solid: press `E` beside it to open it. `-PWDoorLight` uses the pack's lighter door instead; `-PWOmegaDoorShut` keeps the self-test from opening it, for pictures. Corridor and entrance lamps are kept low, and the red and amber outside lamps stand clear of the entrance building so they do not light its rooms through the walls. The self-test checks the ten sections, that the door blocks while shut and that it lets the hero through once open.

### Blacksite Omega V6 | the great room

The reactor hall and its entrance building stand in a walled great room, 110 m by 190 m and about 56 m tall: 1080 of the pack's patterned wall panels drawn as one instanced mesh, washed by amber lamps at two heights (`-PWCavernLight=4` is their strength). One more floor panel, with solid ground under it, closes the gap just inside the blast door. The self-test checks that the walls are there.

### Blacksite Omega V6 | villains

Every room but the entrance holds a villain gang, two in the larger rooms, as behind a mission door: Gilt Circle on the main floor, Hollow on the reactor level. The preview's map is empty, so the walkable area is made while the game runs. `-PWOmegaNoVillains` leaves them out. The self-test checks that at least 21 villains stand in the site and that a path runs from the entrance to the last room.

### Blacksite Omega V7 | wall equipment and specimens

Use the V6 preview checkout with the same local contents. Link the Bunker, Fab (military barracks), Clinic, Alien_Biomass, Modular_Scifi_Mechanic_Base and Data_Center folders under Content for the complete pass. Keep these packs local. From the built project folder, with the editor closed, launch in PowerShell:

```powershell
& "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" "$PWD\ParagonWorld.uproject" "/Engine/Maps/Entry?game=/Script/ParagonWorld.PWFractureMode" -game -PWPsychicPreview -PWAjax -PWBlacksiteV4 -PWOmegaV7 -log
```

Compare with the same run without `-PWOmegaV7`. V7 requires the standard V6 clear-floor layer (Sicka installed, no `-PWOmegaV51` or `-PWOmegaFloorProps`). It adds clearance controls, a roster and clock, lab scanners, three growths behind the red grids, electrical boxes, data equipment and emergency supplies. Check orientation, readable labels, wall contact and sightlines on foot and in flight. The lift and reactor use V6 behavior.

Add `-PWSelfTest -PWOmegaRequireV7Art` for all 15 mounts and the existing route, villain and lift checks. Look for `Omega7 wall mounts placed=15/15 missing=0 rejected=0` in the log and review Saved/SelfTest/report.txt. For a fallback test, leave an optional pack such as Clinic unlinked in a separate checkout and omit only `-PWOmegaRequireV7Art`. Expect two missing Clinic mounts and zero rejections. Missing packages are skipped individually. The optional mesh references are under OmegaV7Meshes in DefaultGame.ini.
