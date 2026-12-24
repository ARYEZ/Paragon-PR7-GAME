#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Characters/PWEnemyCharacter.h"
#include "Game/PWZones.h"
#include "PWGameMode.generated.h"

class APWPlayerCharacter;
class APWEnemyCharacter;
class APWEnemySpawnGroup;
class APWContactNPC;
class APWMissionObject;
class APWExplorationMarker;
class APWPlaque;
class APWStoryStage;
enum class EPWMasteryEvent : uint8;

/** The card on the screen: a plaque's text or a Field File. Zone Mastery counts it once the HUD has really drawn it. */
struct FPWReading
{
	bool bOpen = false;
	bool bFile = false;
	/** Still to be counted when it is shown. */
	bool bCounts = false;
	FName Id;
	FString Title;
	FString Under;
	FString Body;
	FVector Where = FVector::ZeroVector;
	/** A collectible Field File (Game/PWFieldFiles.h): the id its progress is kept under, and what this hero may read of it. */
	FName Record;
	int32 Level = 0;
	TArray<FString> Rows;
	FString Intel;
	FString Sealed;
	FString Signed;
};
struct FPWFieldRecord;
class APWHostage;
class APWInterior;
class APWMissionDoor;
class APWZoneBuilder;
class APWTransitStop;
class APWZoneCrowd;

UENUM(BlueprintType)
enum class EPWMissionState : uint8
{
	NotStarted,
	Active,
	ReturnToContact,
	Complete
};

UENUM(BlueprintType)
enum class EPWMissionType : uint8
{
	/** The level-authored one: defeat the boss of the group ticked "Is Mission Target". */
	Authored,
	/** Generated: a named boss takes over one of the street groups. */
	BossHunt,
	/** Generated: defeat a number of villains anywhere in the city. */
	Sweep,
	/** Generated: find and search glowing crates hidden at several gang hideouts. */
	Recover,
	/** Generated: defuse ticking bombs at several hideouts before the clock runs out. Can be failed. */
	Defuse,
	/** Generated: a gang is holding a citizen. Defeat the captors, free the hostage, walk them back to the contact. */
	Rescue
};

USTRUCT()
struct FPWHudMessage
{
	GENERATED_BODY()

	FString Text;
	FLinearColor Color = FLinearColor::White;
	double ExpireTime = 0.0;
};

/**
 * Single-player rules: XP on kills, respawn on defeat (with XP debt), inspiration drops,
 * and the contact's mission chain: the level-authored boss mission first, then generated
 * boss hunts and street sweeps for as long as the player keeps coming back.
 */
