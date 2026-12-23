#include "GAS/PWEnemyPowers.h"
#include "Core/PWFeel.h"
#include "Core/PWAssetSettings.h"
#include "EngineUtils.h"
#include "UI/PWHUD.h"
#include "Characters/PWEnemyCharacter.h"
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
	const float HitStun = StunDuration;
	const float HitPoison = PoisonPerSecond;
	const int32 HitPoisonSeconds = PoisonSeconds;
	const FLinearColor Color = PowerColor;
	const FName Effect = HitEffect;

	auto DoHit = [WeakCharacter, HitDamage, HitRange, HitKnockback, HitStun, HitPoison, HitPoisonSeconds, Color, Effect]()
	{
		APWCharacterBase* Attacker = WeakCharacter.Get();
		if (!Attacker || Attacker->IsDead())
		{
			return;
		}
		const FVector Center = Attacker->GetActorLocation() + Attacker->GetActorForwardVector() * HitRange * 0.5f;
		for (APWCharacterBase* Target : UPWCombatLibrary::GetHostilesInSphere(Attacker, Center, HitRange * 0.6f))
		{
			const bool bHit = UPWCombatLibrary::ApplyDamage(Attacker, Target, HitDamage);
			if (bHit && HitPoison > 0.f)
			{
				Target->AddPoison(HitPoison, HitPoisonSeconds, Attacker);
			}
			if (bHit && HitStun > 0.f)
			{
				Target->Stun(HitStun);
			}
			if (HitKnockback > 0.f)
			{
				UPWCombatLibrary::Knockback(Target, Attacker->GetActorLocation(), HitKnockback, 250.f);
			}
		}
		APWPowerVisual::SpawnEffectOrPulse(Attacker, Effect, Center, HitRange * 0.35f, Color, 0.15f, Attacker->GetActorRotation());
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
	HitEffect = TEXT("BossHit");
}

UPWAbility_LieutenantMelee::UPWAbility_LieutenantMelee()
{
	PowerName = LOCTEXT("LtMeleeName", "Heavy Swing");
	Damage = 16.f;
	Range = 240.f;
	HitDelay = 0.4f;
	Knockback = 350.f;
	CooldownDuration = 1.9f;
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
	CastEffect = TEXT("MinionMuzzle");
	TrailEffect = NAME_None;
	ImpactEffect = TEXT("EnemyBoltImpact");
	WorldHitEffect = NAME_None;
}

UPWAbility_NationArrow::UPWAbility_NationArrow()
{
	PowerName = LOCTEXT("NationArrowName", "Arrow");
	ShortName = TEXT("Arrow");
	Damage = 9.f;
	ProjectileSpeed = 3200.f;
	CooldownDuration = 2.8f;
	PowerColor = FLinearColor(0.95f, 0.85f, 0.6f);
	CastEffect = NAME_None; // (a bow has no muzzle flash)
}

bool UPWAbility_NationArrow::ExecutePower(APWCharacterBase* Character)
{
	// The draw has begun (the attack animation is already playing): the arrow itself waits for the string hand to open.
	Character->FaceTowards(Character->GetAimPoint());
	TWeakObjectPtr<UPWAbility_NationArrow> Self(this);
	TWeakObjectPtr<APWCharacterBase> Archer(Character);
	// (Each body draws at its own pace: one with its own animations says when its string hand opens.)
	float Delay = LooseDelay;
	const UPWAssetSettings* Settings = GetDefault<UPWAssetSettings>();
	const APWEnemyCharacter* Enemy = Cast<APWEnemyCharacter>(Character);
	if (Enemy && Settings->VillainLooks.IsValidIndex(Enemy->GetVillainLook()) && Settings->VillainLooks[Enemy->GetVillainLook()].ShotDelay > 0.f)
	{
		Delay = Settings->VillainLooks[Enemy->GetVillainLook()].ShotDelay;
	}
	FTimerHandle Handle;
	Character->GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(Character, [Self, Archer]()
	{
		if (Self.IsValid() && Archer.IsValid() && !Archer->IsDead())
		{
			Self->UPWAbility_MindBolt::ExecutePower(Archer.Get());
		}
	}), Delay, false);
	return false;
}

UPWAbility_NationHex::UPWAbility_NationHex()
{
	PowerName = LOCTEXT("NationHexName", "Thorn Hex");
	ShortName = TEXT("Hex");
	SlowFraction = 0.45f; // thorns round the ankles: the hero runs at just over half speed for a while
	SlowDuration = 5.f;
	Damage = 16.f;
	ProjectileSpeed = 1500.f;
	CooldownDuration = 3.4f;
	PowerColor = FLinearColor(0.45f, 0.85f, 0.35f);
}

