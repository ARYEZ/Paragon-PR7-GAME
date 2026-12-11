#include "AI/PWEnemySpawnGroup.h"
#include "AI/PWEnemyAIController.h"
#include "ParagonWorld.h"
#include "Components/BillboardComponent.h"
#include "Engine/World.h"
#include "NavigationSystem.h"
#include "TimerManager.h"
#include "Game/PWPlayerState.h"
#include "Kismet/GameplayStatics.h"

#define LOCTEXT_NAMESPACE "PWSpawnGroup"

APWEnemySpawnGroup::APWEnemySpawnGroup()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

#if WITH_EDITORONLY_DATA
	Sprite = CreateEditorOnlyDefaultSubobject<UBillboardComponent>(TEXT("Sprite"));
	if (Sprite)
	{
		Sprite->SetupAttachment(Root);
	}
#endif

	EnemyClass = APWEnemyCharacter::StaticClass();
	LocationName = LOCTEXT("DefaultLocation", "the warehouse");
}

void APWEnemySpawnGroup::BeginPlay()
{
	Super::BeginPlay();
	// Mission groups wait for the contact to hand out the mission.
	if (bSpawnOnBeginPlay && !bSpawnOnMissionStart)
	{
		SpawnGroup();
	}
}

int32 APWEnemySpawnGroup::GetHeroLevel() const
{
	const APWPlayerState* PS = Cast<APWPlayerState>(UGameplayStatics::GetPlayerState(this, 0));
	return PS ? PS->GetHeroLevel() : 1;
}

void APWEnemySpawnGroup::SpawnGroup()
{
	if (!EnemyClass)
	{
		return;
	}

	Members.RemoveAll([](const TWeakObjectPtr<APWEnemyCharacter>& M) { return !M.IsValid() || M->IsDead(); });
	bHasSpawned = true;

	// Villains keep pace with the hero so the streets stay worth fighting in.
	const APWPlayerState* HeroPS = Cast<APWPlayerState>(UGameplayStatics::GetPlayerState(this, 0));
	const int32 Notoriety = HeroPS ? HeroPS->GetNotoriety() : 0;
	const int32 Level = (MissionLevel > 0 ? MissionLevel : FMath::Max(GroupLevel, GetHeroLevel())) + APWPlayerState::GetNotorietyLevelBonus(Notoriety);
	const bool bBoss = bMissionBoss || (bSpawnBoss && !bRetired);

	if (bMissionBoss)
	{
		CurrentFaction = MissionFaction;
	}
	else if (bRandomFaction && !bBoss && !FParse::Param(FCommandLine::Get(), TEXT("PWSelfTest")))
	{
		CurrentFaction = FMath::FRand() < 0.4f ? EPWFaction::Gilt : EPWFaction::Scrap;
	}
	else
	{
		CurrentFaction = Faction;
	}

	int32 Lieutenants = NumLieutenants;
	int32 Melee = NumMeleeMinions + APWPlayerState::GetNotorietyExtraMinions(Notoriety);
	if (Level >= 3 && Melee > 0)
	{
		++Lieutenants; // a brawler gets promoted
		--Melee;
	}

	const int32 Ring = Melee + Lieutenants + NumRangedMinions;
	int32 Index = 0;

	if (bBoss)
	{
		// Boss stands at the center.
		SpawnOne(EPWEnemyRank::Boss, Level, FindSpawnPoint(-1, Ring, 140.f), bMissionBoss ? MissionBossName : BossName);
	}
	for (int32 i = 0; i < Lieutenants; ++i)
	{
		SpawnOne(EPWEnemyRank::Lieutenant, Level, FindSpawnPoint(Index++, Ring, 110.f), FText::GetEmpty());
	}
	for (int32 i = 0; i < Melee; ++i)
	{
		SpawnOne(EPWEnemyRank::MeleeMinion, Level, FindSpawnPoint(Index++, Ring, 90.f), FText::GetEmpty());
	}
	for (int32 i = 0; i < NumRangedMinions; ++i)
	{
		SpawnOne(EPWEnemyRank::RangedMinion, Level, FindSpawnPoint(Index++, Ring, 90.f), FText::GetEmpty());
	}
}

void APWEnemySpawnGroup::BeginMission(int32 Level, const FText& InBossName, EPWFaction InFaction)
{
	GetWorldTimerManager().ClearTimer(RespawnTimer);
	for (const TWeakObjectPtr<APWEnemyCharacter>& Member : Members)
	{
		if (Member.IsValid())
		{
			Member->Destroy();
		}
	}
	Members.Reset();

	bMissionBoss = true;
	MissionLevel = FMath::Max(1, Level);
	MissionBossName = InBossName;
	MissionFaction = InFaction;
	SpawnGroup();
}

