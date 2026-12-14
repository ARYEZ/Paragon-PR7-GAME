#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "PWAssetSettings.generated.h"

class USkeletalMesh;
class UAnimInstance;
class UAnimMontage;
class UAnimSequenceBase;

/**
 * One look for the city: where the sun is, how strong the sky and fog are, and the picture grade on top.
 * The level is never changed on disk; these are applied when the game starts and when F8 is pressed.
 */
USTRUCT(BlueprintType)
struct FPWCityLookSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Look")
	FString Name = TEXT("Look");

	/** Leave the level exactly as its asset pack made it (everything below is ignored). */
	UPROPERTY(EditAnywhere, Category = "Look")
	bool bAsShipped = false;

	/** Sun height in degrees above the horizon (90 = straight overhead) and compass direction it shines towards. */
	UPROPERTY(EditAnywhere, Category = "Sun")
	float SunHeight = 40.f;

	UPROPERTY(EditAnywhere, Category = "Sun")
	float SunYaw = 60.f;

	/** Times the level's own sun brightness. */
	UPROPERTY(EditAnywhere, Category = "Sun")
	float SunScale = 1.f;

	UPROPERTY(EditAnywhere, Category = "Sun")
	FLinearColor SunColor = FLinearColor::White;

	/** Times the level's own sky light (the fill light in shadows). */
	UPROPERTY(EditAnywhere, Category = "Sky")
	float SkyLightScale = 1.f;

	UPROPERTY(EditAnywhere, Category = "Sky")
	FLinearColor SkyLightColor = FLinearColor::White;

	/** Times the level's own fog density. */
	UPROPERTY(EditAnywhere, Category = "Sky")
	float FogScale = 1.f;

	/** Times the brightness of the level's street lamps (not vehicle lights). The pack's lamps are very dim: night wants about 40. */
	UPROPERTY(EditAnywhere, Category = "Sky")
	float LampScale = 1.f;

	UPROPERTY(EditAnywhere, Category = "Sky")
	FLinearColor LampColor = FLinearColor::White;

	/** Picture brightness in stops: +1 is twice as bright. */
	UPROPERTY(EditAnywhere, Category = "Picture")
	float Exposure = 0.f;

	UPROPERTY(EditAnywhere, Category = "Picture")
	float Saturation = 1.f;

	UPROPERTY(EditAnywhere, Category = "Picture")
	float Contrast = 1.f;

	/** Overall colour cast (white = none). */
	UPROPERTY(EditAnywhere, Category = "Picture")
	FLinearColor Tint = FLinearColor::White;

	/** Colour cast in the dark parts of the picture only (white = none). */
	UPROPERTY(EditAnywhere, Category = "Picture")
	FLinearColor ShadowTint = FLinearColor::White;

	/** While the comic ink is on: a poster palette. Shadows are pushed towards one colour and bright parts towards another (white = none). */
	UPROPERTY(EditAnywhere, Category = "Picture")
	FLinearColor InkShadowTint = FLinearColor::White;

	UPROPERTY(EditAnywhere, Category = "Picture")
	FLinearColor InkHighlightTint = FLinearColor::White;

	/** Glow around bright things. The level ships with 0.1. */
	UPROPERTY(EditAnywhere, Category = "Picture")
	float Bloom = 0.4f;

	/** Darkening towards the corners. */
	UPROPERTY(EditAnywhere, Category = "Picture")
	float Vignette = 0.25f;

	/** Contact shadows in corners and under things. */
	UPROPERTY(EditAnywhere, Category = "Picture")
	float AmbientOcclusion = 0.6f;

	/** Sharpening, 0 = none. */
	UPROPERTY(EditAnywhere, Category = "Picture")
	float Sharpen = 0.5f;
};

/**
 * The comic-book ink: black outlines round characters and buildings and deep shadow filled with black,
 * drawn over whichever city look is showing. F7 turns it on and off.
 */
USTRUCT(BlueprintType)
struct FPWInkSettings
{
	GENERATED_BODY()

	/** The full-screen effect, made by Tools/make_ink_material.py. Empty or missing = no ink. */
	UPROPERTY(EditAnywhere, Category = "Ink", meta = (AllowedClasses = "/Script/Engine.MaterialInterface"))
	FSoftObjectPath Material;

	/** On the first time the game starts (after that the F7 choice is remembered). */
	UPROPERTY(EditAnywhere, Category = "Ink")
	bool bOnAtStart = true;

	/** Outline thickness in pixels on a 1080p screen (thicker on bigger screens). */
	UPROPERTY(EditAnywhere, Category = "Ink")
	float LineWidth = 2.f;

