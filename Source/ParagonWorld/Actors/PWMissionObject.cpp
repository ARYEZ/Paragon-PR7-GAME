#include "Actors/PWMissionObject.h"
#include "Actors/PWPowerVisual.h"
#include "Characters/PWCharacterBase.h"
#include "Game/PWGameMode.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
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
}

void APWMissionObject::BeginPlay()
{
	Super::BeginPlay();
	APWPowerVisual::ApplyGlow(Mesh, FLinearColor(0.3f, 0.2f, 0.04f), 0.8f);
}

void APWMissionObject::MakeBomb()
{
	bBomb = true;
	SearchTime = 2.5f;
	Light->SetLightColor(FLinearColor(1.f, 0.15f, 0.1f));
	APWPowerVisual::ApplyGlow(Mesh, FLinearColor(0.35f, 0.03f, 0.02f), 0.8f);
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
	AddActorWorldRotation(FRotator(0.f, 40.f * DeltaSeconds, 0.f));
	Light->SetIntensity(3000.f * (0.7f + 0.3f * FMath::Sin(Age * (bBomb ? 10.f : 4.f))));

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
