#pragma once

#include "CoreMinimal.h"
#include "GAS/PWGameplayAbility.h"
#include "PWPlayerPowers.generated.h"

class APWCharacterBase;

/** Fast psionic projectile. Cheap, short recharge. */
UCLASS()
class UPWAbility_MindBolt : public UPWGameplayAbility
{
	GENERATED_BODY()

public:
	UPWAbility_MindBolt();

protected:
	virtual bool ExecutePower(APWCharacterBase* Character) override;

	UPROPERTY(EditDefaultsOnly, Category = "Power") float Damage = 18.f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float ProjectileSpeed = 4000.f;
	/** Particle effects by short name (APWPowerVisual::SpawnEffect); None = no effect. */
	FName CastEffect = TEXT("BoltCast");
	FName TrailEffect = TEXT("BoltTrail");
	FName ImpactEffect = TEXT("BoltImpact");
	FName WorldHitEffect = TEXT("BoltHitWorld");
	float EffectScale = 1.f;

	/** Optional knockback, and an explosion where the bolt lands (the Arclight set). */
	UPROPERTY(EditDefaultsOnly, Category = "Power") float KnockbackChance = 0.f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float KnockbackStrength = 0.f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float KnockbackUp = 0.f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float BlastRadius = 0.f;

	/** Optional slow applied to whoever the bolt hits. */
	UPROPERTY(EditDefaultsOnly, Category = "Power") float SlowFraction = 0.f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float SlowDuration = 0.f;
	/** Optional burn left on whoever is hit (the Cinder set). */
	UPROPERTY(EditDefaultsOnly, Category = "Power") float BurnPerSecond = 0.f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") int32 BurnSeconds = 0;

public:
	float GetSlowDuration() const { return SlowDuration; }

protected:
};

/** Heavy piercing beam. Hits every enemy along the line, long recharge. */
UCLASS()
class UPWAbility_PsionicLance : public UPWGameplayAbility
{
	GENERATED_BODY()

public:
	UPWAbility_PsionicLance();

protected:
	virtual bool ExecutePower(APWCharacterBase* Character) override;

	UPROPERTY(EditDefaultsOnly, Category = "Power") float Damage = 75.f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float Range = 3500.f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float BeamRadius = 45.f;
	/** Particle effects where the beam ends, and on everyone it goes through. */
	FName EndEffect = TEXT("BeamImpact");
	FName StruckEffect;
	/** Optional burn left on whoever is hit (the Cinder set). */
	UPROPERTY(EditDefaultsOnly, Category = "Power") float BurnPerSecond = 0.f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") int32 BurnSeconds = 0;
};

/** Point-blank AoE that damages and knocks enemies back. */
UCLASS()
class UPWAbility_KineticBurst : public UPWGameplayAbility
{
	GENERATED_BODY()

public:
	UPWAbility_KineticBurst();

protected:
	virtual bool ExecutePower(APWCharacterBase* Character) override;

	UPROPERTY(EditDefaultsOnly, Category = "Power") float Damage = 28.f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float Radius = 600.f;
	/** Particle effect for the burst, how big, and whether it belongs on the ground. */
	FName BurstEffect = TEXT("Burst");
	float BurstEffectScale = 1.f;
	bool bBurstOnGround = false;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float KnockbackStrength = 1400.f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float KnockbackUp = 450.f;
	/** Optional burn left on whoever is hit (the Cinder set). */
	UPROPERTY(EditDefaultsOnly, Category = "Power") float BurnPerSecond = 0.f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") int32 BurnSeconds = 0;
};

/** Travel power (not a toggle): jump to where the camera is pointing, up to Range away. */
UCLASS()
class UPWAbility_Teleport : public UPWGameplayAbility
{
	GENERATED_BODY()
public:
	UPWAbility_Teleport();
protected:
	virtual bool ExecutePower(APWCharacterBase* Character) override;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float Range = 6000.f;
};

/** Cinder set, power 1: a weaker dart that leaves its target burning. */
UCLASS()
class UPWAbility_EmberDart : public UPWAbility_MindBolt
{
	GENERATED_BODY()
public:
	UPWAbility_EmberDart();
};

/** Cinder set, power 2: a piercing beam of fire; everyone along it burns. */
UCLASS()
class UPWAbility_SearingLance : public UPWAbility_PsionicLance
{
	GENERATED_BODY()
public:
	UPWAbility_SearingLance();
};

