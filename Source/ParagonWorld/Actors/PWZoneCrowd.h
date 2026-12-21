#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Actors/PWCityLife.h"
#include "PWZoneCrowd.generated.h"

class APWPedestrian;

/**
 * The people of a safe zone: travellers who stand about in twos and threes, walk from one part of the place to
 * another, leave by one of the lines out and arrive by another. They only show: nobody fights them and they never
 * stand in the hero's way. The same sidewalk people as the city's, from the asset settings (CityLife).
 */
UCLASS()
class PARAGONWORLD_API APWZoneCrowd : public AActor
{
	GENERATED_BODY()

public:
	APWZoneCrowd();
	/** Places are where people gather; gates are where they leave and arrive. */
	void Setup(const TArray<FVector>& InPlaces, const TArray<FVector>& InGates, int32 InCount);
	virtual void Tick(float DeltaSeconds) override;

	// --- For the self-test ---
	int32 GetNumPeople() const { return People.Num(); }
	int32 GetNumWalking() const;
	int32 GetNumPlaces() const { return Places.Num(); }
	float GetDistanceWalked() const { return DistanceWalked; }
	/** How many have left by a line or come in by one. */
	int32 GetTrips() const { return Trips; }

protected:
	enum class EState : uint8 { Stand, Walk, Away };
	struct FPerson
	{
		TWeakObjectPtr<APWPedestrian> Actor;
		FPWCityPath Path;
		float S = 0.f;
		float Pace = 150.f;
		float Timer = 0.f;
		EState State = EState::Stand;
		/** Where they are headed: a place, or a gate when bToGate. */
		int32 Goal = 0;
		bool bToGate = false;
		FVector Look = FVector::ForwardVector;
	};

	/** Puts the people out once the floor can be walked. False while it cannot yet. */
	bool Fill();
	/** Sets somebody walking: to another place, or (when they may leave) to one of the lines out. */
	bool SendOff(FPerson& Person, const FVector& From, bool bMayLeave);
	bool OnFloor(const FVector& Where, FVector& Out) const;
	float GroundAt(const FVector& Where) const;

	TArray<FVector> Places;
	TArray<FVector> Gates;
	TArray<FPerson> People;
	int32 Count = 0;
	bool bFilled = false;
	float Waited = 0.f;
	float FillTimer = 0.f;
	float DistanceWalked = 0.f;
	int32 Trips = 0;
};
