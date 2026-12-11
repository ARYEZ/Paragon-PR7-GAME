#include "GAS/PWGameplayAbility.h"
#include "Engine/World.h"
#include "Game/PWGameMode.h"
#include "ParagonWorld.h"
#include "Characters/PWCharacterBase.h"

UPWGameplayAbility::UPWGameplayAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
}

APWCharacterBase* UPWGameplayAbility::GetPWCharacter(const FGameplayAbilityActorInfo* ActorInfo) const
{
	return ActorInfo ? Cast<APWCharacterBase>(ActorInfo->AvatarActor.Get()) : nullptr;
}

bool UPWGameplayAbility::CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, FGameplayTagContainer* OptionalRelevantTags) const
{
	const APWCharacterBase* Character = GetPWCharacter(ActorInfo);
	return Character && !Character->IsDead() && Character->GetEndurance() >= EnduranceCost;
}

void UPWGameplayAbility::ApplyCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const
{
	if (APWCharacterBase* Character = GetPWCharacter(ActorInfo))
	{
		Character->AddEndurance(-EnduranceCost);
	}
}

bool UPWGameplayAbility::CheckCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, FGameplayTagContainer* OptionalRelevantTags) const
{
	const APWCharacterBase* Character = GetPWCharacter(ActorInfo);
	return Character && Character->GetCooldownRemaining(GetClass()) <= 0.f;
}

void UPWGameplayAbility::ApplyCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const
{
	if (CooldownDuration <= 0.f)
	{
		return;
	}
	if (APWCharacterBase* Character = GetPWCharacter(ActorInfo))
	{
		Character->StartCooldown(GetClass(), CooldownDuration);
	}
}

void UPWGameplayAbility::GetCooldownTimeRemainingAndDuration(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, float& TimeRemaining, float& OutCooldownDuration) const
{
	TimeRemaining = 0.f;
	OutCooldownDuration = 0.f;
	if (const APWCharacterBase* Character = GetPWCharacter(ActorInfo))
	{
		TimeRemaining = Character->GetCooldownRemaining(GetClass());
		OutCooldownDuration = Character->GetCooldownDuration(GetClass());
	}
}

void UPWGameplayAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	APWCharacterBase* Character = GetPWCharacter(ActorInfo);
	if (!Character || !CheckTargeting(Character) || !CanExecutePower(Character) || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	if (!MontageKey.IsNone())
	{
		Character->PlayMontageByKey(MontageKey);
	}

	if (!ExecutePower(Character))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
	}
}

bool UPWGameplayAbility::CheckTargeting(APWCharacterBase* Character) const
{
	const APWCharacterBase* Target = Character->GetPowerTarget();
	const bool bIsHero = Character->GetTeamId() == PWTeam::Heroes;
	APWGameMode* GM = bIsHero ? Character->GetWorld()->GetAuthGameMode<APWGameMode>() : nullptr;

	if (bRequiresTarget && !Target)
	{
		if (GM) { GM->ShowMessage(FString::Printf(TEXT("%s needs a target (Tab or click an enemy)."), *PowerName.ToString()), FLinearColor(1.f, 0.6f, 0.4f), 1.5f); }
		return false;
	}
	if (Target && MaxTargetRange > 0.f && FVector::DistSquared(Target->GetActorLocation(), Character->GetActorLocation()) > FMath::Square(MaxTargetRange))
	{
		if (GM) { GM->ShowMessage(TEXT("Target is out of range."), FLinearColor(1.f, 0.6f, 0.4f), 1.5f); }
		return false;
	}
	return true;
}

void UPWGameplayAbility::EndSelf(bool bWasCancelled)
{
	if (IsActive())
	{
		EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, bWasCancelled);
	}
}
