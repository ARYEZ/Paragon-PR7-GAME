#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "PWMastery.generated.h"

/**
 * What one hero has earned towards Zone Mastery, in every zone. Kept apart from the story facts on purpose: a story
 * that writes its own facts back cannot wipe a discovery made since. Every entry is a stable key such as
 * "ZM.Xenolith.Visit.N10": never a name people see, never a place in a list.
 */
USTRUCT()
struct FPWMasteryState
{
	GENERATED_BODY()

	UPROPERTY() int32 Schema = 1;
	UPROPERTY() TSet<FName> Receipts;
	/** The one entry the hero asked to be reminded of. */
	UPROPERTY() FName Tracked;
};

/** The only things that can change a hero's mastery. */
enum class EPWMasteryEvent : uint8
{
	/** A Field File was really put on the screen. */
	FileViewed,
	/** The hero stood in a district. */
	DistrictEntered,
	/** A plaque's text was really put on the screen. */
	PlaqueViewed,
	/** A regional story was finished and saved. */
	RegionalArcCommitted,
	/** The signature story was finished and saved. */
	SignatureCommitted,
	/** The hero was already inside the signature story before the gate existed: they keep their way in. */
	SignatureResumed
};

namespace EPWSeal
{
	enum Type { Intelligence, Explorer, Historian, Protector, Num };
}

struct FPWMasteryFile
{
	FName Id;
	FString Name;
	/** The regional story after which the desk hands out a public copy. */
	FName DeskAfterArc;
	FString Hint;
	FString Role;
};

struct FPWMasteryPlace
{
	FName District;
	FString Name;
	FName Plaque;
	FString Site;
	FString Date;
	FString Reading;
	/** The neighbourhood of the built zone that is this district; empty when the zone has none yet. */
	FString Anchor;
};

struct FPWMasteryHistory
{
	FName Chapter;
	FString Title;
	FName Arc;
	FString Date;
	FString Summary;
};

/** One zone's requirements, as read from Config/ZoneMastery.json. */
struct FPWMasteryZone
{
	FName Zone;
	int32 Edition = 1;
	FString Recovery;
	/** The districts a recovery desk stands in; with none named, one stands in the first district built. */
	TArray<FName> Desks;
	FName Signature;
	FString SignatureName;
	FString MasterTitle;
	TArray<FName> Arcs;
	TArray<FPWMasteryFile> Files;
	TArray<FPWMasteryPlace> Places;
	TArray<FPWMasteryHistory> History;
	/** Which regional stories the running game can really finish, and what proves it. */
	TMap<FName, FString> ArcSources;
	/** The data file asks for the gate. */
	bool bWantGate = false;
	/** Why the gate is held off although asked for, or would be: something a hero needs cannot be reached yet. */
	TArray<FString> Unbound;

	/** The signature story is only locked when everything a hero needs to open it can be reached. */
	bool IsGateLive() const { return bWantGate && Unbound.Num() == 0; }
	const FPWMasteryFile* FindFile(FName Id) const;
	const FPWMasteryPlace* FindDistrict(FName Id) const;
	const FPWMasteryPlace* FindPlaque(FName Id) const;
	const FPWMasteryPlace* FindByAnchor(const FString& Label) const;
};

/** What the journal shows: read-only, worked out from the receipts. */
struct FPWMasteryView
{
	int32 Have[EPWSeal::Num] = { 0, 0, 0, 0 };
	int32 Need[EPWSeal::Num] = { 0, 0, 0, 0 };
	bool bSeal[EPWSeal::Num] = { false, false, false, false };
	bool bAvailable = false;
	bool bInProgress = false;
	bool bMaster = false;
	int32 Percent = 0;
	/** One thing to do next, safe to show. */
	FString Next;
};

/**
 * Zone Mastery: the same rules for every zone, driven by a data file. A hero earns four seals in a zone (Intelligence,
 * Explorer, Historian, Protector), which together open that zone's signature story; finishing the story makes them
 * Master of the zone. Adding a zone is adding an entry to the data file.
 */
UCLASS()
class UPWMasterySubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	static UPWMasterySubsystem* Get(const UObject* WorldContext);

	const TArray<FPWMasteryZone>& GetZones() const { return Zones; }
	const FPWMasteryZone* Find(FName Zone) const;
	/** What was wrong with the data file: a zone with an error is left out altogether. */
	const TArray<FString>& GetErrors() const { return Errors; }
	/** The built zone tells which of its neighbourhoods exist, so a district nobody can stand in holds the gate off. */
	void BindDistricts(FName Zone, const TArray<FString>& Labels);
	/** For the self-test only: a copy of a zone with its gate switched on and nothing held off. */
	static FPWMasteryZone MakeFixture(const FPWMasteryZone& From);

	static bool Parse(const FString& Json, TArray<FPWMasteryZone>& OutZones, TArray<FString>& OutErrors);
	static FName Key(FName Zone, const TCHAR* Kind, FName Id = NAME_None);
	static const TCHAR* SealName(int32 Seal);

	/** The one place mastery changes. True when something new was earned; Says gets what to tell the player. */
	static bool Reduce(const FPWMasteryZone& Zone, FPWMasteryState& State, EPWMasteryEvent Event, FName Id, TArray<FString>& Says);
	static FPWMasteryView View(const FPWMasteryZone& Zone, const FPWMasteryState& State);
	/** May this hero start the zone's signature story? Why is filled in when not. A zone without a live gate never refuses. */
	static bool CanStartSignature(const FPWMasteryZone* Zone, const FPWMasteryState& State, FString& Why);

private:
	TArray<FPWMasteryZone> Zones;
	TArray<FString> Errors;
};