/** Cinder set, power 3: fire in every direction. No knockback; everyone near the hero burns. */
UCLASS()
class UPWAbility_Flashfire : public UPWAbility_KineticBurst
{
	GENERATED_BODY()
public:
	UPWAbility_Flashfire();
};

/** Arclight set, power 1: a quick bolt of light that now and then knocks its target off its feet. */
UCLASS()
class UPWAbility_ArcBolt : public UPWAbility_MindBolt
{
	GENERATED_BODY()
public:
	UPWAbility_ArcBolt();
};

/** Arclight set, power 2: one big blast that usually sends its target flying. */
UCLASS()
class UPWAbility_ArcCannon : public UPWAbility_MindBolt
{
	GENERATED_BODY()
public:
	UPWAbility_ArcCannon();
};

/** Arclight set, power 3: a bolt that explodes where it lands. */
UCLASS()
class UPWAbility_Starburst : public UPWAbility_MindBolt
{
	GENERATED_BODY()
public:
	UPWAbility_Starburst();
};

/** Arclight set, offered at level-ups: a wide wave of light in front of the hero. */
UCLASS()
class UPWAbility_ArcWave : public UPWGameplayAbility
{
	GENERATED_BODY()
public:
	UPWAbility_ArcWave();
protected:
	virtual bool ExecutePower(APWCharacterBase* Character) override;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float Damage = 36.f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float Range = 1200.f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float HalfAngleDegrees = 32.f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float KnockbackChance = 0.6f;
};

/** A power that gathers for a moment before it goes off. Being held or beaten meanwhile breaks it off. */
UCLASS(Abstract)
class UPWAbility_Charged : public UPWGameplayAbility
{
	GENERATED_BODY()
public:
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;
	float GetChargeSeconds() const { return ChargeSeconds; }
protected:
	virtual bool ExecutePower(APWCharacterBase* Character) override;
	virtual void Release(APWCharacterBase* Character) {}
	void ChargeTick();

	UPROPERTY(EditDefaultsOnly, Category = "Power") float ChargeSeconds = 1.5f;
	/** The animation of letting go; MontageKey is the one of gathering. */
	FName ReleaseKey;
	float ChargeSize = 1.f;
	bool bWholeBody = false;

	TWeakObjectPtr<APWCharacterBase> Marked; // who it was aimed at when the charge began
	TWeakObjectPtr<class APWEnergyFX> Gathering;
	FTimerHandle ChargeTimer;
	double ChargeEnds = 0.0;
};

/** Arclight set, offered at level-ups: a slow, very strong beam that reaches further than anything else. */
UCLASS()
class UPWAbility_Longshot : public UPWAbility_Charged
{
	GENERATED_BODY()
public:
	UPWAbility_Longshot();
protected:
	virtual void Release(APWCharacterBase* Character) override;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float Damage = 130.f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float Range = 8000.f;
};

/** Arclight set, its last power: everything round the hero is thrown back by a burst of daylight. */
UCLASS()
class UPWAbility_Daybreak : public UPWAbility_Charged
{
	GENERATED_BODY()
public:
	UPWAbility_Daybreak();
protected:
	virtual void Release(APWCharacterBase* Character) override;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float Damage = 115.f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float Radius = 900.f;
};

/** Travel power toggle: switches to flying movement and drains endurance while on. */
UCLASS()
class UPWAbility_Flight : public UPWGameplayAbility
{
	GENERATED_BODY()

public:
	UPWAbility_Flight();

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

protected:
	virtual bool ExecutePower(APWCharacterBase* Character) override;
	void DrainTick();

	/** Gross drain; the hero's regen (6/s) still applies, so net is about -3/s. */
	UPROPERTY(EditDefaultsOnly, Category = "Power") float EndurancePerSecond = 9.f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float FlySpeed = 1600.f;

	FTimerHandle DrainTimer;
};

/** Travel power toggle: enormous leaps with full control in the air. */
UCLASS()
class UPWAbility_SuperJump : public UPWAbility_Flight
{
	GENERATED_BODY()

public:
	UPWAbility_SuperJump();
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

protected:
	virtual bool ExecutePower(APWCharacterBase* Character) override;

	UPROPERTY(EditDefaultsOnly, Category = "Power") float JumpVelocity = 1900.f;
	float SavedJumpVelocity = 0.f;
	float SavedAirControl = 0.f;
};

/** Travel power toggle: run faster than traffic. */
UCLASS()
class UPWAbility_SuperSpeed : public UPWAbility_Flight
{
	GENERATED_BODY()

public:
	UPWAbility_SuperSpeed();
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

protected:
	virtual bool ExecutePower(APWCharacterBase* Character) override;

