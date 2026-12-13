#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "PWAssetSettings.generated.h"

class USkeletalMesh;
class UAnimInstance;
class UAnimMontage;
class UAnimSequenceBase;

/** How a character type looks. Leave Mesh empty to use the placeholder cylinder. */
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
