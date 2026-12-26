#pragma once

#include "CoreMinimal.h"
#include "Templates/Function.h"
#include "GameFramework/Actor.h"
#include "Game/PWZones.h"
#include "PWZoneBuilder.generated.h"

class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInterface;
class APostProcessVolume;
class UPrimitiveComponent;

/** What a piece of a zone built by code is made of. The patterns are drawn by Tools/make_zone_materials.py. */
enum class EPWSurface : uint8
{
	Plain,
	Slabs,
	Brick,
	Sheet,
	Planks,
	Gravel,
	Steel,
	Slates,
	Windows
};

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
	/** How many shapes the zone was built from, and whether they have their brick and steel or only flat paint. */
	int32 GetPieceCount() const { return Pieces; }
	bool HasSurface() const { return Surface != nullptr; }
	/** True for a zone that is one building with a roof over all of it. */
	bool IsUnderRoof() const { return bUnderRoof; }
	/** How many lit rings lead out of a zone whose lines are portals, not platforms. None for any other zone. */
	int32 GetPortalCount() const { return Portals; }
	/** How many arrival spots are a disc of light under a beam. */
	int32 GetArrivalLightCount() const { return ArrivalLights; }
	/** Where the people of a safe zone stand about. */
	const TArray<FVector>& GetGatherings() const { return Gatherings; }
	float GetRoofHeight() const { return RoofHeight; }
	/** How many flat pieces our own water is laid in. */
	int32 GetWaterPieceCount() const { return WaterPieces; }

protected:
	/** A plain box, feet-first sizes in centimetres. Solid ones stop heroes and villains and can be walked on. */
	UStaticMeshComponent* Block(const FVector& Centre, const FVector& Size, const FLinearColor& Colour, bool bSolid = true);
	/** Any shape, turned any way, made of a surface. Sizes are in centimetres for the engine's one-metre shapes. */
	UStaticMeshComponent* Piece(UStaticMesh* Shape, const FVector& Centre, const FVector& Size, const FRotator& Turn, const FLinearColor& Colour, EPWSurface Kind, bool bSolid = true, float Glow = 0.f);
	UStaticMeshComponent* Box(const FVector& Centre, const FVector& Size, const FLinearColor& Colour, EPWSurface Kind, bool bSolid = true, float Glow = 0.f);
	/** Many of one shape in a line, drawn together: sleepers, piers. Nothing can bump into them. */
	void Row(UStaticMesh* Shape, const FVector& First, const FVector& Step, int32 Count, const FVector& Size, const FLinearColor& Colour, EPWSurface Kind);
	void Paint(UPrimitiveComponent* Part, const FLinearColor& Colour, EPWSurface Kind, float Glow);
	/** Many of a pack's own piece, wearing the pack's own materials. Nothing can bump into them: see Solid(). */
	class UInstancedStaticMeshComponent* Kit(UStaticMesh* Shape);
	/** One of a pack's own pieces, wearing the pack's own materials, to be looked at only. */
	void Stand(UStaticMesh* Shape, const FTransform& Where);
	/** One of a pack's own pieces to walk in and be stopped by, using its own shape when it brings no simpler one. */
	void StandSolid(UStaticMesh* Shape, const FTransform& Where);
	/** How high the floor is at a place, looking down from a height. */
	float FloorAt(float X, float Y, float From = 1200.f) const;
	/** Something to stand on or be stopped by that is not drawn. A roof is not counted as one by a search for open street. */
	void Solid(const FVector& Centre, const FVector& Size, bool bRoof = false);
	void Mark(FName AnchorId, EPWAnchorKind Kind, const FVector& Feet, float Yaw, FName Tag = NAME_None, const FString& Label = FString());
	/** Where villains may find their way about. */
	void Walkable(const FVector& Centre, const FVector& HalfSize);
	/** Sun, sky and haze for a zone with none of its own. */
	void Daylight(const FRotator& SunAngle, float SunStrength, const FLinearColor& SunColour);
	// Lets the picture's brightness follow what is in view. Daylight() does this itself.
	void OpenExposure(float Bias = 0.f);
	void Lamp(const FVector& Where, const FLinearColor& Colour, float Strength, float Reach);
	/**
	 * Our own water (Tools/make_water_material.py), laid along a line. Line holds the middle of the water and, as Z, half
	 * its width there: below nought closes an end. Flow is in centimetres a second towards the line's end, and Chop is how
	 * rough it is (1 for a river). Nobody stands on it. False, with nothing laid, when the material has not been made.
	 */
	bool Ribbon(const TArray<FVector>& Line, float Top, float Flow, float Chop);

	TArray<FPWZoneAnchor> Anchors;
	TArray<FVector> Gatherings;
	bool bBuilt = false;
	TWeakObjectPtr<APostProcessVolume> OutdoorGrade;
	/** Sun, sky and haze: an open-air haze is a solid wall of fog a hundred metres underground. */
	TArray<TWeakObjectPtr<USceneComponent>> OutdoorAir;

	UPROPERTY()
	TObjectPtr<UStaticMesh> Cube;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Plain;
	UPROPERTY()
	TObjectPtr<UStaticMesh> Cylinder;
	UPROPERTY()
	TObjectPtr<UStaticMesh> Cone;
	UPROPERTY()
	TObjectPtr<UStaticMesh> Ball;
	/** Our own brick, concrete and steel. Without it everything is flat paint, as it was first built. */
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Surface;
	int32 Pieces = 0;
	bool bUnderRoof = false;
	int32 Portals = 0;
	int32 ArrivalLights = 0;
	int32 WaterPieces = 0;
	float RoofHeight = 0.f;
};