	UPROPERTY(EditDefaultsOnly, Category = "Power") float RunSpeed = 2000.f;
};

// ---------------------------------------------------------------------------
// Level-up pool
// ---------------------------------------------------------------------------

/** Single-target telekinetic hit that hurls the enemy into the air. */
UCLASS()
class UPWAbility_TelekineticSlam : public UPWGameplayAbility
{
	GENERATED_BODY()

public:
	UPWAbility_TelekineticSlam();

protected:
	virtual bool CanExecutePower(APWCharacterBase* Character) const override;
	virtual bool ExecutePower(APWCharacterBase* Character) override;
	APWCharacterBase* FindTarget(APWCharacterBase* Character) const;

	UPROPERTY(EditDefaultsOnly, Category = "Power") float Damage = 55.f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float Range = 2200.f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float LaunchUp = 900.f;
};

/** Self heal. */
UCLASS()
class UPWAbility_PsychicMend : public UPWGameplayAbility
{
	GENERATED_BODY()

public:
	UPWAbility_PsychicMend();

protected:
	virtual bool ExecutePower(APWCharacterBase* Character) override;

	UPROPERTY(EditDefaultsOnly, Category = "Power") float HealFraction = 0.35f;
};

/** Cone attack in front of the hero. */
UCLASS()
class UPWAbility_PsychicScream : public UPWGameplayAbility
{
	GENERATED_BODY()

public:
	UPWAbility_PsychicScream();

protected:
	virtual bool ExecutePower(APWCharacterBase* Character) override;

	UPROPERTY(EditDefaultsOnly, Category = "Power") float Damage = 35.f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float Range = 1000.f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float HalfAngleDegrees = 35.f;
};

/** Area attack at the point under the crosshair. */
UCLASS()
class UPWAbility_MindStorm : public UPWGameplayAbility
{
	GENERATED_BODY()

public:
	UPWAbility_MindStorm();

protected:
	virtual bool ExecutePower(APWCharacterBase* Character) override;

	UPROPERTY(EditDefaultsOnly, Category = "Power") float Damage = 45.f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float Radius = 450.f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float Range = 3000.f;
};

/** Defensive buff: take less damage for a while. */
UCLASS()
class UPWAbility_PsiBarrier : public UPWGameplayAbility
{
	GENERATED_BODY()

public:
	UPWAbility_PsiBarrier();

protected:
	virtual bool ExecutePower(APWCharacterBase* Character) override;

	UPROPERTY(EditDefaultsOnly, Category = "Power") float Resistance = 0.5f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float Duration = 12.f;
};

/** Control: holds the enemy under the crosshair helpless. Bosses shake it off quickly. */
UCLASS()
class UPWAbility_MindLock : public UPWGameplayAbility
{
	GENERATED_BODY()

public:
	UPWAbility_MindLock();

protected:
	virtual bool CanExecutePower(APWCharacterBase* Character) const override;
	virtual bool ExecutePower(APWCharacterBase* Character) override;

	UPROPERTY(EditDefaultsOnly, Category = "Power") float Damage = 12.f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float Range = 2500.f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float HoldSeconds = 6.f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float BossHoldSeconds = 2.f;
};

/** Level-up pool: drain a target's will to refill your own endurance and health. */
UCLASS()
class UPWAbility_DrainPsyche : public UPWGameplayAbility
{
	GENERATED_BODY()

public:
	UPWAbility_DrainPsyche();

protected:
	virtual bool CanExecutePower(APWCharacterBase* Character) const override;
	virtual bool ExecutePower(APWCharacterBase* Character) override;

	UPROPERTY(EditDefaultsOnly, Category = "Power") float Damage = 20.f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float Range = 2000.f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float EnduranceGain = 25.f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float HealthFractionGain = 0.08f;
};

/** Level-up pool: a wave of dread that holds every villain around you. */
UCLASS()
class UPWAbility_DreadWave : public UPWGameplayAbility
{
	GENERATED_BODY()

public:
	UPWAbility_DreadWave();
	float GetRadius() const { return Radius; }

protected:
	virtual bool ExecutePower(APWCharacterBase* Character) override;

	UPROPERTY(EditDefaultsOnly, Category = "Power") float Radius = 550.f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float HoldSeconds = 4.f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float BossHoldSeconds = 1.f;
};

/** Level-up pool: gather yourself for a burst of extra damage. */
UCLASS()
class UPWAbility_Focus : public UPWGameplayAbility
{
	GENERATED_BODY()

public:
	UPWAbility_Focus();

protected:
	virtual bool ExecutePower(APWCharacterBase* Character) override;

