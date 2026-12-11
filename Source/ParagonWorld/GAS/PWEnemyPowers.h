#pragma once

#include "CoreMinimal.h"
#include "GAS/PWGameplayAbility.h"
#include "GAS/PWPlayerPowers.h"
#include "PWEnemyPowers.generated.h"

/** Short-range swing; damage lands after HitDelay so the player can react. */
UCLASS()
class UPWAbility_EnemyMelee : public UPWGameplayAbility
{
	GENERATED_BODY()

public:
	UPWAbility_EnemyMelee();

	float GetRange() const { return Range; }

protected:
	virtual bool ExecutePower(APWCharacterBase* Character) override;

	UPROPERTY(EditDefaultsOnly, Category = "Power") float Damage = 9.f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float Range = 200.f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float HitDelay = 0.35f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float Knockback = 0.f;
};

UCLASS()
class UPWAbility_BossMelee : public UPWAbility_EnemyMelee
{
	GENERATED_BODY()

public:
	UPWAbility_BossMelee();
};

UCLASS()
class UPWAbility_LieutenantMelee : public UPWAbility_EnemyMelee
{
	GENERATED_BODY()

public:
	UPWAbility_LieutenantMelee();
};

/** Ranged minion shot (a weaker, slower Mind Bolt). */
UCLASS()
class UPWAbility_EnemyBolt : public UPWAbility_MindBolt
{
	GENERATED_BODY()

public:
	UPWAbility_EnemyBolt();
};

/** Boss ground slam: big AoE knockback. */
UCLASS()
class UPWAbility_BossSlam : public UPWAbility_KineticBurst
{
	GENERATED_BODY()

public:
	UPWAbility_BossSlam();

	float GetRadius() const { return Radius; }

protected:
	/** Shows a warning ring first; the damage lands WindUp seconds later so the hero can get clear. */
	virtual bool ExecutePower(APWCharacterBase* Character) override;

	UPROPERTY(EditDefaultsOnly, Category = "Power") float WindUp = 1.0f;
};
