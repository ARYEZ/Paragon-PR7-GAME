#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "PWEffects.generated.h"

/** Instant effect: SetByCaller "Damage" -> Damage meta attribute. Defined in C++, no asset needed. */
UCLASS()
class UPWDamageEffect : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UPWDamageEffect();

	static const FName MagnitudeName;
};

/** Instant effect: SetByCaller "Healing" -> Healing meta attribute. */
UCLASS()
class UPWHealEffect : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UPWHealEffect();

	static const FName MagnitudeName;
};
