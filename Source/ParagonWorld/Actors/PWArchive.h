#pragma once

#include "CoreMinimal.h"
#include "Actors/PWInterior.h"
#include "PWArchive.generated.h"

class APWEnemySpawnGroup;
class APWGameMode;
class APWPedestrian;
class APWPlayerCharacter;
class UStaticMeshComponent;

/** Something in the Archive the hero can use: a rail to catch, a bench to guard, a lift. */
struct FPWStoryProp
{
	FName Id;
	/** What using it sends to the story ("use:Rail"). Several props can send the same thing. */
	FName Event;
	FString Prompt;
	FVector Where = FVector::ZeroVector;
	float Range = 420.f;
	/** Usable in any part of the story (the lifts out). */
	bool bAlways = false;
	bool bOn = false;
	TWeakObjectPtr<UStaticMeshComponent> Marker;
};

/**
 * The Infinite Archive: Xenolith's story inside the Survey lander (Codex's bible, campaign X5). Unlike the other
 * insides it is not a bought map: its rooms are built here, to the bible's ground plan, so that the story can be
 * staged on known ground. It also runs that story: who speaks, what the hero is asked to do, which way they chose.
 *
 * Built so far: R1 Customs, and the first bend of R2 with the rain case that answers. Story so far: IA01 and the
 * opening of IA02, to the first reply (checkpoint CP2A).
 */
UCLASS()
class PARAGONWORLD_API APWArchive : public APWInterior
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Starts the story where the saved hero left it (or at the quay), and takes the hero in when the rooms are ready. */
	void Board(APWPlayerCharacter* Player, const FVector& InQuay);
	bool IsBoarding() const { return bBoarding; }

	/** The hero pressed the use key: true when something of the story took it. */
	bool TryInteract(APWPlayerCharacter* Player);
	const FPWStoryProp* FindPropInRange(const AActor* Who) const;
	const TArray<FPWStoryProp>& GetProps() const { return Props; }

	/** What is being said now (false: nothing). */
	bool GetCaption(FString& OutWho, FString& OutText) const;
	const FString& GetGoal() const { return Goal; }

	// --- The story's state ---
	FName GetNode() const { return Node; }
	FString GetFact(FName Key) const { const FString* Found = Facts.Find(Key); return Found ? *Found : FString(); }
	/** Something happened in the world ("use:Rail", "clear:Patrol", "arrive"): takes the way out of the node that waits for it. */
	bool Fire(FName Event);
	/** For tests and for a hero who comes back: puts the story at a node and sets the rooms up for it. */
	void GoTo(FName NodeId);
	static int32 GetNumNodes();
	static int32 GetNumLines();

	// --- For the self-test ---
	int32 GetNumPeople() const { return People.Num(); }
	const TMap<FString, TWeakObjectPtr<APWPedestrian>>& GetNamed() const { return Named; }
	int32 GetNumLamps() const { return Windows.Num(); }
	int32 GetCovered() const { return Covered; }
	/** Which windows of the rain case are dark at this moment of its sweep, as a row of 0s and 1s. */
	FString GetReply(float AtTime) const;
	int32 GetCommits() const { return Commits; }
	bool IsGateOpen() const { return bGateOpen; }
	int32 GetNumDressed() const { return Dressed; }
	bool IsAuditOpen() const { return bAuditOpen; }
	float GetIslandLift() const { return IslandLift; }
	FVector GetCalfPlace() const { return CalfAt; }
	static FVector GetGardenCorner();
	static FVector GetAcquisitionsCorner();
	static FVector GetEngineCorner();
	int32 GetNumLumeWindows() const { return LumeWindows.Num(); }
	/** Where Lume's corner is, in the Archive's own measure: the town is a second room beside the gallery. */
	static FVector GetLumeCorner();
	int32 GetNumOutdoorsHidden() const { return bOutdoorsHidden ? Outdoors.Num() : 0; }
	const APWEnemySpawnGroup* GetCrew() const { return Crew.Get(); }
	FVector GetRoomPoint(const FVector& Local) const { return GetActorTransform().TransformPosition(Local); }