UCLASS()
class APWGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	APWGameMode();

	virtual void BeginPlay() override;

	/** How many character assets (models, animations, animation classes) are held loaded for the session. */
	int32 GetPinnedAssetCount() const { return PinnedAssets.Num(); }

	void OnEnemyKilled(APWEnemyCharacter* Enemy, AActor* Killer);
	void OnPlayerDied(APWPlayerCharacter* Player);
	void TryInteract(APWPlayerCharacter* Player);

	void ShowMessage(const FString& Text, const FLinearColor& Color = FLinearColor::White, float Duration = 4.f);
	const TArray<FPWHudMessage>& GetMessages() const { return Messages; }
	/** Messages that came up while the screen was busy with something else stay as much longer. (Not the ones that start with Except.) */
	void HoldMessages(float Seconds, const FString& Except);

	EPWMissionState GetMissionState() const { return MissionState; }
	EPWMissionType GetMissionType() const { return MissionType; }
	APWEnemySpawnGroup* GetMissionGroup() const { return MissionGroup.Get(); }
	int32 GetSweepTarget() const { return SweepTarget; }
	int32 GetSweepCount() const { return SweepCount; }
	/** Recover and Defuse missions both send the hero to objects in the city. */
	bool IsObjectMission() const { return MissionType == EPWMissionType::Recover || MissionType == EPWMissionType::Defuse; }
	/** Seconds left on a timed mission, 0 when there is no clock running. */
	float GetMissionTimeLeft() const;
	/** True from the moment a mission is failed until the next one is accepted. */
	bool HasMissionFailed() const { return bMissionFailed; }
	/** The clock ran out (also called by the self-test). */
	void ExpireMissionTimer();
	int32 GetRecoverTarget() const { return RecoverTarget; }
	int32 GetRecoverCount() const { return RecoverCount; }
	const TArray<TWeakObjectPtr<APWMissionObject>>& GetMissionObjects() const { return MissionObjects; }
	APWMissionObject* FindObjectInRange(const AActor* Player) const;
	void OnObjectRecovered(APWMissionObject* Object);
	FString GetMissionObjectiveText() const;

	// --- Rescue missions ---
	APWHostage* GetHostage() const { return Hostage.Get(); }
	APWEnemySpawnGroup* GetRescueGroup() const { return RescueGroup.Get(); }
	/** Villains of the gang still standing near the hostage. */
	int32 GetCaptorsLeft() const;
	int32 GetRescuesDone() const { return RescuesDone; }
	/** Drops the current mission with no reward; the contact offers a new one (used by the self-test). */
	void AbandonMission();
	/** A street job off the police band, taken from the journal: no contact needed, pays itself out, half the reward. */
	bool StartPoliceBandJob();
	bool CanStartPoliceBandJob() const;
	bool IsPoliceBandJob() const { return bPoliceBandJob; }
	/** The next mission the contact hands out is a rescue (used by the self-test). */
	bool bForceRescueNext = false;
	/** -1 rolls the dice for enhancement drops; the tests set 0 (always) or 1 (never). */
	static float EnhancementDropRollOverride;

	// --- Story arc: three linked missions from the first contact, offered from the tenth mission on ---
	static const int32 StoryArcLength = 3;
	static const TCHAR* GetStoryArcName() { return TEXT("The Gilded Ledger"); }
	/** The rift researcher has an arc of her own, offered from her third job on. */
	static const TCHAR* GetArcName(bool bRiftArc) { return bRiftArc ? TEXT("What the Rift Remembers") : GetStoryArcName(); }
	bool IsMissionArcRift() const { return bMissionArcRift; }
	/** 1..StoryArcLength while the current mission is a part of the arc, otherwise 0. */
	int32 GetMissionArcPart() const { return MissionArcPart; }
	/** Start the arc at the next mission regardless of how many are done (tests). */
	bool bForceArcNext = false;
	/** Marks the current objective as done, as if the hero had finished it (tests). */
	void CompleteObjectiveNow() { if (MissionState == EPWMissionState::Active) { ObjectiveDone(TEXT("Objective complete")); } }
	/** Where the HUD's objective marker points. */
	AActor* GetObjectiveActor() const;

	// --- Mission doors: the inside of a building is a map of its own, loaded out of sight under the streets ---
	/** Starts loading interior Index of the asset settings (any index: they are taken in turn). Only one is open at a time. */
	APWInterior* OpenInterior(int32 Index);
	void CloseInterior();
	APWInterior* GetInterior() const { return Interior; }
	/** Where the insides are put: straight under the middle of the city, far below the streets. */
	FVector GetInteriorSlot() const { return InteriorSlot; }
	/** The current mission plays behind a door. */
	bool IsMissionInside() const { return bMissionInside; }
	/** The hero is through the door, inside. */
	bool IsHeroInside() const;
	/** The inside is loaded and its villains are standing ready. */
	bool IsInteriorPopulated() const { return bInteriorPopulated; }
	APWMissionDoor* GetStreetDoor() const { return StreetDoor.Get(); }
	APWMissionDoor* GetExitDoor() const { return ExitDoor.Get(); }
	APWMissionDoor* FindDoorInRange(const AActor* Player) const;
	/** Through the door. False while the inside is not ready. */
	bool EnterInterior(APWPlayerCharacter* Player);
	bool LeaveInterior(APWPlayerCharacter* Player);

	// --- The Infinite Archive: Xenolith's story inside the Survey lander, boarded from the quay by the gate ---
	class APWArchive* GetArchive() const;
	/** Builds its rooms far below (if they are not there already). */
	class APWArchive* OpenArchive();
	bool HasArchiveQuay() const { return bArchiveQuay; }
	FVector GetArchiveQuay() const { return ArchiveQuay; }
	bool IsAtArchiveQuay(const AActor* Who) const;
	void ArchiveEnter(APWPlayerCharacter* Player);
	void ArchiveLeave(APWPlayerCharacter* Player);
	/** From one room of the Archive to another (the Fold Table). */
	void ArchiveMove(APWPlayerCharacter* Player, const FVector& Feet, float Yaw, const FString& Title, const FString& Under);
	const TArray<TWeakObjectPtr<APWEnemySpawnGroup>>& GetInteriorGroups() const { return InteriorGroups; }
	APWContactNPC* GetBreachContact() const { return BreachContact.Get(); }
	int32 GetDoorJobsDone() const { return DoorJobsDone; }
	/** Which kind the next door job is (0 a raid on a boss, 1 evidence to recover, 2 a hostage) and which interior it uses; -1 takes them in turn (tests). */
	int32 ForceDoorKind = -1;
	int32 ForceInterior = -1;

	// --- Street events: "villains spotted at X", clear them before the clock runs out for a bonus ---
	bool StartStreetEvent(APWEnemySpawnGroup* Group, float Duration = 150.f);
	APWEnemySpawnGroup* GetEventGroup() const { return EventGroup.Get(); }

	/** Exploration: pillars of light on rooftops and far corners, placed the same way every session. */
	void SpawnExplorationMarkers();
	/** True if Point is open street: solid ground within half a metre of its height, room to stand, nothing overhead. OutGround is where the feet go. */
	bool IsOpenStreet(const FVector& Point, FVector& OutGround) const;
	const TArray<TWeakObjectPtr<APWExplorationMarker>>& GetExplorationMarkers() const { return ExplorationMarkers; }
	void OnPlaceDiscovered(APWExplorationMarker* Marker);

	// Zone Mastery (Game/PWMastery.h): the game mode is where the world reports what the hero really did.
	/** Something that can count towards this zone's mastery happened: tells the player what it earned, and saves. */
	void MasteryEvent(EPWMasteryEvent Event, FName Id);
	/** The zone's signature story was entered by a hero who was already in it, or finished. */
	void MasterySignature(bool bDone);
	/** Stands a plaque in every district of the zone's manifest that is built, and the recovery desk in the first. */
	void SpawnPlaques();
	const TArray<TWeakObjectPtr<APWPlaque>>& GetPlaques() const { return Plaques; }
	APWPlaque* FindPlaqueInReach(const AActor* Who) const;
	const FPWReading& GetReading() const { return Reading; }
	/** (From the HUD, which is handed the game mode read-only: the card was really drawn this frame.) */
	void NoteReadingShown() const { bReadingShown = true; }
	void OpenPlaque(FName PlaqueId, bool bCopy, const FVector& Where);
	void OpenFile(FName FileId, const FString& LiveName, const FString& LiveUnder, const FVector& Where);
	void CloseReading() { Reading = FPWReading(); }
	/** I in play: the Field File of the selected character, or of Evi at her quay. */
	void InspectTarget(APWPlayerCharacter* Player);
	/** The recovery desk: one public copy at a time of what the hero has earned the right to but missed. */
	void UseDesk(APWPlayerCharacter* Player);
	/** May this hero start the zone's signature story? Keeps the way in for a hero who was already inside. */
	bool CanStartSignature(FString& Why);

	/** The story arc staged in this zone, if it has one (Actors/PWStoryStage.h). */
	APWStoryStage* GetStoryStage() const { return StoryStage.Get(); }
	/** A number key while a story's choices are up: true when it chose one, so that no power fires. */
	bool StoryChoice(int32 Index);
	/**
	 * The collectible Field File for a zone file's id, or for somebody met in the world. A name alone finds a record
	 * only in the zone that record is written for: a file with no zone is never matched to whoever happens to share its name.
	 */
	const FPWFieldRecord* FindFieldRecord(FName FileId, const FString& LiveName) const;
	/** Giant monster variant: a towering creature appears at the group; bring it down for a big reward. */
	bool StartMonsterEvent(APWEnemySpawnGroup* Group, float Duration = 300.f);
	APWEnemyCharacter* GetEventMonster() const { return EventMonster.Get(); }
	bool IsMonsterEvent() const { return bMonsterEvent; }
	FVector GetEventLocation() const;
	float GetEventTimeRemaining() const;
	FString GetEventText() const;
	int32 GetEventsCompleted() const { return EventsCompleted; }
	// --- The First Nation's test fight (-PWNationFight): an archer and an axe near the hero, and a fresh pair after each win.
	//     Nothing else in the game sends this faction out yet. ---
	/** Stands one archer and one axe by a spot, facing the hero. Returns them (archer first); empty where there is no hero. */
	TArray<APWEnemyCharacter*> SpawnNationPair(const FVector& Near, int32 Level, float Apart = 420.f, EPWFaction Faction = EPWFaction::FirstNation);
	/** The same test fight with the Ghost Legion (-PWGhostFight): a rifle and a blade, and their officer with every third pair. */
	EPWFaction GetTestFightFaction() const { return TestFightFaction; }
	const TArray<TWeakObjectPtr<APWEnemyCharacter>>& GetNationFighters() const { return NationFighters; }
	int32 GetNationFightsWon() const { return NationFightsWon; }
	// --- Rift: Hollow creatures pour out of a tear in the street, in waves. Defeat them all in time to close it. ---
	bool StartRiftEvent(float Duration = 180.f);
	bool IsRiftOpen() const { return bRiftOpen; }
	FVector GetRiftLocation() const { return RiftLocation; }
	const TArray<TWeakObjectPtr<APWEnemyCharacter>>& GetRiftCreatures() const { return RiftCreatures; }
	int32 GetRiftWave() const { return RiftWave; }
	int32 GetRiftsClosed() const { return RiftsClosed; }
	static const int32 RiftWaves = 2;
	/** Ends whatever event is running, with no reward (a rift or monster simply goes away). For tests and resets. */
	void CancelEvents();
	/** Any event on: a street event, a giant monster or a rift. */
	bool HasEvent() const { return EventGroup.IsValid() || bRiftOpen || bRobbery; }

	/**
	 * Robbery: a crew holds up a spot a block or two away. After a while (or once he is hurt, or his crew is down)
	 * the bagman runs for a getaway point with the loot. Drop him before he gets there.
	 */
	bool StartRobberyEvent();
	bool IsRobbery() const { return bRobbery; }
	bool IsBagmanRunning() const { return bBagmanRunning; }
	APWEnemyCharacter* GetRobberyBagman() const { return Bagman.Get(); }
	FVector GetRobberyGetaway() const { return GetawaySpot; }
	int32 GetRobberiesFoiled() const { return RobberiesFoiled; }
	/** (self-test) The bagman bolts on the next update instead of waiting out the hold-up. */
	void ForceRobberyRun() { RobberyRunTime = 0.0; }

	// --- Ambush: a crew comes looking for the hero after a mission ---
	bool StartAmbush(EPWFaction Faction);
	const TArray<TWeakObjectPtr<APWEnemyCharacter>>& GetAmbushers() const { return Ambushers; }
	int32 GetAmbushesSprung() const { return AmbushesSprung; }
	/** Runs once a second. */
	void UpdateStreetEvent();
	APWContactNPC* FindContactInRange(const AActor* Player) const;

	/** How much of the view round a spot has no building within 60 m (0 in a street, towards 1 at the map's edge). */
	float GetOpenSkyline(const FVector& Spot) const;
	/** The second contact, placed by code in a quiet corner away from the first. Null until it has been placed. */
	APWContactNPC* GetRiftContact() const { return RiftContact.Get(); }
	void SpawnRiftContact();
	/** The third contact, in another quiet corner, away from the other two. Null until it has been placed. */
	APWContactNPC* GetWatchContact() const { return WatchContact.Get(); }
	void SpawnWatchContact();
	int32 GetWatchJobsDone() const { return WatchJobsDone; }
	/** The level ships with a handful of gang hangouts; this adds up to four more on quiet street corners, so the city is not empty between them. */
	void SpawnExtraGangs();
	int32 GetRiftJobsDone() const { return RiftJobsDone; }

