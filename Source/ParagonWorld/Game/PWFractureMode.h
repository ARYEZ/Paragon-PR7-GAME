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
	bool HasOmegaSeven() const { return bOmegaSeven; }
	int32 GetOmegaSevenParts() const { return OmegaSevenParts; }
	bool HasOmegaSix() const { return bOmegaSix; }
	// The reactor hall of the reactor pack, loaded as its own level far under Blacksite Omega and reached by a lift at the sealed door.
	bool HasReactorLevel() const { return bReactorLevel; }
	// Rides the lift down, checks there is floor under the hero, and rides back. For the self-test.
	bool SelfTestLift();
	void SelfTestRide(bool bDown) { RideLift(bDown); }
	FVector GetReactorOrigin() const { return ReactorOrigin; }
	// Villain gangs standing in the rooms of Blacksite Omega, and whether they can find a way from the entrance to the last room.
	int32 CountOmegaVillains() const;
	// The blast door between the long corridor and the reactor hall: shut and solid until opened, then open and passable. For the self-test.
	bool SelfTestBlastDoor();
	int32 GetCorridorSections() const { return CorridorSections; }
	// Wall panels of the great room that the reactor hall and its entrance building stand in.
	int32 GetCavernPanels() const { return CavernPanels; }
	bool OmegaPathReady() const;

private:
	bool bOmegaFitout = false;
	bool bOmegaSix = false;
	bool bOmegaSeven = false;
	int32 OmegaSevenParts = 0;
	// The reactor room has a pit one storey down, so falling out of the site is judged lower there.
	bool bOmegaDeep = false;
	double ModularPitch = 0.;
	bool bReactorLevel = false;
	bool bBelow = false;
	bool bLiftHeld = false;
	float LiftHintAt = -10.f;
	FVector ReactorOrigin = FVector::ZeroVector;
	FVector LiftTop = FVector::ZeroVector;
	FVector LiftBottom = FVector::ZeroVector;
	// The reactor level's own haze and its darker picture, switched on only while the hero is down there.
	TWeakObjectPtr<class UExponentialHeightFogComponent> ReactorMist;
	TWeakObjectPtr<class APostProcessVolume> ReactorGrade;
	void SetReactorAir(bool bDown);
	TWeakObjectPtr<class ASkeletalMeshActor> ReactorDoor;
	TWeakObjectPtr<AActor> ReactorDoorBlock;
	bool bReactorDoorOpen = false;
	int32 CorridorSections = 0;
	int32 CavernPanels = 0;
	FVector ReactorDoorAt = FVector::ZeroVector;
	void OpenReactorDoor();
	TArray<TWeakObjectPtr<class APWEnemySpawnGroup>> OmegaGroups;
	FTimerHandle OmegaGangTimer;
	void StartOmegaVillains();
	void StartReactorLevel();
	void RideLift(bool bDown);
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