protected:
	virtual void BuildBare() override;

	void BuildCustoms();
	void BuildGalleryBend();
	void BuildGalleryDeep();
	void BuildLume();
	/** Pieces from the bought packs over the plain rooms: looks only, nothing the story or the floor depends on. */
	void DressGallery();
	void DressCustoms();
	void DressStory();
	/** Stop drawing the plain block at this spot once a pack piece stands in for it; it still blocks the way. */
	void HidePlain(const FVector& Centre);
	void DressLume();
	void DressAcquisitions();
	void DressEngine();
	UStaticMeshComponent* Dress(const TCHAR* Path, const FVector& Where, float Yaw, const FVector& Scale);
	int32 Dressed = 0;
	void BuildGarden();
	void BuildAcquisitions();
	void BuildEngine();
	void ApplyGate();
	/** Moves the hero within the Archive, with a card that says where they now are. */
	void Carry(const FVector& Local, float Yaw, const TCHAR* Title, const TCHAR* Under);
	void PlaceForNode();
	UStaticMeshComponent* AddPiece(const TCHAR* Path, const FVector& Where, float Yaw, float Scale);
	UStaticMeshComponent* Glow(const FVector& Centre, const FVector& Size, const FLinearColor& Colour);
	void AddLamp(const FVector& Where, const FLinearColor& Colour, float Strength, float Reach, bool bShadows);
	void AddProp(FName Id, const TCHAR* Event, const TCHAR* Prompt, const FVector& Local, bool bAlways = false);
	APWPedestrian* AddPerson(const FString& Name, const FVector& Local, float Yaw, int32 Look);

	void EnterNode();
	void RefreshProps();
	/** Writes what has been decided so far into the saved hero. */
	void Commit();
	void SpawnCrew(const FVector& Local, const TCHAR* Place, int32 Level, const TCHAR* BossName);
	void StandCrewDown();
	void UpdateRainCase(float Now);
	/** A zone's own sun, sky and ground fog reach down here (they belong to its map, not to the city): off while aboard. */
	void HideOutdoors(bool bHide);
	UPROPERTY(Transient) TArray<TObjectPtr<USceneComponent>> Outdoors;
	bool bOutdoorsHidden = false;
	/** A soft light that walks with the hero, so nobody is a black shape against the glass. */
	UPROPERTY(Transient) TObjectPtr<class UPointLightComponent> HeroFill;
	/** The camera's exposure while aboard: fixed, as in the city, whatever the zone's own map does outdoors. */
	UPROPERTY(Transient) TObjectPtr<class APostProcessVolume> Camera;
	bool IsDark(int32 Row, int32 Column, float AtTime) const;

	TArray<FPWStoryProp> Props;
	TMap<FName, FString> Facts;
	FName Node;
	FString Goal;
	int32 Line = 0;
	float LineTime = 0.f;
	float NodeTime = 0.f;
	bool bLinesDone = false;
	int32 Commits = 0;

	bool bBoarding = false;
	FVector Quay = FVector::ZeroVector;
	TWeakObjectPtr<APWPlayerCharacter> Hero;

	UPROPERTY(Transient) TArray<TObjectPtr<APWPedestrian>> People;
	TMap<FString, TWeakObjectPtr<APWPedestrian>> Named;
	TWeakObjectPtr<APWEnemySpawnGroup> Crew;
	FName CrewEvent;
	float CrewTime = 0.f;

	/** The cradle that carries Bo off, and the door of the white collar. */
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Cradle;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Collar;
	float CradleX = 0.f;
	bool bCradleRuns = false;
	bool bHingeLeft = false, bHingeRight = false, bPanOne = false, bPanTwo = false;
	/** The dispatch gate of the gallery, and the things with two halves further in. */
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Gate;
	bool bGateOpen = false, bPostOne = false, bPostTwo = false, bGateSteps = false, bGateRoof = false, bAnchorOne = false, bAnchorTwo = false;
	/** The same windows as the rain case's, at full size in Lume. They go dark together. */
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> LumeWindows;
	/** The garden: the island that stands up when the hero finds it, and the calf that follows. */
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> IslandParts;
	TArray<FVector> IslandBase;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Calf;
	FVector CalfAt = FVector::ZeroVector, CalfTarget = FVector::ZeroVector;
	float IslandLift = 0.f;
	bool bIslandUp = false;
	int32 ShadeStep = 0;
	bool bSluiceOne = false, bSluiceTwo = false;
	/** Acquisitions' records shutter; the engine's pins, culture and paired release. */
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Shutter5;
	bool bAuditOpen = false, bPinOne = false, bPinTwo = false, bCulture = false, bPaired = false;

	/** The rain case's windows, three rows of eight, and which one the hero has covered (-1: none). */
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Windows;
	int32 Covered = -1;
};
