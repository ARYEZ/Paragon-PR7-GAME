#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "AbilitySystemInterface.h"
#include "GameplayAbilitySpecHandle.h"
#include "PWCharacterBase.generated.h"

class UAbilitySystemComponent;
class UPWAttributeSet;
class UGameplayAbility;
class UStaticMeshComponent;
class UAnimSequenceBase;
class UAnimSequence;
class UPWSimpleAnimInstance;
struct FPWCharacterVisual;

/** Shared hero/villain character: GAS component, vitals, cooldown bookkeeping, death. */
UCLASS(Abstract)
class APWCharacterBase : public ACharacter, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	APWCharacterBase();

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	virtual void PossessedBy(AController* NewController) override;
	virtual void Tick(float DeltaSeconds) override;

	// --- Vitals ---
	UFUNCTION(BlueprintPure, Category = "Stats") float GetHealth() const;
	UFUNCTION(BlueprintPure, Category = "Stats") float GetMaxHealth() const;
	UFUNCTION(BlueprintPure, Category = "Stats") float GetEndurance() const;
	UFUNCTION(BlueprintPure, Category = "Stats") float GetMaxEndurance() const;
	UFUNCTION(BlueprintPure, Category = "Stats") bool IsDead() const { return bDead; }
	UFUNCTION(BlueprintPure, Category = "Stats") int32 GetCharacterLevel() const { return CharacterLevel; }
	UFUNCTION(BlueprintPure, Category = "Stats") int32 GetTeamId() const { return TeamId; }
	const FText& GetCharacterName() const { return CharacterName; }
	bool IsUsingPlaceholder() const;
	bool IsUsingSimpleAnim() const { return bUseSimpleAnim; }
	/** The villains' animation player (null for characters with an Animation Blueprint). */
	UPWSimpleAnimInstance* GetSimpleAnim() const;
	/** Animation only: the character was thrown back or into the air. */
	virtual void OnKnockedBack(float Strength, float UpStrength);

	// --- Weight and impact (for the eye only, see Core/PWFeel.h) ---
	virtual void Landed(const FHitResult& Hit) override;
	virtual void MoveBlockedBy(const FHitResult& Impact) override;
	/** The dead fly off with this speed: limp when the model has a full set of joints (returns true), else still playing its fall. */
	bool ThrowBody(const FVector& Velocity);
	bool CanThrowBody() const;
	bool IsBodyThrown() const { return bBodyThrown; }
	/** The model freezes for a moment, shuddering if it was the one hit. Movement and timers run on. */
	void HitPause(float Seconds, bool bShudder);
	bool IsHitPaused() const;
	FRotator GetLean() const { return Lean; }
	int32 GetNumHardLandings() const { return HardLandings; }
	/** How heavy the last direct hit was, 0..1. */
	float GetLastHitWeight() const { return LastHitWeight; }
	FVector GetLastHitDirection() const { return LastHitDirection; }
	int32 GetNumSimpleAttacks() const { return SimpleAttacks.Num(); }
	int32 GetNumSimpleDeaths() const { return SimpleDeaths.Num(); }
	int32 GetNumSimpleEmotes() const { return SimpleEmotes.Num(); }
	int32 GetNumEmotesPlayed() const { return NumEmotesPlayed; }
	/** Something to do while standing about. False if there is nothing to play or something else is playing. */
	bool PlayIdleEmote();
	/** Drop it at once: there is a fight. */
	void StopIdleEmote();
	int32 GetNumSimpleHits() const;
	bool HasSimpleStun() const { return SimpleStun != nullptr; }
	bool HasSimpleKnock() const { return SimpleKnock != nullptr; }

	void SetMaxVitals(float NewMaxHealth, float NewMaxEndurance, bool bRefill);
	void AddEndurance(float Delta);

	// --- Status effects ---
	/** Held in place: cannot move or use powers until the time runs out. */
	void Stun(float Duration);
	bool IsStunned() const;
	/** Gathering a power that takes a moment to let go: no other power can be used meanwhile. */
	void SetCharging(bool bNow) { bCharging = bNow; }
	bool IsCharging() const { return bCharging; }
	/** Takes Fraction (0..1) less damage for Duration seconds. */
	void AddDamageResistance(float Fraction, float Duration);
	/** The timed part of the resistance only (a power, an inspiration, the grace after a respawn); 0 once it has run out. */
	float GetTimedResistance() const;
	/** Dodge: attackers' chance to hit this character is lowered by Fraction for Duration seconds. The stronger one wins. */
	void AddDodge(float Fraction, float Duration);
	float GetDodge() const;
	float GetDodgeRemaining() const;
	void ClearDodge() { DodgeUntil = 0.0; }
	/** True while the timed resistance came from an Iron Hide inspiration (the HUD names it). */
	bool bResistanceFromInspiration = false;
	float GetDamageResistance() const;
	/** Always-on traits of the character itself (the hero's archetype). */
	virtual float GetInnateResistance() const { return 0.f; }
	virtual float GetInnateDamageScale() const { return 1.f; }
	/** Chance that a landed attack is a critical hit (half as much damage again). */
	virtual float GetCriticalChance() const { return 0.f; }
	/** Multiplies how long this character's holds, sleeps and confusions last. */
	virtual float GetControlDurationScale() const { return 1.f; }
	/** Share of the damage a melee attacker deals to this character that the attacker takes back. */
	virtual float GetReflectFraction() const { return 0.f; }
	/** Taunt (the Bulwark's other trait): a villain this character hits turns on it, even if it was busy with one of the hero's helpers. */
	virtual bool DrawsAggro() const { return false; }
	float GetDamageResistanceRemaining() const;
	void ClearDamageResistance() { ResistanceUntil = 0.0; }

	/** Mind Veil: villains only notice a veiled character from close by. The first hit it lands ends the veil. */
	bool IsVeiled() const { return bVeiled; }
	void SetVeiled(bool bInVeiled) { bVeiled = bInVeiled; }
	/** Share of a villain's normal sight range at which it notices this character. */
	virtual float GetNoticeScale() const { return bVeiled ? 0.3f : 1.f; }
	/** Deals (1 + Fraction) damage for Duration seconds. */
	void AddDamageBoost(float Fraction, float Duration);
	float GetDamageMultiplier() const;
	float GetDamageBoostRemaining() const;

	// --- Resonance: the hero's inherent power. Each landed attack adds a stack of bonus damage that fades if the hero stops attacking. ---
	static const int32 MaxResonanceStacks = 5;
	static constexpr float ResonancePerStack = 0.04f;
	static constexpr float ResonanceDuration = 8.f;
	/** One more stack (at most one every 0.4 s, so an area power counts once) and the timer starts over. */
	void AddResonance();
	void ClearResonance() { ResonanceStacks = 0; ResonanceUntil = 0.0; }
	int32 GetResonanceStacks() const;
	float GetResonanceRemaining() const;

	virtual void OnDamaged(float Amount, AActor* DamageInstigator);
	virtual void HandleDeath(AActor* Killer);

	// --- Powers ---
	FGameplayAbilitySpecHandle GrantAbility(TSubclassOf<UGameplayAbility> AbilityClass);
	/** Activates, or cancels if it is an active toggle. */
	bool TryActivatePower(TSubclassOf<UGameplayAbility> AbilityClass);
	bool IsPowerActive(TSubclassOf<UGameplayAbility> AbilityClass) const;

	void StartCooldown(const UClass* AbilityClass, float Duration);
	float GetCooldownRemaining(const UClass* AbilityClass) const;
	float GetCooldownDuration(const UClass* AbilityClass) const;

	/** Where powers should be aimed. Player: crosshair; AI: focus actor. */
	virtual FVector GetAimPoint() const;
	/** Who single-target powers go to. Player: selected target (else crosshair); AI: focus actor. */
	/** Moves at (1 - Fraction) speed for Duration seconds. */
	void AddSlow(float Fraction, float Duration);
	float GetSlowFactor() const;
	float GetSlowRemaining() const;

	/** Ends any hold and shrugs off new ones for ImmunityDuration seconds. */
	void BreakFree(float ImmunityDuration);
	/** Poison: DamagePerSecond every second for Seconds seconds. A new dose replaces a weaker or shorter one. */
	void AddPoison(float DamagePerSecond, int32 Seconds, AActor* Source, bool bBurn = false);
	/** The same damage over time, shown as fire (the Cinder power set). */
	bool IsBurning() const { return PoisonTicksLeft > 0 && bPoisonIsBurn; }
	bool IsPoisoned() const { return PoisonTicksLeft > 0; }
	/** Ends any poison and shrugs off new doses for ImmunitySeconds. */
	void CurePoison(float ImmunitySeconds);
	bool IsPoisonImmune() const;
	float GetPoisonImmunityLeft() const;
	int32 GetPoisonSecondsLeft() const { return PoisonTicksLeft; }
	/** Poison ticks dealt to anyone since the game started (for the self-test). */
	static int32 GetPoisonTicksDealt();

	/** Sleep: helpless like a hold, but the first hit that lands wakes the sleeper. */
	void Sleep(float Duration);
	bool IsAsleep() const { return bAsleep && IsStunned(); }
	float GetStunImmunityRemaining() const;

	virtual APWCharacterBase* GetPowerTarget() const;

	/** True only for the player's own hero (allies and pets are on the hero team but are not "you"). */
	virtual bool IsPlayerHero() const { return false; }

	/** Per-power multipliers from enhancements (heroes only; everyone else gets 1). */
	virtual float GetPowerDamageScale(const UClass* AbilityClass) const { return 1.f; }
	virtual float GetPowerCostScale(const UClass* AbilityClass) const { return 1.f; }
	/** Added to the chance to hit while AbilityClass is the power in use (Accuracy enhancements). */
	virtual float GetPowerAccuracyBonus(const UClass* AbilityClass) const { return 0.f; }
	/** The bonus of the power used most recently: its shots may land a moment after it was fired. */
	float GetAccuracyBonus() const { return AccuracyBonus; }
	void SetAccuracyBonus(float Bonus) { AccuracyBonus = FMath::Clamp(Bonus, 0.f, 1.f); }
	virtual float GetPowerRechargeScale(const UClass* AbilityClass) const { return 1.f; }
	FVector GetMuzzleLocation() const;
	/** The model this character's shots fly as (an arrow), or null for the usual ball of light. */
	USkeletalMesh* GetShotMesh() const { return ShotMesh.LoadSynchronous(); }
	void FaceTowards(const FVector& Point);
	virtual void PlayMontageByKey(FName Key);

