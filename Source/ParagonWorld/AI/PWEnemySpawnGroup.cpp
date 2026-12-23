#include "AI/PWEnemySpawnGroup.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "Characters/PWEnemyCharacter.h"
#include "Game/PWGameMode.h"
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

void APWEnemySpawnGroup::SetupFrom(const APWEnemySpawnGroup* Template, const FText& InLocationName)
{
	if (Template)
	{
		EnemyClass = Template->EnemyClass;
		NumMeleeMinions = Template->NumMeleeMinions;
		NumRangedMinions = Template->NumRangedMinions;
		NumLieutenants = Template->NumLieutenants;
		Faction = Template->Faction;
		bRandomFaction = Template->bRandomFaction;
		GroupLevel = Template->GroupLevel;
		SpawnRadius = Template->SpawnRadius;
		RespawnDelay = Template->RespawnDelay;
	}
	bSpawnBoss = false;
	bIsMissionTarget = false;
	bSpawnOnMissionStart = false;
	bSpawnOnBeginPlay = true;
	LocationName = InLocationName;
}

void APWEnemySpawnGroup::SetupIndoor(const APWEnemySpawnGroup* Template, const FText& InLocationName, EPWFaction InFaction, float InRadius)
{
	SetupFrom(Template, InLocationName);
	NumMeleeMinions = 2;
	NumRangedMinions = 1;
	NumLieutenants = 0;
	Faction = InFaction;
	bRandomFaction = false;
	SpawnRadius = InRadius;
	RespawnDelay = 0.f;
	bSpawnOnBeginPlay = false;
	bIndoor = true;
}

void APWEnemySpawnGroup::SetupStreet(const FText& InLocationName, EPWFaction InFaction, float InRadius)
{
	SetupFrom(nullptr, InLocationName);
	Faction = InFaction;
	bRandomFaction = false;
	SpawnRadius = InRadius;
	bSpawnOnBeginPlay = false;
}

void APWEnemySpawnGroup::BeginPlay()
{
	Super::BeginPlay();
	// Mission groups wait for the contact to hand out the mission.
	if (bSpawnOnBeginPlay && !bSpawnOnMissionStart)
	{
		SpawnGroup();
	}
	if (PWRandomBehavioursEnabled() && !bIndoor)
	{
		GetWorldTimerManager().SetTimer(CatchUpTimer, this, &APWEnemySpawnGroup::CatchUpTick, 5.f, true, FMath::FRandRange(3.f, 8.f));
	}
}

void APWEnemySpawnGroup::SetRestsFarOff()
{
	bRestsFarOff = true;
	GetWorldTimerManager().SetTimer(RestTimer, this, &APWEnemySpawnGroup::RestTick, 0.5f, true, FMath::FRandRange(1.f, 1.5f));
}

void APWEnemySpawnGroup::RestTick()
{
	const APawn* Hero = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Hero)
	{
		return;
	}
	// (Awake a little further out than asleep, so a hero at the edge does not flick a camp on and off.)
	float Nearest = FVector::Dist(GetActorLocation(), Hero->GetActorLocation());
	for (const TWeakObjectPtr<APWEnemyCharacter>& Member : Members)
	{
		if (Member.IsValid()) { Nearest = FMath::Min(Nearest, FVector::Dist(Member->GetActorLocation(), Hero->GetActorLocation())); }
	}
	const bool bRest = Nearest > (bResting ? 20000.f : 23000.f);
	for (const TWeakObjectPtr<APWEnemyCharacter>& Member : Members)
	{
		APWEnemyCharacter* E = Member.Get();
		if (!E || E->IsDead() || E->IsActorTickEnabled() == !bRest)
		{
			continue;
		}
		E->SetActorTickEnabled(!bRest);
		if (UCharacterMovementComponent* Move = E->GetCharacterMovement()) { Move->SetComponentTickEnabled(!bRest); }
		if (AController* Mind = E->GetController()) { Mind->SetActorTickEnabled(!bRest); }
		TInlineComponentArray<USkeletalMeshComponent*> Bodies(E);
		for (USkeletalMeshComponent* Body : Bodies) { Body->SetComponentTickEnabled(!bRest); }
	}
	bResting = bRest;
}

