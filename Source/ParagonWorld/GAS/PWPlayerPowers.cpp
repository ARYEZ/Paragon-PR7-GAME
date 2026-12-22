#include "GAS/PWPlayerPowers.h"
#include "Actors/PWEnergyFX.h"
#include "Actors/PWPsychicFX.h"
#include "Core/PWSound.h"
#include "Core/PWFeel.h"
#include "UI/PWHUD.h"
#include "EngineUtils.h"
#include "Characters/PWAllyCharacter.h"
#include "Characters/PWPlayerCharacter.h"
#include "GAS/PWCombatLibrary.h"
#include "Actors/PWProjectile.h"
#include "Actors/PWPowerVisual.h"
#include "Particles/ParticleSystemComponent.h"
#include "Characters/PWCharacterBase.h"
#include "Characters/PWEnemyCharacter.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "PWPowers"

namespace
{
	FVector AimDirection(APWCharacterBase* Character)
	{
		return (Character->GetAimPoint() - Character->GetMuzzleLocation()).GetSafeNormal();
	}

	/** The character's current target if it is a living hostile within Range. */
	APWCharacterBase* FindAimedHostile(APWCharacterBase* Character, float Range)
	{
		APWCharacterBase* Target = Character->GetPowerTarget();
		if (Target && !Target->IsDead() && UPWCombatLibrary::CanAttack(Character, Target)
			&& FVector::DistSquared(Target->GetActorLocation(), Character->GetActorLocation()) <= FMath::Square(Range))
		{
			return Target;
		}
		return nullptr;
	}
}

// ---------------------------------------------------------------------------
// Mind Bolt
// ---------------------------------------------------------------------------

UPWAbility_MindBolt::UPWAbility_MindBolt()
{
	PowerName = LOCTEXT("MindBoltName", "Mind Bolt");
	ShortName = TEXT("Bolt");
	Description = LOCTEXT("MindBoltDesc", "Fast psionic shot at your target.");
	EnduranceCost = 5.f;
	CooldownDuration = 1.f;
	MontageKey = TEXT("MindBolt");
	PowerColor = FLinearColor(0.7f, 0.3f, 1.f);
	MaxTargetRange = 4000.f;
}

bool UPWAbility_MindBolt::ExecutePower(APWCharacterBase* Character)
{
	Character->FaceTowards(Character->GetAimPoint());

	const FVector Start = Character->GetMuzzleLocation();
	const FVector Dir = AimDirection(Character);

	FActorSpawnParameters Params;
	Params.Owner = Character;
	Params.Instigator = Character;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	if (APWProjectile* Projectile = Character->GetWorld()->SpawnActor<APWProjectile>(APWProjectile::StaticClass(), Start, Dir.Rotation(), Params))
	{
		APWCharacterBase* Target = Character->GetPowerTarget();
		Projectile->InitProjectile(Character, Damage, ProjectileSpeed, Dir, PowerColor, (Target && UPWCombatLibrary::CanAttack(Character, Target)) ? Target : nullptr);
		Projectile->SlowFraction = SlowFraction;
		Projectile->SlowDuration = SlowDuration;
		Projectile->BurnPerSecond = BurnPerSecond;
		Projectile->BurnSeconds = BurnSeconds;
		Projectile->KnockbackChance = KnockbackChance;
		Projectile->KnockbackStrength = KnockbackStrength;
		Projectile->KnockbackUp = KnockbackUp;
		Projectile->BlastRadius = BlastRadius;
		Projectile->SetEffects(TrailEffect, ImpactEffect, WorldHitEffect, EffectScale);
		Projectile->SetModel(Character->GetShotMesh());
		APWPowerVisual::SpawnEffect(Character, CastEffect, Start, Dir.Rotation());
		if (GetClass() == UPWAbility_MindBolt::StaticClass() || GetClass() == UPWAbility_EchoBolt::StaticClass())
		{
			Projectile->bPsychicTrail = true;
			const float Width = Character->GetDamageBoostRemaining() > 0.f ? 1.45f : (Character->IsPlayerHero() ? 1.f : 0.7f);
			APWPsychicFX::Play(Character, EPWPsi::Bolt, Start, 10.f, Width, FVector::ZeroVector, Projectile);
			APWPsychicFX::Play(Character, EPWPsi::Hit, Start, 0.16f, 31.f * Width);
		}
	}
	return false;
}

// ---------------------------------------------------------------------------
// Psionic Lance
// ---------------------------------------------------------------------------

UPWAbility_PsionicLance::UPWAbility_PsionicLance()
{
	PowerName = LOCTEXT("LanceName", "Psionic Lance");
	ShortName = TEXT("Lance");
	Description = LOCTEXT("LanceDesc", "Heavy beam that pierces every enemy in a line.");
	EnduranceCost = 20.f;
	CooldownDuration = 12.f;
	MontageKey = TEXT("PsionicLance");
	PowerColor = FLinearColor(0.3f, 0.6f, 1.f);
	MaxTargetRange = Range;
}

bool UPWAbility_PsionicLance::ExecutePower(APWCharacterBase* Character)
{
	UWorld* World = Character->GetWorld();
	Character->FaceTowards(Character->GetAimPoint());

	const FVector Start = Character->GetMuzzleLocation();
	FVector End = Start + AimDirection(Character) * Range;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(PsionicLance), false, Character);

	// Walls stop the beam.
	FHitResult WallHit;
	if (World->LineTraceSingleByObjectType(WallHit, Start, End, FCollisionObjectQueryParams(ECC_WorldStatic), Params))
	{
		End = WallHit.ImpactPoint;
	}

	// Every pawn along the beam gets hit once.
	TArray<FHitResult> Hits;
	World->SweepMultiByObjectType(Hits, Start, End, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(BeamRadius), Params);

	TSet<AActor*> Damaged;
	for (const FHitResult& Hit : Hits)
	{
		AActor* Target = Hit.GetActor();
		if (Target && !Damaged.Contains(Target) && UPWCombatLibrary::ApplyDamage(Character, Target, Damage))
		{
			Damaged.Add(Target);
			APWPowerVisual::SpawnEffect(Character, StruckEffect, Target->GetActorLocation());
			if (GetClass() == UPWAbility_PsionicLance::StaticClass())
			{
				APWPsychicFX::Play(Character, EPWPsi::Hit, Hit.ImpactPoint, 0.31f, 81.f);
			}
			if (APWCharacterBase* Struck = BurnSeconds > 0 ? Cast<APWCharacterBase>(Target) : nullptr) { Struck->AddPoison(BurnPerSecond, BurnSeconds, Character, true); }
		}
	}

	if (GetClass() == UPWAbility_PsionicLance::StaticClass())
	{
		APWPsychicFX::Play(Character, EPWPsi::Lance, Start, 0.38f, 1.f, End);
		if (WallHit.bBlockingHit) { APWPsychicFX::Play(Character, EPWPsi::Hit, End, 0.4f, 128.f); }
	}
	else
	{
		APWPowerVisual::SpawnBeam(Character, Start, End, 30.f, PowerColor, 0.35f);
	}
	APWPowerVisual::SpawnEffect(Character, EndEffect, End);
	return false;
}

// ---------------------------------------------------------------------------
// Kinetic Burst
// ---------------------------------------------------------------------------

