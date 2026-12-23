#pragma once

#include "CoreMinimal.h"
#include "Actors/PWStoryStage.h"
#include "PWCrossing.generated.h"

/**
 * "The Last Crossing" (Mercy's Reach, arc A01, written by Codex): the Last Ferry landing at Thornwind Canyon, and
 * what changes there as the story goes. The story itself is data (Docs/Zones/MercysReach/LastCrossing/Data) played by
 * the stage this is built on; here are only the river, the buildings, where each scene stands and who waits there.
 *
 * The rooms the script names (dispatch booth, ice plant, diner, studio) are not built as insides: each scene uses the
 * outdoor fallback the script itself lists for it.
 */
UCLASS()
class PARAGONWORLD_API APWCrossing : public APWStoryStage
{
	GENERATED_BODY()

public:
	/** Where the arc's data is kept. */
	static FString DataDir();
	bool IsWreckShown() const;
	bool IsRampShut() const;
	FVector GetOrigin() const { return Origin; }

protected:
	virtual bool BuildSet() override;
	virtual void OnNode(FName NodeId, bool bFresh) override;
	virtual void OnCut(FName Sequence, int32 Cut) override;
	virtual FName ResolveAnchor(FName Anchor) const override;
	virtual bool StageShot(FName Sequence, int32 Cut, FVector& Eye, FVector& Aim) const override;
	virtual bool IsCueDue(const FPWArcAmbient& Cue, const AActor* Hero) const override;

private:
	FVector At(float X, float Y, float Z = 0.f) const;
	bool FindRoom();
	/** How far the story has come: the mission the hero is in (0 to 5), 6 when it is over. */
	int32 Chapter() const;

	FVector Origin = FVector::ZeroVector;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Wreck;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> FarFerry;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Float;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> BentRail;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Barricade;
};
