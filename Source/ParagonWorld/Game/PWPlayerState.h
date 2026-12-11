#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "PWPlayerState.generated.h"

class UPWGameplayAbility;

/** One-use boosts that drop from defeated villains and sit in a small tray (keys Z X V B). */
UENUM(BlueprintType)
enum class EPWInspiration : uint8
{
	SecondWind,	// heal
	ClearMind,	// endurance
	Surge		// damage boost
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

	// --- XP debt: defeat adds debt, and half of all XP earned pays it off first ---
	int32 GetXPDebt() const { return XPDebt; }
	void AddDefeatDebt();

	// --- Missions ---
	int32 GetMissionsCompleted() const { return MissionsCompleted; }
	void RecordMissionComplete();

	// --- Influence (currency) and badges ---
	int32 GetInfluence() const { return Influence; }
	void AddInfluence(int32 Amount);
	int32 GetDefeats() const { return Defeats; }
	void RecordDefeat(bool bBoss);
	static const int32 NumBadges = 7;
	bool HasBadge(int32 Index) const { return (Badges & (1 << Index)) != 0; }
	int32 GetBadgeCount() const;
	static FString GetBadgeName(int32 Index);
	static FString GetBadgeRequirement(int32 Index);
	/** Awards any badge whose requirement is now met. */
	void CheckBadges();

	// --- Inspirations ---
	static const int32 MaxInspirations = 4;
	const TArray<EPWInspiration>& GetInspirations() const { return Inspirations; }
	bool AddInspiration(EPWInspiration Type);
	bool UseInspiration(int32 Slot);
	static FString GetInspirationName(EPWInspiration Type);
	static FString GetInspirationEffect(EPWInspiration Type);
	static FLinearColor GetInspirationColor(EPWInspiration Type);

	// --- Saved progress (level, XP, powers). Disabled during the automated self-test. ---
	void SaveProgress() const;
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

	int32 XPDebt = 0;
	int32 Influence = 0;
	int32 Defeats = 0;
	int32 BossDefeats = 0;
	int32 Badges = 0;
	int32 MissionsCompleted = 0;
	TArray<EPWInspiration> Inspirations;
};
