#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "PWAssetSettings.generated.h"

class USkeletalMesh;
class UAnimInstance;
class UAnimMontage;
class UAnimSequenceBase;
class UMaterialInterface;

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

	/**
	 * A light from over the camera's shoulder that falls on people only (the hero, villains, passers-by), never on the
	 * street: in a dark look nobody is a black shape between two lamps. 0: none.
	 */
	UPROPERTY(EditAnywhere, Category = "Light")
	float KeyLight = 0.f;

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

	/** Brightens the shade without touching what is already bright, so people can be read in it. 0 = off, 1 = no contrast left. */
	UPROPERTY(EditAnywhere, Category = "Look")
	float ShadowLift = 0.f;

	/** Strength of the light that bounces off streets and walls. 1 = as in nature. */
	UPROPERTY(EditAnywhere, Category = "Look")
	float BounceScale = 1.f;

	/** Thin haze over distance, which also hides where the city ends. 0.004 takes about a fifth of the contrast at 500 m. */
	UPROPERTY(EditAnywhere, Category = "Look")
	float Haze = 0.f;

	/** How bright the rooms behind the windows are. 1 = as the pack made them (nearly dark). */
	UPROPERTY(EditAnywhere, Category = "Look")
	float WindowLight = 1.f;

	/** Cars drive with their lights on. */
	UPROPERTY(EditAnywhere, Category = "Look")
	bool bDark = false;

	/** Sharpening, 0 = none. */
	UPROPERTY(EditAnywhere, Category = "Picture")
	float Sharpen = 0.5f;
};

/**
 * The comic-book ink: black outlines round characters and buildings and light in a few clean tones,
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
	bool bOnAtStart = false;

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

	/** The same for leaves: full-strength lines turn trees into black scribble. */
	UPROPERTY(EditAnywhere, Category = "Ink")
	float LeafInk = 0.2f;

	/** Lines on near things are this many times as thick, fading to FarWeight by WeightDistance (cm). */
	UPROPERTY(EditAnywhere, Category = "Ink")
	float NearWeight = 1.5f;

	UPROPERTY(EditAnywhere, Category = "Ink")
	float FarWeight = 0.6f;

	UPROPERTY(EditAnywhere, Category = "Ink")
	float WeightDistance = 4000.f;

	/** Shading: 0 = smooth, 1 = light snaps to clean tones BandStops apart (1 = each tone twice as bright as the last). */
	UPROPERTY(EditAnywhere, Category = "Shading")
	float Bands = 0.9f;

	UPROPERTY(EditAnywhere, Category = "Shading")
	float BandStops = 1.3f;

	/** How soft the edge between two tones is (0 = razor sharp, 0.5 = no visible edge). */
	UPROPERTY(EditAnywhere, Category = "Shading")
	float BandSoft = 0.1f;

	/** Moves the tone edges: raise it if open ground in the sun falls on an edge and looks patchy. */
	UPROPERTY(EditAnywhere, Category = "Shading")
	float BandOffset = 0.f;

	/** The darkest shade, in halvings below open ground in the sun (2 = a quarter as bright). Smaller = lighter shade. */
	UPROPERTY(EditAnywhere, Category = "Shading")
	float ShadeStops = 2.6f;

	/** How many pixels (at 1080p) the light is averaged over, so bumps and glints do not speckle the tones. */
	UPROPERTY(EditAnywhere, Category = "Shading")
	float Smooth = 2.f;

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

/** One number of a character's materials set to something else (how strong a dye is, how much dirt). */
USTRUCT(BlueprintType)
struct FPWScalarChange
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Colour")
	FName Parameter;

	UPROPERTY(EditAnywhere, Category = "Colour")
	float Value = 0.f;

	/** Only parts of the model whose name contains this; empty for every part that has the number. */
	UPROPERTY(EditAnywhere, Category = "Colour")
	FString Part;
};

