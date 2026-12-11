#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "PWSaveGame.generated.h"

/** Hero progression written to Saved/SaveGames/ParagonHero.sav. */
UCLASS()
class UPWSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY() int32 HeroLevel = 1;
	UPROPERTY() int32 XP = 0;
	UPROPERTY() int32 UnspentPicks = 0;
	/** Hotbar order. */
	UPROPERTY() TArray<FSoftClassPath> Powers;
};
