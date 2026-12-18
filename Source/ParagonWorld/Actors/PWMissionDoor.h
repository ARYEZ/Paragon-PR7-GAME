#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PWMissionDoor.generated.h"

class UPointLightComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;

/**
 * A lit doorway. In the city it is the way in to a mission that plays inside a building; inside, it is the way
 * back out. Walk up and press E. It is only a marker: the game mode moves the hero.
 */
UCLASS()
class PARAGONWORLD_API APWMissionDoor : public AActor
{
	GENERATED_BODY()

public:
	APWMissionDoor();

	virtual void Tick(float DeltaSeconds) override;

	/** The door stands with its back to a wall: the actor's forward is the way out of the wall. */
	void Setup(const FString& InPlace, bool bInExit);
	const FString& GetPlaceName() const { return PlaceName; }
	bool IsExit() const { return bExit; }
	/** Dim while the inside is still being got ready. */
	void SetOpen(bool bInOpen);
	bool IsOpen() const { return bOpen; }

	bool IsInRange(const AActor* Other) const;
	/** Where someone who has just come through stands (feet on the ground), looking away from the door. */
	FVector GetStandPoint() const { return GetActorLocation() + GetActorForwardVector() * 140.f; }
	FRotator GetStandRotation() const { return FRotator(0.f, GetActorRotation().Yaw, 0.f); }

protected:
	UStaticMeshComponent* AddPart(const TCHAR* Name, const FVector& Centre, const FVector& Size);

	UPROPERTY(VisibleAnywhere, Category = "Door") TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, Category = "Door") TObjectPtr<UStaticMeshComponent> Panel;
	UPROPERTY(VisibleAnywhere, Category = "Door") TObjectPtr<UPointLightComponent> Light;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Frame;

	UPROPERTY(EditAnywhere, Category = "Door") float InteractRange = 330.f;

	FString PlaceName;
	bool bExit = false;
	bool bOpen = true;
	float Age = 0.f;
	float BaseLight = 5000.f;
};