/** One of a model's materials swapped for another (dyed hair, a painted skin, an outfit in other colours). */
USTRUCT(BlueprintType)
struct FPWMaterialChange
{
	GENERATED_BODY()

	/** The exact name of the part of the model (its material slot) to change. */
	UPROPERTY(EditAnywhere, Category = "Colour")
	FString Part;

	UPROPERTY(EditAnywhere, Category = "Colour")
	TSoftObjectPtr<UMaterialInterface> Material;
};

/** A piece of a character built from parts (a torso, boots, hair, a necklace): on the body's skeleton, it follows the body's pose. */
USTRUCT(BlueprintType)
struct FPWBodyPart
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Part")
	TSoftObjectPtr<USkeletalMesh> Mesh;

	/** The same piece as moving cloth (a Chaos Cloth asset), worn instead while cloth is switched on. Empty for a stiff piece. */
	UPROPERTY(EditAnywhere, Category = "Part")
	TSoftObjectPtr<UObject> Cloth;

	/** Not drawn from further than this, for small things nobody sees across a street. 0 = always drawn. */
	UPROPERTY(EditAnywhere, Category = "Part")
	float DrawDistance = 0.f;
};

/** A loose thing held or carried at one bone: a bow in the hand, a quiver on the back, an axe. */
USTRUCT(BlueprintType)
struct FPWAttachment
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Held")
	TSoftObjectPtr<USkeletalMesh> Mesh;

	/** The bone or socket of the body it is fixed to (e.g. "hand_r"). */
	UPROPERTY(EditAnywhere, Category = "Held")
	FName Bone;

	UPROPERTY(EditAnywhere, Category = "Held")
	FVector Offset = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, Category = "Held")
	FRotator Turn = FRotator::ZeroRotator;

	UPROPERTY(EditAnywhere, Category = "Held")
	float Scale = 1.f;

	/** Looped on the thing itself (a bow at rest), if it has a skeleton of its own. */
	UPROPERTY(EditAnywhere, Category = "Held")
	TSoftObjectPtr<UAnimSequenceBase> Anim;

	/** Played once on the thing itself each time its bearer attacks, in step with the attack (the string drawn and let go). */
	UPROPERTY(EditAnywhere, Category = "Held")
	TSoftObjectPtr<UAnimSequenceBase> ActionAnim;
};

/** One of the face's shapes held at a strength, so the same head does not always wear the same expression. */
USTRUCT(BlueprintType)
struct FPWMorph
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Face")
	FName Name;

	UPROPERTY(EditAnywhere, Category = "Face")
	float Value = 0.f;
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

	/** Bones whose part of the model is not shown (e.g. "gun", so a citizen is not armed). */
	UPROPERTY(EditAnywhere, Category = "Visual")
	TArray<FName> HideBones;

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

	/** Things to do while standing about with nobody to fight (lean on the gun, look around, a war cry): one now and then. */
	UPROPERTY(EditAnywhere, Category = "Simple Animation")
	TArray<TSoftObjectPtr<UAnimSequenceBase>> IdleEmotes;

	/** A contact's greeting (a salute, a wave), played once when a hero walks up to them. */
	UPROPERTY(EditAnywhere, Category = "Simple Animation")
	TSoftObjectPtr<UAnimSequenceBase> GreetAnim;

	/** Looped while the character is held or asleep. */
	UPROPERTY(EditAnywhere, Category = "Simple Animation")
	TSoftObjectPtr<UAnimSequenceBase> StunAnim;

	/** Played when the character is knocked back or into the air. */
	UPROPERTY(EditAnywhere, Category = "Simple Animation")
	TSoftObjectPtr<UAnimSequenceBase> KnockAnim;

	// --- A character built from parts: Mesh is the head (or any piece with the whole skeleton), these are the rest ---
	/** Body pieces, clothes, armour and hair on the same skeleton as Mesh. */
	UPROPERTY(EditAnywhere, Category = "Parts")
	TArray<FPWBodyPart> Parts;

	/** Things held or carried: weapons, a quiver. */
	UPROPERTY(EditAnywhere, Category = "Parts")
	TArray<FPWAttachment> Attachments;

	/** Materials swapped on every piece that has the named part. Done before Colors and Scalars. */
	UPROPERTY(EditAnywhere, Category = "Parts")
	TArray<FPWMaterialChange> Materials;

	/** Numbers of the materials set to something else, as Colors does for colours. */
	UPROPERTY(EditAnywhere, Category = "Parts")
	TArray<FPWScalarChange> Scalars;

	/** Shapes of the face held on (Mesh must have them). */
	UPROPERTY(EditAnywhere, Category = "Parts")
	TArray<FPWMorph> Morphs;

	/** What this character's shots look like in flight (an arrow) instead of a ball of light. */
	UPROPERTY(EditAnywhere, Category = "Parts")
	TSoftObjectPtr<USkeletalMesh> ShotMesh;
};