UPWAbility_KineticBurst::UPWAbility_KineticBurst()
{
	PowerName = LOCTEXT("BurstName", "Kinetic Burst");
	ShortName = TEXT("Burst");
	Description = LOCTEXT("BurstDesc", "Shockwave around you that damages and knocks enemies back.");
	EnduranceCost = 15.f;
	CooldownDuration = 8.f;
	MontageKey = TEXT("KineticBurst");
	PowerColor = FLinearColor(1.f, 0.8f, 0.3f);
}

bool UPWAbility_KineticBurst::ExecutePower(APWCharacterBase* Character)
{
	const FVector Center = Character->GetActorLocation();
	for (APWCharacterBase* Target : UPWCombatLibrary::GetHostilesInSphere(Character, Center, Radius))
	{
		const bool bLanded = UPWCombatLibrary::ApplyDamage(Character, Target, Damage);
		if (KnockbackStrength > 0.f) { UPWCombatLibrary::Knockback(Target, Center, KnockbackStrength, KnockbackUp); }
		if (bLanded && BurnSeconds > 0) { Target->AddPoison(BurnPerSecond, BurnSeconds, Character, true); }
	}
	if (GetClass() == UPWAbility_KineticBurst::StaticClass())
	{
		const bool bAir = !Character->GetCharacterMovement()->IsMovingOnGround();
		const FVector Base = bAir ? Center : Center - FVector::UpVector * (Character->GetSimpleCollisionHalfHeight() - 8.f);
		APWPsychicFX::Play(Character, EPWPsi::Burst, Base, 0.43f, Radius, FVector::ZeroVector, nullptr, bAir ? 1.f : 0.f);
	}
	else
	{
		APWPowerVisual::SpawnPulse(Character, Center, Radius, PowerColor, 0.3f);
	}
	PWFeel::Shake(Character, Center, 0.35f, 3000.f);
	APWPowerVisual::SpawnEffect(Character, BurstEffect, Center - FVector(0.f, 0.f, bBurstOnGround ? Character->GetSimpleCollisionHalfHeight() : 0.f), FRotator::ZeroRotator, BurstEffectScale);
	return false;
}

// ---------------------------------------------------------------------------
// Teleport (travel power)
// ---------------------------------------------------------------------------

UPWAbility_Teleport::UPWAbility_Teleport()
{
	PowerName = LOCTEXT("TeleportName", "Teleport");
	ShortName = TEXT("Port");
	Description = LOCTEXT("TeleportDesc", "Jump to where you are looking, up to 60 m away. Each jump costs endurance.");
	EnduranceCost = 12.f;
	CooldownDuration = 1.5f;
	PowerColor = FLinearColor(0.6f, 0.8f, 1.f);
	MontageKey = TEXT("Teleport");
}

bool UPWAbility_Teleport::ExecutePower(APWCharacterBase* Character)
{
	UWorld* World = Character->GetWorld();
	// Along the camera, not at the selected target: this is for getting about, not for landing on a villain.
	FVector ViewLoc = Character->GetMuzzleLocation();
	FRotator ViewRot = Character->GetActorRotation();
	if (const AController* Controller = Character->GetController())
	{
		Controller->GetPlayerViewPoint(ViewLoc, ViewRot);
	}
	const FVector Dir = ViewRot.Vector();
	const FVector From = Character->GetActorLocation();
	const FVector End = ViewLoc + Dir * (Range + FVector::Dist(ViewLoc, From));

	FVector Dest = End;
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(Teleport), false, Character);
	if (World->LineTraceSingleByChannel(Hit, ViewLoc, End, ECC_Visibility, Params))
	{
		Dest = Hit.ImpactPoint + Hit.ImpactNormal * 60.f - Dir * 60.f; // just short of whatever is in the way
	}
	Dest.Z += Character->GetSimpleCollisionHalfHeight() + 10.f;
	if (FVector::DistSquared(Dest, From) > FMath::Square(Range))
	{
		Dest = From + (Dest - From).GetSafeNormal() * Range;
	}

	const bool bMoved = Character->TeleportTo(Dest, Character->GetActorRotation()) || Character->TeleportTo(Dest - Dir * 200.f, Character->GetActorRotation());
	if (bMoved)
	{
		Character->GetCharacterMovement()->StopMovementImmediately();
		APWPowerVisual::SpawnEffectOrPulse(Character, TEXT("TeleportOut"), From, 160.f, PowerColor, 0.35f);
		APWPowerVisual::SpawnEffectOrPulse(Character, TEXT("SpawnIn"), Character->GetActorLocation() - FVector(0.f, 0.f, Character->GetSimpleCollisionHalfHeight()), 160.f, PowerColor, 0.35f);
	}
	else
	{
		APWHUD::AddFloatingText(Character, From + FVector(0.f, 0.f, Character->GetSimpleCollisionHalfHeight() + 50.f), TEXT("NO ROOM THERE"), FLinearColor(1.f, 0.6f, 0.4f), 1.2f);
	}
	return false;
}

// ---------------------------------------------------------------------------
// The Cinder set: the three starting powers as fire. Less damage up front, more over time, no knockback.
// ---------------------------------------------------------------------------

UPWAbility_EmberDart::UPWAbility_EmberDart()
{
	PowerName = LOCTEXT("EmberDartName", "Ember Dart");
	ShortName = TEXT("Dart");
	Description = LOCTEXT("EmberDartDesc", "A quick dart of fire. Less damage than Mind Bolt at first, but the target burns for 3 seconds.");
	Damage = 13.f;
	BurnPerSecond = 3.f;
	BurnSeconds = 3;
	PowerColor = FLinearColor(1.f, 0.5f, 0.15f);
	MontageKey = TEXT("EmberDart");
	CastEffect = TEXT("FireCast");
	TrailEffect = TEXT("FireTrail");
	ImpactEffect = TEXT("FireHit");
	WorldHitEffect = TEXT("FireHitWorld");
}

UPWAbility_SearingLance::UPWAbility_SearingLance()
{
	PowerName = LOCTEXT("SearingLanceName", "Searing Lance");
	ShortName = TEXT("Sear");
	Description = LOCTEXT("SearingLanceDesc", "A beam of fire through every enemy in a line. Each one burns for 4 seconds.");
	Damage = 55.f;
	BurnPerSecond = 8.f;
	BurnSeconds = 4;
	PowerColor = FLinearColor(1.f, 0.35f, 0.1f);
	MontageKey = TEXT("SearingLance");
	EndEffect = TEXT("FireBeamHit");
	StruckEffect = TEXT("FireBeamHit");
}

UPWAbility_Flashfire::UPWAbility_Flashfire()
{
	PowerName = LOCTEXT("FlashfireName", "Flashfire");
	ShortName = TEXT("Flash");
	Description = LOCTEXT("FlashfireDesc", "Fire in every direction. No knockback, but everyone near you burns for 4 seconds.");
	Damage = 22.f;
	KnockbackStrength = 0.f;
	BurnPerSecond = 5.f;
	BurnSeconds = 4;
	PowerColor = FLinearColor(1.f, 0.65f, 0.2f);
	MontageKey = TEXT("Flashfire");
	BurstEffect = TEXT("FireBurst");
	BurstEffectScale = 1.6f;
	bBurstOnGround = true;
}

// ---------------------------------------------------------------------------
// The Arclight set: blasts of light that hit hard, reach far and throw villains about.
// ---------------------------------------------------------------------------

