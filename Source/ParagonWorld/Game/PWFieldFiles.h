#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "PWFieldFiles.generated.h"

class UTexture2D;

/** One line of a Field File's table, shown from a given level up. */
struct FPWFieldRow
{
	FString Label;
	FString Value;
	int32 MinLevel = 1;
};

/** One of a Field File's five levels: its name, how it is come by, and what it says. */
struct FPWFieldTier
{
	FString Name;
	FString Hint;
	FString Copy;
};

/** A Field File as its writer (Codex) gave it: Config/FieldFiles/<faction>/Data/<id>.json. */
struct FPWFieldRecord
{
	/** The number on the card ("FN-12"). A label for the collector, never what progress is kept under. */
	FName Label;
	/** What progress is kept under ("W09" for FN-12; otherwise the same as the label). */
	FName Canonical;
	FString Name;
	FString Faction;
	FString Division;
	/** The zone the file belongs to, as written; empty when its place in the world is not decided. */
	FString Zone;
	/** Where its last line is signed from. */
	FString SignedAt;
	/** Who signs it, when that is not the subject (a creature's file is signed by whoever watched it). */
	FString QuoteBy;
	/** The zone whose mastery asks for this file ("Canyon"); none for the faction collections. */
	FName MasteryZone;
	/** What a list calls the file before the hero has met its subject, so that a list tells no story. */
	FString Alias;
	/** The mission of the zone's story that introduces them; until it is reached, somebody standing there is the alias and no more. */
	FName IntroducedAt;
	FString Portrait;
	/** The complete illustrated card: everything on it, so only ever shown for a finished file. */
	FString Card;
	TArray<FPWFieldRow> Rows;
	TArray<FPWFieldTier> Tiers;
	/** The second level is advice for a fight. It is shown only once that fight exists in the game as written. */
	bool bCueVerified = false;
};

/** What a Field File says to one hero now: only what their level allows. */
struct FPWFieldView
{
	int32 Level = 0;
	TArray<FString> Rows;
	FString Body;
	FString Intel;
	FString Sealed;
	FString Signed;
};

/**
 * The Field Files: collectible records written by Codex, read from Config/FieldFiles: 48 on FIRST NATION and BLACK
 * WARRANT, and 19 on the people of Mercy's Reach and Xenolith that those zones' mastery asks for (the twentieth it
 * asks for is FIRST NATION's Longstrike, kept once). Each has five levels. A hero's level is kept as receipts in their Zone Mastery ledger
 * ("FF.<canonical id>.<level>"), so nothing in the save changes shape and nothing is granted twice.
 *
 * The portraits are the owner's (Content/PW/UI/FieldFiles, not on GitHub); a file without one is text only.
 */
UCLASS()
class PARAGONWORLD_API UPWFieldFileSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	static UPWFieldFileSubsystem* Get(const UObject* WorldContext);

	const TArray<FPWFieldRecord>& GetRecords() const { return Records; }
	const TArray<FString>& GetErrors() const { return Errors; }
	const FPWFieldRecord* FindByName(const FString& Name) const;
	const FPWFieldRecord* FindByCanonical(FName Canonical) const;

	static FName Key(FName Canonical, int32 Level);
	/**
	 * The level a hero has: as many levels as they hold in an unbroken run from the first. Evidence found early is
	 * kept, and shows once the levels before it are held. A file already counted for a zone's mastery is at least identified.
	 */
	static int32 LevelOf(const TSet<FName>& Receipts, const FPWFieldRecord& Record);
	/** Adds a level's receipt. False when the hero already had it. */
	static bool Grant(TSet<FName>& Receipts, const FPWFieldRecord& Record, int32 Level);
	/** What the file says at a level, and nothing above it. */
	static FPWFieldView Compose(const FPWFieldRecord& Record, int32 Level);

	/** The portrait, muted below the last level and in full colour at it. Null when the picture is not on this PC. */
	UTexture2D* GetPortrait(const FPWFieldRecord& Record, bool bFullColour);
	/** The complete card, for a file a hero has finished. Null when the picture is not on this PC. */
	UTexture2D* GetCard(const FPWFieldRecord& Record);

	bool Parse(const FString& Dir, TArray<FPWFieldRecord>& Out, TArray<FString>& OutErrors) const;

private:
	TArray<FPWFieldRecord> Records;
	TArray<FString> Errors;
	UPROPERTY(Transient) TMap<FName, TObjectPtr<UTexture2D>> Portraits;
};