/** Another body for an ordinary villain, so a gang is not all one model. Only looks: the fight is the same. */
USTRUCT(BlueprintType)
struct FPWVillainLook
{
	GENERATED_BODY()

	/** Shown over its head; empty keeps the usual name. */
	UPROPERTY(EditAnywhere, Category = "Villain")
	FString Name;

	/** Who may look like this: Scrap, Gilt or Hollow, then Melee, Ranged, Lieutenant or Siege (e.g. "GiltLieutenant"). */
	UPROPERTY(EditAnywhere, Category = "Villain")
	FName Kind;

	UPROPERTY(EditAnywhere, Category = "Villain")
	FPWCharacterVisual Visual;

	/** This one's health and speed against the usual for its kind (1 = the same). */
	UPROPERTY(EditAnywhere, Category = "Villain")
	float Health = 1.f;

	UPROPERTY(EditAnywhere, Category = "Villain")
	float Speed = 1.f;

	/** How far up its capsule reaches, for a taller or shorter body than the kind's usual. 0 = the usual. */
	UPROPERTY(EditAnywhere, Category = "Villain")
	float HalfHeight = 0.f;

	/** Seconds into this body's attack animation when its arrow leaves the string. 0 = the power's usual moment. */
	UPROPERTY(EditAnywhere, Category = "Villain")
	float ShotDelay = 0.f;

	/** How often this body is picked against the others of its kind (1 = as often as any; 0.3 = a rare sight). */
	UPROPERTY(EditAnywhere, Category = "Villain")
	float Weight = 1.f;

	/** A hexer: stands off and throws a slowing hex in place of its kind's usual blow. */
	UPROPERTY(EditAnywhere, Category = "Villain")
	bool bCaster = false;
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

	/** Further pieces worn by the model (hair, a backpack). They take the Colors too, and move with it if they share its skeleton. */
	UPROPERTY(EditAnywhere, Category = "Costume")
	TArray<TSoftObjectPtr<USkeletalMesh>> Extras;

	/** Where pieces with a skeleton of their own are fixed on: a socket or bone of the model. */
	UPROPERTY(EditAnywhere, Category = "Costume")
	FName ExtraSocket;

	/** Recolours the model. */
	UPROPERTY(EditAnywhere, Category = "Costume")
	TArray<FPWColorChange> Colors;

	/** For citizens and bosses: the names that always get this look. Any other name is dealt one of the looks by its spelling. */
	UPROPERTY(EditAnywhere, Category = "Costume")
	TArray<FString> Names;

	/** Bones whose part of the model is not shown (e.g. "gun", so a citizen is not armed). */
	UPROPERTY(EditAnywhere, Category = "Costume")
	TArray<FName> HideBones;

	/** For citizens whose model has a skeleton of its own: how it stands and runs. Empty = the Hostage's animations. */
	UPROPERTY(EditAnywhere, Category = "Costume")
	TSoftObjectPtr<class UAnimSequenceBase> IdleAnim;