/**
 * Kestrel Junction, where the lines meet. With the sun temple kit installed it is a round hall whose rings are portals
 * to the other zones; with only the modular sci-fi kit, a roofed terminal built from that kit's floors, walls and
 * ceilings; with neither, a walled goods yard made of the engine's plain shapes and our own surfaces.
 */
UCLASS()
class APWZoneJunction : public APWZoneBuilder
{
	GENERATED_BODY()

public:
	virtual bool Build(const FPWZoneDef& Def) override;

private:
	bool BuildRotunda(const FPWZoneDef& Def);
	void Portal(const FVector& Centre, const FVector& Facing, float Radius, const FLinearColor& Tint, const FString& Name);
	bool BuildTerminal(const FPWZoneDef& Def);
	void BuildYard(const FPWZoneDef& Def);
	void Track(float Y, float FromX, float ToX);
	void Wagon(const FVector& At, int32 Sort, const FLinearColor& Colour);
	void YardLamp(const FVector& Foot);
	void Backdrop();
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

protected:
	bool GroundUnder(const FVector& Near, FVector& OutFeet) const;
	/** For a level with no start point whose middle is empty air: a street where the small things stand thickest. */
	bool StartAmongDetail();

	FVector Arrival = FVector::ZeroVector;
	float ArrivalYaw = 0.f;
	/** Where the gang corners are looked for round, when that is not the arrival spot. */
	FVector CampsRound = FVector::ZeroVector;
};

/**
 * Mercy's Reach (zone id Canyon; Thornwind Canyon is its neighbourhood at the gate): the canyon pack's own level, which is a rock massif standing on a flat floor two kilometres
 * square, with country of our own laid out on that floor from the pack's cliffs, stones and palms: a rim of cliffs
 * round the whole floor, a field of tall buttes, a winding box canyon, a palm oasis, and a camp or three in each.
 * Each part is a neighbourhood with a name and a level its camps start at.
 */
