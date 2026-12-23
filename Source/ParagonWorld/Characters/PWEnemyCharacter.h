#pragma once

#include "CoreMinimal.h"
#include "Characters/PWCharacterBase.h"
#include "PWEnemyCharacter.generated.h"

class APWEnemySpawnGroup;
class UPWGameplayAbility;

UENUM(BlueprintType)
enum class EPWEnemyRank : uint8
{
	MeleeMinion,
	RangedMinion,
	Boss,
	Lieutenant,
	/** Giant monster: a city event, far tougher than a boss. */
	Monster,
	/** Artillery: slow and fragile, lobs shells that land where the hero was standing. */
	Siege
};

/** Which gang a villain belongs to: decides names, look and attack style. */
UENUM(BlueprintType)
enum class EPWFaction : uint8
{
	/** Scrap gangs: slow, heavy hitters. */
	Scrap,
	/** The Gilt Circle: quicker, lighter blows, and Templars whose strikes stun. */
	Gilt,
	/** The Hollow: creatures from the rifts. Venomous bites, wisps that drain endurance, brutes that burst. */
	Hollow,
	/** The First Nation: warriors built from parts, each one its own person. Archers at range, axes up close. */
	FirstNation,
	/** The Ghost Legion: mercenaries in black armour with one yellow mark. Rifles at range, a staff and blades up close, an officer who shoots. */
	GhostLegion
};

/** Villain. Rank decides stats, powers, look and XP reward. */
UCLASS()
class APWEnemyCharacter : public APWCharacterBase
{
	GENERATED_BODY()

public:
	APWEnemyCharacter();

	/** Call before FinishSpawning (the spawn group does this). */
	void SetupEnemy(EPWEnemyRank InRank, int32 InLevel, APWEnemySpawnGroup* InGroup, const FText& InNameOverride, EPWFaction InFaction = EPWFaction::Scrap);
	/** Which of the faction's boss looks a named boss wears; -1 for the standard model. */
	int32 GetBossLook() const { return BossLook; }
	/** Which of the Villain Looks this one drew; -1 = the usual body. */
	int32 GetVillainLook() const { return VillainLook; }
	int32 VillainLook = -1;
	/** For the self-test and its galleries: -2 deals looks at random, -1 gives everyone the usual body, others that look. */
	static int32 VillainLookOverride;
	int32 BossLook = -1;

	/**
	 * A hero's summoned ally: call MarkSummoned before the spawn finishes (it picks the look and attack),
	 * then BeginSummon. It fights villains, keeps close to the hero, and fades when its time is up.
	 */
	void MarkSummoned() { bSummoned = true; }
	void BeginSummon(float Duration);
	bool IsSummoned() const { return bSummoned; }
	/** Ends the summon now (also used when a new one replaces it). */
	void Dismiss();

	virtual void OnDamaged(float Amount, AActor* DamageInstigator) override;
	virtual void HandleDeath(AActor* Killer) override;
	virtual bool IsTooBigToThrow() const override;
	/** A defeated villain does not just blink out: the body breaks apart. */
	virtual void LifeSpanExpired() override;

	EPWEnemyRank GetRank() const { return Rank; }
	FString GetRankName() const;
	/**
	 * Mind-turned: for Duration seconds this villain is on the hero's side and attacks its own gang.
	 * Bosses and giant monsters cannot be turned (returns false).
	 */
	bool Confuse(float Duration);
	void EndConfuse();
	bool IsConfused() const { return ConfusedUntil > 0.0; }
	float GetConfuseRemaining() const;

	/** Scrap Enforcers fly into a rage when badly hurt: more damage for a while. */
	bool IsEnraged() const { return bEnraged && GetDamageBoostRemaining() > 0.f; }

	/** Shouts a battle cry over its head (and into the combat log). Throttled unless bForce. */
	/** Shouts a line. Wary: the quieter kind, for a hero seen coming who is not yet close enough to fight. */
	bool Bark(bool bForce = false, bool bWary = false);
	EPWFaction GetFaction() const { return Faction; }
	static FString GetFactionName(EPWFaction InFaction);
	/** Whose a Villain Look is, from its Kind ("GiltRanged" is the Gilt Circle's). */
	static EPWFaction FactionOfKind(const FString& Kind);
	APWEnemySpawnGroup* GetSpawnGroup() const { return SpawnGroup.Get(); }
	int32 GetXPReward() const { return XPReward; }
	float GetAttackRange() const { return AttackRange; }
	TSubclassOf<UPWGameplayAbility> GetPrimaryAttack() const { return PrimaryAttack; }
	TSubclassOf<UPWGameplayAbility> GetSecondaryAttack() const { return SecondaryAttack; }
	/** A power used on allies rather than the hero (the Gilt Seer's mend). */
	TSubclassOf<UPWGameplayAbility> GetSupportPower() const { return SupportPower; }
	float GetSecondaryRange() const { return SecondaryRange; }
	bool IsRanged() const { return Rank == EPWEnemyRank::RangedMinion || Rank == EPWEnemyRank::Siege; }

	/** Full heal, used when the group resets after leashing. */
	void ResetVitals();

protected:
	virtual void BeginPlay() override;
	void ApplyRankDefaults();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy")
	EPWEnemyRank Rank = EPWEnemyRank::MeleeMinion;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy")
	EPWFaction Faction = EPWFaction::Scrap;

	UPROPERTY(EditAnywhere, Category = "Enemy")
	FText NameOverride;
	bool bSummoned = false;

	UPROPERTY(VisibleInstanceOnly, Category = "Enemy")
	int32 XPReward = 20;

	UPROPERTY(VisibleInstanceOnly, Category = "Enemy")
	float AttackRange = 180.f;

	UPROPERTY(VisibleInstanceOnly, Category = "Enemy")
	float SecondaryRange = 0.f;

	UPROPERTY(VisibleInstanceOnly, Category = "Enemy")
	TSubclassOf<UPWGameplayAbility> PrimaryAttack;

	UPROPERTY(VisibleInstanceOnly, Category = "Enemy")
	TSubclassOf<UPWGameplayAbility> SecondaryAttack;
	TSubclassOf<UPWGameplayAbility> SupportPower;

	TWeakObjectPtr<APWEnemySpawnGroup> SpawnGroup;
	float BaseMaxHealth = 70.f;
	bool bCalledReinforcements = false;
	bool bEnraged = false;
	double ConfusedUntil = 0.0;
	FTimerHandle ConfuseTimer;
};
