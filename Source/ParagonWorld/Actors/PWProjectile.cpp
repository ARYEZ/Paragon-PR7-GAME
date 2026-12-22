#include "Actors/PWProjectile.h"
#include "Actors/PWEnergyFX.h"
#include "Actors/PWPsychicFX.h"
#include "Core/PWFeel.h"
#include "Core/PWSound.h"
#include "Actors/PWPowerVisual.h"
#include "ParagonWorld.h"
#include "GAS/PWCombatLibrary.h"
#include "Characters/PWCharacterBase.h"
#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

APWProjectile::APWProjectile()
{
	PrimaryActorTick.bCanEverTick = true;
	InitialLifeSpan = 3.f;

	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	Collision->InitSphereRadius(14.f);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionObjectType(ECC_WorldDynamic);
	Collision->SetCollisionResponseToAllChannels(ECR_Ignore);
	Collision->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Collision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Collision->SetGenerateOverlapEvents(true);
	RootComponent = Collision;

	Visual = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Visual"));
	Visual->SetupAttachment(Collision);
	Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Visual->SetRelativeScale3D(FVector(0.3f));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (Sphere.Succeeded())
	{
		Visual->SetStaticMesh(Sphere.Object);
	}

	Visual->CastShadow = false;

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Collision);
	Glow->SetCastShadows(false);
	Glow->SetIntensityUnits(ELightUnits::Unitless);
	Glow->SetIntensity(3000.f);
	Glow->SetAttenuationRadius(350.f);

	Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Movement"));
	Movement->UpdatedComponent = Collision;
	Movement->ProjectileGravityScale = 0.f;
	Movement->bRotationFollowsVelocity = true;
	Movement->InitialSpeed = 3000.f;
	Movement->MaxSpeed = 3000.f;
}

void APWProjectile::BeginPlay()
{
	Super::BeginPlay();
	Collision->OnComponentBeginOverlap.AddDynamic(this, &APWProjectile::OnOverlap);
	Collision->OnComponentHit.AddDynamic(this, &APWProjectile::OnHit);
}

void APWProjectile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bHoming || bConsumed)
	{
		return;
	}
	const APWCharacterBase* Target = Cast<APWCharacterBase>(HomingTarget.Get());
	if (!Target || Target->IsDead())
	{
		bHoming = false; // keep flying straight
		return;
	}
	const FVector ToTarget = Target->GetActorLocation() - GetActorLocation();
	if (!ToTarget.IsNearlyZero())
	{
		Movement->Velocity = ToTarget.GetSafeNormal() * HomingSpeed;
	}
}

int32 APWProjectile::ModelsFlown = 0;

void APWProjectile::SetModel(USkeletalMesh* Model)
{
	if (!Model)
	{
		return;
	}
	USkeletalMeshComponent* Shaft = NewObject<USkeletalMeshComponent>(this);
	Shaft->SetupAttachment(Collision);
	Shaft->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Shaft->RegisterComponent();
	Shaft->SetSkeletalMeshAsset(Model);
	// The longest side of the model lies along the flight.
	const FVector Size = Model->GetBounds().BoxExtent;
	Shaft->SetRelativeRotation(Size.X >= Size.Y && Size.X >= Size.Z ? FRotator::ZeroRotator : Size.Y >= Size.Z ? FRotator(0.f, 90.f, 0.f) : FRotator(90.f, 0.f, 0.f));
	Visual->SetVisibility(false);
	Glow->SetVisibility(false);
	++ModelsFlown;
}

void APWProjectile::InitProjectile(AActor* InSource, float InDamage, float Speed, const FVector& Direction, const FLinearColor& Color, AActor* InHomingTarget)
{
	HomingTarget = InHomingTarget;
	bHoming = InHomingTarget != nullptr;
	HomingSpeed = Speed;
	Source = InSource;
	Damage = InDamage;
	if (InSource)
	{
		Collision->IgnoreActorWhenMoving(InSource, true);
	}
	Movement->InitialSpeed = Speed;
	Movement->MaxSpeed = Speed;
	Movement->Velocity = Direction.GetSafeNormal() * Speed;
	UE_LOG(LogParagonWorld, Verbose, TEXT("Projectile from %s start %s dir %s speed %.0f"), *GetNameSafe(InSource), *GetActorLocation().ToCompactString(), *Direction.ToCompactString(), Speed);

	APWPowerVisual::ApplyGlow(Visual, Color, 0.9f);
	Glow->SetLightColor(Color);
}