UPWAbility_ArcBolt::UPWAbility_ArcBolt()
{
	PowerName = LOCTEXT("ArcBoltName", "Arc Bolt");
	ShortName = TEXT("Arc");
	Description = LOCTEXT("ArcBoltDesc", "A quick bolt of light. Sometimes it knocks the target off its feet.");
	Damage = 18.f;
	ProjectileSpeed = 5000.f;
	KnockbackChance = 0.15f;
	KnockbackStrength = 500.f;
	KnockbackUp = 320.f;
	PowerColor = FLinearColor(0.25f, 0.62f, 1.f);
	MontageKey = TEXT("ArcBolt");
	CastEffect = TEXT("ArcCast");
	TrailEffect = TEXT("ArcBolt");
	ImpactEffect = TEXT("ArcHit");
	WorldHitEffect = TEXT("ArcHitWorld");
}

UPWAbility_ArcCannon::UPWAbility_ArcCannon()
{
	PowerName = LOCTEXT("ArcCannonName", "Arc Cannon");
	ShortName = TEXT("Cannon");
	Description = LOCTEXT("ArcCannonDesc", "One heavy blast at your target. It usually sends them flying.");
	EnduranceCost = 16.f;
	CooldownDuration = 9.f;
	Damage = 62.f;
	ProjectileSpeed = 4200.f;
	KnockbackChance = 0.8f;
	KnockbackStrength = 1500.f;
	KnockbackUp = 480.f;
	PowerColor = FLinearColor(0.12f, 0.4f, 1.f);
	MontageKey = TEXT("ArcCannon");
	CastEffect = TEXT("ArcHeavyCast");
	TrailEffect = TEXT("ArcBolt");
	ImpactEffect = TEXT("ArcHeavyHit");
	WorldHitEffect = TEXT("ArcHeavyHit");
	EffectScale = 1.8f;
}

UPWAbility_Starburst::UPWAbility_Starburst()
{
	PowerName = LOCTEXT("StarburstName", "Starburst");
	ShortName = TEXT("Star");
	Description = LOCTEXT("StarburstDesc", "A ball of light that explodes where it lands. Hurts everyone nearby and may knock them down.");
	EnduranceCost = 19.f;
	CooldownDuration = 12.f;
	Damage = 32.f;
	ProjectileSpeed = 3200.f;
	BlastRadius = 450.f;
	KnockbackChance = 0.5f;
	KnockbackStrength = 700.f;
	KnockbackUp = 420.f;
	PowerColor = FLinearColor(0.35f, 0.8f, 1.f);
	MontageKey = TEXT("Starburst");
	CastEffect = TEXT("ArcHeavyCast");
	TrailEffect = TEXT("ArcBolt");
	ImpactEffect = TEXT("ArcHit");
	WorldHitEffect = TEXT("ArcHit");
	EffectScale = 1.3f;
}

UPWAbility_ArcWave::UPWAbility_ArcWave()
{
	PowerName = LOCTEXT("ArcWaveName", "Arc Wave");
	ShortName = TEXT("Wave");
	Description = LOCTEXT("ArcWaveDesc", "A wide wave of light in front of you. Hurts everyone in it and often knocks them back.");
	EnduranceCost = 18.f;
	CooldownDuration = 11.f;
	PowerColor = FLinearColor(0.2f, 0.75f, 0.95f);
	MontageKey = TEXT("ArcWave");
}

bool UPWAbility_ArcWave::ExecutePower(APWCharacterBase* Character)
{
	Character->FaceTowards(Character->GetAimPoint());
	const FVector Origin = Character->GetActorLocation();
	const FVector Forward = Character->GetActorForwardVector();
	const float CosHalfAngle = FMath::Cos(FMath::DegreesToRadians(HalfAngleDegrees));
	for (APWCharacterBase* Target : UPWCombatLibrary::GetHostilesInSphere(Character, Origin, Range))
	{
		const FVector ToTarget = (Target->GetActorLocation() - Origin).GetSafeNormal2D();
		if (FVector::DotProduct(Forward.GetSafeNormal2D(), ToTarget) >= CosHalfAngle
			&& UPWCombatLibrary::ApplyDamage(Character, Target, Damage) && UPWCombatLibrary::RollKnockback(KnockbackChance))
		{
			UPWCombatLibrary::Knockback(Target, Origin, 1000.f, 420.f);
		}
	}
	APWEnergyFX::Cone(Character, Origin + Forward * 60.f + FVector(0.f, 0.f, 25.f), Forward, Range, HalfAngleDegrees, APWEnergyFX::GetColor());
	PWSound::Play(Character, TEXT("ArcWave"), Origin);
	PWFeel::Shake(Character, Origin, 0.6f, 2500.f);
	PWFeel::Kick(Character, Origin, 0.6f, 2500.f);
	return false;
}

bool UPWAbility_Charged::ExecutePower(APWCharacterBase* Character)
{
	Marked = Character->GetPowerTarget();
	Character->FaceTowards(Character->GetAimPoint());
	Character->SetCharging(true);
	Gathering = APWEnergyFX::Charge(Character, ChargeSeconds + 0.1f, ChargeSize, bWholeBody, APWEnergyFX::GetColor());
	PWSound::Play(Character, TEXT("ArcCharge"), Character->GetActorLocation(), 1.f, 1.5f / ChargeSeconds); // (the sound is 1.5 s long)
	ChargeEnds = Character->GetWorld()->GetTimeSeconds() + ChargeSeconds;
	Character->GetWorld()->GetTimerManager().SetTimer(ChargeTimer, this, &UPWAbility_Charged::ChargeTick, 0.05f, true);
	return true;
}

void UPWAbility_Charged::ChargeTick()
{
	APWCharacterBase* Character = GetPWCharacter(GetCurrentActorInfo());
	if (!Character || Character->IsDead() || Character->IsStunned())
	{
		if (Character && !Character->IsDead())
		{
			APWHUD::AddFloatingText(Character, Character->GetActorLocation() + FVector(0.f, 0.f, Character->GetSimpleCollisionHalfHeight() + 50.f), TEXT("INTERRUPTED"), FLinearColor(1.f, 0.6f, 0.4f), 1.2f);
		}
		EndSelf(true);
		return;
	}
	if (Character->GetWorld()->GetTimeSeconds() < ChargeEnds)
	{
		return;
	}
	Character->SetAccuracyBonus(Character->GetPowerAccuracyBonus(GetClass()));
	Character->PlayMontageByKey(ReleaseKey);
	Release(Character);
	EndSelf(false);
}

void UPWAbility_Charged::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (APWCharacterBase* Character = GetPWCharacter(ActorInfo))
	{
		if (ChargeTimer.IsValid())
		{
			Character->GetWorld()->GetTimerManager().ClearTimer(ChargeTimer);
			Character->SetCharging(false);
		}
	}
	if (APWEnergyFX* FX = Gathering.Get()) { FX->EndSoon(bWasCancelled ? 0.2f : 0.05f); }
	Gathering = nullptr;
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

UPWAbility_Longshot::UPWAbility_Longshot()
{
	PowerName = LOCTEXT("LongshotName", "Longshot");
	ShortName = TEXT("Long");
	Description = LOCTEXT("LongshotDesc", "Takes a moment to charge, then one very strong beam that reaches 80 m. Being stunned while you charge breaks it off.");
	EnduranceCost = 24.f;
	CooldownDuration = 18.f;
	MaxTargetRange = Range;
	bRequiresTarget = true;
	PowerColor = FLinearColor(0.45f, 0.65f, 1.f);
	MontageKey = TEXT("LongshotCharge");
	ReleaseKey = TEXT("Longshot");
	ChargeSeconds = 1.5f;
}

