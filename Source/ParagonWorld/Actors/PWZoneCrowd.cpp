#include "Actors/PWZoneCrowd.h"
#include "ParagonWorld.h"
#include "Core/PWAssetSettings.h"
#include "Core/PWLook.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"

APWZoneCrowd::APWZoneCrowd()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void APWZoneCrowd::Setup(const TArray<FVector>& InPlaces, const TArray<FVector>& InGates, int32 InCount)
{
	Places = InPlaces;
	Gates = InGates;
	Count = InCount;
}

int32 APWZoneCrowd::GetNumWalking() const
{
	int32 Sum = 0;
	for (const FPerson& P : People) { Sum += P.State == EState::Walk ? 1 : 0; }
	return Sum;
}

bool APWZoneCrowd::OnFloor(const FVector& Where, FVector& Out) const
{
	UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld());
	FNavLocation Found;
	if (Nav && Nav->ProjectPointToNavigation(Where, Found, FVector(250.f, 250.f, 400.f)))
	{
		Out = Found.Location;
		return true;
	}
	return false;
}

float APWZoneCrowd::GroundAt(const FVector& Where) const
{
	FHitResult Hit;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(CrowdGround), false);
	if (GetWorld()->LineTraceSingleByObjectType(Hit, Where + FVector(0.f, 0.f, 120.f), Where - FVector(0.f, 0.f, 260.f), FCollisionObjectQueryParams(ECC_WorldStatic), Params))
	{
		return Hit.ImpactPoint.Z;
	}
	return Where.Z;
}

bool APWZoneCrowd::Fill()
{
	const TArray<FPWCostume>& Looks = UPWAssetSettings::Get()->CityLife.People;
	if (Looks.IsEmpty() || Count <= 0) { return true; } // nobody to put out: the place is only quieter
	// The floor is laid out for walking a moment after the place is built: wait for most of it.
	TArray<FVector> Good, GoodGates;
	for (const FVector& P : Places) { FVector On; if (OnFloor(P, On)) { Good.Add(On); } }
	for (const FVector& G : Gates) { FVector On; if (OnFloor(G, On)) { GoodGates.Add(On); } }
	if (Good.Num() < Places.Num() && Waited < 8.f) { return false; }
	if (Good.Num() < 2) { return Waited > 30.f; }
	Places = MoveTemp(Good);
	Gates = MoveTemp(GoodGates);

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const int32 FirstLook = FMath::RandHelper(Looks.Num());
	for (int32 i = 0; i < Count; ++i)
	{
		const FPWCostume& Look = Looks[(FirstLook + i) % Looks.Num()];
		if (!Look.Mesh.LoadSynchronous()) { continue; }
		// Twos and threes at each place, turned to one another.
		const int32 Place = (i / 3) % Places.Num();
		const FVector Out = FRotator(0.f, i * 137.f, 0.f).RotateVector(FVector(FMath::FRandRange(70.f, 120.f), 0.f, 0.f));
		FVector Feet = Places[Place] + Out;
		Feet.Z = GroundAt(Feet);
		APWPedestrian* Actor = GetWorld()->SpawnActor<APWPedestrian>(APWPedestrian::StaticClass(), FTransform((-Out).Rotation(), Feet + FVector(0.f, 0.f, 88.f)), Params);
		if (!Actor) { continue; }
		Actor->Setup(Look, FMath::FRandRange(0.95f, 1.06f));
		FPerson& P = People.AddDefaulted_GetRef();
		P.Actor = Actor;
		P.Pace = FMath::FRandRange(120.f, 170.f);
		P.Look = -Out.GetSafeNormal2D();
		P.Goal = Place;
		// A third set straight off, so the place is moving when a hero walks in; the rest in their own time.
		P.Timer = i % 3 == 0 ? FMath::FRandRange(0.2f, 4.f) : FMath::FRandRange(8.f, 70.f);
		// And a few are still on their way here: they step out of the lines over the first moments.
		if (i % 6 == 5 && Gates.Num() > 0)
		{
			Actor->SetActorHiddenInGame(true);
			P.State = EState::Away;
			P.bToGate = true;
			P.Timer = FMath::FRandRange(1.f, 12.f);
		}
	}
	UE_LOG(LogParagonWorld, Display, TEXT("Zone crowd: %d people at %d places, %d gates"), People.Num(), Places.Num(), Gates.Num());
	return true;
}

