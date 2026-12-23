#pragma once

#include "CoreMinimal.h"
#include "Game/PWMastery.h"
#include "GameFramework/PlayerState.h"
#include "PWPlayerState.generated.h"

class UPWGameplayAbility;

/** Permanent upgrades bought with influence and slotted into a power (three slots each). */
UENUM(BlueprintType)
enum class EPWEnhancement : uint8
{
	Damage,		// +20% damage / healing each
	Recharge,	// recharges 25% faster each
	Endurance,	// costs 25% less to use each
	Accuracy	// +10% chance to hit each (to-hit is still capped at 95%)
};

/** One-use boosts that drop from defeated villains and sit in a small tray (keys Z X V B). */
UENUM(BlueprintType)
enum class EPWInspiration : uint8
{
	SecondWind,	// heal
	ClearMind,	// endurance
	Surge,		// damage boost
	BreakFree,	// ends a hold, immunity for a while
	Awaken,		// used automatically on defeat: get back up where you fell
	Purge,		// cures poison, immunity for a while (dropped by the Hollow)
	LuckyBreak,	// dodge: villains miss more often for a while
	IronHide	// damage resistance for a while
};

/** Temporary powers: mission rewards with a handful of uses, on the Q key. Only one is carried at a time. */
UENUM(BlueprintType)
enum class EPWTempPower : uint8
{
	None,
	/** From recover missions: a burst of healing and heavy damage resistance. */
	ShieldCore,
	/** From bomb scares: a salvaged charge thrown at the target, a big blast with knockback. */
	BlastCharge
};

/**
 * Hero progression. Lives on the player state so it survives death/respawn.
 * Each level-up offers a choice of new powers from PowerPool (F1/F2/F3).
 */
UCLASS()
class APWPlayerState : public APlayerState
{
	GENERATED_BODY()

public:
	APWPlayerState();

	UFUNCTION(BlueprintPure, Category = "Progression") int32 GetHeroLevel() const { return HeroLevel; }
	UFUNCTION(BlueprintPure, Category = "Progression") int32 GetXP() const { return XP; }
	UFUNCTION(BlueprintPure, Category = "Progression") int32 GetXPForNextLevel() const;
	UFUNCTION(BlueprintPure, Category = "Progression") bool IsMaxLevel() const { return HeroLevel >= MaxLevel; }

	const TArray<TSubclassOf<UPWGameplayAbility>>& GetPowers() const { return Powers; }
	const TArray<TSubclassOf<UPWGameplayAbility>>& GetPendingChoices() const { return PendingChoices; }

	UFUNCTION(BlueprintCallable, Category = "Progression")
	void AddXP(int32 Amount);

	/** Pick PendingChoices[Index]. Returns false if there is no pending choice. */
	UFUNCTION(BlueprintCallable, Category = "Progression")
	bool ChoosePower(int32 Index);
	/** Two trays of nine: the most powers a hero can know. Level-ups past that give free enhancements. */
	static const int32 MaxPowers = 18;

	// --- Tips: one-time hints shown when each thing first matters (see APWPlayerCharacter::UpdateTips). Saved. ---
	static const int32 NumTips = 9;
	static FString GetTipText(int32 Tip);
	bool HasSeenTip(int32 Tip) const { return (TipsSeen & (1 << Tip)) != 0; }
	void MarkTipSeen(int32 Tip) { TipsSeen |= (1 << Tip); SaveProgress(); }
	void ResetTips() { TipsSeen = 0; }

	// --- Respec: pay influence to take back every power pick and choose again ---
	static const int32 NumStarterPowers = 3;
	int32 GetUnspentPicks() const { return UnspentPicks; }
	int32 GetPickedPowerCount() const { return FMath::Max(0, Powers.Num() - NumStarterPowers); }
	int32 GetRespecCost() const { return 400 * HeroLevel; }
	/** The picked powers are forgotten, their enhancements come back as free ones, and the picks are offered again. */
	bool Respec();
	/** Teaches a power outright (self-test and future rewards). False if already known or the trays are full. */
	bool LearnPower(TSubclassOf<UPWGameplayAbility> Power);

	// --- XP debt: defeat adds debt, and half of all XP earned pays it off first ---
	int32 GetXPDebt() const { return XPDebt; }

	/**
	 * Patrol XP: a pool earned while away from the game. While any is left, XP earned is worth half
	 * as much again, paid out of the pool.
	 */
	int32 GetPatrolXP() const { return PatrolXP; }