UCLASS()
class APWZoneCanyon : public APWZoneMapBuilder
{
	GENERATED_BODY()

public:
	virtual bool Build(const FPWZoneDef& Def) override;
	/** How many rocks and how many plants were stood, for the self-test. */
	int32 GetRockCount() const { return Rocks; }
	int32 GetPlantCount() const { return Plants; }
	int32 GetTrailStoneCount() const { return TrailStones; }
	int32 GetCairnCount() const { return Cairns; }
	/** What was built from the camp, village and windmill packs (none of it without them). */
	int32 GetTentCount() const { return Tents; }
	int32 GetHouseCount() const { return Houses; }
	int32 GetMillCount() const { return Mills; }
	int32 GetPoolCount() const { return Pools; }
	int32 GetMountainCount() const { return Mountains; }
	/** What stands in the districts built round Thornwind Canyon (PWZoneReach.cpp). */
	int32 GetDistrictPieceCount() const { return DistrictPieces; }
	int32 GetParkedCarCount() const { return ParkedCars; }
	int32 GetDamCount() const { return Dams; }
	int32 GetHomesteadCount() const { return Homesteads; }
	/** Ground a district is built on, which loose rock keeps off. */
	static bool IsBuiltOn(float X, float Y, float Margin);

private:
	void Dress();
	int32 Rocks = 0;
	int32 Plants = 0;
	int32 TrailStones = 0;
	int32 Cairns = 0;
	int32 Tents = 0;
	int32 Houses = 0;
	int32 Mills = 0;
	int32 Pools = 0;
	int32 Mountains = 0;
	/** Taken says whether a spot, with that much room round it, is a camp's, a trail's or a built place's already. */
	void Districts(TFunctionRef<bool(float X, float Y, float Room)> Taken);
	int32 DistrictPieces = 0;
	int32 ParkedCars = 0;
	int32 Dams = 0;
	int32 Homesteads = 0;
};

/**
 * Xenolith: a world that is not ours. The monolith pack's own level is one megastructure on a plain of blue dunes half
 * a kilometre across; round it, on those dunes, country of our own is laid out from the pack's monoliths, pillars,
 * walls and machines. Each part is a neighbourhood with a name, and its camps are harder the farther it is from the gate.
 */
UCLASS()
class APWZoneXenolith : public APWZoneMapBuilder
{
	GENERATED_BODY()

public:
	virtual bool Build(const FPWZoneDef& Def) override;
	/** What was stood, for the self-test. */
	int32 GetMonolithCount() const { return Monoliths; }
	int32 GetRuinCount() const { return Ruins; }
	int32 GetBoulderCount() const { return Boulders; }
	int32 GetMachineCount() const { return Machines; }
	int32 GetBeamCount() const { return Beams; }
	/** From other packs, and none of it there without them: living growths, the survey outpost's gear, and pools. */
	int32 GetGrowthCount() const { return Growths; }
	int32 GetOutpostCount() const { return Outpost; }
	int32 GetPoolCount() const { return Pools; }
	/** Lichen and fans, and the orchard's trees. */
	int32 GetPlantCount() const { return Plants; }
	int32 GetOrchardCount() const { return Orchard; }

private:
	void Dress();
	int32 Monoliths = 0;
	int32 Ruins = 0;
	int32 Boulders = 0;
	int32 Machines = 0;
	int32 Beams = 0;
	int32 Growths = 0;
	int32 Outpost = 0;
	int32 Pools = 0;
	int32 Plants = 0;
	int32 Orchard = 0;
};

/** A stop on the line: stand at it and press E to travel to where it leads. */
UCLASS()
class APWTransitStop : public AActor
{
	GENERATED_BODY()

public:
	APWTransitStop();

	void Setup(FName InAnchor, FName InToZone, FName InToAnchor);
	/** For a stop that is a portal in the wall: nothing of its own is drawn or stood. */
	void SetBare();
	/**
	 * For a stop that leads to the junction: a ring of the junction's stone with the portal's light in it, behind a
	 * round dais under beams of light, with a wall of rising light and mist about it. False (and the plain post stays) when the sun temple kit is not installed.
	 */
	bool SetGate(bool bGrand, bool bCentred, float Glow = 1.f);
	float GetGateGlow() const { return GateGlow; }
	/** How high the top of a centred dais stands over the stop, and how wide the dais of this stop is. */
	static constexpr float CentredDaisTop = 40.f;
	float GetDaisRadius() const { return DaisRadius; }
	bool IsGate() const { return bGate; }
	/** True for a gate at full size: there was room behind the arrival spot for the great ring. */
	bool IsGrandGate() const { return bGrandGate; }
	int32 GetMistCount() const { return MistCount; }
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
	bool bGate = false;
	bool bGrandGate = false;
	int32 MistCount = 0;
	float GateGlow = 1.f;
	float DaisRadius = 150.f;
};
