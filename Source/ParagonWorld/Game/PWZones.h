#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Templates/SubclassOf.h"
#include "PWZones.generated.h"

class UPWSaveGame;
class APWZoneBuilder;

/** What a marked spot in a zone is for. */
enum class EPWAnchorKind : uint8
{
	Arrival,
	Station,
	Gate,
	WalkExit,
	MissionDoor,
	GangSpot,
	ContactSpot,
	Landmark,
	Recovery
};

/** A named spot a zone hands to the game: where to arrive, where a gang lives, where a door stands. */
struct FPWZoneAnchor
{
	/** Unique within the zone, and never changed once heroes have been saved there. */
	FName AnchorId;
	EPWAnchorKind Kind = EPWAnchorKind::Arrival;
	/** Feet on the ground. */
	FVector Location = FVector::ZeroVector;
	FRotator Facing = FRotator::ZeroRotator;
	/** Free room the zone promises round the spot. */
	float ClearRadius = 60.f;
	float ClearHeight = 200.f;
	/** Which gang lives at a gang spot: Scrap, Gilt or Hollow. */
	FName Tag;
	/** The name people see: the corner a gang holds, a contact's name, a landmark. */
	FString Label;
	/** The lowest level of the gang at a gang spot (heroes above it meet their own level); 0 = the zone's usual. */
	int32 Level = 0;
};

/** A way out of a zone: this stop here leads to that spot there. */
struct FPWZoneConnection
{
	FName FromAnchor;
	EPWAnchorKind Kind = EPWAnchorKind::Station;
	FName ToZone;
	FName ToAnchor;
};

/** One outdoor place the hero can travel to. */
struct FPWZoneDef
{
	/** Saved with the hero: independent of the map, the builder and the name on screen. */
	FName ZoneId;
	FString DisplayName;
	/** The level to open. Code-built zones share the engine's empty map. */
	FString Map;
	/** Builds the place by code; none for a zone that is all in its saved map. */
	TSubclassOf<APWZoneBuilder> Builder;
	/** Content folders (as /Game/Folder) the zone cannot do without, and ones that only dress it. */
	TArray<FString> RequiredPacks;
	TArray<FString> OptionalPacks;
	int32 MinLevel = 1;
	int32 MaxLevel = 50;
	/** How high above the ground a hero may fly here; none when zero. */
	float FlightCeiling = 0.f;
	/** The edge of the zone; no edge when not valid. */
	FBox Bounds = FBox(ForceInit);
	/** Where to stand when any other arrival fails. */
	FName SafeArrival;
	/** Arrival spots the zone promises, known before it is loaded. */
	TArray<FName> Arrivals;
	TArray<FPWZoneConnection> Connections;
	/** Only reachable by the self-test. */
	/** For a zone that is a pack's own level: how many gang corners to find on its ground, what they are called, and who lives there. */
	int32 AutoGangs = 0;
	/** A place to travel through, not to fight in: no gangs, nobody handing out jobs, and a crowd of travellers. */
	bool bSafe = false;
	/** How strongly the gate to the junction glows here: under 1 in a dark place, where its full light is a white glare. */
	float GateGlow = 1.f;
	/** The colour of that gate's light. The junction's ring for this zone shines in the same colour. */
	FLinearColor GateLight = FLinearColor(1.f, 0.78f, 0.42f);
	/** A pack's level toned down for our game, each 1 to leave it alone: how bright its sky stays, how bright its haze,
	    and how strong its colours. */
	float SkyDim = 1.f;
	float HazeDim = 1.f;
	/** And how bright its sun or moon stays, which is what lights the haze. */
	float SunDim = 1.f;
	float Colour = 1.f;
	/** Stops added to the brightness the picture settles at (less than nothing is darker). */
	float Exposure = 0.f;
	/** The comic look's numbers for this place, over the usual ones (see APWCityLook::TuneInk). Empty = the usual. */
	FString InkTweaks;
	TArray<FString> GangLabels;
	TArray<FName> GangTags;
	FString ContactName;
	FString BreachName;
	/** How far from the arrival spot the zone reaches, when it has no edge of its own (centimetres). */
	float Reach = 15000.f;
	/** How far apart its gang corners must be; 0 = a fifth of its reach. Less for a place of narrow walkable ground. */
	float GangApart = 0.f;
	/** Camps may stand on any walkable ground, not only ground a villain could walk to from the arrival spot: for
	    broken country (ledges, mesas) that heroes cross by flying or leaping. Such a camp needs wider ground round it. */
	bool bCampsAnywhere = false;
	/** Where heroes arrive in a pack's level that has no start point of its own, or a poor one. */
	bool bHasStart = false;
	FVector Start = FVector::ZeroVector;
	float StartYaw = 0.f;
	bool bTestOnly = false;
};