	/**
	 * Titles: worn after the hero's name. 0 is none; the others are earned by level or by a badge.
	 * U (on the info screen or off it) moves to the next one the hero has earned.
	 */
	static const int32 NumTitles = 8;
	static FString GetTitleName(int32 Index);
	static FString GetTitleRequirement(int32 Index);
	bool HasTitle(int32 Index) const;
	int32 GetTitle() const { return Title; }
	/** The hero's name with the chosen title after it. */
	FString GetTitledName(const FString& HeroName) const;
	void CycleTitle();

	/** Story arc: how many of its parts are done (see APWGameMode::StoryArcLength). Saved. */
	int32 GetStoryArcParts() const { return StoryArcParts; }
	void SetStoryArcParts(int32 Parts) { StoryArcParts = FMath::Max(0, Parts); SaveProgress(); }
	/** The rift researcher's arc has its own count. */
	int32 GetArcParts(bool bRiftArc) const { return bRiftArc ? RiftArcParts : StoryArcParts; }
	void SetArcParts(bool bRiftArc, int32 Parts) { (bRiftArc ? RiftArcParts : StoryArcParts) = FMath::Max(0, Parts); SaveProgress(); }

	/** Mission journal: one line per completed job, newest last. Keeps the most recent MaxJournal. */
	static const int32 MaxJournal = 14;
	const TArray<FString>& GetJournal() const { return Journal; }
	/** Choices made in the written stories, as they stood at the last checkpoint. */
	const TMap<FName, FString>& GetStoryFacts() const { return StoryFacts; }
	void SetStoryFacts(const TMap<FName, FString>& InFacts) { StoryFacts = InFacts; }
	/** Zone Mastery receipts. Changed only through the game mode, which runs every change through the one set of rules. */
	const FPWMasteryState& GetMastery() const { return Mastery; }
	void SetMastery(const FPWMasteryState& InMastery) { Mastery = InMastery; }
	void AddJournalEntry(const FString& Line);
	/** Adds to the pool, which never holds more than one level's worth. */
	void AddPatrolXP(int32 Amount);
	/** 5% of a level per hour away, up to a whole level. */
	static int32 PatrolXPForHoursAway(double Hours, int32 XPForLevel);
	void AddDefeatDebt();

	// --- Missions ---
	int32 GetMissionsCompleted() const { return MissionsCompleted; }
	void RecordMissionComplete();

	// --- Influence (currency) and badges ---
	int32 GetInfluence() const { return Influence; }
	void AddInfluence(int32 Amount);
	int32 GetDefeats() const { return Defeats; }
	void RecordDefeat(bool bBoss, bool bMonster = false);
	void RecordBombMission();
	void RecordVillainTurned();
	void RecordRescue();
	void RecordHollowDefeat();
	void RecordFamiliarDefeat();
	int32 GetRescues() const { return Rescues; }
	void RecordRobberyFoiled();
	int32 GetRobberiesFoiled() const { return RobberiesFoiled; }
	int32 GetHollowDefeats() const { return HollowDefeats; }
	int32 GetFamiliarDefeats() const { return FamiliarDefeats; }
	int32 GetVillainsTurned() const { return VillainsTurned; }

	// --- Temporary power (mission reward, Q key) ---
	static const int32 MaxTempCharges = 5;
	EPWTempPower GetTempPower() const { return TempCharges > 0 ? TempPower : EPWTempPower::None; }
	int32 GetTempCharges() const { return TempCharges; }
	/** A different power replaces the one carried; the same one adds its charges (up to MaxTempCharges). */
	void GrantTempPower(EPWTempPower Type, int32 Charges);
	bool UseTempPower();
	static FString GetTempPowerName(EPWTempPower Type);
	static FString GetTempPowerDescription(EPWTempPower Type);
	static FLinearColor GetTempPowerColor(EPWTempPower Type);

	// --- Exploration: places in the city worth finding ---
	static const int32 NumPlaces = 5;
	bool HasPlace(int32 Index) const { return (Places & (1 << Index)) != 0; }
	int32 GetPlaceCount() const;
	/** Marks a place as found and pays the finder's reward. False when it was already known. */
	bool DiscoverPlace(int32 Index);

	static const int32 NumBadges = 17;
	bool HasBadge(int32 Index) const { return (Badges & (1 << Index)) != 0; }
	int32 GetBadgeCount() const;
	static FString GetBadgeName(int32 Index);
	static FString GetBadgeRequirement(int32 Index);
	/** Awards any badge whose requirement is now met. */
	void CheckBadges();

