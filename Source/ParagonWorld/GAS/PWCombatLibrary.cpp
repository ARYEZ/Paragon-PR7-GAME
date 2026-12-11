#include "GAS/PWCombatLibrary.h"
#include "GAS/PWEffects.h"
#include "Characters/PWCharacterBase.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"

namespace
{
	bool ApplySetByCallerEffect(AActor* Source, AActor* Target, TSubclassOf<UGameplayEffect> EffectClass, FName DataName, float Amount)
	{
		APWCharacterBase* TargetCharacter = Cast<APWCharacterBase>(Target);
		if (!Source || !TargetCharacter || TargetCharacter->IsDead())
		{
			return false;
		}

		UAbilitySystemComponent* SourceASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Source);
		UAbilitySystemComponent* TargetASC = TargetCharacter->GetAbilitySystemComponent();
		if (!SourceASC || !TargetASC)
		{
			return false;
		}

		FGameplayEffectContextHandle Context = SourceASC->MakeEffectContext();
		FGameplayEffectSpecHandle Spec = SourceASC->MakeOutgoingSpec(EffectClass, 1.f, Context);
		if (!Spec.IsValid())
		{
			return false;
		}

		Spec.Data->SetSetByCallerMagnitude(DataName, Amount);
		SourceASC->ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), TargetASC);
		return true;
	}
}

bool UPWCombatLibrary::ApplyDamage(AActor* Source, AActor* Target, float BaseAmount)
{
	if (!AreHostile(Source, Target))
	{
		return false;
	}
	const APWCharacterBase* TargetCharacter = Cast<APWCharacterBase>(Target);
	const float Taken = TargetCharacter ? 1.f - TargetCharacter->GetDamageResistance() : 1.f;
	return ApplySetByCallerEffect(Source, Target, UPWDamageEffect::StaticClass(), UPWDamageEffect::MagnitudeName, BaseAmount * GetLevelScale(Source) * Taken);
}

bool UPWCombatLibrary::ApplyHealing(AActor* Source, AActor* Target, float Amount)
{
	return ApplySetByCallerEffect(Source, Target, UPWHealEffect::StaticClass(), UPWHealEffect::MagnitudeName, Amount);
}

bool UPWCombatLibrary::AreHostile(const AActor* A, const AActor* B)
{
	const APWCharacterBase* CA = Cast<APWCharacterBase>(A);
	const APWCharacterBase* CB = Cast<APWCharacterBase>(B);
	return CA && CB && CA != CB && CA->GetTeamId() != CB->GetTeamId();
}

void UPWCombatLibrary::Knockback(AActor* Target, const FVector& Origin, float Strength, float UpStrength)
{
	ACharacter* Character = Cast<ACharacter>(Target);
	if (!Character)
	{
		return;
	}

	FVector Dir = Character->GetActorLocation() - Origin;
	Dir.Z = 0.f;
	Dir = Dir.GetSafeNormal();
	if (Dir.IsNearlyZero())
	{
		Dir = Character->GetActorForwardVector() * -1.f;
	}
	Character->LaunchCharacter(Dir * Strength + FVector::UpVector * UpStrength, true, true);
}

TArray<APWCharacterBase*> UPWCombatLibrary::GetHostilesInSphere(const AActor* Source, const FVector& Center, float Radius)
{
	TArray<APWCharacterBase*> Result;
	if (!Source || !Source->GetWorld())
	{
		return Result;
	}

	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(PWHostilesInSphere), false, Source);
	Source->GetWorld()->OverlapMultiByObjectType(
		Overlaps, Center, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeSphere(Radius), Params);

	for (const FOverlapResult& Overlap : Overlaps)
	{
		APWCharacterBase* Candidate = Cast<APWCharacterBase>(Overlap.GetActor());
		if (Candidate && !Candidate->IsDead() && AreHostile(Source, Candidate))
		{
			Result.AddUnique(Candidate);
		}
	}
	return Result;
}

float UPWCombatLibrary::GetLevelScale(const AActor* Source)
{
	const APWCharacterBase* Character = Cast<APWCharacterBase>(Source);
	const int32 Level = Character ? Character->GetCharacterLevel() : 1;
	return 1.f + 0.1f * FMath::Max(0, Level - 1);
}
