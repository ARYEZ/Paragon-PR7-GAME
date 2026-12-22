#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Characters/PWEnemyCharacter.h"
#include "PWEnemySpawnGroup.generated.h"

class UBillboardComponent;
class APWCharacterBase;

/**
 * Drop one in the level to get a pack of villains that aggro together.
 * Tick "Is Mission Target" + "Spawn Boss" on the one inside the warehouse.
 */
UCLASS()
class APWEnemySpawnGroup : public AActor
{
	GENERATED_BODY()

public:
	APWEnemySpawnGroup();

	UFUNCTION(BlueprintCallable, Category = "Spawn")
	void SpawnGroup();

	void AlertGroup(APWCharacterBase* Target, APWEnemyCharacter* SourceMember);
	void OnMemberDied(APWEnemyCharacter* Member);

	UFUNCTION(BlueprintPure, Category = "Spawn")
	bool IsCleared() const;

	/** The level-authored mission target (until its mission has been done). */
	bool IsMissionTarget() const { return bIsMissionTarget && !bRetired; }

	/** Turns this group into a boss encounter for a generated mission: replaces whoever is here. */
	void BeginMission(int32 Level, const FText& InBossName, EPWFaction InFaction = EPWFaction::Scrap);
	EPWFaction GetFaction() const { return CurrentFaction; }
	/** Mission over: becomes (or goes back to being) an ordinary respawning street group. */
	void Retire();
	APWEnemyCharacter* GetBoss() const;
	/** Adds a giant monster at the group's centre (city event). */
	APWEnemyCharacter* SpawnMonster(int32 Level);
	/** The boss is in trouble: a fresh wave arrives and goes straight for Target. Once per boss. */
	void CallReinforcements(APWCharacterBase* Target);
	/**
	 * An idle street gang that is below the hero's level is swapped for a fresh one at the right level.
	 * Only while the hero is too far away to see it happen, unless bForce.
	 */
	bool CatchUpToHero(bool bForce = false);
	/** A clear spot on the ground in the middle of the group (for mission objects). */
	FVector GetCentreSpot(float HalfHeight) const { return FindSpawnPoint(-1, 1, HalfHeight); }
	bool SpawnsOnMissionStart() const { return bSpawnOnMissionStart; }
	const FText& GetLocationName() const { return LocationName; }
	void SetLocationName(const FText& InName) { LocationName = InName; }
	const FText& GetBossName() const { return BossName; }
	bool HasSpawned() const { return bHasSpawned; }
	const TArray<TWeakObjectPtr<APWEnemyCharacter>>& GetMembers() const { return Members; }

	/** For a hangout placed by code: take the make-up of Template (a street gang placed in the level) under a new place name. Call before FinishSpawning. */
	void SetupFrom(const APWEnemySpawnGroup* Template, const FText& InLocationName);
	/**
	 * For a group inside a mission door: Template's kind of villain, but a smaller crew that stands closer together,
	 * always of one gang, never replaced once defeated, and not spawned until told to. Call before FinishSpawning.
	 */
	void SetupIndoor(const APWEnemySpawnGroup* Template, const FText& InLocationName, EPWFaction InFaction, float InRadius);
	/** A street corner in a zone built by code: one gang, who come back after a while, sent out when the ground is ready. */
	void SetupStreet(const FText& InLocationName, EPWFaction InFaction, float InRadius);
	/** The lowest level this group comes at: a harder part of a zone sets it higher. */
	void SetGroupLevel(int32 Level) { GroupLevel = FMath::Max(1, Level); }
	/**
	 * For a zone of many camps: a gang the hero is far from stands still and costs nothing to move or pose until the hero
	 * comes within two hundred metres. It is still there to be seen.
	 */
	void SetRestsFarOff();
	bool IsResting() const { return bResting; }
	/** Inside a mission door: not part of the city's streets (no street events, no map pin, no hangout missions). */
	bool IsIndoor() const { return bIndoor; }
	/** How many of this gang were stood facing in towards its middle when they were put down. */
	int32 GetNumFacingIn() const { return NumFacingIn; }
	int32 NumFacingIn = 0;
	/** Indoors: how much room there is over the boss's head (cm, floor to ceiling), and the size it was given to fit. */
	float IndoorBossClearance = 0.f;
	float IndoorBossScale = 1.f;

protected:
	virtual void BeginPlay() override;

