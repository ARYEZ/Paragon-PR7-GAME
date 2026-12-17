#include "GAS/PWGameplayAbility.h"
#include "Core/PWSound.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Actors/PWPowerVisual.h"
#include "Engine/World.h"
#include "Game/PWGameMode.h"
#include "Game/PWPlayerState.h"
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
	return Character && !Character->IsDead() && Character->GetEndurance() >= EnduranceCost * Character->GetPowerCostScale(GetClass());
}

void UPWGameplayAbility::ApplyCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const
{
	if (APWCharacterBase* Character = GetPWCharacter(ActorInfo))
	{
		Character->AddEndurance(-EnduranceCost * Character->GetPowerCostScale(GetClass()));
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
		Character->StartCooldown(GetClass(), CooldownDuration * Character->GetPowerRechargeScale(GetClass()));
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
	const auto ReportPreview = [this, Character](const TCHAR* Status)
	{
		if (!Character || !Character->IsPlayerHero() || !APWPlayerState::IsPsychicPreview()) { return; }
		const FString Line = FString::Printf(TEXT("%s - %s"), *PowerName.ToString(), Status);
		UE_LOG(LogParagonWorld, Display, TEXT("PWCAST %s"), *Line);
		if (APWGameMode* GM = Character->GetWorld()->GetAuthGameMode<APWGameMode>())
		{
			GM->ShowMessage(Line, PowerColor, 1.5f);
		}
	};
	const bool bTargetOK = Character && CheckTargeting(Character);
	const bool bReady = bTargetOK && CanExecutePower(Character);
	if (!bReady || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		if (bTargetOK) { ReportPreview(bReady ? TEXT("Commit refused") : TEXT("Power conditions unmet")); }
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	ApplyEnhancements(Character);
	Character->SetAccuracyBonus(Character->GetPowerAccuracyBonus(GetClass()));

	if (!MontageKey.IsNone())
	{
		Character->PlayMontageByKey(MontageKey);
	}

	// A little voice: the hero's effort on a cast, a big villain's grunt on a swing.
	if (Character->IsPlayerHero())
	{
		if (EnduranceCost > 0.f)
		{
			APWPowerVisual::PlayVoice(Character, TEXT("HeroCast"), 2.5f);
		}
	}
	else if (Character->GetSimpleCollisionHalfHeight() > 120.f && Character->GetTeamId() != PWTeam::Heroes)
	{
		APWPowerVisual::PlayVoice(Character, TEXT("BossAttack"), 3.f, Character->GetSimpleCollisionHalfHeight() > 160.f ? 0.75f : 1.f);
	}

	const int32 SoundsBefore = PWSound::GetNumPlayed();
	const bool bStays = ExecutePower(Character);
	ReportPreview(TEXT("Cast executed"));
	if (Character->IsPlayerHero() && PWSound::GetNumPlayed() == SoundsBefore)
	{
		// Powers with no effect of their own still answer the key.
		const FName Answer = Character->GetCharacterMovement()->IsFlying() && bIsToggle ? TEXT("TakeOff") : bIsToggle ? TEXT("Buff") : TEXT("PsiCast");
		PWSound::Play(Character, Answer, Character->GetActorLocation());
	}
	if (!bStays)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
	}
}

bool UPWGameplayAbility::CheckTargeting(APWCharacterBase* Character) const
{
	const APWCharacterBase* Target = Character->GetPowerTarget();
	const bool bIsHero = Character->IsPlayerHero();
	APWGameMode* GM = bIsHero ? Character->GetWorld()->GetAuthGameMode<APWGameMode>() : nullptr;

	if (bRequiresTarget && !Target)
	{
		if (GM) { GM->ShowMessage(FString::Printf(TEXT("%s needs a target (Tab or click an enemy)."), *PowerName.ToString()), FLinearColor(1.f, 0.6f, 0.4f), 1.5f); PWSound::Play2D(Character, TEXT("Deny")); }
		return false;
	}
	if (Target && MaxTargetRange > 0.f && FVector::DistSquared(Target->GetActorLocation(), Character->GetActorLocation()) > FMath::Square(MaxTargetRange))
	{
		if (GM) { GM->ShowMessage(TEXT("Target is out of range."), FLinearColor(1.f, 0.6f, 0.4f), 1.5f); PWSound::Play2D(Character, TEXT("Deny")); }
		return false;
	}
	return true;
}

static const FName PWScalableProps[] = { TEXT("Damage"), TEXT("HealFraction") };

bool UPWGameplayAbility::HasScalableEffect(const UClass* AbilityClass)
{
	for (const FName& Name : PWScalableProps)
	{
		if (AbilityClass && FindFProperty<FFloatProperty>(AbilityClass, Name))
		{
			return true;
		}
	}
	return false;
}

void UPWGameplayAbility::ApplyEnhancements(APWCharacterBase* Character)
{
	const float Scale = Character->GetPowerDamageScale(GetClass());
	const UObject* CDO = GetClass()->GetDefaultObject();
	for (const FName& Name : PWScalableProps)
	{
		if (const FFloatProperty* Prop = FindFProperty<FFloatProperty>(GetClass(), Name))
		{
			Prop->SetPropertyValue_InContainer(this, Prop->GetPropertyValue_InContainer(CDO) * Scale);
		}
	}
}

void UPWGameplayAbility::EndSelf(bool bWasCancelled)
{
	if (IsActive())
	{
		EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, bWasCancelled);
	}
}