void APWEnemySpawnGroup::Retire()
{
	bMissionBoss = false;
	MissionLevel = 0;
	bRetired = true;
	if (IsCleared() && RespawnDelay > 0.f)
	{
		GetWorldTimerManager().SetTimer(RespawnTimer, this, &APWEnemySpawnGroup::SpawnGroup, bHasSpawned ? RespawnDelay : 0.5f, false);
	}
}

void APWEnemySpawnGroup::CallReinforcements(APWCharacterBase* Target)
{
	const APWEnemyCharacter* Boss = GetBoss();
	const int32 Level = Boss ? Boss->GetCharacterLevel() : FMath::Max(GroupLevel, GetHeroLevel());
	const int32 First = Members.Num();
	SpawnOne(EPWEnemyRank::MeleeMinion, Level, FindSpawnPoint(0, 3, 90.f), FText::GetEmpty());
	SpawnOne(EPWEnemyRank::MeleeMinion, Level, FindSpawnPoint(1, 3, 90.f), FText::GetEmpty());
	SpawnOne(EPWEnemyRank::RangedMinion, Level, FindSpawnPoint(2, 3, 90.f), FText::GetEmpty());
	for (int32 i = First; i < Members.Num(); ++i)
	{
		if (APWEnemyAIController* AI = Members[i].IsValid() ? Cast<APWEnemyAIController>(Members[i]->GetController()) : nullptr)
		{
			AI->Aggro(Target, false);
		}
	}
}

APWEnemyCharacter* APWEnemySpawnGroup::GetBoss() const
{
	for (const TWeakObjectPtr<APWEnemyCharacter>& Member : Members)
	{
		if (Member.IsValid() && !Member->IsDead() && Member->GetRank() == EPWEnemyRank::Boss)
		{
			return Member.Get();
		}
	}
	return nullptr;
}

FVector APWEnemySpawnGroup::FindSpawnPoint(int32 Index, int32 Count, float HalfHeight) const
{
	FVector Point = GetActorLocation();
	if (Index >= 0)
	{
		const float Angle = (2.f * PI * Index) / FMath::Max(1, Count);
		Point += FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * SpawnRadius;
	}

	// Snap to the navmesh if one exists, else to the ground below.
	if (UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
	{
		FNavLocation NavLocation;
		if (Nav->ProjectPointToNavigation(Point, NavLocation, FVector(200.f, 200.f, 500.f)))
		{
			return NavLocation.Location + FVector(0.f, 0.f, HalfHeight + 10.f);
		}
	}

	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(SpawnGround), false, this);
	if (GetWorld()->LineTraceSingleByChannel(Hit, Point + FVector(0, 0, 300.f), Point - FVector(0, 0, 2000.f), ECC_Visibility, Params))
	{
		return Hit.ImpactPoint + FVector(0.f, 0.f, HalfHeight + 10.f);
	}
	return Point + FVector(0.f, 0.f, HalfHeight);
}

void APWEnemySpawnGroup::SpawnOne(EPWEnemyRank Rank, int32 Level, const FVector& Location, const FText& NameOverride)
{
	const FRotator Facing(0.f, FMath::FRandRange(0.f, 360.f), 0.f);
	const FTransform Transform(Facing, Location);

	APWEnemyCharacter* Enemy = GetWorld()->SpawnActorDeferred<APWEnemyCharacter>(
		EnemyClass, Transform, this, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Enemy)
	{
		return;
	}

	Enemy->SetupEnemy(Rank, Level, this, NameOverride, CurrentFaction);
	Enemy->FinishSpawning(Transform);
	Members.Add(Enemy);
}

void APWEnemySpawnGroup::AlertGroup(APWCharacterBase* Target, APWEnemyCharacter* SourceMember)
{
	for (const TWeakObjectPtr<APWEnemyCharacter>& Member : Members)
	{
		if (Member.IsValid() && Member.Get() != SourceMember && !Member->IsDead())
		{
			if (APWEnemyAIController* AI = Cast<APWEnemyAIController>(Member->GetController()))
			{
				AI->Aggro(Target, false);
			}
		}
	}
}

void APWEnemySpawnGroup::OnMemberDied(APWEnemyCharacter* Member)
{
	const bool bMissionOnly = bMissionBoss || (bIsMissionTarget && !bRetired);
	if (IsCleared() && RespawnDelay > 0.f && !bMissionOnly)
	{
		GetWorldTimerManager().SetTimer(RespawnTimer, this, &APWEnemySpawnGroup::SpawnGroup, RespawnDelay, false);
	}
}

bool APWEnemySpawnGroup::IsCleared() const
{
	for (const TWeakObjectPtr<APWEnemyCharacter>& Member : Members)
	{
		if (Member.IsValid() && !Member->IsDead())
		{
			return false;
		}
	}
	return true;
}

#undef LOCTEXT_NAMESPACE
