#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PWPlaque.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;

/**
 * A public plaque on a plinth, or a zone's recovery desk: something to walk up to and read. It only stands there;
 * the game mode opens the reading, and Zone Mastery counts it when the text is really on the screen.
 */
UCLASS()
class APWPlaque : public AActor
{
	GENERATED_BODY()

public:
	APWPlaque();

	/** A plaque of this zone; no plaque id makes it the zone's recovery desk. */
	void Setup(FName InZone, FName InPlaque, const FString& InSite);
	FName GetZone() const { return Zone; }
	FName GetPlaque() const { return Plaque; }
	bool IsDesk() const { return Plaque.IsNone(); }
	const FString& GetSite() const { return Site; }
	/** Where a reader stands. */
	FVector GetFootLocation() const { return GetActorLocation(); }

protected:
	UPROPERTY(VisibleAnywhere, Category = "Plaque") TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, Category = "Plaque") TObjectPtr<UStaticMeshComponent> Plinth;
	UPROPERTY(VisibleAnywhere, Category = "Plaque") TObjectPtr<UStaticMeshComponent> Plate;
	UPROPERTY(VisibleAnywhere, Category = "Plaque") TObjectPtr<UPointLightComponent> Light;

	FName Zone;
	FName Plaque;
	FString Site;
};
