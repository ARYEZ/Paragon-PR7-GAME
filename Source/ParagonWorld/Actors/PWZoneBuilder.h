#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Game/PWZones.h"
#include "PWZoneBuilder.generated.h"

class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInterface;
class APostProcessVolume;

/**
 * Builds an outdoor zone by code on an empty map and hands the game its marked spots.
 * A zone made this way needs nothing saved in the repository, and can check for its packs before it builds.
 */
UCLASS()
class APWZoneBuilder : public AActor
{
	GENERATED_BODY()

public:
	APWZoneBuilder();

	/** Lays the place out. Returns false when something it cannot do without is missing. */
	virtual bool Build(const FPWZoneDef& Def);

	/** Called every second once the zone is up, until it answers true: for spots that can only be found when the ground has been worked out for walking. */
	virtual bool Settle(const FPWZoneDef& Def, float Waited) { return true; }

	bool IsBuilt() const { return bBuilt; }
	/** Marks a box of the world as somewhere villains may find their way about. */
	static void AddWalkable(UWorld* World, const FVector& Centre, const FVector& HalfSize);
	/** Off while the hero is behind a mission door, whose rooms are lit for the project's fixed exposure. */
	void SetOutdoors(bool bOutdoors);
	const TArray<FPWZoneAnchor>& GetAnchors() const { return Anchors; }

protected:
	/** A plain box, feet-first sizes in centimetres. Solid ones stop heroes and villains and can be walked on. */
	UStaticMeshComponent* Block(const FVector& Centre, const FVector& Size, const FLinearColor& Colour, bool bSolid = true);
	void Mark(FName AnchorId, EPWAnchorKind Kind, const FVector& Feet, float Yaw, FName Tag = NAME_None, const FString& Label = FString());
	/** Where villains may find their way about. */
	void Walkable(const FVector& Centre, const FVector& HalfSize);
	/** Sun, sky and haze for a zone with none of its own. */
	void Daylight(const FRotator& SunAngle, float SunStrength, const FLinearColor& SunColour);
	// Lets the picture's brightness follow what is in view. Daylight() does this itself.
	void OpenExposure();
	void Lamp(const FVector& Where, const FLinearColor& Colour, float Strength, float Reach);

	TArray<FPWZoneAnchor> Anchors;
	bool bBuilt = false;
	TWeakObjectPtr<APostProcessVolume> OutdoorGrade;
	/** Sun, sky and haze: an open-air haze is a solid wall of fog a hundred metres underground. */
	TArray<TWeakObjectPtr<USceneComponent>> OutdoorAir;

	UPROPERTY()
	TObjectPtr<UStaticMesh> Cube;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Plain;
};

/** Kestrel Junction: a walled goods yard at the end of the line, made of plain shapes. */
UCLASS()
class APWZoneJunction : public APWZoneBuilder
{
	GENERATED_BODY()

public:
	virtual bool Build(const FPWZoneDef& Def) override;
};

/**
 * A zone that is a pack's own level, opened as it is. Nothing is placed by hand: the hero arrives where the level's
 * own start point is, and the gang corners and the contact are found on ground villains can walk to.
 */
UCLASS()
class APWZoneMapBuilder : public APWZoneBuilder
{
	GENERATED_BODY()

public:
	virtual bool Build(const FPWZoneDef& Def) override;
	virtual bool Settle(const FPWZoneDef& Def, float Waited) override;

private:
	bool GroundUnder(const FVector& Near, FVector& OutFeet) const;

	FVector Arrival = FVector::ZeroVector;
	float ArrivalYaw = 0.f;
};

/** A stop on the line: stand at it and press E to travel to where it leads. */
UCLASS()
class APWTransitStop : public AActor
{
	GENERATED_BODY()

public:
	APWTransitStop();

	void Setup(FName InAnchor, FName InToZone, FName InToAnchor);
	bool IsInRange(const AActor* Player) const;
	FName GetAnchorId() const { return AnchorId; }
	FName GetToZone() const { return ToZone; }
	FName GetToAnchor() const { return ToAnchor; }
	FString GetDestinationName() const;

private:
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Post;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Sign;

	FName AnchorId;
	FName ToZone;
	FName ToAnchor;
};
