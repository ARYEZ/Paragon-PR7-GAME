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
	Lieutenant
};

/** Villain. Rank decides stats, powers, look and XP reward. */
UCLASS()
class APWEnemyCharacter : public APWCharacterBase
{
	GENERATED_BODY()

public:
	APWEnemyCharacter();

	/** Call before FinishSpawning (the spawn group does this). */
	void SetupEnemy(EPWEnemyRank InRank, int32 InLevel, APWEnemySpawnGroup* InGroup, const FText& InNameOverride);

	virtual void OnDamaged(float Amount, AActor* DamageInstigator) override;
	virtual void HandleDeath(AActor* Killer) override;

	EPWEnemyRank GetRank() const { return Rank; }
	FString GetRankName() const;
	APWEnemySpawnGroup* GetSpawnGroup() const { return SpawnGroup.Get(); }
	int32 GetXPReward() const { return XPReward; }
	float GetAttackRange() const { return AttackRange; }
	TSubclassOf<UPWGameplayAbility> GetPrimaryAttack() const { return PrimaryAttack; }
	TSubclassOf<UPWGameplayAbility> GetSecondaryAttack() const { return SecondaryAttack; }
	float GetSecondaryRange() const { return SecondaryRange; }
	bool IsRanged() const { return Rank == EPWEnemyRank::RangedMinion; }

	/** Full heal, used when the group resets after leashing. */
	void ResetVitals();

protected:
	virtual void BeginPlay() override;
	void ApplyRankDefaults();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy")
	EPWEnemyRank Rank = EPWEnemyRank::MeleeMinion;

	UPROPERTY(EditAnywhere, Category = "Enemy")
	FText NameOverride;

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

	TWeakObjectPtr<APWEnemySpawnGroup> SpawnGroup;
	float BaseMaxHealth = 70.f;
};