void APWEnemySpawnGroup::CatchUpTick()
{
	CatchUpToHero(false);
}

bool APWEnemySpawnGroup::CatchUpToHero(bool bForce)
{
	const APWGameMode* GM = GetWorld()->GetAuthGameMode<APWGameMode>();
	if (!bHasSpawned || MissionLevel > 0 || bMissionBoss || IsMissionTarget() || (GM && (GM->GetMissionGroup() == this || GM->GetEventGroup() == this)))
	{
		return false;
	}
	const APWPlayerState* HeroPS = Cast<APWPlayerState>(UGameplayStatics::GetPlayerState(this, 0));
	const APawn* Hero = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!HeroPS || !Hero)
	{
		return false;
	}
	const int32 Wanted = FMath::Max(GroupLevel, HeroPS->GetHeroLevel()) + APWPlayerState::GetNotorietyLevelBonus(HeroPS->GetNotoriety());
	bool bBehind = false;
	TArray<APWEnemyCharacter*> Alive;
	for (const TWeakObjectPtr<APWEnemyCharacter>& M : Members)
	{
		APWEnemyCharacter* E = M.Get();
		if (!E || E->IsDead())
		{
			continue;
		}
		const APWEnemyAIController* AI = Cast<APWEnemyAIController>(E->GetController());
		// Leave alone anyone who is fighting, hurt, or special.
		if (!AI || AI->GetState() != EPWAIState::Idle || E->GetHealth() < E->GetMaxHealth() || E->GetRank() == EPWEnemyRank::Boss || E->GetRank() == EPWEnemyRank::Monster)
		{
			return false;
		}
		if (!bForce && FVector::DistSquared(E->GetActorLocation(), Hero->GetActorLocation()) < FMath::Square(4500.f))
		{
			return false;
		}
		bBehind |= E->GetCharacterLevel() < Wanted;
		Alive.Add(E);
	}
	if (!bBehind || Alive.Num() == 0)
	{
		return false;
	}
	for (APWEnemyCharacter* E : Alive)
	{
		E->Destroy();
	}
	SpawnGroup();
	return true;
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
	else if (bRandomFaction && !bBoss && PWRandomBehavioursEnabled())
	{
		const float Roll = FMath::FRand();
		CurrentFaction = Roll < 0.25f ? EPWFaction::Hollow : Roll < 0.55f ? EPWFaction::Gilt : EPWFaction::Scrap;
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
	int32 Ranged = NumRangedMinions;
	// A new hero's first bosses keep a small crew: two brawlers, no gunners, nobody promoted. (A bot playing a
	// level 2-3 hero with the starting powers was floored by the full crew in 13-21 seconds, five times of five.)
	if (bBoss && GetHeroLevel() <= 4 && Notoriety == 0)
	{
		Lieutenants = NumLieutenants;
		Melee = FMath::Min(NumMeleeMinions, 2);
		Ranged = 0;
	}
	// Up to level 9 a boss still keeps a short crew, now with one gunner: the owner, playing a level 6 hero, found the boss
	// with a full gang round it far too hard.
	else if (bBoss && GetHeroLevel() <= 9 && Notoriety == 0)
	{
		Lieutenants = NumLieutenants;
		Melee = FMath::Min(NumMeleeMinions, 2);
		Ranged = FMath::Min(NumRangedMinions, 1);
	}

	// From level 5 the gangs bring artillery. It stands in the ring with the rest: the middle of a
	// hideout is where mission crates and bombs go.
	const bool bSiege = Level >= 5 && !bBoss && CurrentFaction != EPWFaction::Hollow && CurrentFaction != EPWFaction::FirstNation && CurrentFaction != EPWFaction::GhostLegion && Melee + Lieutenants + Ranged >= 3;
	const int32 Ring = Melee + Lieutenants + Ranged + (bSiege ? 1 : 0);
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
	for (int32 i = 0; i < Ranged; ++i)
	{
		SpawnOne(EPWEnemyRank::RangedMinion, Level, FindSpawnPoint(Index++, Ring, 90.f), FText::GetEmpty());
	}
	if (bSiege)
	{
		SpawnOne(EPWEnemyRank::Siege, Level, FindSpawnPoint(Index++, Ring, 90.f), FText::GetEmpty());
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

APWEnemyCharacter* APWEnemySpawnGroup::SpawnMonster(int32 Level)
{
	const int32 Before = Members.Num();
	SpawnOne(EPWEnemyRank::Monster, FMath::Max(1, Level), FindSpawnPoint(-1, 1, 170.f), FText::GetEmpty());
	return Members.Num() > Before ? Members.Last().Get() : nullptr;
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
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	FCollisionObjectQueryParams Scenery;
	Scenery.AddObjectTypesToQuery(ECC_WorldStatic);
	Scenery.AddObjectTypesToQuery(ECC_WorldDynamic);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(SpawnGround), false, this);
	const FCollisionShape Body = FCollisionShape::MakeCapsule(55.f, HalfHeight);

	// Try the ring position first; if a bench, kiosk or wall is in the way, pull in towards the centre.
	FVector Best = GetActorLocation() + FVector(0.f, 0.f, HalfHeight);
	static const float RadiusScales[] = { 1.f, 0.7f, 1.35f, 0.4f, 0.f };
	for (int32 Try = 0; Try < UE_ARRAY_COUNT(RadiusScales); ++Try)
	{
		FVector Point = GetActorLocation();
		if (Index >= 0)
		{
			const float Angle = (2.f * PI * Index) / FMath::Max(1, Count);
			Point += FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * SpawnRadius * RadiusScales[Try];
		}

		// Snap to the navmesh if one exists, else to the ground below.
		FVector Candidate = Point + FVector(0.f, 0.f, HalfHeight);
		FNavLocation NavLocation;
		FHitResult Hit;
		if (Nav && Nav->ProjectPointToNavigation(Point, NavLocation, FVector(200.f, 200.f, 500.f)))
		{
			Candidate = NavLocation.Location + FVector(0.f, 0.f, HalfHeight + 10.f);
		}
		else if (GetWorld()->LineTraceSingleByChannel(Hit, Point + FVector(0, 0, 300.f), Point - FVector(0, 0, 2000.f), ECC_Visibility, Params))
		{
			Candidate = Hit.ImpactPoint + FVector(0.f, 0.f, HalfHeight + 10.f);
		}

		if (Try == 0)
		{
			Best = Candidate;
		}
		// Lifted a little so the floor itself does not count as an obstacle.
		if (!GetWorld()->OverlapAnyTestByObjectType(Candidate + FVector(0.f, 0.f, 25.f), FQuat::Identity, Scenery, Body, Params))
		{
			return Candidate;
		}
		if (Index < 0)
		{
			break; // the centre has no ring to shrink
		}
	}
	return Best;
}

void APWEnemySpawnGroup::SpawnOne(EPWEnemyRank Rank, int32 Level, const FVector& Location, const FText& NameOverride)
{
	// A gang hangs about in a huddle: those round the outside face in towards the middle, give or take, not any which way.
	FRotator Facing(0.f, FMath::FRandRange(0.f, 360.f), 0.f);
	const FVector In = GetActorLocation() - Location;
	if (In.SizeSquared2D() > FMath::Square(60.f))
	{
		Facing.Yaw = In.Rotation().Yaw + (Facing.Yaw / 360.f - 0.5f) * 50.f;
		++NumFacingIn;
	}
	const FTransform Transform(Facing, Location);

	APWEnemyCharacter* Enemy = GetWorld()->SpawnActorDeferred<APWEnemyCharacter>(
		EnemyClass, Transform, this, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Enemy)
	{
		return;
	}

	Enemy->SetupEnemy(Rank, Level, this, NameOverride, CurrentFaction);
	Enemy->FinishSpawning(Transform);
	if (APWEnemyAIController* Mind = bIndoor ? Cast<APWEnemyAIController>(Enemy->GetController()) : nullptr)
	{
		// Indoors a gang holds its own room: it does not come running from the far end of a hall the moment the door opens.
		Mind->SetAggroRadius(1100.f);
	}
	if (bIndoor && Rank == EPWEnemyRank::Boss)
	{
		// A boss is built for the street. Under a low ceiling it is made to fit: head clear of the roof, and not so wide
		// that it fills the room and pins the hero in a corner.
		FCollisionQueryParams Params(FName(TEXT("PWCeiling")), false, Enemy);
		// How much room there is over a spot: measured from chest height, over the spot and at four points round it, so a
		// bench or a planter on the floor is not taken for a roof. A point behind a wall is another room's ceiling.
		auto RoomOver = [this, &Params](const FVector& Spot, float& FloorZ)
		{
			float Room = 100000.f;
			FHitResult Floor;
			if (!GetWorld()->LineTraceSingleByChannel(Floor, Spot + FVector(0.f, 0.f, 40.f), Spot - FVector(0.f, 0.f, 400.f), ECC_Visibility, Params))
			{
				return -1.f;
			}
			FloorZ = Floor.ImpactPoint.Z;
			const FVector Chest = Floor.ImpactPoint + FVector(0.f, 0.f, 150.f);
			for (int32 Probe = 0; Probe < 5; ++Probe)
			{
				const FVector At = Chest + (Probe == 0 ? FVector::ZeroVector : FRotator(0.f, Probe * 90.f, 0.f).Vector() * 250.f);
				FHitResult Wall, Roof;
				if (Probe > 0 && GetWorld()->LineTraceSingleByChannel(Wall, Chest, At, ECC_Visibility, Params)) { continue; }
				if (GetWorld()->LineTraceSingleByChannel(Roof, At, At + FVector(0.f, 0.f, 3000.f), ECC_Visibility, Params) && !Roof.bStartPenetrating)
				{
					Room = FMath::Min(Room, Roof.ImpactPoint.Z - Floor.ImpactPoint.Z);
				}
			}
			return Room;
		};
		const float Tall = Enemy->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() * 2.f * 1.3f; // (the model's head and shoulders stand above its capsule)
		float FloorZ = Location.Z;
		float Clearance = RoomOver(Location, FloorZ);
		if (Clearance >= 0.f && Clearance < Tall + 40.f)
		{
			// Under a stair or an awning with open floor beside it, the boss steps out from under it sooner than shrink.
			const FVector Feet(Location.X, Location.Y, FloorZ);
			for (int32 Try = 0; Try < 8; ++Try)
			{
				const FVector Side = Feet + FRotator(0.f, Try * 90.f + 45.f, 0.f).Vector() * (Try < 4 ? 350.f : 600.f);
				FHitResult Wall;
				if (GetWorld()->LineTraceSingleByChannel(Wall, Feet + FVector(0.f, 0.f, 150.f), Side + FVector(0.f, 0.f, 150.f), ECC_Visibility, Params)) { continue; }
				float SideZ = FloorZ;
				const float SideRoom = RoomOver(Side, SideZ);
				if (SideRoom >= Tall + 40.f && FMath::Abs(SideZ - FloorZ) < 30.f)
				{
					Enemy->AddActorWorldOffset(FVector(Side.X - Feet.X, Side.Y - Feet.Y, SideZ - FloorZ));
					Clearance = SideRoom;
					break;
				}
			}
		}
		if (Clearance < 0.f) { Clearance = 100000.f; }
		IndoorBossClearance = Clearance;
		UE_LOG(LogParagonWorld, Display, TEXT("Indoor boss: %.0f cm of room where it waits"), FMath::Min(Clearance, 9999.f));
		// (40 cm of air is left over its head: a head that just touches the roof still looks jammed in.)
		IndoorBossScale = FMath::Clamp((Clearance - 40.f) / Tall, 0.6f, 1.f);
		if (IndoorBossScale < 0.98f)
		{
			Enemy->SetActorScale3D(FVector(IndoorBossScale));
			Enemy->AddActorWorldOffset(FVector(0.f, 0.f, -Enemy->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() * (1.f - IndoorBossScale)));
		}
	}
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