void UPWAbility_Longshot::Release(APWCharacterBase* Character)
{
	APWCharacterBase* Target = Marked.Get();
	if (!Target || Target->IsDead()) { Target = FindAimedHostile(Character, Range); }
	const FVector Aim = Target ? Target->GetActorLocation() : Character->GetAimPoint();
	Character->FaceTowards(Aim);
	const FVector Start = Character->GetMuzzleLocation();
	FVector End = Target ? Aim : Start + (Aim - Start).GetSafeNormal() * Range;
	FHitResult Wall;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(Longshot), false, Character);
	const bool bBlocked = Character->GetWorld()->LineTraceSingleByObjectType(Wall, Start, End, FCollisionObjectQueryParams(ECC_WorldStatic), Params);
	if (bBlocked) { End = Wall.ImpactPoint; }
	const FVector Back = (Start - End).GetSafeNormal();
	if (Target && !bBlocked)
	{
		End += Back * Target->GetSimpleCollisionRadius() * 0.8f;
		if (UPWCombatLibrary::ApplyDamage(Character, Target, Damage)) { UPWCombatLibrary::Knockback(Target, Start, 900.f, 350.f); }
	}
	APWEnergyFX::Beam(Character, Start, End, 80.f, 0.6f, APWEnergyFX::GetColor());
	APWEnergyFX::Impact(Character, End, bBlocked ? FVector(Wall.ImpactNormal) : Back, 2.3f, APWEnergyFX::GetColor());
	PWSound::Play(Character, TEXT("ArcBeam"), Start);
	PWSound::Play(Character, TEXT("ArcHit"), End, 1.4f);
	PWFeel::Shake(Character, Start, 0.8f, 2000.f);
	PWFeel::Kick(Character, Start, 1.f, 2000.f);
	Character->HitPause(0.07f, false); // the shot holds her for a beat
}

UPWAbility_Daybreak::UPWAbility_Daybreak()
{
	PowerName = LOCTEXT("DaybreakName", "Daybreak");
	ShortName = TEXT("Dawn");
	Description = LOCTEXT("DaybreakDesc", "Gather every bit of light in you and let it go: huge damage to everyone within 9 m, and they all go flying. Long recharge.");
	EnduranceCost = 45.f;
	CooldownDuration = 60.f;
	PowerColor = FLinearColor(0.75f, 0.9f, 1.f);
	MontageKey = TEXT("DaybreakCharge");
	ReleaseKey = TEXT("Daybreak");
	ChargeSeconds = 1.1f;
	ChargeSize = 2.6f;
	bWholeBody = true;
}

void UPWAbility_Daybreak::Release(APWCharacterBase* Character)
{
	const FVector Center = Character->GetActorLocation();
	for (APWCharacterBase* Target : UPWCombatLibrary::GetHostilesInSphere(Character, Center, Radius))
	{
		UPWCombatLibrary::ApplyDamage(Character, Target, Damage);
		UPWCombatLibrary::Knockback(Target, Center, 1600.f, 600.f);
	}
	APWEnergyFX::Nova(Character, Center, Radius, APWEnergyFX::GetColor());
	PWSound::Play(Character, TEXT("ArcNova"), Center);
	PWFeel::Slam(Character, Center, 420.f, 1.f);
	Character->HitPause(0.1f, false); // everything she has leaves at once
}

// ---------------------------------------------------------------------------
// Flight
// ---------------------------------------------------------------------------

UPWAbility_Flight::UPWAbility_Flight()
{
	PowerName = LOCTEXT("FlightName", "Flight");
	ShortName = TEXT("Fly");
	Description = LOCTEXT("FlightDesc", "Toggle flight. Space to rise, C/Ctrl to descend. Drains endurance.");
	EnduranceCost = 5.f;
	CooldownDuration = 1.f;
	bIsToggle = true;
	PowerColor = FLinearColor(0.4f, 0.9f, 1.f);
}

bool UPWAbility_Flight::ExecutePower(APWCharacterBase* Character)
{
	UCharacterMovementComponent* Move = Character->GetCharacterMovement();
	Move->MaxFlySpeed = FlySpeed;
	Move->SetMovementMode(MOVE_Flying);

	Character->GetWorld()->GetTimerManager().SetTimer(DrainTimer, this, &UPWAbility_Flight::DrainTick, 0.25f, true);
	return true; // stay active until toggled off or out of endurance
}

void UPWAbility_Flight::DrainTick()
{
	APWCharacterBase* Character = GetPWCharacter(GetCurrentActorInfo());
	if (!Character || Character->IsDead())
	{
		EndSelf(true);
		return;
	}

	// Normal regen keeps running, so the net drain is EndurancePerSecond - regen.
	const float Cost = EndurancePerSecond * 0.25f;
	if (Character->GetEndurance() < Cost)
	{
		EndSelf(true);
		return;
	}
	Character->AddEndurance(-Cost);
}