	/** How big a jump in distance draws a line: smaller = more lines. */
	UPROPERTY(EditAnywhere, Category = "Ink")
	float DepthEdge = 0.02f;

	/** How sharp a crease draws a line: smaller = more lines inside shapes. */
	UPROPERTY(EditAnywhere, Category = "Ink")
	float NormalEdge = 0.5f;

	/** Crease lines fade out by this distance (cm), so far buildings do not turn into scribble. */
	UPROPERTY(EditAnywhere, Category = "Ink")
	float FadeDistance = 6000.f;

	/** How black the lines are, 0 to 1. */
	UPROPERTY(EditAnywhere, Category = "Ink")
	float Ink = 1.f;

	/** Anything darker than this (0.18 is mid grey) is filled with black; ShadowSoft is the width of the edge. */
	UPROPERTY(EditAnywhere, Category = "Ink")
	float ShadowLevel = 0.02f;

	UPROPERTY(EditAnywhere, Category = "Ink")
	float ShadowSoft = 0.015f;

	/** How black the filled shadow is, 0 to 1. */
	UPROPERTY(EditAnywhere, Category = "Ink")
	float ShadowInk = 0.8f;

	/** Lines on near things are this many times as thick, fading to FarWeight by WeightDistance (cm). */
	UPROPERTY(EditAnywhere, Category = "Ink")
	float NearWeight = 1.5f;

	UPROPERTY(EditAnywhere, Category = "Ink")
	float FarWeight = 0.6f;

	UPROPERTY(EditAnywhere, Category = "Ink")
	float WeightDistance = 4000.f;

	/** Flat colour: 0 = surfaces as they are, 1 = texture detail wiped into flat patches FlatRadius pixels across (at 1080p). */
	UPROPERTY(EditAnywhere, Category = "Colour")
	float Flat = 1.f;

	UPROPERTY(EditAnywhere, Category = "Colour")
	float FlatRadius = 4.f;

	/** Bands: 0 = smooth shading, 1 = brightness snaps to steps BandStops apart (1 = each step twice as bright as the last). */
	UPROPERTY(EditAnywhere, Category = "Colour")
	float Bands = 0.55f;

	UPROPERTY(EditAnywhere, Category = "Colour")
	float BandStops = 1.f;

	/** The print on the finished picture, made by the same script: hatching, paper grain, rough edges. Empty = none. */
	UPROPERTY(EditAnywhere, Category = "Print", meta = (AllowedClasses = "/Script/Engine.MaterialInterface"))
	FSoftObjectPath PrintMaterial;

	/** Hatching is drawn where the finished picture is darker than HatchLevel (0 black to 1 white); below BlackLevel it is solid. */
	UPROPERTY(EditAnywhere, Category = "Print")
	float HatchLevel = 0.15f;

	UPROPERTY(EditAnywhere, Category = "Print")
	float BlackLevel = 0.02f;

	/** How black the hatch lines are, and how far apart (pixels at 1080p). */
	UPROPERTY(EditAnywhere, Category = "Print")
	float HatchInk = 0.6f;

	UPROPERTY(EditAnywhere, Category = "Print")
	float HatchSpacing = 6.f;

	/** Paper grain (0.04 = 4% light and dark speckle) and how uneven edges are (pixels). */
	UPROPERTY(EditAnywhere, Category = "Print")
	float Grain = 0.04f;

	UPROPERTY(EditAnywhere, Category = "Print")
	float Rough = 0.6f;

	/** Times the look's own colour strength and contrast while the ink is on. */
	UPROPERTY(EditAnywhere, Category = "Ink")
	float Saturation = 1.15f;

	UPROPERTY(EditAnywhere, Category = "Ink")
	float Contrast = 1.1f;
};

/** How a character type looks. Leave Mesh empty to use the placeholder cylinder. */
/** One colour of a character's materials set to something else (jacket leather, hair tips, lipstick...). */
USTRUCT(BlueprintType)
struct FPWColorChange
{
	GENERATED_BODY()

	/** The material's name for the colour, e.g. "Leather Color" or "TipColor". */
	UPROPERTY(EditAnywhere, Category = "Colour")
	FName Parameter;

	UPROPERTY(EditAnywhere, Category = "Colour")
	FLinearColor Color = FLinearColor::White;

	/** Only parts of the model whose name contains this (e.g. "hair"); empty for every part that has the colour. */
	UPROPERTY(EditAnywhere, Category = "Colour")
	FString Part;
};

