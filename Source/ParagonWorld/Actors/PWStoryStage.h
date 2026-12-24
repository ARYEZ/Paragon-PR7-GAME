#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Game/PWStoryArc.h"
#include "PWStoryStage.generated.h"

class ACameraActor;
class APWPedestrian;
class APWPlayerCharacter;
class APWPlayerState;
class UStaticMeshComponent;

/**
 * Plays a story arc (Game/PWStoryArc.h) in the world: where each scene is, who stands there, what is said, what the
 * hero may choose, the clock, the camera scenes, the evidence, and the saved record. It knows nothing of any one story;
 * a story's own place is a subclass that builds the set and names its sites (APWCrossing is the first).
 */
UCLASS()
class PARAGONWORLD_API APWStoryStage : public AActor
{
	GENERATED_BODY()

public:
	APWStoryStage();
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Reads the arc and builds its place. False when the data is missing or wrong, or there is no room for the set. */
	bool Open(const FString& DataDir, const FString& InPrefix);
	/** Puts the story where the saved hero left it. */
	void Restore(const APWPlayerState* PS);

	const FPWStoryArc& GetArc() const { return Arc; }
	const FPWArcState& GetState() const { return State; }
	bool IsReady() const { return Arc.IsLoaded() && Sites.Num() > 0; }
	bool IsStarted() const { return bStarted; }
	/** Has the story come as far as this mission (it is the one in hand, or behind the hero)? The first always has. */
	bool HasReached(FName Mission) const;
	/** Where one of the story's people stands, by the name on their file; zero when they are not on the stage. */
	FVector GetNamedPlace(const FString& Name) const;
	bool IsDone() const { return State.IsDone(); }

	/** The hero pressed the use key: true when the story took it. */
	bool TryInteract(APWPlayerCharacter* Player);
	/** A number key while choices are up: true when it chose one. */
	bool Choose(int32 Index);
	bool ChooseEdge(FName EdgeId);
	/** Ends whatever is being said or shown, leaving the hero at the choices. */
	void SkipLines();

	// --- For the screen ---
	/** Standing where the story begins, before it has: the offer to begin. */
	bool IsOffering(const AActor* Who) const;
	FString GetOfferPrompt() const;
	bool GetCaption(FString& OutWho, FString& OutText) const;
	/** The ways out on offer now (none while lines play, or away from the place). */
	void GetChoices(TArray<FString>& Out) const;
	/** Seconds left on the clock, below zero when none is running. */
	float GetSecondsLeft() const;
	bool IsClockRunning() const { return bClockRunning; }
	bool IsInScene() const { return bInScene; }
	FString GetGoal() const;
	FString GetMissionTitle() const;
	/** Where the story wants the hero next. False when it wants them nowhere. */
	bool GetGoalPlace(FVector& Out) const;
	bool IsAtGoal() const { return bAtGoal; }
	const TMap<FString, TWeakObjectPtr<APWPedestrian>>& GetNamed() const { return Named; }
	/** The named person nearest to someone, within reach (the I key). */
	FString FindNamedNear(const AActor* Who, float Reach) const;
	/** The case file for the journal: what each finished mission established, and the evidence filed. */
	void GetCaseFile(TArray<FString>& OutMissions, TArray<FString>& OutEvidence) const;

	// --- For the self-test ---
	FVector GetSitePlace(FName Key) const;
	int32 GetNumSites() const { return Sites.Num(); }
	int32 GetNumPieces() const { return Pieces; }
	int32 GetScenesPlayed() const { return ScenesPlayed; }
	int32 GetAsidesPlayed() const { return AsidesPlayed; }
	int32 GetSaves() const { return Saves; }
	void SetRemainingForTest(int32 Ms) { State.RemainingMs = Ms; }
	/** Starts again from nothing (the hero's saved record of the arc is replaced at the next save). */
	void ResetForTest();
	const TArray<FString>& GetLoadErrors() const { return LoadErrors; }

protected:
	/** Builds the set and names the sites. False when there is nowhere to put it. */
	virtual bool BuildSet() { return false; }
	/** The story came to a node: move people, change what is seen. */
	virtual void OnNode(FName NodeId, bool bFresh) {}
	/** A scene's camera cut began. */
	virtual void OnCut(FName Sequence, int32 Cut) {}
	/** A place whose site depends on what has happened ("Meeting"). */
	virtual FName ResolveAnchor(FName Anchor) const { return Anchor; }
	/** Where a scene's camera stands and looks, when the story's place has a better idea than the usual three shots. */
	virtual bool StageShot(FName Sequence, int32 Cut, FVector& Eye, FVector& Aim) const { return false; }
	/** Whether a background line's moment has come ("idle_after" at the ice plant). */
	virtual bool IsCueDue(const FPWArcAmbient& Cue, const AActor* Hero) const { return false; }

	void SetSite(FName Key, const FVector& Where);
	APWPedestrian* AddPerson(const FString& CastKey, const FVector& Where, float Yaw, int32 Look);
	void MovePerson(const FString& CastKey, const FVector& Where, float Yaw);
	UStaticMeshComponent* AddPiece(const TCHAR* Path, const FVector& Where, const FRotator& Turn, const FVector& Scale, bool bSolid);
	/** The ground under a point, or the point itself when there is none. */
	FVector OnGround(const FVector& Where) const;
	/** Says a background line once, when nothing else is being said. */
	void Aside(FName LineId);
	/** How long the hero has stood at the present choice (or, before the story, at all). */
	float GetIdle() const { return Idle; }
	bool AreLinesDone() const { return bLinesDone; }

	FPWStoryArc Arc;
	FPWArcState State;
	FString Prefix;
	TMap<FName, FVector> Sites;
	TMap<FString, TWeakObjectPtr<APWPedestrian>> Named;
	TMap<FString, TWeakObjectPtr<APWPedestrian>> ByKey;

private:
	void EnterNode(bool bFresh);
	void Save();
	void BeginScene(const FPWArcSequence& Sequence);
	void EndScene();
	void AimCamera(int32 Cut);
	void TickCues(float DeltaSeconds, const AActor* Hero);
	float LineLength(FName LineId) const;

	TArray<FString> LoadErrors;
	bool bStarted = false;
	bool bAtGoal = false;
	bool bClockRunning = false;
	/** The lines of the node the hero hears, and how far along. */
	TArray<FName> Queue;
	int32 Line = 0;
	float LineTime = 0.f;
	bool bLinesDone = true;
	bool bLinesBegun = false;
	/** A scene is not played again for a hero who comes back to it from a save. */
	bool bSceneWanted = false;
	bool bInScene = false;
	FName Scene;
	int32 ShotNow = -1;
	float SceneTime = 0.f;
	float SceneLength = 0.f;
	UPROPERTY(Transient) TObjectPtr<ACameraActor> Camera;
	/** A background line being said. */
	FName AsideLine;
	float AsideTime = 0.f;
	TSet<FName> AsidesSaid;
	float Idle = 0.f;
	int32 Pieces = 0;
	int32 ScenesPlayed = 0;
	int32 AsidesPlayed = 0;
	int32 Saves = 0;
};