	// --- Travel power (0 Flight, 1 Super Jump, 2 Super Speed) ---
	// Costume: 0 is the standard look, the rest come from the asset settings. Free to change, saved with the hero.
	/** True once per session for a brand-new hero (no save, level 1): the game then opens the "create your hero" panel. */
	bool ConsumeCreationOffer();
	bool WasLoadedFromSave() const { return bLoadedFromSave; }
	static int32 GetNumCostumes();
	static FString GetCostumeName(int32 Index);
	int32 GetCostume() const { return FMath::Clamp(Costume, 0, GetNumCostumes() - 1); }
	void SetCostume(int32 Index);
	int32 GetTravelChoice() const { return TravelChoice; }
	void SetTravelChoice(int32 Index) { TravelChoice = Index; SaveProgress(); }

	// --- Archetype: what kind of hero this is. 0 Adept (balanced), 1 Striker, 2 Bulwark, 3 Warden. Saved. ---
	static const int32 NumArchetypes = 4;
	int32 GetArchetype() const { return Archetype; }
	/** Free at level 1; later it costs the price of a respec. Always free when playing from inside the editor, so that every set can be tried. */
	int32 GetArchetypeChangeCost() const;
	bool SetArchetype(int32 NewArchetype);
	static FString GetArchetypeName(int32 Type);

	/** Primary power set: which three starting powers the hero has. Psionics (0), Cinder (1) or Arclight (2). Changing costs the same as an archetype change. */
	static const int32 NumPowerSets = 3;
	int32 GetPowerSet() const;
	static FString GetPowerSetName(int32 Set);
	static FString GetPowerSetSummary(int32 Set);
	static TArray<TSubclassOf<UPWGameplayAbility>> GetStarterPowers(int32 Set);
	/** More powers of the same set, offered one after the other at level-ups and only to a hero who has the set. */
	static TArray<TSubclassOf<UPWGameplayAbility>> GetSetPicks(int32 Set);
	/** How many of those the hero knows. They are handed back as new picks when the set is changed. */
	int32 GetNumSetPicks() const;
	/** The next one to offer, or null. The last and strongest waits until level 8. */
	TSubclassOf<UPWGameplayAbility> GetNextSetPick() const;
	bool SetPowerSet(int32 NewSet);
	static FString GetArchetypeSummary(int32 Type);
	static float GetArchetypeDamageScale(int32 Type);
	static float GetArchetypeHealthScale(int32 Type);
	static float GetArchetypeResistance(int32 Type);
	static float GetArchetypeEnduranceScale(int32 Type);
	static float GetArchetypeRechargeScale(int32 Type);
	/** Signature traits: the Striker's critical hits, the Warden's longer holds, the Bulwark's retaliation. */
	static float GetArchetypeCritChance(int32 Type);
	static float GetArchetypeControlScale(int32 Type);
	static float GetArchetypeReflect(int32 Type);

	// --- Notoriety: how hard the villains come at you (0..3) ---
	static const int32 NumNotorietyLevels = 4;
	int32 GetNotoriety() const { return Notoriety; }
	void SetNotoriety(int32 Level);
	static FString GetNotorietyName(int32 Level);
	/** Levels added to every villain group that spawns. */
	static int32 GetNotorietyLevelBonus(int32 Level);
	/** Extra minions added to every group that spawns. */
	static int32 GetNotorietyExtraMinions(int32 Level);
	int32 GetBossDefeats() const { return BossDefeats; }

	// --- Enhancements ---
	static const int32 MaxEnhancementSlots = 3;
	static FString GetEnhancementName(EPWEnhancement Type);
	static FLinearColor GetEnhancementColor(EPWEnhancement Type);
	const TArray<EPWEnhancement>& GetEnhancements(const UClass* Power) const;
	int32 CountEnhancements(const UClass* Power, EPWEnhancement Type) const;
	/** Price of the next slot for this power, or 0 when it is full. */
	int32 GetEnhancementCost(const UClass* Power) const;
	bool BuyEnhancement(TSubclassOf<UPWGameplayAbility> Power, EPWEnhancement Type);
	/** Earned on level-ups that bring no new power; each pays for one enhancement of any price. */
	int32 GetFreeEnhancements() const { return FreeEnhancements; }
	void AddFreeEnhancements(int32 Count) { FreeEnhancements = FMath::Max(0, FreeEnhancements + Count); }
	float GetDamageScale(const UClass* Power) const { return 1.f + 0.20f * CountEnhancements(Power, EPWEnhancement::Damage); }
	float GetRechargeScale(const UClass* Power) const { return 1.f / (1.f + 0.25f * CountEnhancements(Power, EPWEnhancement::Recharge)); }
	float GetAccuracyBonus(const UClass* Power) const { return 0.10f * CountEnhancements(Power, EPWEnhancement::Accuracy); }
	float GetCostScale(const UClass* Power) const { return 1.f / (1.f + 0.25f * CountEnhancements(Power, EPWEnhancement::Endurance)); }

