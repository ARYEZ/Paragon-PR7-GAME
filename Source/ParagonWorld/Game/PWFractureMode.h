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

private:
	void UpdateFracture();
	bool BuildZone();
	bool bZoneReady = false;
	FTimerHandle FractureTimer;
	TWeakObjectPtr<UStaticMeshComponent> Debris;
	double NextGateTime = 0.0;
};
