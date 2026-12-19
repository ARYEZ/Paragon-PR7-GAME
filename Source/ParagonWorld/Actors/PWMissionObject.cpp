#include "Actors/PWMissionObject.h"
#include "Actors/PWPowerVisual.h"
#include "Characters/PWCharacterBase.h"
#include "Game/PWGameMode.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	const FLinearColor ObjectColor(1.f, 0.8f, 0.25f);
}

APWMissionObject::APWMissionObject()
{
	PrimaryActorTick.bCanEverTick = true;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (Cube.Succeeded())
	{
		Mesh->SetStaticMesh(Cube.Object);
	}
	Mesh->SetWorldScale3D(FVector(0.8f));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);

	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(Mesh);
	Light->SetLightColor(ObjectColor);
	Light->SetIntensity(3000.f);
	Light->SetAttenuationRadius(450.f);
	Light->SetCastShadows(false);

	for (int32 i = 0; i < 2; ++i)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(i == 0 ? TEXT("Body") : TEXT("Lights"));
		Part->SetupAttachment(Mesh);
		Part->SetUsingAbsoluteScale(true);
		Part->SetUsingAbsoluteRotation(true);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCastShadow(i == 0);
		Part->SetVisibility(false);
		(i == 0 ? Body : Lights) = Part;
	}

	// The model's bulk, for people only: shots, the camera and a click on a villain behind it go through as before.
	Solid = CreateDefaultSubobject<UBoxComponent>(TEXT("Solid"));
	Solid->SetupAttachment(Mesh);
	Solid->SetUsingAbsoluteScale(true);
	Solid->SetUsingAbsoluteRotation(true);
	Solid->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Solid->SetCollisionResponseToAllChannels(ECR_Ignore);
	Solid->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	Solid->SetCanEverAffectNavigation(false);
}

bool APWMissionObject::IsSolid() const
{
	return Solid && Solid->GetCollisionEnabled() != ECollisionEnabled::NoCollision;
}

