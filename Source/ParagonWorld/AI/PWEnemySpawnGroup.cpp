#include "AI/PWEnemySpawnGroup.h"
#include "AI/PWEnemyAIController.h"
#include "ParagonWorld.h"
#include "Components/BillboardComponent.h"
#include "Engine/World.h"
#include "NavigationSystem.h"
#include "TimerManager.h"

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

void APWEnemySpawnGroup::SpawnGroup()
{
	if (!EnemyClass)
	{
		return;
	}

	Members.RemoveAll([](const TWeakObjectPtr<APWEnemyCharacter>& M) { return !M.IsValid() || M->IsDead(); });
	bHasSpawned = true;

	const int32 Total = NumMeleeMinions + NumRangedMinions + (bSpawnBoss ? 1 : 0);
	int32 Index = 0;

	if (bSpawnBoss)
	{
		// Boss stands at the center.
		SpawnOne(EPWEnemyRank::Boss, FindSpawnPoint(-1, Total, 140.f), BossName);
	}
	for (int32 i = 0; i < NumMeleeMinions; ++i)
	{
		SpawnOne(EPWEnemyRank::MeleeMinion, FindSpawnPoint(Index++, Total, 90.f), FText::GetEmpty());
	}
	for (int32 i = 0; i < NumRangedMinions; ++i)
	{
		SpawnOne(EPWEnemyRank::RangedMinion, FindSpawnPoint(Index++, Total, 90.f), FText::GetEmpty());
	}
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

void APWEnemySpawnGroup::SpawnOne(EPWEnemyRank Rank, const FVector& Location, const FText& NameOverride)
{
	const FRotator Facing(0.f, FMath::FRandRange(0.f, 360.f), 0.f);
	const FTransform Transform(Facing, Location);

	APWEnemyCharacter* Enemy = GetWorld()->SpawnActorDeferred<APWEnemyCharacter>(
		EnemyClass, Transform, this, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Enemy)
	{
		return;
	}

	Enemy->SetupEnemy(Rank, GroupLevel, this, NameOverride);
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
	if (IsCleared() && RespawnDelay > 0.f && !bIsMissionTarget)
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
