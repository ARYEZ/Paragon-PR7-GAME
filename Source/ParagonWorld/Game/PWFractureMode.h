#pragma once

#include "CoreMinimal.h"
#include "Game/PWGameMode.h"
#include "PWFractureMode.generated.h"

class UStaticMeshComponent;

UCLASS()
class APWFractureMode : public APWGameMode
{
	GENERATED_BODY()

public:
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void BeginPlay() override;
	bool IsZoneReady() const { return bZoneReady; }

	bool HasV2Layers() const;

private:
	void UpdateFracture();
	bool BuildZone();
	bool bZoneReady = false;
	FTimerHandle FractureTimer;
	TWeakObjectPtr<UStaticMeshComponent> Debris;
	TWeakObjectPtr<UStaticMeshComponent> StormBolts;
	TWeakObjectPtr<UStaticMeshComponent> GhostTowers;
	TWeakObjectPtr<UStaticMeshComponent> DriftSlabs;
	double NextGateTime = 0.0;
};