	UPROPERTY(EditAnywhere, Category = "Costume")
	TSoftObjectPtr<class UAnimSequenceBase> MoveAnim;

	/** For a contact: the greeting (a wave) played once when a hero walks up. */
	UPROPERTY(EditAnywhere, Category = "Costume")
	TSoftObjectPtr<class UAnimSequenceBase> GreetAnim;

	/** For a contact: small things done while waiting (a shift of weight, a look away), one now and then. Needs a Greet Anim. */
	UPROPERTY(EditAnywhere, Category = "Costume")
	TArray<TSoftObjectPtr<class UAnimSequenceBase>> IdleGestures;

	/** For people on the sidewalk: how it walks. */
	UPROPERTY(EditAnywhere, Category = "Costume")
	TSoftObjectPtr<class UAnimSequenceBase> WalkAnim;

	/** Parts of the model left out of the picture, by the name of their material slot (e.g. "LegBelt"). */
	UPROPERTY(EditAnywhere, Category = "Costume")
	TArray<FString> HideParts;

	/** Size, on top of the character's own (used for the citizens, who are not all one height). */
	UPROPERTY(EditAnywhere, Category = "Costume")
	float Scale = 1.f;

	/**
	 * For a hero costume whose model has a skeleton of its own: how that body moves (the Simple Animation fields,
	 * Scale and offsets; its Mesh and Anim Class are not used). Empty Idle Anim = the costume keeps the Player's animation.
	 */
	UPROPERTY(EditAnywhere, Category = "Costume")
	FPWCharacterVisual Body;

	/** With a Body: looped while the hero is off the ground (jumping, falling, flying). */
	UPROPERTY(EditAnywhere, Category = "Costume")
	TSoftObjectPtr<class UAnimSequenceBase> AirAnim;

	/** With a Body: played for every emote. */
	UPROPERTY(EditAnywhere, Category = "Costume")
	TSoftObjectPtr<class UAnimSequenceBase> EmoteAnim;
};

/** One street: the line down its middle. Streets that end at the same place meet in a junction with traffic lights. */
USTRUCT(BlueprintType)
struct FPWCityStreet
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Street")
	TArray<FVector2D> Points;

	/** From the middle to the kerb, in cm. */
	UPROPERTY(EditAnywhere, Category = "Street")
	float HalfWidth = 1000.f;

	/** How far from the middle each driving lane is, in cm; the same on both sides. */
	UPROPERTY(EditAnywhere, Category = "Street")
	TArray<float> Lanes;
};

USTRUCT(BlueprintType)
struct FPWCityCarLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Car")
	TSoftObjectPtr<USkeletalMesh> Mesh;

	/** The paint, slot by slot (copies made by Tools/make_car_materials.py; the pack's own are not made for moving models). */
	UPROPERTY(EditAnywhere, Category = "Car")
	TArray<TSoftObjectPtr<class UMaterialInterface>> Materials;

	/** How common it is, next to the others. */
	UPROPERTY(EditAnywhere, Category = "Car")
	float Share = 1.f;
};

/** Weight and impact: how hard things look and feel. For the eye only: none of it changes a fight. 0 switches a part off. */
USTRUCT(BlueprintType)
struct FPWFeelSettings
{
	GENERATED_BODY()

	/** Camera shake. 0 = none, 0.5 = half. */
	UPROPERTY(EditAnywhere, Category = "Feel")
	float Shake = 1.f;

	/** The split second both fighters freeze when a heavy blow lands. */
	UPROPERTY(EditAnywhere, Category = "Feel")
	float HitPause = 1.f;

	/** Leaning into turns, speed and flight. */
	UPROPERTY(EditAnywhere, Category = "Feel")
	float Lean = 1.f;

	/** How much the view widens and pulls back at high speed. */
	UPROPERTY(EditAnywhere, Category = "Feel")
	float SpeedView = 1.f;