UPWAbility_NationAxe::UPWAbility_NationAxe()
{
	PowerName = LOCTEXT("NationAxeName", "Axe Blow");
	ShortName = TEXT("Axe");
	Damage = 11.f;
	HitDelay = 0.45f;
	CooldownDuration = 1.9f;
	Knockback = 260.f;
	PowerColor = FLinearColor(0.95f, 0.8f, 0.55f);
}

UPWAbility_GiltMelee::UPWAbility_GiltMelee()
{
	PowerName = LOCTEXT("GiltMeleeName", "Quick Cut");
	Damage = 6.f;
	HitDelay = 0.25f;
	CooldownDuration = 1.0f;
	PowerColor = FLinearColor(1.f, 0.85f, 0.3f);
}

UPWAbility_TemplarStrike::UPWAbility_TemplarStrike()
{
	PowerName = LOCTEXT("TemplarName", "Judgement");
	Damage = 14.f;
	Range = 240.f;
	HitDelay = 0.5f;
	StunDuration = 1.5f;
	CooldownDuration = 3.0f;
	PowerColor = FLinearColor(1.f, 0.9f, 0.4f);
}

UPWAbility_GiltBolt::UPWAbility_GiltBolt()
{
	PowerName = LOCTEXT("GiltBoltName", "Gilded Ray");
	SlowFraction = 0.4f; // leaden limbs: the hero runs at 60% for a few seconds
	SlowDuration = 4.f;
	Damage = 11.f;
	ProjectileSpeed = 1700.f;
	CooldownDuration = 3.0f;
	PowerColor = FLinearColor(1.f, 0.9f, 0.3f);
}

UPWAbility_GiltMend::UPWAbility_GiltMend()
{
	PowerName = LOCTEXT("GiltMendName", "Gilded Mend");
	ShortName = TEXT("Mend");
	EnduranceCost = 0.f;
	CooldownDuration = 9.f;
	MontageKey = TEXT("MinionShot");
	PowerColor = FLinearColor(0.75f, 1.f, 0.45f);
}

APWEnemyCharacter* UPWAbility_GiltMend::FindPatient(const APWEnemyCharacter* Healer)
{
	if (!Healer || Healer->IsDead())
	{
		return nullptr;
	}
	const UPWAbility_GiltMend* Defaults = GetDefault<UPWAbility_GiltMend>();
	APWEnemyCharacter* Worst = nullptr;
	float WorstFraction = Defaults->HealthThreshold;
	for (TActorIterator<APWEnemyCharacter> It(Healer->GetWorld()); It; ++It)
	{
		if (It->IsDead() || It->GetFaction() != Healer->GetFaction() || FVector::DistSquared(It->GetActorLocation(), Healer->GetActorLocation()) > FMath::Square(Defaults->Range))
		{
			continue;
		}
		const float Fraction = It->GetHealth() / FMath::Max(1.f, It->GetMaxHealth());
		if (Fraction < WorstFraction)
		{
			WorstFraction = Fraction;
			Worst = *It;
		}
	}
	return Worst;
}

