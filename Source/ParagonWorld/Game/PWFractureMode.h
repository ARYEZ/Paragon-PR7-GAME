#pragma once

#include "CoreMinimal.h"
#include "Game/PWGameMode.h"
#include "PWFractureMode.generated.h"

class UStaticMeshComponent;
class USoundWave;
class UAudioComponent;

UCLASS()
class APWFractureMode : public APWGameMode
{
	GENERATED_BODY()

public:
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	bool HasOmegaTour() const;
	bool IsZoneReady() const { return bZoneReady; }

	bool HasV3Layers() const;

	bool IsArcadiaSoundReady() const { return bArcadiaSoundReady; }
	bool IsArcadiaReady() const { return bArcadia && bZoneReady && MallLayerCount == 10; }

	bool HasNativeBlacksite() const { return BlacksiteWing != INDEX_NONE && bZoneReady && BlacksiteFrom.Num() == 12; }

	bool HasModularOmega() const { return ModularPitch > 0. && bZoneReady && BlacksiteFrom.Num() == 24; }
	bool HasOmegaFitout() const { return bOmegaFitout; }
	bool HasOmegaSix() const { return bOmegaSix; }

private:
	bool bOmegaFitout = false;
	bool bOmegaSix = false;
	// The reactor room has a pit one storey down, so falling out of the site is judged lower there.
	bool bOmegaDeep = false;
	double ModularPitch = 0.;
	void StartModularOmega();
	void TrackModularOmega();
	int32 BlacksiteWing = INDEX_NONE;
	FVector BlacksiteEntry = FVector::ZeroVector;
	TArray<FVector> BlacksiteFrom;
	TArray<FVector> BlacksiteTo;
	TArray<FVector> BlacksiteAim;
	void StartBlacksite();
	void SurveyBlacksite();
	void RecallBlacksite();
	void UpdateBlacksite();
	void MoveBlacksiteCamera();
	TArray<TWeakObjectPtr<UStaticMeshComponent>> OmegaParts;
	void* OmegaPipe = nullptr;
	int32 OmegaFrameIndex = 0;
	int32 OmegaSettle = 120;
	int32 OmegaWaitTicks = 0;
	int32 OmegaProof = 0;
	FString OmegaProofDir;
	bool OmegaWaiting = false;
	void StartOmegaTour();
	void StepOmegaTour();
	void WriteOmegaFrame(int32 PixelWidth, int32 PixelHeight, const TArray<FColor>& Pixels);
	void CloseOmegaStream();
	void FinishOmegaTour();
	int32 SiteNumber = 0;
	bool bOmega = false;
	void UpdateOmegaSector(int32 SectorIndex);
	bool LoadSiteLighting(class FMemoryReader& Input);
	bool bArcadia = false;
	int32 MallLayerCount = 0;
	UPROPERTY(Transient)
	TArray<TObjectPtr<USoundWave>> MallSteps;
	TWeakObjectPtr<UAudioComponent> MallPA;
	FVector StepAnchor = FVector::ZeroVector;
	bool bHaveStepAnchor = false;
	bool bProfileMall = false;
	double NextMallReport = 0.;
	int32 LastRoom = INDEX_NONE;
	bool bArcadiaSoundReady = false;
	void StartArcadiaAudio();
	void LightArcadia();
	void UpdateArcadia();
	void UpdateFracture();
	void UpdatePostcards();
	FTimerHandle PostcardTimer;
	TWeakObjectPtr<class ACameraActor> PostcardCamera;
	FString PostcardFolder;
	int32 PostcardStep = 0;
	bool BuildZone();
	bool bZoneReady = false;
	FTimerHandle FractureTimer;
	TWeakObjectPtr<UStaticMeshComponent> Debris;
	TWeakObjectPtr<UStaticMeshComponent> StormBolts;
	TWeakObjectPtr<UStaticMeshComponent> GhostTowers;
	TWeakObjectPtr<UStaticMeshComponent> DriftSlabs;
	TArray<TWeakObjectPtr<UStaticMeshComponent>> ArchitecturalLayers;
	double NextGateTime = 0.0;
};