	UPROPERTY(EditDefaultsOnly, Category = "Power") float DamageBonus = 0.4f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float Duration = 10.f;
};

/** The Psionic Echo's own attack: a weaker Mind Bolt that costs nothing. */
UCLASS()
class UPWAbility_EchoBolt : public UPWAbility_MindBolt
{
	GENERATED_BODY()

public:
	UPWAbility_EchoBolt();
};

/** Level-up pool: summon a psionic copy of yourself that fights beside you for a while. */
UCLASS()
class UPWAbility_PsionicEcho : public UPWGameplayAbility
{
	GENERATED_BODY()

public:
	UPWAbility_PsionicEcho();

protected:
	virtual bool ExecutePower(APWCharacterBase* Character) override;

	UPROPERTY(EditDefaultsOnly, Category = "Power") float Lifetime = 30.f;

	TWeakObjectPtr<class APWAllyCharacter> Echo;
};

/** Level-up pool toggle: psychic fire around the hero burns nearby villains for as long as the endurance lasts. */
UCLASS()
class UPWAbility_MindfireAura : public UPWGameplayAbility
{
	GENERATED_BODY()

public:
	UPWAbility_MindfireAura();

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

protected:
	virtual bool ExecutePower(APWCharacterBase* Character) override;
	void AuraTick();

	/** Per pulse, to every villain in range. */
	UPROPERTY(EditDefaultsOnly, Category = "Power") float Damage = 7.f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float Radius = 420.f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float PulseInterval = 1.f;
	/** Gross drain; the hero's own recovery still applies. */
	UPROPERTY(EditDefaultsOnly, Category = "Power") float EndurancePerSecond = 9.f;

	FTimerHandle AuraTimer;
};

/** Level-up pool toggle: villains only notice the hero from close by; the first hit from the veil is an ambush and ends it. */
UCLASS()
class UPWAbility_MindVeil : public UPWGameplayAbility
{
	GENERATED_BODY()

public:
	UPWAbility_MindVeil();

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

protected:
	virtual bool ExecutePower(APWCharacterBase* Character) override;
	void VeilTick();

	UPROPERTY(EditDefaultsOnly, Category = "Power") float TickInterval = 0.5f;
	/** Gross drain; the hero's own recovery still applies. */
	UPROPERTY(EditDefaultsOnly, Category = "Power") float EndurancePerSecond = 4.f;

	FTimerHandle VeilTimer;
};

/** Level-up pool control: the target villain fights its own gang for a while. Bosses are only dazed. */
UCLASS()
class UPWAbility_Turncoat : public UPWGameplayAbility
{
	GENERATED_BODY()

public:
	UPWAbility_Turncoat();

	float GetConfuseSeconds() const { return ConfuseSeconds; }

protected:
	virtual bool CanExecutePower(APWCharacterBase* Character) const override;
	virtual bool ExecutePower(APWCharacterBase* Character) override;

	UPROPERTY(EditDefaultsOnly, Category = "Power") float Range = 2500.f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float ConfuseSeconds = 15.f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float BossDazeSeconds = 2.f;
};

/** Level-up pool control: the target and every villain near it fall asleep. A hit wakes a sleeper. */
UCLASS()
class UPWAbility_Hush : public UPWGameplayAbility
{
	GENERATED_BODY()

public:
	UPWAbility_Hush();
	float GetRadius() const { return Radius; }

protected:
	virtual bool CanExecutePower(APWCharacterBase* Character) const override;
	virtual bool ExecutePower(APWCharacterBase* Character) override;

	UPROPERTY(EditDefaultsOnly, Category = "Power") float Range = 2500.f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float Radius = 600.f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float SleepSeconds = 20.f;
	UPROPERTY(EditDefaultsOnly, Category = "Power") float BossSleepSeconds = 5.f;
};

/** Pool power: call a psychic familiar that fights at your side for a minute. One at a time. */
UCLASS()
class UPWAbility_SummonFamiliar : public UPWGameplayAbility
{
	GENERATED_BODY()

public:
	UPWAbility_SummonFamiliar();

	float GetSummonSeconds() const { return SummonSeconds; }
	/** The hero's living familiar, if there is one. */
	static class APWEnemyCharacter* FindFamiliar(const UObject* WorldContext);

protected:
	virtual bool ExecutePower(APWCharacterBase* Character) override;

	UPROPERTY(EditDefaultsOnly, Category = "Power") float SummonSeconds = 60.f;
};