USTRUCT(BlueprintType)
struct FPWCharacterVisual
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Visual")
	TSoftObjectPtr<USkeletalMesh> Mesh;

	/** Animation Blueprint class for the mesh (needed for locomotion and montages). */
	UPROPERTY(EditAnywhere, Category = "Visual")
	TSoftClassPtr<UAnimInstance> AnimClass;

	UPROPERTY(EditAnywhere, Category = "Visual")
	float Scale = 1.f;

	/** Paragon meshes face +Y, so they usually need -90. */
	UPROPERTY(EditAnywhere, Category = "Visual")
	float YawOffset = -90.f;

	/** Extra vertical offset added after aligning the mesh to the bottom of the capsule. */
	UPROPERTY(EditAnywhere, Category = "Visual")
	float ZOffset = 0.f;

	/** Optional socket that projectiles and beams start from (e.g. a hand socket). */
	UPROPERTY(EditAnywhere, Category = "Visual")
	FName MuzzleSocket;

	/** Recolours the model, so the same model can be a different person. */
	UPROPERTY(EditAnywhere, Category = "Visual")
	TArray<FPWColorChange> Colors;

	// --- Simple animation: used only when Anim Class is empty (e.g. Paragon Minions, which ship no Anim BP) ---

	UPROPERTY(EditAnywhere, Category = "Simple Animation")
	TSoftObjectPtr<UAnimSequenceBase> IdleAnim;

	/** Idle/Run blendspaces are not supported here; use a looping jog sequence. */
	UPROPERTY(EditAnywhere, Category = "Simple Animation")
	TSoftObjectPtr<UAnimSequenceBase> MoveAnim;

	/** Played once whenever this character uses a power. */
	UPROPERTY(EditAnywhere, Category = "Simple Animation")
	TSoftObjectPtr<UAnimSequenceBase> AttackAnim;

	UPROPERTY(EditAnywhere, Category = "Simple Animation")
	TSoftObjectPtr<UAnimSequenceBase> DeathAnim;

	/** More attacks: one is picked at random each time (Attack Anim is one of the choices). */
	UPROPERTY(EditAnywhere, Category = "Simple Animation")
	TArray<TSoftObjectPtr<UAnimSequenceBase>> AttackAnims;

	/** Played for the big wind-up attacks (ground pounds) instead of an ordinary attack. */
	UPROPERTY(EditAnywhere, Category = "Simple Animation")
	TSoftObjectPtr<UAnimSequenceBase> HeavyAttackAnim;

	/** Flinches when hit, in this order: from the front, from behind, from the left, from the right. */
	UPROPERTY(EditAnywhere, Category = "Simple Animation")
	TArray<TSoftObjectPtr<UAnimSequenceBase>> HitAnims;

	/** More ways to fall: one is picked at random (Death Anim is one of the choices). */
	UPROPERTY(EditAnywhere, Category = "Simple Animation")
	TArray<TSoftObjectPtr<UAnimSequenceBase>> DeathAnims;

	/** Looped while the character is held or asleep. */
	UPROPERTY(EditAnywhere, Category = "Simple Animation")
	TSoftObjectPtr<UAnimSequenceBase> StunAnim;

	/** Played when the character is knocked back or into the air. */
	UPROPERTY(EditAnywhere, Category = "Simple Animation")
	TSoftObjectPtr<UAnimSequenceBase> KnockAnim;
};

/** One more look for the hero: the same skeleton as the Player mesh, so it keeps the Player's animation. */
USTRUCT(BlueprintType)
struct FPWCostume
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Costume")
	FString Name;

	UPROPERTY(EditAnywhere, Category = "Costume")
	TSoftObjectPtr<USkeletalMesh> Mesh;

	/** Recolours the model. */
	UPROPERTY(EditAnywhere, Category = "Costume")
	TArray<FPWColorChange> Colors;

	/** For citizens and bosses: the names that always get this look. Any other name is dealt one of the looks by its spelling. */
	UPROPERTY(EditAnywhere, Category = "Costume")
	TArray<FString> Names;

	/** Size, on top of the character's own (used for the citizens, who are not all one height). */
	UPROPERTY(EditAnywhere, Category = "Costume")
	float Scale = 1.f;
};

