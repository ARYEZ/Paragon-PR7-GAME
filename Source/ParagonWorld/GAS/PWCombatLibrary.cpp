#include "GAS/PWCombatLibrary.h"
#include "EngineUtils.h"
#include "AI/PWEnemyAIController.h"
#include "GAS/PWEffects.h"
#include "Characters/PWCharacterBase.h"
#include "Characters/PWEnemyCharacter.h"
#include "ParagonWorld.h"
#include "UI/PWHUD.h"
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

bool UPWCombatLibrary::bAlwaysHit = false;
bool UPWCombatLibrary::bResonance = true;
float UPWCombatLibrary::CritRollOverride = -1.f;
float UPWCombatLibrary::KnockRollOverride = -1.f;

float UPWCombatLibrary::GetHitChance(const AActor* Source, const AActor* Target)
{
	const APWCharacterBase* S = Cast<APWCharacterBase>(Source);
	const APWCharacterBase* T = Cast<APWCharacterBase>(Target);
	if (!S || !T || T->IsStunned())
	{
		return 1.f; // helpless targets are always hit
	}
	const float Base = S->GetTeamId() == PWTeam::Heroes ? 0.85f : 0.70f;
	const int32 LevelDiff = T->GetCharacterLevel() - S->GetCharacterLevel();
	return FMath::Clamp(Base - 0.05f * LevelDiff + S->GetAccuracyBonus() - T->GetDodge(), 0.10f, 0.95f);
}

