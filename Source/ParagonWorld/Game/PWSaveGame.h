#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Game/PWMastery.h"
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
	UPROPERTY() int32 XPDebt = 0;
	UPROPERTY() int32 MissionsCompleted = 0;
	UPROPERTY() int32 Influence = 0;
	UPROPERTY() int32 TravelChoice = 0;
	UPROPERTY() int32 Costume = 0;
	UPROPERTY() int32 Notoriety = 0;
	UPROPERTY() int32 Archetype = 0;
	UPROPERTY() int32 Title = 0;
	UPROPERTY() int32 TipsSeen = 0;
	UPROPERTY() int32 FreeEnhancements = 0;
	UPROPERTY() int32 Defeats = 0;
	UPROPERTY() int32 BossDefeats = 0;
	UPROPERTY() int32 Badges = 0;
	UPROPERTY() int32 Places = 0;
	UPROPERTY() uint8 TempPower = 0;
	UPROPERTY() int32 TempCharges = 0;
	UPROPERTY() int32 MonsterDefeats = 0;
	UPROPERTY() int32 BombMissions = 0;
	UPROPERTY() int32 VillainsTurned = 0;
	UPROPERTY() int32 Rescues = 0;
	UPROPERTY() int32 RobberiesFoiled = 0;
	UPROPERTY() int32 PatrolXP = 0;
	UPROPERTY() TArray<FString> Journal;
	UPROPERTY() int32 StoryArcParts = 0;
	UPROPERTY() int32 RiftArcParts = 0;
	/** When the hero was last saved (UTC, Unix seconds): time away earns Patrol XP. */
	UPROPERTY() int64 LastPlayedUnix = 0;
	UPROPERTY() int32 HollowDefeats = 0;
	UPROPERTY() int32 FamiliarDefeats = 0;
	UPROPERTY() TArray<uint8> Inspirations;
	/** Parallel arrays: power class name, and its slotted enhancements as digits ("012"). */
	UPROPERTY() TArray<FString> EnhancedPowers;
	UPROPERTY() TArray<FString> EnhancementSlots;
	/** The zone the hero last arrived in, and the spot there. None means the city (every save from before zones). */
	UPROPERTY() FName ZoneId;
	UPROPERTY() FName ArrivalAnchor;
	UPROPERTY() FName LastStation;
	/** The outdoor door the hero went in by, while they are inside: a hero saved inside comes back at that door. */
	UPROPERTY() FName DoorZone;
	UPROPERTY() FName DoorAnchor;
	UPROPERTY() FName DoorMission;
	UPROPERTY() FVector DoorSpot = FVector::ZeroVector;

	/** What the hero has decided in the written stories (the Infinite Archive: "XEN.IA.rescue" is "Hand"). A save from before has none. */
	UPROPERTY() TMap<FName, FString> StoryFacts;

	/** Zone Mastery: what the hero has seen, read, visited and finished in each zone. A save from before has none. */
	UPROPERTY() FPWMasteryState Mastery;
};