protected:
	/**
	 * The demo city's navmesh only covers a few blocks, so villains outside it cannot path around
	 * obstacles. Stretches the level's nav bounds over the whole play area and lets it rebuild.
	 */
	void ExpandNavigation();
	void AcceptMission(APWContactNPC* Contact);
	/** Decides what the next mission is and returns the contact's briefing line for it. */
	FString PrepareNextMission(APWContactNPC* Contact);
	void ObjectiveDone(const FString& What);
	int32 MissionArcPart = 0;
	bool bMissionArcRift = false;
	void MaybeDropInspiration(const APWEnemyCharacter* Enemy);
	/** Now and then a defeated villain leaves an enhancement: one free slot-in (bosses far more often). */
	void MaybeDropEnhancement(const APWEnemyCharacter* Enemy);
	int32 GetMissionsCompleted() const;
	void CompleteMission(APWContactNPC* Contact);
	void RespawnPlayer(AController* Controller);
	APWEnemySpawnGroup* FindMissionTargetGroup() const;

	UPROPERTY(EditDefaultsOnly, Category = "Mission")
	int32 MissionXPReward = 400;

	UPROPERTY(EditDefaultsOnly, Category = "Rules")
	float RespawnDelay = 4.f;

	/** Time on the ground before an Awaken inspiration gets the hero back up. */
	float AwakenDelay = 2.5f;

	UPROPERTY(VisibleInstanceOnly, Category = "Mission")
	EPWMissionState MissionState = EPWMissionState::NotStarted;

	UPROPERTY(VisibleInstanceOnly, Category = "Mission")
	EPWMissionType MissionType = EPWMissionType::Authored;

	TWeakObjectPtr<APWEnemySpawnGroup> MissionGroup;
	TWeakObjectPtr<APWEnemySpawnGroup> LastMissionGroup;
	FString MissionBossName;
	int32 SweepTarget = 0;
	int32 SweepCount = 0;
	int32 RecoverTarget = 0;
	int32 RecoverCount = 0;
	TArray<TWeakObjectPtr<APWMissionObject>> MissionObjects;
	TWeakObjectPtr<APWHostage> Hostage;
	TWeakObjectPtr<APWEnemySpawnGroup> RescueGroup;
	int32 RescuesDone = 0;
	void UpdateRescue();
	int32 CurrentReward = 0;
	bool bPoliceBandNext = false;
	bool bPoliceBandJob = false;

	TWeakObjectPtr<APWContactNPC> MissionContact;
	TWeakObjectPtr<APWContactNPC> RiftContact;
	int32 RiftJobsDone = 0;
	TWeakObjectPtr<APWContactNPC> WatchContact;
	int32 WatchJobsDone = 0;
	/** A walkable street-level spot some way from the first contact, as far from the gangs (and from Avoid) as the streets allow. */
	bool FindQuietSpot(const APWContactNPC* First, const AActor* Avoid, FVector& Best) const;

	TWeakObjectPtr<APWEnemySpawnGroup> EventGroup;
	TWeakObjectPtr<APWEnemyCharacter> EventMonster;
	bool bMonsterEvent = false;
	double EventEndTime = 0.0;
	double NextEventTime = 0.0;
	int32 EventsCompleted = 0;
	FTimerHandle EventTimer;
	FTimerHandle NationTimer;
	void TickNationFight();
	TArray<TWeakObjectPtr<APWEnemyCharacter>> NationFighters;
	int32 NationFightsWon = 0;
	EPWFaction TestFightFaction = EPWFaction::FirstNation;
	double NationNextAt = 0.0;
	TArray<TWeakObjectPtr<APWEnemyCharacter>> Ambushers;
	TArray<TWeakObjectPtr<APWEnemyCharacter>> RiftCreatures;

	/**
	 * Every asset named in the asset settings, loaded once and held for the whole session.
	 * Without this, a model is unloaded when the last villain using it is cleaned up, and the game
	 * crashed in the renderer at the next garbage collection (seen with the Gilt, the giant monster
	 * and the Hollow brutes). It also means no loading hitch when a new kind of villain appears.
	 */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UObject>> PinnedAssets;
	UPROPERTY(Transient)
	TObjectPtr<APWInterior> Interior;
	FVector InteriorSlot = FVector::ZeroVector;
	bool bMissionInside = false;
	bool bInteriorPopulated = false;
	int32 DoorJobsDone = 0;
	int32 InsideLevel = 1;
	EPWFaction InsideFaction = EPWFaction::Scrap;
	FString InsideHostageName;
	TWeakObjectPtr<APWMissionDoor> StreetDoor;
	TWeakObjectPtr<APWMissionDoor> ExitDoor;
	FVector ArchiveQuay = FVector::ZeroVector;
	bool bArchiveQuay = false;
	TWeakObjectPtr<AActor> QuayHand;
	TArray<TWeakObjectPtr<APWEnemySpawnGroup>> InteriorGroups;
	TWeakObjectPtr<APWContactNPC> BreachContact;
	FTimerHandle DoorTimer;
	void SpawnBreachContact();
	FString PrepareDoorMission(APWContactNPC* Contact, int32 HeroLevel);
	/** A place for a door in the streets round Near: against a wall if one can be found, with room to stand in front. */
	bool FindDoorSpot(int32 Turn, const APWContactNPC* Near, FVector& OutSpot, FRotator& OutFacing) const;
	/** Villains, objective and way out, once the inside is loaded. */
	void PopulateInterior();
	void UpdateDoors();
	/** Hero back on the street, villains gone, doors gone, inside unloaded. */
	void EndDoorMission();
	void MoveHero(APWPlayerCharacter* Player, const FVector& Feet, const FRotator& Facing);
	FString GetPlainObjectiveText() const;
	AActor* FindObjectiveActor() const;
	void PinCharacterAssets();
	FVector RiftLocation = FVector::ZeroVector;
	double RiftEndTime = 0.0;
	bool bRiftOpen = false;
	bool UpdateRobbery(double Now);
	void EndRobbery(bool bFoiled);
	bool bRobbery = false;
	bool bBagmanRunning = false;
	TWeakObjectPtr<APWEnemyCharacter> Bagman;
	TArray<TWeakObjectPtr<APWEnemyCharacter>> RobberyCrew;
	FVector RobberySite = FVector::ZeroVector;
	FVector GetawaySpot = FVector::ZeroVector;
	double RobberyRunTime = 0.0;
	double RobberyEndTime = 0.0;
	int32 RobberiesFoiled = 0;
	int32 RiftWave = 0;
	int32 RiftsClosed = 0;
	void SpawnRiftWave();
	/** True while a rift is open (it then owns the event slot). */
	bool UpdateRift(double Now);
	TArray<TWeakObjectPtr<APWExplorationMarker>> ExplorationMarkers;
	bool bPlacedExplorationMarkers = false;
	TArray<TWeakObjectPtr<APWPlaque>> Plaques;
	TWeakObjectPtr<APWStoryStage> StoryStage;
	FPWReading Reading;
	mutable bool bReadingShown = false;
	/** The neighbourhood last reported as visited, so standing still reports nothing. */
	FString MasteryHood;
	FTimerHandle MasteryTimer;
	void TickMastery();
	void ReconcileMastery();
	double AmbushEndTime = 0.0;
	int32 AmbushesSprung = 0;
	EPWFaction LastMissionFaction = EPWFaction::Scrap;
	FTimerHandle AmbushTimer;
	FTimerHandle MissionTimer;
	bool bMissionFailed = false;
	void SpringPendingAmbush();
	TArray<FPWHudMessage> Messages;