/**
 * The list of zones, and what has to outlive a change of level: where the hero is going, where they last stood
 * safely, which door they went in by, and the hero themself while saving is switched off.
 */
UCLASS()
class UPWZoneSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static const FName CityId;
	static const FName CityStart;
	static const FName CityStation;

	static const TArray<FPWZoneDef>& All();
	static const FPWZoneDef* Find(FName ZoneId);
	static UPWZoneSubsystem* Get(const UObject* WorldContext);
	/** True when a content folder such as /Game/SomePack is on this PC. */
	static bool HasPack(const FString& Root);
	/** The file name of a zone's travel picture, or nothing for a zone without one. */
	static const TCHAR* ArtFileFor(FName ZoneId);
	/** A zone's travel picture, read once from `Content/PW/UI/LoadingScreens/PNG` (pictures kept off GitHub) and
	    kept across changes of level. Null when the zone has none or the file is not on this PC. */
	class UTexture2D* GetZoneArt(FName ZoneId);

	/** What can be known without loading the zone: it exists, its packs are here, the arrival is one it promises. */
	bool Preflight(FName ZoneId, FName AnchorId, FString& OutWhy) const;
	/** Remembers the trip; the game mode opens the level a moment later. */
	void BeginTrip(FName ZoneId, FName AnchorId, UPWSaveGame* Hero);
	/** The level to open for the pending trip, and the options to open it with. */
	FString GetTripMap() const;
	FString GetTripOptions() const;
	/** Called once the hero stands on solid ground at the far end. */
	void ConfirmArrival(FName ZoneId, FName AnchorId);
	void ClearTrip();

	void ReadFrom(const UPWSaveGame* Save);
	void WriteTo(UPWSaveGame* Save) const;
	/** The hero as they were when they left the last level, handed over once. */
	const UPWSaveGame* TakeCarriedHero();
	/** As after closing and starting the game again (the self-test's stand-in for a restart). */
	void ForgetSession();

	void RememberDoor(FName Mission, const FVector& Spot, FName Anchor = NAME_None);
	void ForgetDoor();

	/** Last confirmed outdoor arrival: also the last safe place to go back to. */
	FName Zone;
	FName Anchor;
	FName LastStation;
	/** The outdoor door the hero went in by, from stepping in until stepping out. */
	FName DoorZone;
	FName DoorAnchor;
	FName DoorMission;
	FVector DoorSpot = FVector::ZeroVector;

	/** Where somebody at the junction said the work is, until the hero takes a job (this session only, never saved). */
	FName LeadZone;
	bool bLeadBreach = false;

	FName PendingZone;
	FName PendingAnchor;
	bool bTravelling = false;
	/** The trip under way is a way back after a failed arrival: do not try that again. */
	bool bRecovering = false;
	/** The saved zone has been acted on this session. */
	bool bResumed = false;
	/** A save was read this session. */
	bool bReadSave = false;

	// The self-test's own notes, which must survive the changes of level it is testing.
	int32 ProbeStage = 0;
	int32 ProbePasses = 0;
	int32 ProbeFails = 0;
	FString ProbeReport;
	FString ProbeNote;

private:
	UPROPERTY()
	TObjectPtr<UPWSaveGame> Carried;
	UPROPERTY()
	TMap<FName, TObjectPtr<class UTexture2D>> ZoneArt;
};
