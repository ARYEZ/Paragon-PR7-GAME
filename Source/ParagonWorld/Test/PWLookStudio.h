#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Core/PWAssetSettings.h"
#include "PWLookStudio.generated.h"

class ACameraActor;
class USkeletalMeshComponent;

/**
 * A photo studio instead of the game: a grey room, soft lights, and characters stood in it one after another to
 * be photographed or timed. It reads a list of jobs (Saved/FirstNation/shots.txt, or -PWShots=file), one per line,
 * tab-separated, each character written exactly as it would be in DefaultGame.ini:
 *   shot <name> <view> <animation> <visual>       one picture; view is body|upper|face|legs|held|at-<bone>, then :yaw, then :pitch
 *   perf <name> <count> <seconds> <animation> <visual>   that many of them moving, and what a frame then costs
 *   set  <cloth|wait|ev> <value>                   for the jobs after it
 * Animation is empty, a path, or idle|move|attack|death|hit, optionally @seconds into it.
 * Start it on an empty map:  /Engine/Maps/Entry?game=/Script/ParagonWorld.PWLookStudio
 * Pictures go to Saved/FirstNation/Shots, and what was counted and timed to Saved/FirstNation/studio_report.txt.
 */
UCLASS()
class APWLookStudio : public AGameModeBase
{
	GENERATED_BODY()

public:
	APWLookStudio();
	virtual void StartPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	struct FJob
	{
		FString Kind;
		FString Name;
		FString View;
		FString Anim;
		int32 Count = 1;
		float Seconds = 0.f;
		FString Visual;
	};

	void BuildRoom();
	void Begin(const FJob& Job);
	AActor* Stand(const FPWCharacterVisual& Visual, const FVector& At, const FString& Anim, bool bMoving, FString& OutNote);
	void Frame(const FJob& Job);
	void Say(const FString& Line);
	void ClearStage();

	TArray<FJob> Jobs;
	int32 JobIndex = -1;
	int32 Step = 0;
	float Clock = 0.f;
	float Wait = 1.2f;
	FString OutDir;
	FString ShotDir;
	FString Report;

	// What a frame costs, summed while a perf job runs.
	int32 Frames = 0;
	double SumFrame = 0.0, SumGame = 0.0, SumRender = 0.0, SumGPU = 0.0, SumDraws = 0.0, SumPrims = 0.0;
	float WorstFrame = 0.f;

	UPROPERTY()
	TArray<TObjectPtr<AActor>> Stage;

	UPROPERTY()
	TObjectPtr<ACameraActor> Camera;

	UPROPERTY()
	TObjectPtr<class APostProcessVolume> Grade;
};