public:
	UFUNCTION()
	void StopLevelCinematics();

	// --- Zones: the outdoor places a hero travels between, one loaded at a time. ---
	FName GetZoneId() const { return ZoneId; }
	bool IsCityZone() const { return ZoneId == UPWZoneSubsystem::CityId; }
	FString GetZoneName() const;
	/** The marked spots this zone has handed over. */
	const TArray<FPWZoneAnchor>& GetZoneAnchors() const { return ZoneAnchors; }
	const FPWZoneAnchor* FindZoneAnchor(FName AnchorId) const;
	APWTransitStop* FindStopInRange(const AActor* Player) const;
	APWTransitStop* FindStop(FName AnchorId) const;
	const TArray<TWeakObjectPtr<APWTransitStop>>& GetTransitStops() const { return TransitStops; }
	/** Boards for another zone. False, with the reason on screen, when the trip cannot be made. */
	bool TravelTo(APWPlayerCharacter* Player, FName ToZone, FName ToAnchor, FName ViaStation = NAME_None);
	/** As TravelTo without the checks before leaving: what the far end does with a bad ticket is the self-test's business. */
	void SelfTestTrip(FName ToZone, FName ToAnchor);
	/** True from the far side's first frame until the hero stands on solid ground with control back. */
	bool IsArriving() const { return bArriving; }
	bool IsDeparting() const { return bDeparting; }
	/** How much of the screen the travel card covers (0 to 1), and what it says. */
	float GetTravelCover(FString& OutTitle) const;
	/** The zone the travel card is for: where the hero is going, or has just arrived. */
	FName GetTravelZone() const { return TravelZone; }
	/** The self-test's: holds the travel card up for a zone (or takes it down, with no zone) so it can be looked at. */
	void HoldTravelCardForTest(FName Zone);
	int32 CountZoneVillains() const;
	const TArray<TWeakObjectPtr<APWEnemySpawnGroup>>& GetZoneGangs() const { return ZoneGangs; }
	/** The zone's first contact, who gives street jobs. */
	APWContactNPC* GetZoneContact() const { return ZoneContact.Get(); }
	/** The travellers of a safe zone; none anywhere else. */
	APWZoneCrowd* GetZoneCrowd() const { return ZoneCrowd.Get(); }
	/**
	 * For the self-test: fills a safe zone's corners and contact spots as any other zone's would be, so zone jobs
	 * and doors can be tried on a machine with no pack. The game itself never does this.
	 */
	void OpenSafeZoneForTest();
	const TArray<TWeakObjectPtr<APWContactNPC>>& GetReferrers() const { return Referrers; }
	/** True once a zone's gangs and contacts have been put out. */
	bool IsZoneSettled() const { return bZoneSettled; }
	/** The actor that laid this zone out, for the self-test to ask what it was made of. */
	const APWZoneBuilder* GetZoneBuilder() const;
	/** What the last arrival had to fall back on: 0 nothing, 1 the zone's safe spot. */
	int32 GetArrivalFallbacks() const { return ArrivalFallbacks; }

