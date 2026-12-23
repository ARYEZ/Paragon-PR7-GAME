#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "PWSelfTestSubsystem.generated.h"

class APWPlayerCharacter;
class APWPlayerState;
class APWGameMode;
class APWEnemySpawnGroup;
class APWEnemyCharacter;
class APWCharacterBase;
class UPWGameplayAbility;

/**
 * Automated playthrough used to verify the game without a human at the keyboard.
 * Only exists when the game is launched with -PWSelfTest. It scripts the hero through
 * spawn, flight, combat, level-up, the contact mission and death/respawn, takes
 * screenshots and writes Saved/SelfTest/report.txt, then quits.
 */
UCLASS()
class UPWSelfTestSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

private:
	struct FStep
	{
		FString Name;
		float Delay = 0.f;
		TFunction<void()> Run;
	};

	void BuildSteps();
	/** The mission doors: four jobs played from the briefing to the hand-in. */
	void AddDoorSteps();
	/** The zones: a round trip that crosses three changes of level, picked up again after each. */
	void AddZoneProbeSteps();
	void AddZoneLookSteps();
	void AddGateLookSteps();
	/** A film of the zone (-PWZoneFly): a camera flown through its viewpoints, one picture a frame, no checks. */
	void AddZoneFlySteps();
	/** -PWArchiveProbe: boards the Infinite Archive from Xenolith's quay and plays its arrival block through. */
	void AddArchiveSteps();
	/** -PWCrossingProbe: plays The Last Crossing (Mercy's Reach, arc A01) through at the Last Ferry landing. */
	void AddCrossingSteps();
	void FlyTick();
	bool bFlying = false;
	int32 FlyFrame = 0;
	TArray<FVector> FlyPath;
	FRotator FlyTurn = FRotator::ZeroRotator;
	TWeakObjectPtr<class ACameraActor> FlyCamera;
	/** The First Nation's test fight (-PWNationProbe): an archer and an axe sent at the hero, watched, then defeated. */
	void AddNationFightSteps();
	TArray<TWeakObjectPtr<class APWEnemyCharacter>> NationPair;
	float NationHealthBefore = 0.f;
	int32 NationArrowsBefore = 0;
	/** The same fight with the Ghost Legion's rifle and blade (-PWGhostProbe). */
	bool bGhostProbe = false;
	void AddCardLookSteps();
	/** The checks on the zones that need no travelling. */
	void AddZoneChecks();
	void Add(const TCHAR* Name, float Delay, TFunction<void()> Run);
	void Check(bool bCondition, const FString& What);
	void Note(const FString& Text);
	/** Presses and releases a real key on the player controller, so the key bindings themselves are tested. */
	void PressKey(const FKey& Key, float HoldSeconds = 0.12f);
	void Shot(const FString& Name);
	void Flush();
	void Finish();

	APWPlayerCharacter* Hero() const;
	APWPlayerState* HeroState() const;
	APWGameMode* GM() const;
	APWEnemySpawnGroup* FindGroup(bool bMissionTarget) const;
	TArray<APWEnemyCharacter*> AliveMembers(const APWEnemySpawnGroup* Group) const;
	void TeleportHero(const FVector& Location);
	void RefillHero();
	FString Describe(const APWCharacterBase* Character) const;

	TArray<FStep> Steps;
	int32 StepIndex = 0;
	float StepTimer = 0.f;
	bool bBuilt = false;
	bool bFinished = false;
	int32 Passes = 0;
	int32 Fails = 0;
	FString Report;
	FString OutDir;

	TWeakObjectPtr<AActor> AimTarget;
	TWeakObjectPtr<class APWEnemyCharacter> TestBoss;
	TWeakObjectPtr<APWEnemySpawnGroup> StreetGroup;
	TWeakObjectPtr<APWEnemySpawnGroup> BossGroup;
	TWeakObjectPtr<APWEnemyCharacter> Victim;
	/** A second held villain and a wall for the target-key checks. */
	TWeakObjectPtr<APWEnemyCharacter> FarVictim;
	TWeakObjectPtr<AActor> SightWall;
	TWeakObjectPtr<APWEnemyCharacter> TestPet;
	// Fight probe: a bot plays the hero with the three starting powers against a street gang.
	FTimerHandle ProbeTimer;
	double ProbeStart = 0.0;
	double ProbeEnd = 0.0;
	int32 ProbeGang = 0;
	int32 ProbeLeft = 0;
	int32 ProbeOutcome = 0; // 0 still fighting, 1 gang beaten, 2 hero nearly beaten
	float ProbeHealthLeft = 0.f;
	void ProbeTick();
	/** Puts the probe's hero on open street about Distance from Around (never blind: this city has hollow buildings). False if there is none. */
	bool PlaceProbeHero(const FVector& Around, float Distance);
	/** A held boss 6 m from the hero with nothing between them (not behind a lamp post or on a car), the hero turned to face it. */
	APWEnemyCharacter* SpawnKeyTarget();
	/** One report line per villain of Group still alive: where it is, what its AI is doing, what stands between it and the hero. */
	void NoteSurvivors(class APWEnemySpawnGroup* Group);
	float SavedA = 0.f;
	float SavedB = 0.f;
	int32 SavedInt = 0;
	int32 SavedC = 0;
	FVector SavedLoc = FVector::ZeroVector;
	/** The walk off a gate's dais: which way, and from where. */
	FVector GateWalk = FVector::ZeroVector;
	FVector GateWalkFrom = FVector::ZeroVector;
};
