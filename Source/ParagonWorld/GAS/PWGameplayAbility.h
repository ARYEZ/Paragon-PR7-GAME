#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "PWGameplayAbility.generated.h"

class APWCharacterBase;

/**
 * Base for every power. Endurance cost and cooldown are tracked directly on the
 * character (no cost/cooldown effect assets needed), but still go through the
 * standard GAS CheckCost/ApplyCost/CheckCooldown/ApplyCooldown hooks.
 *
 * Subclasses implement ExecutePower(). Returning true keeps the ability active
 * (used by toggles such as Flight); returning false ends it immediately.
 */
UCLASS(Abstract)
class UPWGameplayAbility : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UPWGameplayAbility();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Power")
	FText PowerName;

	/** Up to ~6 characters, shown on the hotbar button. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Power")
	FString ShortName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Power", meta = (MultiLine = true))
	FText Description;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Power")
	float EnduranceCost = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Power")
	float CooldownDuration = 0.f;

	/** Activating again while active cancels it (Flight). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Power")
	bool bIsToggle = false;

	/** Needs an enemy target (selected, or under the crosshair) to activate. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Power")
	bool bRequiresTarget = false;

	/** 0 = unlimited. If there is a target it must be within this distance. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Power")
	float MaxTargetRange = 0.f;

	/** Looked up in Project Settings > Paragon World Assets > Power Montages. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Power")
	FName MontageKey;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Power")
	FLinearColor PowerColor = FLinearColor(0.6f, 0.3f, 1.f);

	/** True when the power deals damage or heals, i.e. a Damage enhancement does something. */
	static bool HasScalableEffect(const UClass* AbilityClass);

	// UGameplayAbility
	virtual bool CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	virtual void ApplyCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const override;
	virtual bool CheckCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	virtual void ApplyCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const override;
	virtual void GetCooldownTimeRemainingAndDuration(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, float& TimeRemaining, float& OutCooldownDuration) const override;
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** Checked before cost/cooldown are committed (e.g. "needs a target"). */
	virtual bool CanExecutePower(APWCharacterBase* Character) const { return true; }

	/** Do the work. Return true to stay active (toggles). */
	virtual bool ExecutePower(APWCharacterBase* Character) { return false; }

	/** Target/range rules shared by every power; tells the player why a power did not fire. */
	bool CheckTargeting(APWCharacterBase* Character) const;

	/** Copies the class defaults of "Damage" / "HealFraction" onto this instance, scaled by the owner's enhancements. */
	void ApplyEnhancements(APWCharacterBase* Character);

	APWCharacterBase* GetPWCharacter(const FGameplayAbilityActorInfo* ActorInfo) const;
	void EndSelf(bool bWasCancelled);
};
