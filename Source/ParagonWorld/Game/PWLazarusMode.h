#pragma once

#include "CoreMinimal.h"
#include "Game/PWGameMode.h"
#include "PWLazarusMode.generated.h"

class ACameraActor;
class UAudioComponent;

// Standalone, opt-in spatial preview. No mission state or city population.
UCLASS()
class APWLazarusMode : public APWGameMode
{
	GENERATED_BODY()
public:
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	bool IsInstituteReady() const { return bReady; }
	bool HasDressing() const { return Placed == 18 && SickaPlaced > 0 && Effects == 6; }
	bool HasAmbience() const { return Loops.Num() == 4; }
private:
	bool BuildInstitute();
	void Dress();
	void Track();
	void StartTour();
	void StepTour();
	void WriteFrame(int32 Width, int32 Height, const TArray<FColor>& Pixels);
	void CloseStream();
	void FinishTour();

	bool bReady = false;
	int32 Placed = 0;
	int32 SickaPlaced = 0;
	int32 Effects = 0;
	FTimerHandle TrackHandle;
	TArray<TWeakObjectPtr<UAudioComponent>> Loops;
	TWeakObjectPtr<ACameraActor> TourCamera;
	void* PipeHandle = nullptr;
	int32 FrameIndex = 0;
	int32 Settle = 150;
	int32 WaitTicks = 0;
	bool bWaiting = false;
};