	/** How much faster than normal the hero drops after the top of an ordinary jump (Super Jump is not changed). */
	UPROPERTY(EditAnywhere, Category = "Feel")
	float FallGravity = 1.45f;

	/** A close-up of the contact while they speak. Any key that does something ends it. */
	UPROPERTY(EditAnywhere, Category = "Feel")
	bool bTalkCloseUp = true;

	/** Brightness of the soft light on the speaker's face in that close-up. 0 = none. */
	UPROPERTY(EditAnywhere, Category = "Feel")
	float TalkLight = 1.f;

	/** Size of everything on the screen display: 1 = normal, 1.2 = a fifth larger. (It never grows past what fits the window.) */
	UPROPERTY(EditAnywhere, Category = "Feel")
	float HudSize = 1.f;

	/** Villains finished by a heavy blow are thrown as limp bodies. */
	UPROPERTY(EditAnywhere, Category = "Feel")
	bool bThrowBodies = true;

	UPROPERTY(EditAnywhere, Category = "Feel")
	TSoftObjectPtr<class UMaterialInterface> Crack;

	UPROPERTY(EditAnywhere, Category = "Feel")
	float CrackSeconds = 12.f;

	UPROPERTY(EditAnywhere, Category = "Feel")
	int32 MaxCracks = 12;
};

/** How loud the sound effects are. 1 = as made, 0.5 = half, 0 = off. */
USTRUCT(BlueprintType)
struct FPWSoundSettings
{
	GENERATED_BODY()

	/** Everything below together. */
	UPROPERTY(EditAnywhere, Category = "Sound")
	float Volume = 1.f;

	/** Use the sounds mixed from a bought sound library where they are installed. Off = always our own. */
	UPROPERTY(EditAnywhere, Category = "Sound")
	bool bUseLicensed = true;

	/** Blows, powers, landings and falling bodies. */
	UPROPERTY(EditAnywhere, Category = "Sound")
	float Fights = 1.f;

	UPROPERTY(EditAnywhere, Category = "Sound")
	float Footsteps = 1.f;

	/** The rush of air in fast flight and at Super Speed. */
	UPROPERTY(EditAnywhere, Category = "Sound")
	float Wind = 1.f;

	/** Car engines and horns. */
	UPROPERTY(EditAnywhere, Category = "Sound")
	float Traffic = 1.f;

	/** The level's own background of streets and birds. */
	UPROPERTY(EditAnywhere, Category = "Sound")
	float Street = 0.6f;

	/** Clicks, pick-ups and fanfares. */
	UPROPERTY(EditAnywhere, Category = "Sound")
	float Buttons = 1.f;
};

/** Traffic, people on the sidewalks, traffic lights and steam. */
USTRUCT(BlueprintType)
struct FPWCityLifeSettings
{
	GENERATED_BODY()

	/** How many moving cars and people there are around the hero at a time. 0 = none. */
	UPROPERTY(EditAnywhere, Category = "City")
	int32 MaxCars = 16;

	UPROPERTY(EditAnywhere, Category = "City")
	int32 MaxPeople = 22;

	/** Rising from every so-many-th manhole. */
	UPROPERTY(EditAnywhere, Category = "City", meta = (AllowedClasses = "/Script/Engine.ParticleSystem"))
	FSoftObjectPath Steam;

	UPROPERTY(EditAnywhere, Category = "City")
	int32 SteamEvery = 3;

	UPROPERTY(EditAnywhere, Category = "City")
	float SteamScale = 1.f;

	UPROPERTY(EditAnywhere, Category = "City")
	TArray<FPWCityStreet> Streets;

	UPROPERTY(EditAnywhere, Category = "City")
	TArray<FPWCityCarLook> Cars;

	/** Who walks about. Each needs an Idle Anim, a Walk Anim and a Move Anim (a run). */
	UPROPERTY(EditAnywhere, Category = "City")
	TArray<FPWCostume> People;
};