	// --- Inspirations ---
	static const int32 MaxInspirations = 4;
	const TArray<EPWInspiration>& GetInspirations() const { return Inspirations; }
	bool AddInspiration(EPWInspiration Type);
	/** Influence price at the enhancement screen (0 = not for sale). */
	static int32 GetInspirationPrice(EPWInspiration Type);
	bool BuyInspiration(EPWInspiration Type);
	bool UseInspiration(int32 Slot);
	/** Removes one inspiration of this type if there is one. */
	bool ConsumeInspiration(EPWInspiration Type);
	void ClearInspirations() { Inspirations.Reset(); }
	static FString GetInspirationName(EPWInspiration Type);
	static FString GetInspirationEffect(EPWInspiration Type);
	static FLinearColor GetInspirationColor(EPWInspiration Type);

	// --- Saved progress (level, XP, powers). Disabled during the automated self-test. ---
	void SaveProgress() const;
	/** The hero as a save, without writing it: what crosses a change of zone. */
	class UPWSaveGame* MakeSnapshot() const;
	bool LoadProgress();
	void EraseSavedProgress();
	static bool IsSavingEnabled();

	virtual void PostInitializeComponents() override;
	virtual void BeginPlay() override;

protected:
	void LevelUp();
	void BuildChoices();

	UPROPERTY(VisibleInstanceOnly, Category = "Progression")
	int32 HeroLevel = 1;

	UPROPERTY(VisibleInstanceOnly, Category = "Progression")
	int32 XP = 0;

	UPROPERTY(EditDefaultsOnly, Category = "Progression")
	int32 MaxLevel = 20;

	UPROPERTY(EditDefaultsOnly, Category = "Progression")
	int32 ChoicesOffered = 2;

	/** Hotbar order: slot 1 = Powers[0]. */
	UPROPERTY(EditDefaultsOnly, Category = "Progression")
	TArray<TSubclassOf<UPWGameplayAbility>> Powers;

	/** Powers that can be offered on level-up. */
	UPROPERTY(EditDefaultsOnly, Category = "Progression")
	TArray<TSubclassOf<UPWGameplayAbility>> PowerPool;

	UPROPERTY(VisibleInstanceOnly, Category = "Progression")
	TArray<TSubclassOf<UPWGameplayAbility>> PendingChoices;

	/** Level-ups whose power pick hasn't been made yet. */
	int32 UnspentPicks = 0;

	bool bLoadedFromSave = false;
	bool bCreationOffered = false;

	TMap<FName, TArray<EPWEnhancement>> Enhancements;
	int32 TravelChoice = 0;
	int32 Costume = 0;
	int32 Notoriety = 0;
	int32 Archetype = 0;
	int32 Title = 0;
	int32 TipsSeen = 0;
	int32 FreeEnhancements = 0;
	int32 XPDebt = 0;
	int32 PatrolXP = 0;
	TArray<FString> Journal;
	TMap<FName, FString> StoryFacts;
	FPWMasteryState Mastery;
	int32 StoryArcParts = 0;
	int32 RiftArcParts = 0;
	int32 PatrolGainedOnLoad = 0;
	double HoursAwayOnLoad = 0.0;
	int32 Influence = 0;
	int32 Defeats = 0;
	int32 BossDefeats = 0;
	int32 Badges = 0;
	int32 Places = 0;
	EPWTempPower TempPower = EPWTempPower::None;
	int32 TempCharges = 0;
	int32 MonsterDefeats = 0;
	int32 BombMissions = 0;
	int32 VillainsTurned = 0;
	int32 Rescues = 0;
	int32 RobberiesFoiled = 0;
	int32 HollowDefeats = 0;
	int32 FamiliarDefeats = 0;
	int32 MissionsCompleted = 0;
	TArray<EPWInspiration> Inspirations;
};