void APWProjectile::OnOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	UE_LOG(LogParagonWorld, Verbose, TEXT("Projectile overlap %s (%s) at %s"), *GetNameSafe(OtherActor), *GetNameSafe(OtherComp), *GetActorLocation().ToCompactString());
	if (bConsumed || !OtherActor || OtherActor == Source.Get())
	{
		return;
	}

	const APWCharacterBase* Target = Cast<APWCharacterBase>(OtherActor);
	// (A turned villain is only struck when it was the one aimed at; stray shots pass it by.)
	const bool bMayHit = UPWCombatLibrary::AreHostile(Source.Get(), OtherActor) || (OtherActor == HomingTarget.Get() && UPWCombatLibrary::CanAttack(Source.Get(), OtherActor));
	if (!Target || Target->IsDead() || !bMayHit)
	{
		return; // pass through friends and corpses
	}
	if (HomingTarget.IsValid() && OtherActor != HomingTarget.Get())
	{
		return; // aimed at someone else
	}

	bConsumed = true;
	if (BlastRadius > 0.f)
	{
		Explode(GetActorLocation());
		return;
	}
	const bool bLanded = UPWCombatLibrary::ApplyDamage(Source.Get(), OtherActor, Damage);
	if (bLanded && BurnSeconds > 0)
	{
		if (APWCharacterBase* Struck = Cast<APWCharacterBase>(OtherActor))
		{
			Struck->AddPoison(BurnPerSecond, BurnSeconds, Source.Get(), true);
		}
	}
	if (bLanded && KnockbackStrength > 0.f && UPWCombatLibrary::RollKnockback(KnockbackChance))
	{
		UPWCombatLibrary::Knockback(OtherActor, Source.IsValid() ? Source->GetActorLocation() : GetActorLocation() - GetVelocity(), KnockbackStrength, KnockbackUp);
	}
	if (bLanded && SlowDuration > 0.f)
	{
		if (APWCharacterBase* Struck = Cast<APWCharacterBase>(OtherActor))
		{
			Struck->AddSlow(SlowFraction, SlowDuration);
		}
	}
	if (bPsychicTrail)
	{
		APWPsychicFX::Play(this, bLanded ? EPWPsi::Hit : EPWPsi::Glance, GetActorLocation(), 0.28f, bLanded ? 76.f : 38.f);
	}
	if (!bPsychicTrail || bLanded)
	{
		APWPowerVisual::SpawnEffectOrPulse(this, ImpactEffect, GetActorLocation(), 60.f, FLinearColor(1.f, 1.f, 1.f), 0.15f, (-GetVelocity()).Rotation(), EffectScale);
	}
	Destroy();
}

void APWProjectile::Explode(const FVector& Where)
{
	const FVector From = Where - GetVelocity().GetSafeNormal() * 60.f; // pushes the one it struck onwards
	for (APWCharacterBase* Near : UPWCombatLibrary::GetHostilesInSphere(Source.Get(), Where, BlastRadius))
	{
		if (UPWCombatLibrary::ApplyDamage(Source.Get(), Near, Damage) && KnockbackStrength > 0.f && UPWCombatLibrary::RollKnockback(KnockbackChance))
		{
			UPWCombatLibrary::Knockback(Near, From, KnockbackStrength, KnockbackUp);
		}
	}
	APWEnergyFX::Explosion(this, Where, BlastRadius, APWEnergyFX::GetColor());
	PWSound::Play(this, TEXT("ArcBlast"), Where);
	PWFeel::Slam(this, Where, BlastRadius * 0.3f, 0.8f);
	Destroy();
}

void APWProjectile::SetEffects(FName Trail, FName Impact, FName WorldHit, float Scale)
{
	EffectScale = Scale;
	if (APWEnergyFX::Handles(Trail) && APWPowerVisual::HasEffect(Trail))
	{
		// It has a shape and a light of its own.
		Visual->SetVisibility(false);
		Glow->SetVisibility(false);
	}
	ImpactEffect = Impact;
	WorldHitEffect = WorldHit;
	APWPowerVisual::SpawnEffect(this, Trail, GetActorLocation(), GetActorRotation(), Scale, GetRootComponent());
}

void APWProjectile::OnHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	UE_LOG(LogParagonWorld, Verbose, TEXT("Projectile blocked by %s (%s) at %s"), *GetNameSafe(OtherActor), *GetNameSafe(OtherComp), *GetActorLocation().ToCompactString());
	if (!bConsumed)
	{
		bConsumed = true;
		if (BlastRadius > 0.f)
		{
			Explode(GetActorLocation() + Hit.ImpactNormal * 20.f);
			return;
		}
		APWPowerVisual::SpawnEffectOrPulse(this, WorldHitEffect, GetActorLocation(), 40.f, FLinearColor(0.8f, 0.8f, 0.8f), 0.12f, Hit.ImpactNormal.Rotation(), EffectScale);
		if (bPsychicTrail) { APWPsychicFX::Play(this, EPWPsi::Glance, Hit.ImpactPoint, 0.23f, 63.f); }
		Destroy();
	}
}
