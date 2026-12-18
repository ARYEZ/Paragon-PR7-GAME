#include "Actors/PWMissionDoor.h"
#include "Actors/PWPowerVisual.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// The same warm gold as the things a mission asks the hero to find.
	const FLinearColor DoorColor(1.f, 0.8f, 0.25f);
	const float DoorWide = 170.f, DoorHigh = 270.f, Post = 22.f;
}

APWMissionDoor::APWMissionDoor()
{
	PrimaryActorTick.bCanEverTick = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Frame.Add(AddPart(TEXT("PostLeft"), FVector(Post * 0.5f, -(DoorWide + Post) * 0.5f, DoorHigh * 0.5f), FVector(Post, Post, DoorHigh)));
	Frame.Add(AddPart(TEXT("PostRight"), FVector(Post * 0.5f, (DoorWide + Post) * 0.5f, DoorHigh * 0.5f), FVector(Post, Post, DoorHigh)));
	Frame.Add(AddPart(TEXT("Lintel"), FVector(Post * 0.5f, 0.f, DoorHigh + Post * 0.5f), FVector(Post, DoorWide + Post * 2.f, Post)));
	Frame.Add(AddPart(TEXT("Step"), FVector(40.f, 0.f, 3.f), FVector(80.f, DoorWide + Post * 2.f, 6.f)));
	Panel = AddPart(TEXT("Panel"), FVector(5.f, 0.f, DoorHigh * 0.5f), FVector(6.f, DoorWide, DoorHigh));

	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(Root);
	Light->SetRelativeLocation(FVector(90.f, 0.f, DoorHigh * 0.6f));
	Light->SetLightColor(DoorColor);
	Light->SetIntensity(5000.f);
	Light->SetAttenuationRadius(700.f);
	Light->SetCastShadows(false);
}

UStaticMeshComponent* APWMissionDoor::AddPart(const TCHAR* Name, const FVector& Centre, const FVector& Size)
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
	Part->SetupAttachment(Root);
	if (Cube.Succeeded())
	{
		Part->SetStaticMesh(Cube.Object);
	}
	Part->SetRelativeLocation(Centre);
	Part->SetRelativeScale3D(Size / 100.f);
	// A marker, not a wall: nothing bumps into it and it is never in the way of a fight.
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetCanEverAffectNavigation(false);
	Part->SetCastShadow(false);
	return Part;
}

void APWMissionDoor::Setup(const FString& InPlace, bool bInExit)
{
	PlaceName = InPlace;
	bExit = bInExit;
	for (UStaticMeshComponent* Part : Frame)
	{
		if (UMaterialInstanceDynamic* Paint = Part ? Part->CreateAndSetMaterialInstanceDynamic(0) : nullptr)
		{
			Paint->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.02f, 0.02f, 0.025f));
		}
	}
	// Inside, the camera is often right beside the way out: a faint sheet of light there, not a wall of it.
	APWPowerVisual::ApplyGlow(Panel, FLinearColor(0.3f, 0.2f, 0.04f), bExit ? 0.2f : 0.8f);
	BaseLight = bExit ? 1500.f : 5000.f;
}

void APWMissionDoor::SetOpen(bool bInOpen)
{
	bOpen = bInOpen;
}

void APWMissionDoor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	// A slow breath of light when open, a low steady glow while the inside is not ready.
	const float Pulse = bOpen ? 0.75f + 0.25f * FMath::Sin(Age * 2.4f) : 0.2f;
	Light->SetIntensity(BaseLight * Pulse);
}

bool APWMissionDoor::IsInRange(const AActor* Other) const
{
	return Other && FVector::DistSquared(Other->GetActorLocation(), GetStandPoint() + FVector(0.f, 0.f, 90.f)) <= FMath::Square(InteractRange);
}
