#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/PWAssetSettings.h"
#include "PWInterior.generated.h"

class APostProcessVolume;
class ULevelStreamingDynamic;
class UStaticMesh;
class UStaticMeshComponent;

UENUM()
enum class EPWInteriorState : uint8
{
	Idle,
	/** The map is being read from disk. */
	Loading,
	/** The map is in; the paths villains walk on are being worked out. */
	Settling,
	Ready
};

/** A walkable spot inside, and how far it is on foot from the way in. */
USTRUCT()
struct FPWInteriorSpot
{
	GENERATED_BODY()

	FVector Location = FVector::ZeroVector;
	/** -1: cannot be reached from the way in. */
	float Walk = -1.f;
	/** The hero can walk here, but the widest villains cannot find a path here from the way in (a narrow door, a round tunnel). */
	bool bHeroOnly = false;
};

/**
 * The inside of a mission door. A whole map is loaded far below the streets, where nobody in the city can
 * see it, and the hero is moved there through the door. While the hero is inside, the city's sun, sky and
 * fog are switched off and the map's own are switched on, so it looks like a place of its own.
 * The map comes from the asset settings (Interiors). If it is not there, plain rooms are built from blocks.
 */
UCLASS()
class PARAGONWORLD_API APWInterior : public AActor
{
	GENERATED_BODY()

public:
	APWInterior();

	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Starts loading. The map's own origin lands where this actor is. */
	void Open(const FPWInteriorSettings& InDef);

	EPWInteriorState GetState() const { return State; }
	bool IsReady() const { return State == EPWInteriorState::Ready; }
	/** Built from plain blocks because the map was missing. */
	bool IsBare() const { return bBare; }
	const FString& GetPlaceName() const { return Def.Name; }
	const FBox& GetBounds() const { return Bounds; }
	bool Contains(const FVector& Point) const { return Bounds.IsValid && Bounds.ExpandBy(600.f).IsInside(Point); }

	/** Where the hero stands on coming in (feet on the floor) and which way they look. */
	FVector GetEntry() const { return Entry; }
	FRotator GetEntryRotation() const { return EntryRotation; }

	/** Every piece of floor that was found, reachable or not. */
	const TArray<FPWInteriorSpot>& GetFloor() const { return Floor; }
	int32 GetNumReachable() const { return NumReachable; }
	/** A place under an open sky, hung above the city and lit by the city's own sun. */
	bool IsOpenAir() const { return Def.bOpenAir && !bBare; }
	/** How strong the light that goes with the hero is here (0: there is none). */
	float GetFillLight() const;
	/** How strong the light that falls on people only is (0: there is none). */
	float GetKeyLight() const;
	/** How many people that light has been set to fall on so far. */
	int32 GetNumKeyLit() const { return NumKeyLit; }
	void UpdateFill();
	/** The picture grade and the haze of this place: on while the hero is in it. */
	void UpdateMood();
	bool IsMoodOn() const;
	bool IsHazeOn() const;
	UStaticMeshComponent* AddGlow(const FVector& Centre, const FVector& Size, const FLinearColor& Color);
	/** How many of those the hero can walk to but villains cannot path to from the way in. */
	int32 GetNumHeroOnly() const { return NumHeroOnly; }
	/**
	 * Places for encounters: reachable from the way in, with room to stand, at least MinApart from each other
	 * and from the way in. Nearest first on foot; the last one is the deepest point of the map.
	 */
	TArray<FVector> PickSpots(int32 Count, float MinApart, bool bVillainPathOnly = false) const;

	/** Switches between the city's sky and the map's own. */
	void SetHeroInside(bool bInside);
	bool IsHeroInside() const { return bHeroInside; }
	/** How many of the map's sky, sun, fog and picture-grade pieces are switched with the hero. */
	int32 GetNumSkyPieces() const { return SkyPieces.Num() + SkyGrades.Num(); }
	int32 GetNumLamps() const { return NumLamps; }
	int32 GetNumCapturesOff() const { return NumCapturesOff; }
	/** Whether bounced light is being worked out the lighter way (while the hero is in a place under the open sky). */
	bool IsLightTracing() const { return bLightTracing; }
	/** Banners, wall lamps and benches put along this place's bare walls. */
	int32 GetNumDressing() const { return Dressing.Num(); }
	const TArray<FVector>& GetDressing() const { return Dressing; }

	/** Build the plain rooms even when the map is there (tests: this is what a player without the map packs gets). */
	static bool bForceBare;

	/** How deep under the streets the insides are put. */
	static constexpr float Depth = 12000.f;

	/** How high above the streets a place under an open sky is hung. */
	static constexpr float Height = 45000.f;

protected:
	void OnMapIn();
	/** (The Archive builds its own rooms here instead.) */
	virtual void BuildBare();
	UStaticMeshComponent* AddBlock(const FVector& Centre, const FVector& Size, const FLinearColor& Color);
	void FindFloor();
	/** Path length on foot, or -1. */
	float WalkLength(const FVector& From, const FVector& To) const;
	/** Spreads out from the way in as a person on foot would, and marks the floor that reaches. */
	void WalkAsHero();
	/** Hangs our own banners, lamps and benches on bare walls beside the floor that is played on. */
	void DressWalls();
	UStaticMeshComponent* AddProp(const TCHAR* Name, const FTransform& At, const FLinearColor& Color, float Shine, bool bSolid);

	FPWInteriorSettings Def;
	EPWInteriorState State = EPWInteriorState::Idle;
	float StateTime = 0.f;
	bool bBare = false;
	bool bHeroInside = false;

	UPROPERTY(Transient) TObjectPtr<ULevelStreamingDynamic> Streaming;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> BlockMesh;
	UPROPERTY(Transient) TArray<TObjectPtr<USceneComponent>> SkyPieces;
	UPROPERTY(Transient) TArray<TObjectPtr<APostProcessVolume>> SkyGrades;

	FBox Bounds = FBox(ForceInit);
	FVector Entry = FVector::ZeroVector;
	FRotator EntryRotation = FRotator::ZeroRotator;
	TArray<FPWInteriorSpot> Floor;
	int32 NumReachable = 0;

	/** Goes with the hero through rooms that have no lamps of their own. */
	UPROPERTY(Transient) TObjectPtr<class UPointLightComponent> Fill;
	UPROPERTY(Transient) TObjectPtr<APostProcessVolume> Mood;
	UPROPERTY(Transient) TObjectPtr<class UExponentialHeightFogComponent> Haze;
	UPROPERTY(Transient) TObjectPtr<class UPointLightComponent> KeyLamp;
	float KeyTime = 0.f;
	int32 NumKeyLit = 0;
	int32 NumHeroOnly = 0;
	int32 NumLamps = 0;
	int32 NumLampsFreed = 0;
	/** Mirrors and cameras of the map's own that drew the place a second time, switched off. */
	int32 NumCapturesOff = 0;
	void SetLightTracing(bool bLighter);
	bool bLightTracing = false;
	int32 SavedTracing = 1;
	/** Where each piece of wall dressing is (the foot of the wall). */
	TArray<FVector> Dressing;
};