bool UPWAbility_GiltMend::ExecutePower(APWCharacterBase* Character)
{
	APWEnemyCharacter* Patient = FindPatient(Cast<APWEnemyCharacter>(Character));
	if (!Patient)
	{
		return false;
	}
	Character->FaceTowards(Patient->GetActorLocation());
	UPWCombatLibrary::ApplyHealing(Character, Patient, Patient->GetMaxHealth() * HealFraction);
	if (Patient != Character)
	{
		APWPowerVisual::SpawnBeam(Character, Character->GetMuzzleLocation(), Patient->GetActorLocation(), 10.f, PowerColor, 0.45f);
	}
	APWPowerVisual::SpawnEffect(Character, TEXT("Heal"), Patient->GetActorLocation());
	APWPowerVisual::SpawnEffectOrPulse(Character, TEXT("SelfBuff"), Patient->GetActorLocation(), 120.f, PowerColor, 0.45f);
	APWHUD::AddCombatLog(Character, Patient == Character
		? FString::Printf(TEXT("%s mends its own wounds."), *Character->GetCharacterName().ToString())
		: FString::Printf(TEXT("%s mends %s."), *Character->GetCharacterName().ToString(), *Patient->GetCharacterName().ToString()), PowerColor);
	return false;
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

bool UPWAbility_BossSlam::ExecutePower(APWCharacterBase* Character)
{
	const FVector Center = Character->GetActorLocation();
	APWPowerVisual::SpawnPulse(Character, Center, Radius, FLinearColor(1.f, 0.1f, 0.05f), WindUp);
	APWPowerVisual::SpawnEffect(Character, TEXT("BossRoar"), Center - FVector(0.f, 0.f, Character->GetSimpleCollisionHalfHeight()));
	APWPowerVisual::PlayVoice(Character, TEXT("BossSlam"), 0.f, Character->GetSimpleCollisionHalfHeight() > 160.f ? 0.75f : 1.f);

	TWeakObjectPtr<APWCharacterBase> WeakCharacter(Character);
	const float HitDamage = Damage;
	const float HitRadius = Radius;
	const float Push = KnockbackStrength;
	const float PushUp = KnockbackUp;
	const FLinearColor Color = PowerColor;

	FTimerHandle Handle;
	Character->GetWorld()->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateLambda([WeakCharacter, Center, HitDamage, HitRadius, Push, PushUp, Color]()
	{
		APWCharacterBase* Boss = WeakCharacter.Get();
		if (!Boss || Boss->IsDead() || Boss->IsStunned())
		{
			return; // interrupted
		}
		for (APWCharacterBase* Target : UPWCombatLibrary::GetHostilesInSphere(Boss, Center, HitRadius))
		{
			UPWCombatLibrary::ApplyDamage(Boss, Target, HitDamage);
			UPWCombatLibrary::Knockback(Target, Center, Push, PushUp);
		}
		APWPowerVisual::SpawnPulse(Boss, Center, HitRadius, Color, 0.25f);
		PWFeel::Slam(Boss, Center, HitRadius * 0.6f, 0.85f);
		APWPowerVisual::SpawnEffect(Boss, TEXT("BossShockwave"), Center - FVector(0.f, 0.f, Boss->GetSimpleCollisionHalfHeight()));
		const APWEnemyCharacter* Slammer = Cast<APWEnemyCharacter>(Boss);
		APWPowerVisual::SpawnEffect(Boss, (Slammer && Slammer->GetRank() == EPWEnemyRank::Monster) ? FName(TEXT("MonsterSlam")) : FName(TEXT("BossSlam")),
			Center - FVector(0.f, 0.f, Boss->GetSimpleCollisionHalfHeight()));
	}), WindUp, false);
	return false;
}

// ---------------------------------------------------------------------------
// The Hollow
// ---------------------------------------------------------------------------

UPWAbility_HollowBite::UPWAbility_HollowBite()
{
	PowerName = LOCTEXT("BiteName", "Venomous Bite");
	Damage = 5.f;
	Range = 190.f;
	CooldownDuration = 2.0f;
	PoisonPerSecond = 3.f;
	PoisonSeconds = 5;
	PowerColor = FLinearColor(0.5f, 1.f, 0.3f);
	HitEffect = TEXT("BiteHit");
}

UPWAbility_HollowBossMelee::UPWAbility_HollowBossMelee()
{
	PowerName = LOCTEXT("HollowBossName", "Rending Claws");
	Damage = 24.f;
	PoisonPerSecond = 6.f;
	PoisonSeconds = 6;
	PowerColor = FLinearColor(0.5f, 1.f, 0.3f);
}

UPWAbility_WispDrain::UPWAbility_WispDrain()
{
	PowerName = LOCTEXT("WispName", "Draining Gaze");
	ShortName = TEXT("Drain");
	EnduranceCost = 0.f;
	CooldownDuration = 3.5f;
	MontageKey = TEXT("MinionShot");
	PowerColor = FLinearColor(0.4f, 0.8f, 1.f);
}

bool UPWAbility_WispDrain::ExecutePower(APWCharacterBase* Character)
{
	APWCharacterBase* Target = Character->GetPowerTarget();
	if (!Target || FVector::Dist(Target->GetActorLocation(), Character->GetActorLocation()) > Range)
	{
		return false;
	}
	Character->FaceTowards(Target->GetActorLocation());
	APWPowerVisual::SpawnBeam(Character, Character->GetMuzzleLocation(), Target->GetActorLocation(), 9.f, PowerColor, 0.4f);
	APWPowerVisual::SpawnEffect(Character, TEXT("SpitMuzzle"), Character->GetMuzzleLocation(), (Target->GetActorLocation() - Character->GetMuzzleLocation()).Rotation());
	if (UPWCombatLibrary::ApplyDamage(Character, Target, Damage))
	{
		Target->AddEndurance(-EnduranceDrain);
		if (!APWPowerVisual::SpawnEffect(Character, TEXT("SpitHit"), Target->GetActorLocation()))
		{
			APWPowerVisual::SpawnEffect(Character, TEXT("EnemyBoltImpact"), Target->GetActorLocation());
		}
		if (Target->IsPlayerHero())
		{
			APWHUD::AddCombatLog(Character, FString::Printf(TEXT("%s drains %.0f of your endurance."), *Character->GetCharacterName().ToString(), EnduranceDrain), PowerColor);
		}
	}
	return false;
}