/**
 * Project Settings > Game > Paragon World Assets.
 * Purchased Fab assets are hooked up here so no code references their paths
 * and the repo builds without them.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Paragon World Assets"))
class UPWAssetSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	static const UPWAssetSettings* Get() { return GetDefault<UPWAssetSettings>(); }

	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	UPROPERTY(Config, EditAnywhere, Category = "Characters")
	FPWCharacterVisual Player;

	/** Extra costumes the player can pick on the hero info screen (F6). Costume 0 is always the Player mesh. */
	UPROPERTY(Config, EditAnywhere, Category = "Characters")
	TArray<FPWCostume> Costumes;

	/** Looks for the citizens the hero rescues: the same name always gets the same look. Models must share the Hostage model's skeleton. */
	UPROPERTY(Config, EditAnywhere, Category = "Characters")
	TArray<FPWCostume> Civilians;

	/** Looks for named bosses of the scrap gangs (the same name always gets the same look). Models must share the Boss model's skeleton. */
	UPROPERTY(Config, EditAnywhere, Category = "Characters")
	TArray<FPWCostume> BossLooks;

	/** Looks for named bosses of the Gilt Circle. */
	UPROPERTY(Config, EditAnywhere, Category = "Characters")
	TArray<FPWCostume> GiltBossLooks;

	UPROPERTY(Config, EditAnywhere, Category = "Characters")
	FPWCharacterVisual MeleeMinion;

	UPROPERTY(Config, EditAnywhere, Category = "Characters")
	FPWCharacterVisual RangedMinion;

	/** Tougher minion rank. Leave the mesh empty to use a scaled-up melee minion. */
	UPROPERTY(Config, EditAnywhere, Category = "Characters")
	FPWCharacterVisual Lieutenant;

	/** Second villain faction (the Gilt Circle). Empty meshes fall back to the first faction's look. */
	UPROPERTY(Config, EditAnywhere, Category = "Characters")
	FPWCharacterVisual GiltMelee;

	UPROPERTY(Config, EditAnywhere, Category = "Characters")
	FPWCharacterVisual GiltRanged;

	UPROPERTY(Config, EditAnywhere, Category = "Characters")
	FPWCharacterVisual GiltLieutenant;

	/** Third villain faction (the Hollow: rift creatures). Empty meshes fall back to the first faction's look. */
	UPROPERTY(Config, EditAnywhere, Category = "Characters")
	FPWCharacterVisual HollowMelee;

	UPROPERTY(Config, EditAnywhere, Category = "Characters")
	FPWCharacterVisual HollowRanged;

	UPROPERTY(Config, EditAnywhere, Category = "Characters")
	FPWCharacterVisual HollowLieutenant;

	/** Artillery villains (mortars). Empty meshes fall back to the ranged minion's look. */
	UPROPERTY(Config, EditAnywhere, Category = "Characters")
	FPWCharacterVisual Siege;

	UPROPERTY(Config, EditAnywhere, Category = "Characters")
	FPWCharacterVisual GiltSiege;

	/** Giant monster for city events. Empty mesh = an oversized boss. */
	UPROPERTY(Config, EditAnywhere, Category = "Characters")
	FPWCharacterVisual Monster;

	UPROPERTY(Config, EditAnywhere, Category = "Characters")
	FPWCharacterVisual Boss;

	/** The first contact. With no Anim Class, the Idle Anim loops. */
	UPROPERTY(Config, EditAnywhere, Category = "Characters")
	FPWCharacterVisual Contact;

	/** The second (rift) contact. Empty mesh = looks like the first contact. */
	UPROPERTY(Config, EditAnywhere, Category = "Characters")
	FPWCharacterVisual RiftContact;

	/** Hostages in rescue missions. Empty mesh = looks like the first contact. Idle Anim while waiting, Move Anim while following. */
	UPROPERTY(Config, EditAnywhere, Category = "Characters")
	FPWCharacterVisual Hostage;

	/** The looks F8 goes through; the first is the one the game starts in. None listed = the level as shipped. */
	UPROPERTY(Config, EditAnywhere, Category = "City")
	TArray<FPWCityLookSettings> CityLooks;

	/** The comic-book ink drawn over every look (F7). */
	UPROPERTY(Config, EditAnywhere, Category = "City")
	FPWInkSettings Ink;

	/**
	 * Montages played when powers fire. Keys used by code:
	 * MindBolt, PsionicLance, KineticBurst, TelekineticSlam, PsychicMend, PsychicScream,
	 * MinionMelee, MinionShot, BossMelee, BossSlam
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Animation")
	TMap<FName, TSoftObjectPtr<UAnimMontage>> PowerMontages;

	/**
	 * The hero's own animations: plain sequences played in the slot the power montages use. A power key found here
	 * wins over Power Montages. Other keys used by code: HitFront (and HitBack, HitLeft, HitRight if the pack has them), Knock, Stun, Death,
	 * Respawn, LevelUp. Leave Death out to go limp instead.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Animation")
	TMap<FName, TSoftObjectPtr<class UAnimSequence>> HeroAnims;

	/** Hero emotes (J cycles through them): plain animation sequences, played in the same slot as the power montages. */
	UPROPERTY(Config, EditAnywhere, Category = "Characters")
	TArray<TSoftObjectPtr<class UAnimSequence>> HeroEmotes;
};
