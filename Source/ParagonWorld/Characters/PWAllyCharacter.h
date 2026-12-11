#pragma once

#include "CoreMinimal.h"
#include "Characters/PWCharacterBase.h"
#include "PWAllyCharacter.generated.h"

class UPWGameplayAbility;

/**
 * A summoned helper on the hero's team (the Psionic Echo). Follows its owner, shoots whatever the
 * owner has selected (or the nearest villain) and fades after its lifetime runs out.
 */
UCLASS()
class APWAllyCharacter : public APWCharacterBase
{
	GENERATED_BODY()

public:
	APWAllyCharacter();

	/** Call before FinishSpawning. */
	void SetupAlly(APWCharacterBase* InOwner, float InLifetime);

	virtual void Tick(float DeltaSeconds) override;
	virtual void HandleDeath(AActor* Killer) override;

	APWCharacterBase* GetAllyOwner() const { return AllyOwner.Get(); }
	float GetTimeRemaining() const;
	int32 GetAttacksMade() const { return AttacksMade; }
	/** Fades out now. */
	void Expire();

protected:
	virtual void BeginPlay() override;
	APWCharacterBase* PickTarget() const;

	TWeakObjectPtr<APWCharacterBase> AllyOwner;
	double ExpireTime = 0.0;
	float ThinkTimer = 0.f;
	int32 AttacksMade = 0;

	UPROPERTY(EditDefaultsOnly, Category = "Ally") TSubclassOf<UPWGameplayAbility> Attack;
	UPROPERTY(EditDefaultsOnly, Category = "Ally") float AttackRange = 1600.f;
	UPROPERTY(EditDefaultsOnly, Category = "Ally") float SearchRadius = 2400.f;
};