protected:
	virtual void BeginPlay() override;

	void InitAbilityActorInfo();
	void ApplyVisual(const FPWCharacterVisual& Visual, const FLinearColor& PlaceholderColor);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Abilities")
	TObjectPtr<UAbilitySystemComponent> AbilitySystem;

	UPROPERTY()
	TObjectPtr<UPWAttributeSet> Attributes;

	/** Shown when no skeletal mesh is configured. */
	UPROPERTY(VisibleAnywhere, Category = "Visual")
	TObjectPtr<UStaticMeshComponent> PlaceholderBody;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats")
	FText CharacterName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats")
	int32 TeamId = 0;
	float AccuracyBonus = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats")
	int32 CharacterLevel = 1;

	UPROPERTY(EditAnywhere, Category = "Stats")
	float HealthRegenPerSecond = 0.f;

	UPROPERTY(EditAnywhere, Category = "Stats")
	float EnduranceRegenPerSecond = 5.f;

	UPROPERTY(VisibleInstanceOnly, Category = "Stats")
	bool bDead = false;

	FName MuzzleSocket;
	/** What this character's shots look like in flight (see FPWCharacterVisual::ShotMesh). */
	TSoftObjectPtr<USkeletalMesh> ShotMesh;

	double StunnedUntil = 0.0;
	bool bAsleep = false;

	void PoisonTick();
	FTimerHandle PoisonTimer;
	int32 PoisonTicksLeft = 0;
	double PoisonImmuneUntil = 0.0;
	float PoisonDamage = 0.f;
	bool bPoisonIsBurn = false;
	bool bCharging = false;
	TWeakObjectPtr<AActor> PoisonSource;
	double StunImmuneUntil = 0.0;
	double SlowUntil = 0.0;
	float SlowFraction = 0.f;
	double ResistanceUntil = 0.0;
	bool bVeiled = false;
	float ResistanceFraction = 0.f;
	float DodgeFraction = 0.f;
	double DodgeUntil = 0.0;
	double DamageBoostUntil = 0.0;
	float DamageBoostFraction = 0.f;
	int32 ResonanceStacks = 0;
	double ResonanceUntil = 0.0;
	double ResonanceLastGain = -100.0;

	// Simple animation (no Anim BP): plain sequences cross-faded by UPWSimpleAnimInstance.
	void UpdateSimpleAnimation(float DeltaSeconds);
	virtual void PlayHitReaction(const AActor* From);
	/** 0 front, 1 back, 2 left, 3 right: where a hit came from, as the character sees it. */
	int32 GetHitSide(const AActor* From) const;
	/** Characters with an Animation Blueprint: play a fall instead of going limp. False = go limp. */
	virtual bool PlayDeathAnimation() { return false; }

	// Weight and impact.
	/** Where the model wants to lean, and whether it leans about its middle (1) or its feet (0). */
	virtual FRotator GetWantedLean(float DeltaSeconds, float& OutAboutMiddle) { OutAboutMiddle = 0.f; return FRotator::ZeroRotator; }
	/** Footfalls farther apart than this are left out; 0 = this character's steps raise no dust. */
	virtual float GetDustStride() const;
	/** Extra movement of the model, in the character's own space (hovering). */
	virtual FVector GetModelDrift() const { return FVector::ZeroVector; }
	void UpdateModelFeel(float DeltaSeconds);
	void GoLimp();
	/** Bosses and monsters have falls of their own and are too heavy to throw. */
	virtual bool IsTooBigToThrow() const { return false; }
	void UpdateThrownArc(float DeltaSeconds);
	FVector ArcSpeed = FVector::ZeroVector;
	void UpdateSteps(float DeltaSeconds);
	/** Listens for each foot coming down in the animation that is playing, so that footsteps are heard when they are seen. */
	void UpdateFootfalls(float DeltaSeconds);
	/** The thud of a body reaching the ground, once. */
	void UpdateBodyFall(float DeltaSeconds);
	float FootHeight[2] = { 0.f, 0.f };
	bool bFootComingDown[2] = { false, false };
	bool bFeetKnown = false;
	float DeathClock = 0.f;
	float BodyFallSpeed = 0.f;
	bool bBodyFell = false;
	void FeelHit(float Amount, AActor* From);
	FVector ModelHome = FVector::ZeroVector;
	FQuat ModelHomeTurn = FQuat::Identity;
	bool bModelHomeKnown = false;
	bool bModelMoved = false;
	FRotator Lean = FRotator::ZeroRotator;
	float LeanAboutMiddle = 0.f;
	double PausedUntil = 0.0;
	double PauseLength = 0.0;
	bool bPaused = false;
	bool bShuddering = false;
	float StepDistance = 0.f;
	bool bLeftStep = false;
	bool bKnocked = false;
	bool bBodyThrown = false;
	int32 HardLandings = 0;
	float LastHitWeight = 0.f;
	FVector LastHitDirection = FVector::ZeroVector;

	UPROPERTY(Transient) TObjectPtr<UAnimSequence> SimpleIdle;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> SimpleMove;
	UPROPERTY(Transient) TArray<TObjectPtr<UAnimSequence>> SimpleAttacks;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> SimpleHeavyAttack;
	/** Front, back, left, right (any may be missing). */
	UPROPERTY(Transient) TArray<TObjectPtr<UAnimSequence>> SimpleHits;
	UPROPERTY(Transient) TArray<TObjectPtr<UAnimSequence>> SimpleDeaths;
	UPROPERTY(Transient) TArray<TObjectPtr<UAnimSequence>> SimpleEmotes;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> CurrentEmote;
	int32 NumEmotesPlayed = 0;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> SimpleStun;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> SimpleKnock;
	bool bUseSimpleAnim = false;
	int32 LastSimpleAttack = INDEX_NONE;
	/** True while a venom or burn tick is being applied: those do not make the victim flinch. */
	bool bDamageOverTime = false;
	double LastHitReaction = -100.0;
	/** The "held" stars over a stunned character's head. */
	UPROPERTY(Transient) TObjectPtr<class UParticleSystemComponent> StunEffect;
	/** The flames on a burning character. */
	UPROPERTY(Transient) TObjectPtr<class UParticleSystemComponent> BurnEffect;
	void UpdateBurnEffect();

public:
	bool HasBurnEffect() const { return BurnEffect != nullptr; }

private:
	struct FCooldown
	{
		double EndTime = 0.0;
		float Duration = 0.f;
	};
	TMap<FName, FCooldown> Cooldowns;
};