void UPWAbility_Flight::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (APWCharacterBase* Character = GetPWCharacter(ActorInfo))
	{
		Character->GetWorld()->GetTimerManager().ClearTimer(DrainTimer);
		UCharacterMovementComponent* Move = Character->GetCharacterMovement();
		if (Move->MovementMode == MOVE_Flying)
		{
			Move->SetMovementMode(MOVE_Falling);
		}
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

// ---------------------------------------------------------------------------
// Super Jump / Super Speed
// ---------------------------------------------------------------------------

UPWAbility_SuperJump::UPWAbility_SuperJump()
{
	PowerName = LOCTEXT("SuperJumpName", "Super Jump");
	ShortName = TEXT("Jump");
	Description = LOCTEXT("SuperJumpDesc", "Toggle. Leap over buildings with Space; steer in the air.");
	EnduranceCost = 3.f;
	EndurancePerSecond = 7.f;
	PowerColor = FLinearColor(0.5f, 1.f, 0.5f);
}

bool UPWAbility_SuperJump::ExecutePower(APWCharacterBase* Character)
{
	UCharacterMovementComponent* Move = Character->GetCharacterMovement();
	SavedJumpVelocity = Move->JumpZVelocity;
	SavedAirControl = Move->AirControl;
	Move->JumpZVelocity = JumpVelocity;
	Move->AirControl = 0.9f;
	Character->GetWorld()->GetTimerManager().SetTimer(DrainTimer, this, &UPWAbility_SuperJump::DrainTick, 0.25f, true);
	return true;
}

void UPWAbility_SuperJump::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (APWCharacterBase* Character = GetPWCharacter(ActorInfo))
	{
		if (SavedJumpVelocity > 0.f)
		{
			Character->GetCharacterMovement()->JumpZVelocity = SavedJumpVelocity;
			Character->GetCharacterMovement()->AirControl = SavedAirControl;
			SavedJumpVelocity = 0.f;
		}
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

UPWAbility_SuperSpeed::UPWAbility_SuperSpeed()
{
	PowerName = LOCTEXT("SuperSpeedName", "Super Speed");
	ShortName = TEXT("Speed");
	Description = LOCTEXT("SuperSpeedDesc", "Toggle. Run at tremendous speed.");
	EnduranceCost = 3.f;
	EndurancePerSecond = 8.f;
	PowerColor = FLinearColor(1.f, 0.6f, 0.2f);
}

bool UPWAbility_SuperSpeed::ExecutePower(APWCharacterBase* Character)
{
	if (APWPlayerCharacter* Hero = Cast<APWPlayerCharacter>(Character))
	{
		Hero->SetTravelSpeed(RunSpeed);
	}
	Character->GetWorld()->GetTimerManager().SetTimer(DrainTimer, this, &UPWAbility_SuperSpeed::DrainTick, 0.25f, true);
	return true;
}

void UPWAbility_SuperSpeed::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (APWPlayerCharacter* Hero = Cast<APWPlayerCharacter>(GetPWCharacter(ActorInfo)))
	{
		Hero->SetTravelSpeed(0.f);
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

// ---------------------------------------------------------------------------
// Telekinetic Slam
// ---------------------------------------------------------------------------

UPWAbility_TelekineticSlam::UPWAbility_TelekineticSlam()
{
	PowerName = LOCTEXT("SlamName", "Telekinetic Slam");
	ShortName = TEXT("Slam");
	Description = LOCTEXT("SlamDesc", "Grab your target and hurl them skyward.");
	EnduranceCost = 12.f;
	CooldownDuration = 6.f;
	MontageKey = TEXT("TelekineticSlam");
	PowerColor = FLinearColor(1.f, 0.4f, 0.8f);
	bRequiresTarget = true;
	MaxTargetRange = Range;
}

APWCharacterBase* UPWAbility_TelekineticSlam::FindTarget(APWCharacterBase* Character) const
{
	return FindAimedHostile(Character, Range);
}

bool UPWAbility_TelekineticSlam::CanExecutePower(APWCharacterBase* Character) const
{
	return FindTarget(Character) != nullptr;
}

bool UPWAbility_TelekineticSlam::ExecutePower(APWCharacterBase* Character)
{
	if (APWCharacterBase* Target = FindTarget(Character))
	{
		Character->FaceTowards(Target->GetActorLocation());
		UPWCombatLibrary::ApplyDamage(Character, Target, Damage);
		Target->LaunchCharacter(FVector(0.f, 0.f, LaunchUp), true, true);
		APWPsychicFX::Play(Character, EPWPsi::Lift, Target->GetActorLocation(), 4.f, 1.f, FVector::ZeroVector, Target);
		APWPowerVisual::SpawnEffectOrPulse(Character, TEXT("TargetHit"), Target->GetActorLocation(), 120.f, PowerColor, 0.25f);
	}
	return false;
}

// ---------------------------------------------------------------------------
// Psychic Mend
// ---------------------------------------------------------------------------

UPWAbility_PsychicMend::UPWAbility_PsychicMend()
{
	PowerName = LOCTEXT("MendName", "Psychic Mend");
	ShortName = TEXT("Mend");
	Description = LOCTEXT("MendDesc", "Heal yourself for 35% of your maximum health.");
	EnduranceCost = 15.f;
	CooldownDuration = 20.f;
	MontageKey = TEXT("PsychicMend");
	PowerColor = FLinearColor(0.3f, 1.f, 0.4f);
}

bool UPWAbility_PsychicMend::ExecutePower(APWCharacterBase* Character)
{
	UPWCombatLibrary::ApplyHealing(Character, Character, Character->GetMaxHealth() * HealFraction);
	APWPowerVisual::SpawnEffect(Character, TEXT("Heal"), Character->GetActorLocation());
	APWPsychicFX::Play(Character, EPWPsi::Mend, Character->GetActorLocation(), 0.95f, 1.f, FVector::ZeroVector, Character);
	APWPowerVisual::SpawnEffectOrPulse(Character, TEXT("SelfBuff"), Character->GetActorLocation(), 150.f, PowerColor, 0.4f);
	return false;
}

// ---------------------------------------------------------------------------
// Psychic Scream
// ---------------------------------------------------------------------------

UPWAbility_PsychicScream::UPWAbility_PsychicScream()
{
	PowerName = LOCTEXT("ScreamName", "Psychic Scream");
	ShortName = TEXT("Scream");
	Description = LOCTEXT("ScreamDesc", "Cone of psychic force that hits every enemy in front of you.");
	EnduranceCost = 18.f;
	CooldownDuration = 10.f;
	MontageKey = TEXT("PsychicScream");
	PowerColor = FLinearColor(0.9f, 0.2f, 1.f);
}

bool UPWAbility_PsychicScream::ExecutePower(APWCharacterBase* Character)
{
	Character->FaceTowards(Character->GetAimPoint());

	const FVector Origin = Character->GetActorLocation();
	const FVector Forward = Character->GetActorForwardVector();
	const float CosHalfAngle = FMath::Cos(FMath::DegreesToRadians(HalfAngleDegrees));

	for (APWCharacterBase* Target : UPWCombatLibrary::GetHostilesInSphere(Character, Origin, Range))
	{
		const FVector ToTarget = (Target->GetActorLocation() - Origin).GetSafeNormal2D();
		if (FVector::DotProduct(Forward.GetSafeNormal2D(), ToTarget) >= CosHalfAngle)
		{
			UPWCombatLibrary::ApplyDamage(Character, Target, Damage);
		}
	}

	APWPsychicFX::Play(Character, EPWPsi::Scream, Origin, 0.48f, Range, Origin + Forward, nullptr, HalfAngleDegrees);
	PWSound::Play(Character, TEXT("PsiHold"), Origin, 0.65f, 1.42f);
	APWPowerVisual::SpawnEffect(Character, TEXT("Burst"), Origin + Forward * 200.f, Forward.Rotation());
	return false;
}

// ---------------------------------------------------------------------------
// Mind Storm
// ---------------------------------------------------------------------------

UPWAbility_MindStorm::UPWAbility_MindStorm()
{
	PowerName = LOCTEXT("StormName", "Mind Storm");
	ShortName = TEXT("Storm");
	Description = LOCTEXT("StormDesc", "Psionic detonation on your target that hits everything nearby.");
	EnduranceCost = 22.f;
	CooldownDuration = 14.f;
	MontageKey = TEXT("MindStorm");
	PowerColor = FLinearColor(0.35f, 0.5f, 1.f);
	MaxTargetRange = Range;
}

bool UPWAbility_MindStorm::ExecutePower(APWCharacterBase* Character)
{
	FVector Point = Character->GetAimPoint();
	Character->FaceTowards(Point);

	if (const APWCharacterBase* Target = Character->GetPowerTarget())
	{
		Point = Target->GetActorLocation();
	}

	// Clamp to range.
	const FVector Origin = Character->GetActorLocation();
	const FVector Offset = Point - Origin;
	if (Offset.SizeSquared() > FMath::Square(Range))
	{
		Point = Origin + Offset.GetSafeNormal() * Range;
	}

	for (APWCharacterBase* Target : UPWCombatLibrary::GetHostilesInSphere(Character, Point, Radius))
	{
		UPWCombatLibrary::ApplyDamage(Character, Target, Damage);
	}

	APWPsychicFX::Play(Character, EPWPsi::Storm, Point, 0.88f, Radius);

	PWFeel::Slam(Character, Point, Radius * 0.5f, 0.6f);
	APWPowerVisual::SpawnEffect(Character, TEXT("Burst"), Point + FVector(0.f, 0.f, 60.f));
	APWPowerVisual::SpawnEffect(Character, TEXT("BigBurst"), Point + FVector(0.f, 0.f, 20.f));
	return false;
}

// ---------------------------------------------------------------------------
// Psi Barrier
// ---------------------------------------------------------------------------

UPWAbility_PsiBarrier::UPWAbility_PsiBarrier()
{
	PowerName = LOCTEXT("BarrierName", "Psi Barrier");
	ShortName = TEXT("Barrier");
	Description = LOCTEXT("BarrierDesc", "Wrap yourself in force: take half damage for 12 seconds.");
	EnduranceCost = 15.f;
	CooldownDuration = 30.f;
	MontageKey = TEXT("PsiBarrier");
	PowerColor = FLinearColor(0.3f, 0.9f, 0.9f);
}

bool UPWAbility_PsiBarrier::ExecutePower(APWCharacterBase* Character)
{
	Character->AddDamageResistance(Resistance, Duration);
	APWPsychicFX::Play(Character, EPWPsi::Barrier, Character->GetActorLocation(), Duration, 1.f, FVector::ZeroVector, Character);
	if (UParticleSystemComponent* Dome = APWPowerVisual::SpawnEffect(Character, TEXT("PsiShield"), Character->GetActorLocation(), FRotator::ZeroRotator, 1.f, Character->GetRootComponent()))
	{
		// The dome is there for as long as the protection is.
		TWeakObjectPtr<UParticleSystemComponent> Weak(Dome);
		FTimerHandle Handle;
		Character->GetWorldTimerManager().SetTimer(Handle, [Weak]() { if (Weak.IsValid()) { Weak->DestroyComponent(); } }, Duration, false);
	}
	APWPowerVisual::SpawnEffectOrPulse(Character, TEXT("SelfBuff"), Character->GetActorLocation(), 130.f, PowerColor, 0.5f);
	return false;
}

// ---------------------------------------------------------------------------
// Mind Lock
// ---------------------------------------------------------------------------

UPWAbility_MindLock::UPWAbility_MindLock()
{
	PowerName = LOCTEXT("LockName", "Mind Lock");
	ShortName = TEXT("Lock");
	Description = LOCTEXT("LockDesc", "Seize your target's mind: it cannot move or attack for 6 seconds.");
	EnduranceCost = 10.f;
	CooldownDuration = 12.f;
	MontageKey = TEXT("MindLock");
	PowerColor = FLinearColor(0.7f, 0.5f, 1.f);
	bRequiresTarget = true;
	MaxTargetRange = Range;
}

bool UPWAbility_MindLock::CanExecutePower(APWCharacterBase* Character) const
{
	return FindAimedHostile(Character, Range) != nullptr;
}

bool UPWAbility_MindLock::ExecutePower(APWCharacterBase* Character)
{
	if (APWCharacterBase* Target = FindAimedHostile(Character, Range))
	{
		Character->FaceTowards(Target->GetActorLocation());
		UPWCombatLibrary::ApplyDamage(Character, Target, Damage);
		const APWEnemyCharacter* Enemy = Cast<APWEnemyCharacter>(Target);
		const bool bBoss = Enemy && Enemy->GetRank() == EPWEnemyRank::Boss;
		Target->Stun((bBoss ? BossHoldSeconds : HoldSeconds) * Character->GetControlDurationScale());
		if (Target->IsStunned() && !Target->IsAsleep() && Target->GetStunImmunityRemaining() <= 0.f)
		{
			APWPsychicFX::Play(Character, EPWPsi::Lock, Target->GetActorLocation(),
				(bBoss ? BossHoldSeconds : HoldSeconds) * Character->GetControlDurationScale(), 1.f, FVector::ZeroVector, Target);
		}
		APWPowerVisual::SpawnEffectOrPulse(Character, TEXT("TargetHit"), Target->GetActorLocation(), 110.f, PowerColor, 0.4f);
	}
	return false;
}

// ---------------------------------------------------------------------------
// Drain Psyche / Dread Wave / Focus
// ---------------------------------------------------------------------------

UPWAbility_DrainPsyche::UPWAbility_DrainPsyche()
{
	PowerName = LOCTEXT("DrainName", "Drain Psyche");
	ShortName = TEXT("Drain");
	Description = LOCTEXT("DrainDesc", "Leech your target's will: damages it and restores your endurance and some health.");
	EnduranceCost = 5.f;
	CooldownDuration = 16.f;
	MontageKey = TEXT("DrainPsyche");
	PowerColor = FLinearColor(0.3f, 0.5f, 1.f);
	bRequiresTarget = true;
	MaxTargetRange = Range;
}

bool UPWAbility_DrainPsyche::CanExecutePower(APWCharacterBase* Character) const
{
	return FindAimedHostile(Character, Range) != nullptr;
}

bool UPWAbility_DrainPsyche::ExecutePower(APWCharacterBase* Character)
{
	if (APWCharacterBase* Target = FindAimedHostile(Character, Range))
	{
		Character->FaceTowards(Target->GetActorLocation());
		APWPsychicFX::Play(Character, EPWPsi::Glance, Target->GetActorLocation(), 0.2f, 42.f);
		// The drain only works if the attack connects.
		if (UPWCombatLibrary::ApplyDamage(Character, Target, Damage))
		{
			Character->AddEndurance(EnduranceGain);
			UPWCombatLibrary::ApplyHealing(Character, Character, Character->GetMaxHealth() * HealthFractionGain);
			APWPsychicFX::Play(Character, EPWPsi::Drain, Target->GetActorLocation(), 0.6f, 1.f, Character->GetMuzzleLocation());
			PWSound::Play(Character, TEXT("PsiBeam"), Target->GetActorLocation(), 0.5f, 0.73f);
			APWPowerVisual::SpawnEffectOrPulse(Character, TEXT("SelfBuff"), Character->GetActorLocation(), 100.f, PowerColor, 0.4f);
		}
	}
	return false;
}

UPWAbility_DreadWave::UPWAbility_DreadWave()
{
	PowerName = LOCTEXT("DreadName", "Dread Wave");
	ShortName = TEXT("Dread");
	Description = LOCTEXT("DreadDesc", "Every villain around you is held for 4 seconds (bosses 1). No damage.");
	EnduranceCost = 25.f;
	CooldownDuration = 35.f;
	MontageKey = TEXT("DreadWave");
	PowerColor = FLinearColor(0.55f, 0.3f, 0.8f);
}

bool UPWAbility_DreadWave::ExecutePower(APWCharacterBase* Character)
{
	const FVector Center = Character->GetActorLocation();
	for (APWCharacterBase* Target : UPWCombatLibrary::GetHostilesInSphere(Character, Center, Radius))
	{
		const APWEnemyCharacter* Enemy = Cast<APWEnemyCharacter>(Target);
		const bool bBoss = Enemy && Enemy->GetRank() == EPWEnemyRank::Boss;
		Target->OnDamaged(0.f, Character); // they notice
		Target->Stun((bBoss ? BossHoldSeconds : HoldSeconds) * Character->GetControlDurationScale());
		if (Target->IsStunned() && !Target->IsAsleep() && Target->GetStunImmunityRemaining() <= 0.f)
		{
			APWPsychicFX::Play(Character, EPWPsi::Nightmare, Target->GetActorLocation(),
				(bBoss ? BossHoldSeconds : HoldSeconds) * Character->GetControlDurationScale(), 1.f, FVector::ZeroVector, Target);
		}
	}
	APWPsychicFX::Play(Character, EPWPsi::Dread, Center - FVector::UpVector * 60.f, 0.61f, Radius);
	APWPowerVisual::SpawnEffect(Character, TEXT("Burst"), Center);
	return false;
}

UPWAbility_Focus::UPWAbility_Focus()
{
	PowerName = LOCTEXT("FocusName", "Focus");
	ShortName = TEXT("Focus");
	Description = LOCTEXT("FocusDesc", "Gather yourself: +40% damage for 10 seconds.");
	EnduranceCost = 10.f;
	CooldownDuration = 45.f;
	PowerColor = FLinearColor(1.f, 0.45f, 0.3f);
	MontageKey = TEXT("Focus");
}

bool UPWAbility_Focus::ExecutePower(APWCharacterBase* Character)
{
	Character->AddDamageBoost(DamageBonus, Duration);
	APWPsychicFX::Play(Character, EPWPsi::Focus, Character->GetActorLocation(), Duration, 1.f, FVector::ZeroVector, Character);
	APWPowerVisual::SpawnEffectOrPulse(Character, TEXT("SelfBuff"), Character->GetActorLocation(), 130.f, PowerColor, 0.4f);
	return false;
}

// ---------------------------------------------------------------------------
// Psionic Echo
// ---------------------------------------------------------------------------

UPWAbility_EchoBolt::UPWAbility_EchoBolt()
{
	PowerName = LOCTEXT("EchoBoltName", "Echo Bolt");
	Damage = 10.f;
	EnduranceCost = 0.f;
	CooldownDuration = 1.6f;
	PowerColor = FLinearColor(0.45f, 0.35f, 1.f);
}

UPWAbility_PsionicEcho::UPWAbility_PsionicEcho()
{
	PowerName = LOCTEXT("EchoName", "Psionic Echo");
	ShortName = TEXT("Echo");
	Description = LOCTEXT("EchoDesc", "Summon a psionic copy of yourself that fights beside you for 30 seconds.");
	EnduranceCost = 30.f;
	CooldownDuration = 75.f;
	MontageKey = TEXT("PsionicEcho");
	PowerColor = FLinearColor(0.45f, 0.35f, 1.f);
}

bool UPWAbility_PsionicEcho::ExecutePower(APWCharacterBase* Character)
{
	if (Echo.IsValid())
	{
		Echo->Expire(); // one at a time
	}
	const FVector Location = Character->GetActorLocation() + Character->GetActorRightVector() * 160.f + FVector(0.f, 0.f, 20.f);
	const FTransform Transform(Character->GetActorRotation(), Location);
	APWAllyCharacter* Ally = Character->GetWorld()->SpawnActorDeferred<APWAllyCharacter>(
		APWAllyCharacter::StaticClass(), Transform, Character, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (Ally)
	{
		Ally->SetupAlly(Character, Lifetime);
		Ally->FinishSpawning(Transform);
		Echo = Ally;
		APWPsychicFX::Play(Character, EPWPsi::Echo, Ally->GetActorLocation(), Lifetime, 1.f, Character->GetActorLocation(), Ally);
		PWSound::Play(Character, TEXT("Teleport"), Location, 0.55f, 1.25f);
	}
	return false;
}

// ---------------------------------------------------------------------------
// Mindfire Aura (toggle)
// ---------------------------------------------------------------------------

UPWAbility_MindfireAura::UPWAbility_MindfireAura()
{
	PowerName = LOCTEXT("AuraName", "Mindfire Aura");
	ShortName = TEXT("Aura");
	Description = LOCTEXT("AuraDesc", "Toggle. Psychic fire burns every villain near you once a second. Drains endurance while it is on.");
	EnduranceCost = 8.f;
	CooldownDuration = 4.f;
	bIsToggle = true;
	PowerColor = FLinearColor(1.f, 0.45f, 0.85f);
	MontageKey = TEXT("MindfireAura");
}

bool UPWAbility_MindfireAura::ExecutePower(APWCharacterBase* Character)
{
	Character->GetWorld()->GetTimerManager().SetTimer(AuraTimer, this, &UPWAbility_MindfireAura::AuraTick, PulseInterval, true, 0.1f);
	APWPowerVisual::SpawnEffect(Character, TEXT("SelfBuff"), Character->GetActorLocation());
	APWPsychicFX::Play(Character, EPWPsi::Aura, Character->GetActorLocation(), 1.f, Radius, FVector::ZeroVector, Character);
	return true; // stays on until toggled off, defeated or out of endurance
}

void UPWAbility_MindfireAura::AuraTick()
{
	APWCharacterBase* Character = GetPWCharacter(GetCurrentActorInfo());
	const float Cost = EndurancePerSecond * PulseInterval;
	if (!Character || Character->IsDead() || Character->GetEndurance() < Cost)
	{
		EndSelf(true);
		return;
	}
	Character->AddEndurance(-Cost);

	const FVector Center = Character->GetActorLocation();
	for (APWCharacterBase* Target : UPWCombatLibrary::GetHostilesInSphere(Character, Center, Radius))
	{
		UPWCombatLibrary::ApplyDamage(Character, Target, Damage);
	}
	APWPsychicFX::Play(Character, EPWPsi::Flare, Center - FVector::UpVector * 55.f, 0.47f, Radius);
}

void UPWAbility_MindfireAura::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (const APWCharacterBase* Character = GetPWCharacter(ActorInfo))
	{
		Character->GetWorld()->GetTimerManager().ClearTimer(AuraTimer);
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

// ---------------------------------------------------------------------------
// Mind Veil (stealth toggle)
// ---------------------------------------------------------------------------

UPWAbility_MindVeil::UPWAbility_MindVeil()
{
	PowerName = LOCTEXT("VeilName", "Mind Veil");
	ShortName = TEXT("Veil");
	Description = LOCTEXT("VeilDesc", "Toggle. Villains notice you only up close. Your first hit is an ambush (+50%) and ends it.");
	EnduranceCost = 6.f;
	CooldownDuration = 2.f;
	bIsToggle = true;
	PowerColor = FLinearColor(0.7f, 0.65f, 1.f);
	MontageKey = TEXT("MindVeil");
}

bool UPWAbility_MindVeil::ExecutePower(APWCharacterBase* Character)
{
	Character->SetVeiled(true);
	Character->GetWorld()->GetTimerManager().SetTimer(VeilTimer, this, &UPWAbility_MindVeil::VeilTick, TickInterval, true);
	APWPowerVisual::SpawnEffect(Character, TEXT("SelfBuff"), Character->GetActorLocation());
	APWPsychicFX::Play(Character, EPWPsi::Veil, Character->GetActorLocation(), 1.f, 1.f, FVector::ZeroVector, Character);
	PWSound::Play(Character, TEXT("Teleport"), Character->GetActorLocation(), 0.45f, 0.72f);
	return true; // stays on until toggled off, the hero attacks, is defeated or runs out of endurance
}

void UPWAbility_MindVeil::VeilTick()
{
	APWCharacterBase* Character = GetPWCharacter(GetCurrentActorInfo());
	const float Cost = EndurancePerSecond * TickInterval;
	if (!Character || Character->IsDead() || !Character->IsVeiled() || Character->GetEndurance() < Cost)
	{
		EndSelf(true);
		return;
	}
	Character->AddEndurance(-Cost);
}

void UPWAbility_MindVeil::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (APWCharacterBase* Character = GetPWCharacter(ActorInfo))
	{
		Character->GetWorld()->GetTimerManager().ClearTimer(VeilTimer);
		Character->SetVeiled(false);
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

// ---------------------------------------------------------------------------
// Turncoat (confuse)
// ---------------------------------------------------------------------------

UPWAbility_Turncoat::UPWAbility_Turncoat()
{
	PowerName = LOCTEXT("TurncoatName", "Turncoat");
	ShortName = TEXT("Turn");
	Description = LOCTEXT("TurncoatDesc", "Twist your target's loyalties: it fights its own gang for 15 seconds. The rest do not notice you. Bosses are only dazed.");
	EnduranceCost = 20.f;
	CooldownDuration = 40.f;
	MontageKey = TEXT("Turncoat");
	PowerColor = FLinearColor(0.85f, 0.55f, 1.f);
	bRequiresTarget = true;
	MaxTargetRange = Range;
}

bool UPWAbility_Turncoat::CanExecutePower(APWCharacterBase* Character) const
{
	return FindAimedHostile(Character, Range) != nullptr;
}

bool UPWAbility_Turncoat::ExecutePower(APWCharacterBase* Character)
{
	if (APWCharacterBase* Target = FindAimedHostile(Character, Range))
	{
		Character->FaceTowards(Target->GetActorLocation());
		APWEnemyCharacter* Enemy = Cast<APWEnemyCharacter>(Target);
		if (!Enemy || !Enemy->Confuse(ConfuseSeconds * Character->GetControlDurationScale()))
		{
			Target->Stun(BossDazeSeconds * Character->GetControlDurationScale()); // too strong-willed to turn
			if (Target->IsStunned() && !Target->IsAsleep())
			{
				APWPsychicFX::Play(Character, EPWPsi::Lock, Target->GetActorLocation(),
					BossDazeSeconds * Character->GetControlDurationScale(), 1.f, FVector::ZeroVector, Target);
			}
		}
		else
		{
			APWPsychicFX::Play(Character, EPWPsi::Turn, Target->GetActorLocation(), Enemy->GetConfuseRemaining(), 1.f, FVector::ZeroVector, Target);
		}
		APWPowerVisual::SpawnEffectOrPulse(Character, TEXT("TargetHit"), Target->GetActorLocation(), 130.f, PowerColor, 0.5f);
	}
	return false;
}

// ---------------------------------------------------------------------------
// Summon Familiar (pet)
// ---------------------------------------------------------------------------

UPWAbility_SummonFamiliar::UPWAbility_SummonFamiliar()
{
	PowerName = LOCTEXT("FamiliarName", "Summon Familiar");
	ShortName = TEXT("Pet");
	Description = LOCTEXT("FamiliarDesc", "Call a psychic familiar that follows you and blasts villains for 60 seconds. Villains ignore it. Only one at a time.");
	EnduranceCost = 30.f;
	CooldownDuration = 90.f;
	MontageKey = TEXT("SummonFamiliar");
	PowerColor = FLinearColor(0.5f, 0.7f, 1.f);
}

APWEnemyCharacter* UPWAbility_SummonFamiliar::FindFamiliar(const UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	for (TActorIterator<APWEnemyCharacter> It(World); World && It; ++It)
	{
		if (It->IsSummoned() && !It->IsDead())
		{
			return *It;
		}
	}
	return nullptr;
}

bool UPWAbility_SummonFamiliar::ExecutePower(APWCharacterBase* Character)
{
	UWorld* World = Character->GetWorld();
	if (APWEnemyCharacter* Old = FindFamiliar(Character))
	{
		Old->Dismiss();
	}
	const FVector Where = Character->GetActorLocation() + Character->GetActorForwardVector() * 180.f + Character->GetActorRightVector() * 160.f + FVector(0.f, 0.f, 20.f);
	const FTransform Transform(FRotator(0.f, Character->GetActorRotation().Yaw, 0.f), Where);
	APWEnemyCharacter* Familiar = World->SpawnActorDeferred<APWEnemyCharacter>(
		APWEnemyCharacter::StaticClass(), Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (Familiar)
	{
		Familiar->MarkSummoned();
		Familiar->SetupEnemy(EPWEnemyRank::RangedMinion, Character->GetCharacterLevel(), nullptr, FText::GetEmpty(), EPWFaction::Scrap);
		Familiar->FinishSpawning(Transform);
		Familiar->BeginSummon(SummonSeconds);
		APWPowerVisual::SpawnEffectOrPulse(Character, TEXT("SpawnIn"), Where - FVector(0.f, 0.f, Familiar->GetSimpleCollisionHalfHeight()), 160.f, PowerColor, 0.6f);
		APWPsychicFX::Play(Character, EPWPsi::Familiar, Familiar->GetActorLocation(), SummonSeconds, 1.f, FVector::ZeroVector, Familiar);
		APWHUD::AddCombatLog(Character, FString::Printf(TEXT("A Psi Familiar answers your call (%.0fs)."), SummonSeconds), PowerColor);
	}
	return false;
}

// ---------------------------------------------------------------------------
// Hush (sleep)
// ---------------------------------------------------------------------------

UPWAbility_Hush::UPWAbility_Hush()
{
	PowerName = LOCTEXT("HushName", "Hush");
	ShortName = TEXT("Hush");
	Description = LOCTEXT("HushDesc", "Your target and every villain within 6 m of it fall asleep for 20 seconds (bosses 5). A hit wakes a sleeper. They do not notice you.");
	EnduranceCost = 18.f;
	CooldownDuration = 45.f;
	MontageKey = TEXT("Hush");
	PowerColor = FLinearColor(0.6f, 0.75f, 1.f);
	bRequiresTarget = true;
	MaxTargetRange = Range;
}

bool UPWAbility_Hush::CanExecutePower(APWCharacterBase* Character) const
{
	return FindAimedHostile(Character, Range) != nullptr;
}

bool UPWAbility_Hush::ExecutePower(APWCharacterBase* Character)
{
	if (const APWCharacterBase* Target = FindAimedHostile(Character, Range))
	{
		const FVector Center = Target->GetActorLocation();
		Character->FaceTowards(Center);
		for (APWCharacterBase* Sleeper : UPWCombatLibrary::GetHostilesInSphere(Character, Center, Radius))
		{
			const APWEnemyCharacter* Enemy = Cast<APWEnemyCharacter>(Sleeper);
			const bool bBig = Enemy && (Enemy->GetRank() == EPWEnemyRank::Boss || Enemy->GetRank() == EPWEnemyRank::Monster);
			Sleeper->Sleep((bBig ? BossSleepSeconds : SleepSeconds) * Character->GetControlDurationScale());
			if (Sleeper->IsAsleep())
			{
				APWPsychicFX::Play(Character, EPWPsi::Dream, Sleeper->GetActorLocation(),
					(bBig ? BossSleepSeconds : SleepSeconds) * Character->GetControlDurationScale(), 1.f, FVector::ZeroVector, Sleeper);
			}
		}
		APWPsychicFX::Play(Character, EPWPsi::Hush, Center, 0.94f, Radius);
		PWSound::Play(Character, TEXT("PsiHold"), Center, 0.45f, 0.67f);
	}
	return false;
}

#undef LOCTEXT_NAMESPACE
