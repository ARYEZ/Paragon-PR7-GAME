#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "PWGameMode.generated.h"

class APWPlayerCharacter;
class APWEnemyCharacter;
class APWEnemySpawnGroup;
class APWContactNPC;

UENUM(BlueprintType)
enum class EPWMissionState : uint8
{
	NotStarted,
	Active,
	ReturnToContact,
	Complete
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
 * Single-player rules: XP on kills, respawn on defeat, and the Milestone 1
 * contact mission ("Defeat the boss in the warehouse").
 */
UCLASS()
class APWGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	APWGameMode();

	virtual void BeginPlay() override;

	void OnEnemyKilled(APWEnemyCharacter* Enemy, AActor* Killer);
	void OnPlayerDied(APWPlayerCharacter* Player);
	void TryInteract(APWPlayerCharacter* Player);

	void ShowMessage(const FString& Text, const FLinearColor& Color = FLinearColor::White, float Duration = 4.f);
	const TArray<FPWHudMessage>& GetMessages() const { return Messages; }

	EPWMissionState GetMissionState() const { return MissionState; }
	FString GetMissionObjectiveText() const;
	/** Where the HUD's objective marker points. */
	AActor* GetObjectiveActor() const;
	APWContactNPC* FindContactInRange(const AActor* Player) const;

protected:
	void AcceptMission(APWContactNPC* Contact);
	void CompleteMission(APWContactNPC* Contact);
	void RespawnPlayer(AController* Controller);
	APWEnemySpawnGroup* FindMissionTargetGroup() const;

	UPROPERTY(EditDefaultsOnly, Category = "Mission")
	int32 MissionXPReward = 400;

	UPROPERTY(EditDefaultsOnly, Category = "Rules")
	float RespawnDelay = 4.f;

	UPROPERTY(VisibleInstanceOnly, Category = "Mission")
	EPWMissionState MissionState = EPWMissionState::NotStarted;

	TWeakObjectPtr<APWContactNPC> MissionContact;
	TArray<FPWHudMessage> Messages;

public:
	UFUNCTION()
	void StopLevelCinematics();
};