/** The inside of a mission door: a map that is loaded out of sight while the mission lasts. */
USTRUCT(BlueprintType)
struct FPWInteriorSettings
{
	GENERATED_BODY()

	/** What the place is called in briefings and on the door, for example "the Undercroft". */
	UPROPERTY(EditAnywhere, Category = "Interior")
	FString Name;

	/** The map that is the inside. Missing map: plain rooms are built instead, so the mission still works. */
	UPROPERTY(EditAnywhere, Category = "Interior", meta = (AllowedClasses = "/Script/Engine.World"))
	FSoftObjectPath Map;

	/** Where the hero comes in, in the map's own coordinates. All zero: the game picks one end of the map. */
	UPROPERTY(EditAnywhere, Category = "Interior")
	FVector Entry = FVector::ZeroVector;

	/** Which way the hero faces on coming in. */
	UPROPERTY(EditAnywhere, Category = "Interior")
	float EntryYaw = 0.f;

	/** Only floor inside this box of the map is used (map coordinates, centre and half size). Zero size: the whole map. */
	UPROPERTY(EditAnywhere, Category = "Interior")
	FVector AreaCentre = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, Category = "Interior")
	FVector AreaSize = FVector::ZeroVector;

	/** The map's own sun, sky and fog are used inside (for a map that is a place under an open sky). Off: only its lamps. */
	UPROPERTY(EditAnywhere, Category = "Interior")
	bool bOwnSky = true;

	/**
	 * A soft light that goes with the hero, for a place with rooms that have no lamps of their own (they were lit by
	 * lighting worked out ahead of time, which this game does not use). 0: none. 1: enough to see the room by.
	 */
	UPROPERTY(EditAnywhere, Category = "Interior")
	float FillLight = 0.f;

	/**
	 * A light from over the camera's shoulder that falls on people only (the hero, villains, hostages), never on walls:
	 * so nobody is a black shape against a lit room, and the room keeps its own light. 0: none. 1: plainly lit.
	 */
	UPROPERTY(EditAnywhere, Category = "Interior")
	float KeyLight = 0.f;

	/**
	 * The most banners, wall lamps and benches (our own models) put along the bare walls of this place. 0: none.
	 * For a map whose walls are plain; they stand tight against a wall, out of everyone's way.
	 */
	UPROPERTY(EditAnywhere, Category = "Interior")
	int32 Dressing = 0;

	/** The cloth of the banners here. */
	UPROPERTY(EditAnywhere, Category = "Interior")
	FLinearColor DressingColor = FLinearColor(0.02f, 0.16f, 0.2f);

	/**
	 * The picture while the hero is in this place, on top of the look of the city (F8). Exposure is in stops: +1 is
	 * twice as bright. The others multiply the city's own: 1 leaves them be.
	 */
	UPROPERTY(EditAnywhere, Category = "Interior|Mood")
	float Exposure = 0.f;

	UPROPERTY(EditAnywhere, Category = "Interior|Mood")
	float Contrast = 1.f;

	UPROPERTY(EditAnywhere, Category = "Interior|Mood")
	float Saturation = 1.f;

	UPROPERTY(EditAnywhere, Category = "Interior|Mood")
	float Bloom = 1.f;

	UPROPERTY(EditAnywhere, Category = "Interior|Mood")
	float Vignette = 1.f;

	/** The colour the whole picture leans to, and the colour its shadows lean to. White: neither. */
	UPROPERTY(EditAnywhere, Category = "Interior|Mood")
	FLinearColor Tint = FLinearColor::White;

	UPROPERTY(EditAnywhere, Category = "Interior|Mood")
	FLinearColor ShadowTint = FLinearColor::White;

	/** Light bounced off walls and floor, against the city's. More fills a room lit by a few lamps. */
	UPROPERTY(EditAnywhere, Category = "Interior|Mood")
	float Bounce = 1.f;

	/** Haze in the air that the lamps shine through. 0: clear air. 1: a room you can see the beams in. Not for places under the open sky. */
	UPROPERTY(EditAnywhere, Category = "Interior|Mood")
	float Haze = 0.f;

	UPROPERTY(EditAnywhere, Category = "Interior|Mood")
	FLinearColor HazeColor = FLinearColor(0.75f, 0.85f, 1.f);

	/** A place under an open sky: it is hung high above the city instead of put under the streets, where its sun cannot reach. */
	UPROPERTY(EditAnywhere, Category = "Interior")
	bool bOpenAir = false;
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

	/** Looks for the citizens the hero rescues: the same name always gets the same look. A model with another skeleton needs its own Idle Anim and Move Anim. */
	UPROPERTY(Config, EditAnywhere, Category = "Characters")
	TArray<FPWCostume> Civilians;

	/** Looks for named bosses of the scrap gangs (the same name always gets the same look). Models must share the Boss model's skeleton. */
	UPROPERTY(Config, EditAnywhere, Category = "Characters")
	TArray<FPWCostume> BossLooks;

	/** Looks for named bosses of the Gilt Circle. */
	UPROPERTY(Config, EditAnywhere, Category = "Characters")
	TArray<FPWCostume> GiltBossLooks;

	/** More bodies for ordinary villains. Each villain draws one of those for its kind, or the usual one below. */
	UPROPERTY(Config, EditAnywhere, Category = "Characters")
	TArray<FPWVillainLook> VillainLooks;

	/** The insides of mission doors. A mission takes them in turn. */
	UPROPERTY(Config, EditAnywhere, Category = "Missions")
	TArray<FPWInteriorSettings> Interiors;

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

	/** The third contact (the Lamplight Watch). A whole look, since her model comes in pieces. Empty mesh = looks like the first contact. */
	UPROPERTY(Config, EditAnywhere, Category = "Characters")
	FPWCostume WatchContact;

	/** The fourth contact (door missions). Empty mesh = looks like the first contact. */
	UPROPERTY(Config, EditAnywhere, Category = "Characters")
	FPWCharacterVisual BreachContact;

	/** Hostages in rescue missions. Empty mesh = looks like the first contact. Idle Anim while waiting, Move Anim while following. */
	UPROPERTY(Config, EditAnywhere, Category = "Characters")
	FPWCharacterVisual Hostage;

	/** The looks F8 goes through; the first is the one the game starts in. None listed = the level as shipped. */
	UPROPERTY(Config, EditAnywhere, Category = "City")
	TArray<FPWCityLookSettings> CityLooks;

	/** The comic-book ink drawn over every look (F7). */
	UPROPERTY(Config, EditAnywhere, Category = "City")
	FPWInkSettings Ink;

	/** Traffic, people, traffic lights and steam. */
	UPROPERTY(Config, EditAnywhere, Category = "City")
	FPWCityLifeSettings CityLife;

	/** Weight and impact: shake, hit pause, leaning, dust and cracked ground. */
	UPROPERTY(Config, EditAnywhere, Category = "Feel")
	FPWFeelSettings Feel;

	UPROPERTY(Config, EditAnywhere, Category = "Sound")
	FPWSoundSettings Sound;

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

	/** Optional Niagara laser systems and Free Spells one-shots. Missing slots use the native art. */
	UPROPERTY(Config, EditAnywhere, Category = "Psionics")
	TMap<FName, TSoftObjectPtr<class UNiagaraSystem>> PsiSystems;

	UPROPERTY(Config, EditAnywhere, Category = "Psionics")
	TMap<FName, TSoftObjectPtr<class UParticleSystem>> PsiImpacts;

	/** Hero emotes (J cycles through them): plain animation sequences, played in the same slot as the power montages. */
	UPROPERTY(Config, EditAnywhere, Category = "Characters")
	TArray<TSoftObjectPtr<class UAnimSequence>> HeroEmotes;
};