// ---------------------------------------------------------------------------
// Mortar shell (artillery)
// ---------------------------------------------------------------------------

namespace
{
	int32 GShellsFired = 0;
	int32 GShellsLanded = 0;
	int32 GLastShellHits = 0;
}

int32 UPWAbility_MortarShell::GetShellsFired() { return GShellsFired; }
int32 UPWAbility_MortarShell::GetShellsLanded() { return GShellsLanded; }
int32 UPWAbility_MortarShell::GetLastShellHits() { return GLastShellHits; }

UPWAbility_MortarShell::UPWAbility_MortarShell()
{
	PowerName = LOCTEXT("MortarName", "Mortar Shell");
	ShortName = TEXT("Shell");
	EnduranceCost = 0.f;
	CooldownDuration = 5.f;
	MontageKey = TEXT("MinionShot");
	PowerColor = FLinearColor(1.f, 0.45f, 0.05f);
}

bool UPWAbility_MortarShell::ExecutePower(APWCharacterBase* Character)
{
	const APWCharacterBase* Target = Character->GetPowerTarget();
	UWorld* World = Character->GetWorld();
	if (!Target || !World)
	{
		return false;
	}
	Character->FaceTowards(Target->GetActorLocation());

	// The shell is aimed at the ground under the target as it stands now: keep moving and it misses.
	FVector Ground = Target->GetActorLocation() - FVector(0.f, 0.f, Target->GetSimpleCollisionHalfHeight());
	FHitResult Floor;
	if (World->LineTraceSingleByObjectType(Floor, Target->GetActorLocation(), Target->GetActorLocation() - FVector(0.f, 0.f, 3000.f), FCollisionObjectQueryParams(ECC_WorldStatic)))
	{
		Ground = Floor.ImpactPoint;
	}
	const FVector Center = Ground + FVector(0.f, 0.f, 40.f);
	const FVector Muzzle = Character->GetMuzzleLocation();
	const FVector Apex = (Muzzle + Center) * 0.5f + FVector(0.f, 0.f, 1400.f);

	++GShellsFired;
	APWPowerVisual::SpawnBeam(Character, Muzzle, Apex, 14.f, PowerColor, 0.35f);
	APWPowerVisual::SpawnEffect(Character, TEXT("SiegeMuzzle"), Muzzle, (Apex - Muzzle).Rotation());
	APWPowerVisual::SpawnPulse(Character, Center, Radius, FLinearColor(1.f, 0.15f, 0.05f), FlightTime);
	if (Target->IsPlayerHero())
	{
		APWHUD::AddCombatLog(Character, FString::Printf(TEXT("%s fires a shell - move!"), *Character->GetCharacterName().ToString()), PowerColor);
	}

	TWeakObjectPtr<APWCharacterBase> WeakShooter(Character);
	const float HitDamage = Damage;
	const float HitRadius = Radius;
	const FLinearColor Color = PowerColor;
	FTimerHandle Handle;
	World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateLambda([WeakShooter, Center, Apex, HitDamage, HitRadius, Color]()
	{
		// The shell is already in the air: it lands even if the mortar has been defeated meanwhile.
		APWCharacterBase* Shooter = WeakShooter.Get();
		if (!Shooter)
		{
			return;
		}
		++GShellsLanded;
		GLastShellHits = 0;
		for (APWCharacterBase* Victim : UPWCombatLibrary::GetHostilesInSphere(Shooter, Center, HitRadius))
		{
			UPWCombatLibrary::ApplyDamage(Shooter, Victim, HitDamage);
			UPWCombatLibrary::Knockback(Victim, Center, 350.f, 250.f);
			++GLastShellHits;
		}
		APWPowerVisual::SpawnBeam(Shooter, Apex, Center, 14.f, Color, 0.2f);
		APWPowerVisual::SpawnPulse(Shooter, Center, HitRadius, Color, 0.3f);
		PWFeel::Slam(Shooter, Center, HitRadius * 0.6f, 0.5f);
		APWPowerVisual::SpawnEffect(Shooter, TEXT("BossSlam"), Center - FVector(0.f, 0.f, 40.f));
	}), FlightTime, false);
	return false;
}

#undef LOCTEXT_NAMESPACE