bool APWZoneCrowd::SendOff(FPerson& Person, const FVector& From, bool bMayLeave)
{
	// To one of the lines out, or across to another part of the place.
	const bool bGate = bMayLeave && Gates.Num() > 0 && FMath::FRand() < 0.4f;
	const int32 Goal = FMath::RandHelper(bGate ? Gates.Num() : Places.Num());
	if (!bGate && Goal == Person.Goal && !Person.bToGate) { return false; }
	FVector To = bGate ? Gates[Goal] : Places[Goal] + FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f).RotateVector(FVector(FMath::FRandRange(80.f, 190.f), 0.f, 0.f));
	if (!bGate && !OnFloor(To, To)) { return false; }
	UNavigationPath* Found = UNavigationSystemV1::FindPathToLocationSynchronously(GetWorld(), From, To);
	if (!Found || !Found->IsValid() || Found->IsPartial() || Found->PathPoints.Num() < 2) { return false; }
	TArray<FVector> Points = Found->PathPoints;
	Person.Path.Set(MoveTemp(Points));
	if (Person.Path.Length < 150.f) { return false; }
	Person.S = 0.f;
	Person.Goal = Goal;
	Person.bToGate = bGate;
	Person.State = EState::Walk;
	Person.Look = bGate ? Person.Path.DirectionAt(Person.Path.Length) : (Places[Goal] - To).GetSafeNormal2D();
	return true;
}

void APWZoneCrowd::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bFilled)
	{
		Waited += DeltaSeconds;
		FillTimer -= DeltaSeconds;
		if (FillTimer <= 0.f)
		{
			FillTimer = 0.5f;
			bFilled = Fill();
		}
		return;
	}
	// Finding a way costs something: only a couple set off in any one frame.
	int32 Searches = 2;
	for (FPerson& P : People)
	{
		APWPedestrian* Actor = P.Actor.Get();
		if (!Actor) { continue; }
		if (P.State == EState::Away)
		{
			// Gone down one line; in a moment somebody steps out of another.
			P.Timer -= DeltaSeconds;
			if (P.Timer <= 0.f && Searches > 0 && Gates.Num() > 0)
			{
				--Searches;
				const FVector From = Gates[FMath::RandHelper(Gates.Num())];
				if (SendOff(P, From, false))
				{
					Actor->SetActorLocation(FVector(From.X, From.Y, GroundAt(From) + 88.f));
					Actor->SetActorRotation(P.Path.DirectionAt(0.f).Rotation());
					Actor->SetActorHiddenInGame(false);
					++Trips;
				}
				else
				{
					P.Timer = 1.f;
				}
			}
			continue;
		}
		if (P.State == EState::Stand)
		{
			P.Timer -= DeltaSeconds;
			if (P.Timer <= 0.f && Searches > 0)
			{
				--Searches;
				if (!SendOff(P, Actor->GetActorLocation() - FVector(0.f, 0.f, 88.f), true)) { P.Timer = FMath::FRandRange(1.f, 4.f); }
			}
			if (P.State == EState::Stand)
			{
				Actor->SetPace(0.f);
				Actor->SetActorRotation(FMath::RInterpConstantTo(Actor->GetActorRotation(), FRotator(0.f, P.Look.Rotation().Yaw, 0.f), DeltaSeconds, 200.f));
				continue;
			}
		}
		// Walking.
		const float Step = P.Pace * DeltaSeconds;
		P.S += Step;
		DistanceWalked += Step;
		if (P.S >= P.Path.Length)
		{
			if (P.bToGate)
			{
				Actor->SetActorHiddenInGame(true);
				P.State = EState::Away;
				P.Timer = FMath::FRandRange(2.f, 9.f);
				++Trips;
			}
			else
			{
				P.State = EState::Stand;
				P.Timer = FMath::FRandRange(15.f, 75.f);
			}
			continue;
		}
		FVector Spot = P.Path.At(P.S);
		Spot.Z = GroundAt(Spot);
		Actor->SetPace(P.Pace);
		const FVector Face = P.Path.DirectionAt(P.S);
		const FRotator Turned = FMath::RInterpConstantTo(Actor->GetActorRotation(), FRotator(0.f, Face.Rotation().Yaw, 0.f), DeltaSeconds, 300.f);
		Actor->SetActorLocationAndRotation(Spot + FVector(0.f, 0.f, 88.f), Turned);
	}
}