	FVector FindSpawnPoint(int32 Index, int32 Count, float HalfHeight) const;
	void SpawnOne(EPWEnemyRank Rank, int32 Level, const FVector& Location, const FText& NameOverride);
	int32 GetHeroLevel() const;

	UPROPERTY(VisibleAnywhere, Category = "Spawn")
	TObjectPtr<USceneComponent> Root;

#if WITH_EDITORONLY_DATA
	UPROPERTY(VisibleAnywhere, Category = "Spawn")
	TObjectPtr<UBillboardComponent> Sprite;
#endif

	UPROPERTY(EditAnywhere, Category = "Spawn")
	TSubclassOf<APWEnemyCharacter> EnemyClass;

	UPROPERTY(EditAnywhere, Category = "Spawn", meta = (ClampMin = 0))
	int32 NumMeleeMinions = 3;

	UPROPERTY(EditAnywhere, Category = "Spawn", meta = (ClampMin = 0))
	int32 NumRangedMinions = 2;

	/** Which gang this is when Random Faction is off. */
	UPROPERTY(EditAnywhere, Category = "Spawn")
	EPWFaction Faction = EPWFaction::Scrap;

	/** Each time the group respawns a different gang may have moved in. */
	UPROPERTY(EditAnywhere, Category = "Spawn")
	bool bRandomFaction = true;

	/** Tougher minions. One more is added automatically once the group is level 3 or higher. */
	UPROPERTY(EditAnywhere, Category = "Spawn", meta = (ClampMin = 0))
	int32 NumLieutenants = 0;

	UPROPERTY(EditAnywhere, Category = "Spawn")
	bool bSpawnBoss = false;

	UPROPERTY(EditAnywhere, Category = "Spawn", meta = (EditCondition = "bSpawnBoss"))
	FText BossName;

	/** Minimum level. Groups spawn at the hero's level when that is higher. */
	UPROPERTY(EditAnywhere, Category = "Spawn", meta = (ClampMin = 1))
	int32 GroupLevel = 1;

	UPROPERTY(EditAnywhere, Category = "Spawn")
	float SpawnRadius = 450.f;

	/** Spawn as soon as the level starts. Turn off for mission-only groups. */
	UPROPERTY(EditAnywhere, Category = "Spawn")
	bool bSpawnOnBeginPlay = true;

	/** Spawn when the contact hands out the mission. */
	UPROPERTY(EditAnywhere, Category = "Mission")
	bool bSpawnOnMissionStart = false;

	/** Killing this group's boss completes the mission objective. */
	UPROPERTY(EditAnywhere, Category = "Mission")
	bool bIsMissionTarget = false;

	/** Used in mission text, e.g. "Defeat Kragmaw in the warehouse". */
	UPROPERTY(EditAnywhere, Category = "Mission")
	FText LocationName;

	/** Re-spawn this long after the group is wiped (0 = never). Ignored for mission targets. */
	UPROPERTY(EditAnywhere, Category = "Spawn")
	float RespawnDelay = 60.f;

	UPROPERTY(VisibleInstanceOnly, Category = "Spawn")
	TArray<TWeakObjectPtr<APWEnemyCharacter>> Members;

	bool bHasSpawned = false;
	bool bRetired = false;
	bool bIndoor = false;
	EPWFaction CurrentFaction = EPWFaction::Scrap;
	EPWFaction MissionFaction = EPWFaction::Scrap;
	bool bMissionBoss = false;
	int32 MissionLevel = 0;
	FText MissionBossName;
	FTimerHandle RespawnTimer;
	FTimerHandle CatchUpTimer;
	void CatchUpTick();
	FTimerHandle RestTimer;
	void RestTick();
	bool bRestsFarOff = false;
	bool bResting = false;
};
