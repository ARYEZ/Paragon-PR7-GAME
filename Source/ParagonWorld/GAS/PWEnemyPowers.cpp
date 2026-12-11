#include "GAS/PWEnemyPowers.h"
#include "GAS/PWCombatLibrary.h"
#include "Actors/PWPowerVisual.h"
#include "Characters/PWCharacterBase.h"
#include "Engine/World.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "PWEnemyPowers"

UPWAbility_EnemyMelee::UPWAbility_EnemyMelee()
{
	PowerName = LOCTEXT("MeleeName", "Strike");
	ShortName = TEXT("Strike");
	CooldownDuration = 1.6f;
	MontageKey = TEXT("MinionMelee");
	PowerColor = FLinearColor(1.f, 0.3f, 0.2f);
}

bool UPWAbility_EnemyMelee::ExecutePower(APWCharacterBase* Character)
{
	Character->FaceTowards(Character->GetAimPoint());

	TWeakObjectPtr<APWCharacterBase> WeakCharacter(Character);
	const float HitDamage = Damage;
	const float HitRange = Range;
	const float HitKnockback = Knockback;
	const FLinearColor Color = PowerColor;

	auto DoHit = [WeakCharacter, HitDamage, HitRange, HitKnockback, Color]()
	{
		APWCharacterBase* Attacker = WeakCharacter.Get();
		if (!Attacker || Attacker->IsDead())
		{
			return;
		}
		const FVector Center = Attacker->GetActorLocation() + Attacker->GetActorForwardVector() * HitRange * 0.5f;
		for (APWCharacterBase* Target : UPWCombatLibrary::GetHostilesInSphere(Attacker, Center, HitRange * 0.6f))
		{
			UPWCombatLibrary::ApplyDamage(Attacker, Target, HitDamage);
			if (HitKnockback > 0.f)
			{
				UPWCombatLibrary::Knockback(Target, Attacker->GetActorLocation(), HitKnockback, 250.f);
			}
		}
		APWPowerVisual::SpawnPulse(Attacker, Center, HitRange * 0.35f, Color, 0.15f);
	};

	if (HitDelay > 0.f)
	{
		FTimerHandle Handle;
		Character->GetWorld()->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateLambda(DoHit), HitDelay, false);
	}
	else
	{
		DoHit();
	}
	return false;
}

UPWAbility_BossMelee::UPWAbility_BossMelee()
{
	PowerName = LOCTEXT("BossMeleeName", "Crushing Blow");
	Damage = 28.f;
	Range = 300.f;
	HitDelay = 0.5f;
	Knockback = 700.f;
	CooldownDuration = 2.2f;
	MontageKey = TEXT("BossMelee");
}

UPWAbility_EnemyBolt::UPWAbility_EnemyBolt()
{
	PowerName = LOCTEXT("EnemyBoltName", "Spark Shot");
	ShortName = TEXT("Shot");
	Damage = 7.f;
	ProjectileSpeed = 2200.f;
	EnduranceCost = 0.f;
	CooldownDuration = 2.2f;
	MontageKey = TEXT("MinionShot");
	PowerColor = FLinearColor(1.f, 0.35f, 0.1f);
}

UPWAbility_BossSlam::UPWAbility_BossSlam()
{
	PowerName = LOCTEXT("BossSlamName", "Ground Pound");
	ShortName = TEXT("Pound");
	Damage = 35.f;
	Radius = 550.f;
	KnockbackStrength = 1100.f;
	KnockbackUp = 600.f;
	EnduranceCost = 0.f;
	CooldownDuration = 9.f;
	MontageKey = TEXT("BossSlam");
	PowerColor = FLinearColor(1.f, 0.5f, 0.1f);
}

#undef LOCTEXT_NAMESPACE