private:
	FName ZoneId;
	TArray<FPWZoneAnchor> ZoneAnchors;
	/** The neighbourhood of the zone the hero was last in, so its name is shown once on crossing into it. */
	FName CurrentHood;
public:
	FName GetCurrentHood() const { return CurrentHood; }
private:
	TWeakObjectPtr<APWZoneBuilder> ZoneBuilder;
	TArray<TWeakObjectPtr<APWTransitStop>> TransitStops;
	TArray<TWeakObjectPtr<APWEnemySpawnGroup>> ZoneGangs;
	TWeakObjectPtr<APWContactNPC> ZoneContact;
	TWeakObjectPtr<APWZoneCrowd> ZoneCrowd;
	bool bSafeZoneOpened = false;
	/** The people of a safe place who send heroes down a line to where the work is. */
	TArray<TWeakObjectPtr<APWContactNPC>> Referrers;
	int32 ReferralTurn = 0;
	/** Talks a hero through where to go, and marks the way. */
	FString Refer(const APWContactNPC* Contact, int32 HeroLevel);
	/** The contact a lead points at when the hero is in its zone, or the stop on the way there. */
	AActor* FindLeadActor() const;
	FString GetLeadText() const;
	bool bArriving = false;
	bool bDeparting = false;
	bool bHeroHeld = false;
	bool bTriedSafeArrival = false;
	int32 ArrivalFallbacks = 0;
	FName ArrivalAnchor;
	double ArrivalStart = 0.0;
	double DepartStart = 0.0;
	double LastEdgeNote = -100.0;
	FString TravelTitle;
	FName TravelZone;
	bool bCardHeld = false;
	FTimerHandle ArrivalTimer;
	FTimerHandle DepartTimer;
	FTimerHandle ZoneEdgeTimer;
	/** A zone other than the city: built by code, then arrived in. */
	void BeginZone(FName WantedAnchor);
	void BeginArrival(FName WantedAnchor);
	void TickArrival();
	void FinishArrival(APWPlayerCharacter* Hero, const FPWZoneAnchor& Spot, const FVector& Feet);
	void TrySafeArrival(const TCHAR* Why);
	void FailArrival(const TCHAR* Why);
	void StartTrip(FName ToZone, FName ToAnchor);
	void SpawnZoneStops();
	void SpawnZoneGangs();
	/** Stands the gates that lead to the junction: at full size on open ground near by when there is some, else small and in place. */
	void PlaceZoneGates();
	void SettleZone();
	FTimerHandle ZoneSettleTimer;
	double ZoneSettleStart = 0.;
	bool bZoneSettled = false;
	void SpawnCityStation();
	/** A hero saved in another zone, or behind a door, is put back there. */
	void ResumeSavedZone();
	void KeepInZone();
	bool FindSolidGround(const FVector& Near, FVector& OutFeet) const;
	/** Tones a pack level's own sky, haze and colour down by what its zone asks. */
	void ToneZoneLook(const struct FPWZoneDef& Def);
};
