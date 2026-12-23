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
	/** Holds whoever it hits for this long. */
	UPROPERTY(EditDefaultsOnly, Category = "Power") float StunDuration = 0.f;
	/** Venom: damage per second for PoisonSeconds after a hit that lands. */
	UPROPERTY(EditDefaultsOnly, Category = "Power") float PoisonPerSecond = 0.f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") int32 PoisonSeconds = 0;

	/** Particle effect where the blow lands (APWPowerVisual::SpawnEffect). */
	FName HitEffect = TEXT("MeleeHit");
};

/** Gilt Blade: light and fast. */
UCLASS()
class UPWAbility_GiltMelee : public UPWAbility_EnemyMelee
{
	GENERATED_BODY()

public:
	UPWAbility_GiltMelee();
};

/** Gilt Templar: a heavy blow that leaves the hero held for a moment. */
UCLASS()
class UPWAbility_TemplarStrike : public UPWAbility_EnemyMelee
{
	GENERATED_BODY()

public:
	UPWAbility_TemplarStrike();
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

/** First Nation archer: an arrow, faster and harder than a spark shot, and slower to loose. */
UCLASS()
class UPWAbility_NationArrow : public UPWAbility_EnemyBolt
{
	GENERATED_BODY()

public:
	UPWAbility_NationArrow();

protected:
	virtual bool ExecutePower(APWCharacterBase* Character) override;

	/** The arrow leaves when the string hand opens, not when the draw begins: the length of the draw in her attack
	 *  animation (Tools/make_first_nation.py reports it as "arrow leaves at"). */
	UPROPERTY(EditDefaultsOnly, Category = "Power") float LooseDelay = 1.03f;
};

/** First Nation hexer: a slow bolt of thorn and bone dust that leaves the hero's legs heavy. */
UCLASS()
class UPWAbility_NationHex : public UPWAbility_EnemyBolt
{
	GENERATED_BODY()

public:
	UPWAbility_NationHex();
};

/** First Nation axe: a heavy blow that shoves the hero back a step. */
UCLASS()
class UPWAbility_NationAxe : public UPWAbility_EnemyMelee
{
	GENERATED_BODY()

public:
	UPWAbility_NationAxe();
};

/** Gilt Seer: slower, harder-hitting bolt. */
UCLASS()
class UPWAbility_GiltBolt : public UPWAbility_EnemyBolt
{
	GENERATED_BODY()

public:
	UPWAbility_GiltBolt();
};

/** Gilt Seer: mends the most badly hurt Gilt ally nearby. Defeat the Seers first. */
UCLASS()
class UPWAbility_GiltMend : public UPWGameplayAbility
{
	GENERATED_BODY()

public:
	UPWAbility_GiltMend();

	/** The ally Healer would mend right now, if any. */
	static class APWEnemyCharacter* FindPatient(const class APWEnemyCharacter* Healer);

protected:
	virtual bool ExecutePower(APWCharacterBase* Character) override;

	UPROPERTY(EditDefaultsOnly, Category = "Power") float HealFraction = 0.3f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float Range = 1100.f;
	/** Only allies below this fraction of their health are mended. */
	UPROPERTY(EditDefaultsOnly, Category = "Power") float HealthThreshold = 0.6f;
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

/** Artillery attack: a shell lands where the target was standing. A ring on the ground warns of it first. */
UCLASS()
class UPWAbility_MortarShell : public UPWGameplayAbility
{
	GENERATED_BODY()

public:
	UPWAbility_MortarShell();

	float GetRadius() const { return Radius; }
	float GetFlightTime() const { return FlightTime; }

	/** For the self-test: shells fired, shells landed, and how many victims the last one caught. */
	static int32 GetShellsFired();
	static int32 GetShellsLanded();
	static int32 GetLastShellHits();

protected:
	virtual bool ExecutePower(APWCharacterBase* Character) override;

	UPROPERTY(EditDefaultsOnly, Category = "Power") float Damage = 18.f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float Radius = 260.f;
	/** Seconds between the warning ring appearing and the shell landing. */
	UPROPERTY(EditDefaultsOnly, Category = "Power") float FlightTime = 1.5f;
};

/** Hollow Biter: a quick, weak bite that leaves venom behind. */
UCLASS()
class UPWAbility_HollowBite : public UPWAbility_EnemyMelee
{
	GENERATED_BODY()

public:
	UPWAbility_HollowBite();
};

/** Hollow Wisp: a beam that does little damage but drinks the target's endurance. */
UCLASS()
class UPWAbility_WispDrain : public UPWGameplayAbility
{
	GENERATED_BODY()

public:
	UPWAbility_WispDrain();
	float GetEnduranceDrain() const { return EnduranceDrain; }

protected:
	virtual bool ExecutePower(APWCharacterBase* Character) override;

	UPROPERTY(EditDefaultsOnly, Category = "Power") float Damage = 5.f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float EnduranceDrain = 10.f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float Range = 1500.f;
};

/** Hollow boss: the usual crushing blow, with venom. */
UCLASS()
class UPWAbility_HollowBossMelee : public UPWAbility_BossMelee
{
	GENERATED_BODY()

public:
	UPWAbility_HollowBossMelee();
};
