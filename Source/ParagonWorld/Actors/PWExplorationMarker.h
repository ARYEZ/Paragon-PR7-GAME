#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PWExplorationMarker.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;

/**
 * A pillar of light marking a place worth finding (a rooftop, a far corner of the city).
 * Reaching it earns an exploration badge; the game mode places them when the level starts.
 */
UCLASS()
class APWExplorationMarker : public AActor
{
	GENERATED_BODY()

public:
	APWExplorationMarker();
	virtual void Tick(float DeltaSeconds) override;

	void Setup(int32 InIndex, bool bInRooftop, const FString& InName);
	int32 GetPlaceIndex() const { return PlaceIndex; }
	bool IsRooftop() const { return bRooftop; }
	const FString& GetPlaceName() const { return PlaceName; }
	/** Where a visitor stands: the foot of the pillar. */
	FVector GetFootLocation() const { return GetActorLocation() - FVector(0.f, 0.f, 300.f); }

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Marker") TObjectPtr<UStaticMeshComponent> Mesh;
	UPROPERTY(VisibleAnywhere, Category = "Marker") TObjectPtr<UPointLightComponent> Light;
	UPROPERTY(EditAnywhere, Category = "Marker") float FindRange = 350.f;

	int32 PlaceIndex = 0;
	bool bRooftop = false;
	FString PlaceName;
	float Age = 0.f;
};