void APWMissionObject::Dress()
{
	// Our own models, made by Tools/make_props_blender.py. Without them the glowing block stays.
	UStaticMesh* Shape = LoadObject<UStaticMesh>(nullptr, bBomb ? TEXT("/Game/PW/Props/SM_PropDevice.SM_PropDevice") : TEXT("/Game/PW/Props/SM_PropCase.SM_PropCase"));
	UStaticMesh* Lit = LoadObject<UStaticMesh>(nullptr, bBomb ? TEXT("/Game/PW/Props/SM_PropDeviceGlow.SM_PropDeviceGlow") : TEXT("/Game/PW/Props/SM_PropCaseGlow.SM_PropCaseGlow"));
	bModel = Shape && Lit;
	Mesh->SetVisibility(!bModel, false);
	Body->SetVisibility(bModel);
	Lights->SetVisibility(bModel);
	Solid->SetCollisionEnabled(bModel ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	if (!bModel)
	{
		return;
	}
	Body->SetStaticMesh(Shape);
	Lights->SetStaticMesh(Lit);
	// It stands on the floor under the spot it was put at, turned a little so a row of them is not a parade.
	FVector Ground = GetActorLocation() - FVector(0.f, 0.f, 50.f);
	FHitResult Hit;
	FCollisionQueryParams Params(FName(TEXT("PWObjectGround")), false, this);
	if (GetWorld()->LineTraceSingleByChannel(Hit, GetActorLocation() + FVector(0.f, 0.f, 60.f), GetActorLocation() - FVector(0.f, 0.f, 400.f), ECC_WorldStatic, Params))
	{
		Ground = Hit.ImpactPoint;
	}
	const FRotator Turn(0.f, FMath::Fmod(FMath::Abs(GetActorLocation().X * 0.37f + GetActorLocation().Y * 0.61f), 360.f), 0.f);
	for (UStaticMeshComponent* Part : { Body.Get(), Lights.Get() })
	{
		Part->SetWorldLocationAndRotation(Ground, Turn);
		Part->SetWorldScale3D(FVector(1.f));
	}
	if (UMaterialInstanceDynamic* Paint = Body->CreateAndSetMaterialInstanceDynamic(0))
	{
		Paint->SetVectorParameterValue(TEXT("Color"), bBomb ? FLinearColor(0.045f, 0.04f, 0.04f) : FLinearColor(0.05f, 0.055f, 0.065f));
		Paint->SetScalarParameterValue(TEXT("Rough"), 0.5f);
	}
	LightsPaint = Lights->CreateAndSetMaterialInstanceDynamic(0);
	if (LightsPaint)
	{
		LightsPaint->SetVectorParameterValue(TEXT("Color"), bBomb ? FLinearColor(1.f, 0.1f, 0.06f) : FLinearColor(1.f, 0.5f, 0.06f));
	}
	Light->SetWorldLocation(Ground + FVector(0.f, 0.f, 110.f));
	// A little inside the model's outline, so nobody catches on a corner.
	const FBoxSphereBounds Bounds = Shape->GetBounds();
	Solid->SetBoxExtent(FVector(Bounds.BoxExtent.X * 0.85f, Bounds.BoxExtent.Y * 0.85f, Bounds.BoxExtent.Z));
	Solid->SetWorldLocationAndRotation(Ground + Turn.RotateVector(FVector(Bounds.Origin.X, Bounds.Origin.Y, 0.f)) + FVector(0.f, 0.f, Bounds.BoxExtent.Z), Turn);
}

void APWMissionObject::BeginPlay()
{
	Super::BeginPlay();
	APWPowerVisual::ApplyGlow(Mesh, FLinearColor(0.3f, 0.2f, 0.04f), 0.8f);
	Dress();
}

void APWMissionObject::MakeBomb()
{
	bBomb = true;
	SearchTime = 2.5f;
	Light->SetLightColor(FLinearColor(1.f, 0.15f, 0.1f));
	APWPowerVisual::ApplyGlow(Mesh, FLinearColor(0.35f, 0.03f, 0.02f), 0.8f);
	Dress();
}

bool APWMissionObject::IsInRange(const AActor* Player) const
{
	return Player && FVector::DistSquared(Player->GetActorLocation(), GetActorLocation()) <= FMath::Square(InteractRange);
}

bool APWMissionObject::BeginSearch(APWCharacterBase* InSearcher)
{
	if (!InSearcher || InSearcher->IsDead() || Searcher.IsValid() || !IsInRange(InSearcher))
	{
		return false;
	}
	Searcher = InSearcher;
	SearcherHealth = InSearcher->GetHealth();
	Elapsed = 0.f;
	return true;
}

void APWMissionObject::Interrupt(const TCHAR* Why)
{
	Searcher = nullptr;
	Elapsed = 0.f;
	if (APWGameMode* GM = GetWorld()->GetAuthGameMode<APWGameMode>())
	{
		GM->ShowMessage(Why, FLinearColor(1.f, 0.6f, 0.4f), 3.f);
	}
}

void APWMissionObject::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Slow spin and a heartbeat glow so it catches the eye from across the street.
	Age += DeltaSeconds;
	const float Beat = 0.7f + 0.3f * FMath::Sin(Age * (bBomb ? 10.f : 4.f));
	if (bModel)
	{
		// (A case stands where it was left; its lights do the beckoning.)
		// (Any stronger and the gold of a case burns out to white.)
		if (LightsPaint) { LightsPaint->SetScalarParameterValue(TEXT("Strength"), (bBomb ? 7.f : 2.6f) * Beat); }
	}
	else
	{
		AddActorWorldRotation(FRotator(0.f, 40.f * DeltaSeconds, 0.f));
	}
	Light->SetIntensity(3000.f * Beat);

	APWCharacterBase* Who = Searcher.Get();
	if (!Who)
	{
		return;
	}
	// A search starts within InteractRange but carries on a little beyond it: a shove from a guard should not cancel it.
	const bool bStillClose = FVector::DistSquared(Who->GetActorLocation(), GetActorLocation()) <= FMath::Square(InteractRange + 150.f);
	if (Who->IsDead() || !bStillClose)
	{
		Interrupt(bBomb ? TEXT("Defusing interrupted - you moved away.") : TEXT("Search interrupted - you moved away."));
		return;
	}
	if (Who->GetHealth() < SearcherHealth - 0.5f)
	{
		Interrupt(bBomb ? TEXT("Defusing interrupted - you were hit! Deal with the guards first.") : TEXT("Search interrupted - you were hit! Deal with the guards first."));
		return;
	}
	SearcherHealth = Who->GetHealth();
	Elapsed += DeltaSeconds;
	if (Elapsed >= SearchTime)
	{
		APWPowerVisual::SpawnPulse(this, GetActorLocation(), 220.f, bBomb ? FLinearColor(0.4f, 1.f, 0.5f) : ObjectColor, 0.5f);
		if (APWGameMode* GM = GetWorld()->GetAuthGameMode<APWGameMode>())
		{
			GM->OnObjectRecovered(this);
		}
		Destroy();
	}
}