bool UPWCombatLibrary::ApplyDamage(AActor* Source, AActor* Target, float BaseAmount)
{
	if (!CanAttack(Source, Target))
	{
		return false;
	}
	APWCharacterBase* TargetCharacter = Cast<APWCharacterBase>(Target);
	if (TargetCharacter && TargetCharacter->IsDead())
	{
		return false;
	}
	if (!bAlwaysHit && FMath::FRand() > GetHitChance(Source, Target))
	{
		if (TargetCharacter)
		{
			const FVector Where = TargetCharacter->GetActorLocation() + FVector(0.f, 0.f, TargetCharacter->GetSimpleCollisionHalfHeight() + 20.f);
			APWHUD::AddFloatingText(TargetCharacter, Where, TEXT("MISS"), FLinearColor(0.75f, 0.75f, 0.75f), 0.9f);
			const APWCharacterBase* Attacker = Cast<APWCharacterBase>(Source);
			if (TargetCharacter->GetTeamId() == PWTeam::Heroes && !TargetCharacter->IsPlayerHero())
			{
				// an ally was missed: not worth a log line
			}
			else if (TargetCharacter->IsPlayerHero())
			{
				APWHUD::AddCombatLog(TargetCharacter, FString::Printf(TEXT("%s misses you."), Attacker ? *Attacker->GetCharacterName().ToString() : TEXT("Something")), FLinearColor(0.7f, 0.7f, 0.7f));
			}
			else
			{
				APWHUD::AddCombatLog(TargetCharacter, FString::Printf(TEXT("You miss %s."), *TargetCharacter->GetCharacterName().ToString()), FLinearColor(0.7f, 0.7f, 0.7f));
			}
			TargetCharacter->OnDamaged(0.f, Source); // a miss still gets their attention
			if (APWCharacterBase* Unveiled = Cast<APWCharacterBase>(Source)) { Unveiled->SetVeiled(false); }
		}
		return false;
	}
	APWCharacterBase* SourceCharacter = Cast<APWCharacterBase>(Source);
	const float Taken = TargetCharacter ? 1.f - TargetCharacter->GetDamageResistance() : 1.f;
	const float Multiplier = SourceCharacter ? SourceCharacter->GetDamageMultiplier() : 1.f;
	if (bResonance && SourceCharacter && SourceCharacter->IsPlayerHero() && BaseAmount > 0.f)
	{
		SourceCharacter->AddResonance(); // counts from the next hit on
	}
	float Amount = BaseAmount * GetLevelScale(Source) * Taken * Multiplier;
	// Critical hits (the Striker's trait): half as much again.
	const float CritChance = (SourceCharacter && BaseAmount > 0.f) ? SourceCharacter->GetCriticalChance() : 0.f;
	if (CritChance > 0.f && (CritRollOverride >= 0.f ? CritRollOverride : FMath::FRand()) < CritChance)
	{
		Amount *= 1.5f;
		if (TargetCharacter)
		{
			APWHUD::AddFloatingText(TargetCharacter, TargetCharacter->GetActorLocation() + FVector(0.f, 0.f, TargetCharacter->GetSimpleCollisionHalfHeight() + 60.f), TEXT("CRITICAL!"), FLinearColor(1.f, 0.55f, 0.2f), 1.3f);
		}
	}
	// Ambush: the first hit out of a Mind Veil lands for half as much again, and ends the veil.
	if (SourceCharacter && SourceCharacter->IsVeiled() && BaseAmount > 0.f && TargetCharacter && TargetCharacter != SourceCharacter)
	{
		SourceCharacter->SetVeiled(false);
		Amount *= 1.5f;
		APWHUD::AddFloatingText(TargetCharacter, TargetCharacter->GetActorLocation() + FVector(0.f, 0.f, TargetCharacter->GetSimpleCollisionHalfHeight() + 85.f), TEXT("AMBUSH!"), FLinearColor(0.8f, 0.7f, 1.f), 1.3f);
	}
	const bool bApplied = ApplySetByCallerEffect(Source, Target, UPWDamageEffect::StaticClass(), UPWDamageEffect::MagnitudeName, Amount);
	// Taunt (the Bulwark's other trait): the villain that was hit, and every villain within 8 m of it that is fighting
	// someone else (the hero's pet, echo, a turned gang-mate), comes for the hero and stays on the hero for 8 s.
	if (bApplied && SourceCharacter && TargetCharacter && SourceCharacter->DrawsAggro() && TargetCharacter->GetWorld())
	{
		const FVector Around = TargetCharacter->GetActorLocation();
		for (TActorIterator<APWEnemyCharacter> It(TargetCharacter->GetWorld()); It; ++It)
		{
			APWEnemyAIController* NearAI = Cast<APWEnemyAIController>(It->GetController());
			if (!NearAI || It->IsDead() || !AreHostile(*It, SourceCharacter) || FVector::DistSquared(It->GetActorLocation(), Around) > FMath::Square(800.f))
			{
				continue;
			}
			const APWCharacterBase* Was = NearAI->GetCombatTarget();
			if (*It != TargetCharacter && !Was)
			{
				continue; // bystanders that are not in the fight are left to the gang's own alarm
			}
			if (NearAI->Taunt(SourceCharacter, 8.f) && Was && Was != SourceCharacter)
			{
				APWHUD::AddFloatingText(*It, It->GetActorLocation() + FVector(0.f, 0.f, It->GetSimpleCollisionHalfHeight() + 110.f), TEXT("TAUNTED"), FLinearColor(1.f, 0.8f, 0.5f), 1.2f);
			}
		}
	}
	// Retaliation (the Bulwark's trait): whoever hits from arm's reach takes a share of it back.
	const float Reflect = (bApplied && TargetCharacter && SourceCharacter) ? TargetCharacter->GetReflectFraction() : 0.f;
	if (Reflect > 0.f && Amount > 0.f && !SourceCharacter->IsDead() && FVector::DistSquared(SourceCharacter->GetActorLocation(), TargetCharacter->GetActorLocation()) < FMath::Square(450.f))
	{
		ApplySetByCallerEffect(Target, Source, UPWDamageEffect::StaticClass(), UPWDamageEffect::MagnitudeName, Amount * Reflect);
	}
	return bApplied;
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

bool UPWCombatLibrary::CanAttack(const AActor* Source, const AActor* Target)
{
	if (AreHostile(Source, Target))
	{
		return true;
	}
	const APWCharacterBase* Attacker = Cast<APWCharacterBase>(Source);
	const APWEnemyCharacter* Turned = Cast<APWEnemyCharacter>(Target);
	return Attacker && Attacker->IsPlayerHero() && Turned && Turned->IsConfused() && !Turned->IsSummoned();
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
	if (APWCharacterBase* Thrown = Cast<APWCharacterBase>(Character))
	{
		if (Thrown->IsDead())
		{
			Thrown->ThrowBody(Dir * FMath::Min(Strength, 900.f) + FVector::UpVector * FMath::Min(UpStrength, 500.f));
			return;
		}
		Thrown->OnKnockedBack(Strength, UpStrength);
	}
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
