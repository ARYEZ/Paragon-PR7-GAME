#include "Actors/PWPlaque.h"
#include "Actors/PWPowerVisual.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

APWPlaque::APWPlaque()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));

	// A plinth to chest height with a sloped plate on top, so the text is at a height anyone can read.
	Plinth = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Plinth"));
	Plinth->SetupAttachment(Root);
	Plinth->SetRelativeLocation(FVector(0.f, 0.f, 50.f));
	Plinth->SetRelativeScale3D(FVector(0.45f, 0.7f, 1.f));
	Plinth->SetCollisionProfileName(TEXT("BlockAll"));
	Plinth->SetCanEverAffectNavigation(false);

	Plate = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Plate"));
	Plate->SetupAttachment(Root);
	Plate->SetRelativeLocation(FVector(-4.f, 0.f, 108.f));
	Plate->SetRelativeRotation(FRotator(-28.f, 0.f, 0.f));
	Plate->SetRelativeScale3D(FVector(0.5f, 0.78f, 0.05f));
	Plate->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Plate->SetCastShadow(false);
	if (Cube.Succeeded())
	{
		Plinth->SetStaticMesh(Cube.Object);
		Plate->SetStaticMesh(Cube.Object);
	}

	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(Root);
	Light->SetRelativeLocation(FVector(-60.f, 0.f, 170.f));
	Light->SetIntensity(1800.f);
	Light->SetAttenuationRadius(420.f);
	Light->SetCastShadows(false);
}

void APWPlaque::Setup(FName InZone, FName InPlaque, const FString& InSite)
{
	Zone = InZone;
	Plaque = InPlaque;
	Site = InSite;
	// Brass for a plaque, the cool blue of a public terminal for the desk.
	const FLinearColor Colour = IsDesk() ? FLinearColor(0.3f, 0.75f, 1.f) : FLinearColor(1.f, 0.72f, 0.32f);
	APWPowerVisual::ApplyGlow(Plinth, FLinearColor(0.05f, 0.05f, 0.055f), 0.f);
	APWPowerVisual::ApplyGlow(Plate, Colour * 0.5f, 0.6f);
	Light->SetLightColor(Colour);
	if (IsDesk())
	{
		Plinth->SetRelativeScale3D(FVector(0.6f, 1.6f, 1.f));
		Plate->SetRelativeScale3D(FVector(0.6f, 1.5f, 0.05f));
	}
}
