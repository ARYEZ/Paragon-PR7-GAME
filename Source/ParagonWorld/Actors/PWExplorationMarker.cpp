#include "Actors/PWExplorationMarker.h"
#include "Actors/PWPowerVisual.h"
#include "Game/PWGameMode.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	const FLinearColor MarkerColor(0.3f, 0.9f, 1.f);
}

APWExplorationMarker::APWExplorationMarker()
{
	PrimaryActorTick.bCanEverTick = true;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (Cylinder.Succeeded())
	{
		Mesh->SetStaticMesh(Cylinder.Object);
	}
	// A thin pillar six metres tall, centred on the actor.
	Mesh->SetWorldScale3D(FVector(0.45f, 0.45f, 6.f));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);

	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(Mesh);
	Light->SetLightColor(MarkerColor);
	Light->SetIntensity(4000.f);
	Light->SetAttenuationRadius(600.f);
	Light->SetCastShadows(false);
}

void APWExplorationMarker::BeginPlay()
{
	Super::BeginPlay();
	APWPowerVisual::ApplyGlow(Mesh, FLinearColor(0.05f, 0.3f, 0.4f), 0.35f);
}

void APWExplorationMarker::Setup(int32 InIndex, bool bInRooftop, const FString& InName)
{
	PlaceIndex = InIndex;
	bRooftop = bInRooftop;
	PlaceName = InName;
}

void APWExplorationMarker::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	Light->SetIntensity(4000.f * (0.75f + 0.25f * FMath::Sin(Age * 2.5f)));

	const APawn* Hero = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Hero)
	{
		return;
	}
	const FVector Foot = GetFootLocation();
	if (FVector::Dist2D(Hero->GetActorLocation(), Foot) <= FindRange && FMath::Abs(Hero->GetActorLocation().Z - Foot.Z) < 500.f)
	{
		APWPowerVisual::SpawnPulse(this, Foot + FVector(0.f, 0.f, 60.f), 300.f, MarkerColor, 0.7f);
		if (APWGameMode* GM = GetWorld()->GetAuthGameMode<APWGameMode>())
		{
			GM->OnPlaceDiscovered(this);
		}
		Destroy();
	}
}
