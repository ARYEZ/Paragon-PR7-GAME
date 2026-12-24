#include "Game/PWGameMode.h"
#include "Core/PWSound.h"
#include "Core/PWFeel.h"
#include "Actors/PWCityLife.h"
#include "Actors/PWCityLook.h"
#include "Actors/PWArchive.h"
#include "Actors/PWInterior.h"
#include "Actors/PWMissionDoor.h"
#include "Actors/PWZoneBuilder.h"
#include "Actors/PWZoneCrowd.h"
#include "Game/PWSaveGame.h"
#include "Characters/PWAllyCharacter.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Core/PWAssetSettings.h"
#include "UObject/UnrealType.h"
#include "UObject/SoftObjectPtr.h"
#include "Misc/CommandLine.h"
#include "Actors/PWPowerVisual.h"
#include "AbilitySystemComponent.h"
#include "GAS/PWAttributeSet.h"
#include "ParagonWorld.h"
#include "AI/PWEnemySpawnGroup.h"
#include "Characters/PWEnemyCharacter.h"
#include "Characters/PWPlayerCharacter.h"
#include "Game/PWContactNPC.h"
#include "NavigationSystem.h"
#include "NavMesh/RecastNavMesh.h"
#include "GameFramework/PlayerStart.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "NavigationPath.h"
#include "AI/PWEnemyAIController.h"
#include "Actors/PWMissionObject.h"
#include "Actors/PWExplorationMarker.h"
#include "Actors/PWPlaque.h"
#include "Game/PWFieldFiles.h"
#include "Actors/PWCrossing.h"
#include "Actors/PWStoryStage.h"
#include "Game/PWMastery.h"
#include "Actors/PWHostage.h"
#include "Game/PWPlayerState.h"
#include "UI/PWHUD.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/LocalLightComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/PostProcessVolume.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "HAL/IConsoleManager.h"
#include "LevelSequenceActor.h"
#include "LevelSequencePlayer.h"

APWGameMode::APWGameMode()
{
	DefaultPawnClass = APWPlayerCharacter::StaticClass();
	PlayerStateClass = APWPlayerState::StaticClass();
	HUDClass = APWHUD::StaticClass();
}

void APWGameMode::ExpandNavigation()
{
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!Nav)
	{
		return;
	}

	// Paths are cut for a slim body by default, so lieutenants and bosses scrape along every wall and
	// fence post. Leave room for the wide ones; the small fry just walk a little further from the walls.
	if (ARecastNavMesh* Recast = Cast<ARecastNavMesh>(Nav->GetDefaultNavDataInstance()))
	{
		const float WideBody = 70.f;
		if (Recast->AgentRadius < WideBody)
		{
			UE_LOG(LogParagonWorld, Display, TEXT("Navigation agent radius raised from %.0f to %.0f"), Recast->AgentRadius, WideBody);
			Recast->AgentRadius = WideBody;
			Recast->RebuildAll();
		}
	}

	TActorIterator<ANavMeshBoundsVolume> VolumeIt(GetWorld());
	if (!VolumeIt)
	{
		return;
	}
	ANavMeshBoundsVolume* Volume = *VolumeIt;

	// Everywhere the game takes place, plus room to chase and flee.
	FBox Area(ForceInit);
	for (TActorIterator<APWEnemySpawnGroup> It(GetWorld()); It; ++It) { Area += It->GetActorLocation(); }
	for (TActorIterator<APWContactNPC> It(GetWorld()); It; ++It) { Area += It->GetActorLocation(); }
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It) { Area += It->GetActorLocation(); }
	if (!Area.IsValid)
	{
		return;
	}
	Area = Area.ExpandBy(FVector(5000.f, 5000.f, 0.f));
	Area.Min.Z -= 600.f;
	Area.Max.Z += 1200.f;
	// The insides of mission doors are far below the streets, and villains have to find their way about down there too.
	Area += FBox::BuildAABB(InteriorSlot, FVector(11000.f, 11000.f, 6500.f));
	// ...and the ones under an open sky are far above them.
	Area += FBox::BuildAABB(FVector(InteriorSlot.X, InteriorSlot.Y, APWInterior::Height), FVector(11000.f, 11000.f, 6500.f));

	const FBox Current = Volume->GetComponentsBoundingBox(true);
	if (!Current.IsValid || Current.IsInside(Area))
	{
		return;
	}
	const FBox Wanted = Current + Area;
	const FVector CurrentSize = Current.GetSize();
	const FVector WantedSize = Wanted.GetSize();
	if (CurrentSize.GetMin() < 1.f)
	{
		return;
	}
	if (USceneComponent* VolumeRoot = Volume->GetRootComponent())
	{
		VolumeRoot->SetMobility(EComponentMobility::Movable);
	}
	Volume->SetActorScale3D(Volume->GetActorScale3D() * (WantedSize / CurrentSize));
	Volume->AddActorWorldOffset(Wanted.GetCenter() - Volume->GetComponentsBoundingBox(true).GetCenter());
	Nav->OnNavigationBoundsUpdated(Volume);
	UE_LOG(LogParagonWorld, Display, TEXT("Navigation bounds stretched from %s to %s"), *CurrentSize.ToCompactString(), *Volume->GetComponentsBoundingBox(true).GetSize().ToCompactString());
}

void APWGameMode::PinCharacterAssets()
{
	PinnedAssets.Reset();
	const UPWAssetSettings* Settings = UPWAssetSettings::Get();
	// Every soft reference in the settings, however deeply nested (visual structs, maps, arrays).
	for (TPropertyValueIterator<FSoftObjectProperty> It(UPWAssetSettings::StaticClass(), Settings); It; ++It)
	{
		const FSoftObjectPtr* Ref = static_cast<const FSoftObjectPtr*>(It.Value());
		if (Ref && !Ref->IsNull())
		{
			if (UObject* Loaded = Ref->LoadSynchronous())
			{
				PinnedAssets.AddUnique(Loaded);
			}
		}
	}
	UE_LOG(LogParagonWorld, Display, TEXT("Holding %d character assets loaded for the session."), PinnedAssets.Num());
}

void APWGameMode::BeginPlay()
{
	Super::BeginPlay();

	// Which zone this level is, and whether the hero has just travelled here.
	UPWZoneSubsystem* Zones = UPWZoneSubsystem::Get(this);
	ZoneId = FName(*UGameplayStatics::ParseOption(OptionsString, TEXT("zone")));
	if (!UPWZoneSubsystem::Find(ZoneId))
	{
		ZoneId = UPWZoneSubsystem::CityId;
	}
	const FName WantedAnchor(*UGameplayStatics::ParseOption(OptionsString, TEXT("arrive")));
	const bool bTrip = Zones && Zones->bTravelling && Zones->PendingZone == ZoneId;

	PinCharacterAssets();
	// (Before the zones part ways: the test fight comes to the hero in whichever zone the save opens.)
	const bool bGhostFight = FParse::Param(FCommandLine::Get(), TEXT("PWGhostFight"));
	if ((bGhostFight || FParse::Param(FCommandLine::Get(), TEXT("PWNationFight"))) && !FParse::Param(FCommandLine::Get(), TEXT("PWSelfTest")))
	{
		TestFightFaction = bGhostFight ? EPWFaction::GhostLegion : EPWFaction::FirstNation;
		GetWorldTimerManager().SetTimer(NationTimer, this, &APWGameMode::TickNationFight, 1.f, true, 6.f);
	}
	if (!IsCityZone())
	{
		BeginZone(WantedAnchor);
		return;
	}
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
	{
		InteriorSlot = FVector(It->GetActorLocation().X, It->GetActorLocation().Y, 0.f);
		FPWZoneAnchor& Start = ZoneAnchors.AddDefaulted_GetRef();
		Start.AnchorId = UPWZoneSubsystem::CityStart;
		FindSolidGround(It->GetActorLocation(), Start.Location);
		Start.Facing = It->GetActorRotation();
		break;
	}
	// (After the fourth contact, so that the streets are laid out exactly as they were before there was a line.)
	FTimerHandle StationHandle;
	GetWorldTimerManager().SetTimer(StationHandle, this, &APWGameMode::SpawnCityStation, 4.2f, false);
	if (bTrip)
	{
		BeginArrival(WantedAnchor.IsNone() ? UPWZoneSubsystem::CityStart : WantedAnchor);
	}
	else
	{
		if (Zones)
		{
			Zones->ClearTrip();
		}
		FTimerHandle ResumeHandle;
		GetWorldTimerManager().SetTimer(ResumeHandle, this, &APWGameMode::ResumeSavedZone, 0.3f, false);
	}
	InteriorSlot.Z = -APWInterior::Depth;
	ExpandNavigation();
	APWPowerVisual::PreloadEffects();
	PWSound::SetStreet(GetWorld());
	GetWorld()->SpawnActor<APWCityLook>(APWCityLook::StaticClass(), FTransform::Identity);
	if (!FParse::Param(FCommandLine::Get(), TEXT("PWNoCityLife"))) { GetWorld()->SpawnActor<APWCityLife>(APWCityLife::StaticClass(), FTransform::Identity); }
	// (A moment later: the saved hero has to be loaded first, to know which places are already found.)
	FTimerHandle PlacesHandle;
	GetWorldTimerManager().SetTimer(PlacesHandle, this, &APWGameMode::SpawnExplorationMarkers, 1.f, false);
	FTimerHandle RiftHandle;
	GetWorldTimerManager().SetTimer(RiftHandle, this, &APWGameMode::SpawnRiftContact, 2.f, false);
	FTimerHandle WatchHandle;
	GetWorldTimerManager().SetTimer(WatchHandle, this, &APWGameMode::SpawnWatchContact, 2.5f, false);
	FTimerHandle GangsHandle;
	GetWorldTimerManager().SetTimer(GangsHandle, this, &APWGameMode::SpawnExtraGangs, 3.f, false);
	// (After the gangs, so that the streets are laid out exactly as they were before there was a fourth contact.)
	FTimerHandle BreachHandle;
	GetWorldTimerManager().SetTimer(BreachHandle, this, &APWGameMode::SpawnBreachContact, 3.5f, false);
	GetWorldTimerManager().SetTimer(DoorTimer, this, &APWGameMode::UpdateDoors, 0.25f, true);
	GetWorldTimerManager().SetTimer(MasteryTimer, this, &APWGameMode::TickMastery, 0.2f, true);

	NextEventTime = GetWorld()->GetTimeSeconds() + FMath::FRandRange(75.f, 120.f);
	GetWorldTimerManager().SetTimer(EventTimer, this, &APWGameMode::UpdateStreetEvent, 1.f, true);

	// Marketplace demo maps often ship with an auto-playing fly-through cinematic that steals
	// the camera from the hero. Stop them now and again shortly after (level blueprints may
	// start them a moment after BeginPlay).
	// The demo city's post-process turns fast camera moves into a smear; keep combat readable.
	if (IConsoleVariable* MotionBlur = IConsoleManager::Get().FindConsoleVariable(TEXT("r.MotionBlurQuality")))
	{
		MotionBlur->Set(0, ECVF_SetByGameSetting);
	}

	StopLevelCinematics();
	for (const float Delay : { 0.2f, 1.f, 3.f })
	{
		FTimerHandle CineHandle;
		GetWorldTimerManager().SetTimer(CineHandle, this, &APWGameMode::StopLevelCinematics, Delay, false);
	}

	// A returning hero has already done the authored mission: its group is just a street gang now.
	if (GetMissionsCompleted() > 0)
	{
		for (TActorIterator<APWEnemySpawnGroup> It(GetWorld()); It; ++It)
		{
			if (It->IsMissionTarget())
			{
				It->Retire();
			}
		}
	}

	// No contact placed in the level: hand the mission out automatically so the loop is testable.
	bool bHasContact = false;
	for (TActorIterator<APWContactNPC> It(GetWorld()); It; ++It)
	{
		bHasContact = true;
		break;
	}

	if (!bHasContact && FindMissionTargetGroup())
	{
		FTimerHandle Handle;
		GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this]() { AcceptMission(nullptr); }), 2.f, false);
	}
	else if (bHasContact)
	{
		ShowMessage(TEXT("Find your contact and press E to talk."), FLinearColor(0.6f, 0.9f, 1.f), 6.f);
	}
}

// ---------------------------------------------------------------------------
// Mission doors
// ---------------------------------------------------------------------------

APWInterior* APWGameMode::OpenInterior(int32 Index)
{
	CloseInterior();
	const TArray<FPWInteriorSettings>& All = UPWAssetSettings::Get()->Interiors;
	FPWInteriorSettings Def;
	if (All.Num() > 0)
	{
		Def = All[((Index % All.Num()) + All.Num()) % All.Num()];
	}
	if (Def.Name.IsEmpty())
	{
		Def.Name = TEXT("the back rooms");
	}
	Interior = GetWorld()->SpawnActor<APWInterior>(APWInterior::StaticClass(), FTransform(FVector(InteriorSlot.X, InteriorSlot.Y, Def.bOpenAir ? APWInterior::Height : InteriorSlot.Z)));
	if (Interior)
	{
		Interior->Open(Def);
	}
	return Interior;
}

void APWGameMode::CloseInterior()
{
	if (Interior)
	{
		Interior->Destroy();
		Interior = nullptr;
		if (UPWZoneSubsystem* Zones = UPWZoneSubsystem::Get(this))
		{
			Zones->ForgetDoor();
		}
	}
}

bool APWGameMode::IsHeroInside() const
{
	return Interior && Interior->IsHeroInside();
}

APWArchive* APWGameMode::GetArchive() const
{
	return Cast<APWArchive>(Interior);
}

APWArchive* APWGameMode::OpenArchive()
{
	if (APWArchive* Open = GetArchive())
	{
		return Open;
	}
	CloseInterior();
	bInteriorPopulated = false;
	FPWInteriorSettings Def;
	Def.Name = TEXT("the Infinite Archive");
	Def.FillLight = 0.35f;
	Interior = GetWorld()->SpawnActor<APWArchive>(APWArchive::StaticClass(), FTransform(FVector(InteriorSlot.X, InteriorSlot.Y, -APWInterior::Depth)));
	if (Interior)
	{
		Interior->Open(Def);
	}
	return GetArchive();
}

bool APWGameMode::IsAtArchiveQuay(const AActor* Who) const
{
	return bArchiveQuay && Who && FVector::DistSquared2D(Who->GetActorLocation(), ArchiveQuay) < FMath::Square(450.f) && FMath::Abs(Who->GetActorLocation().Z - ArchiveQuay.Z) < 500.f;
}

void APWGameMode::ArchiveEnter(APWPlayerCharacter* Player)
{
	APWArchive* Story = GetArchive();
	if (!Player || !Story)
	{
		return;
	}
	// The quay is the way back out, also for a hero who stops playing while aboard.
	if (UPWZoneSubsystem* Zones = UPWZoneSubsystem::Get(this))
	{
		Zones->RememberDoor(FName(*Story->GetPlaceName()), ArchiveQuay);
		if (const APWPlayerState* PS = Player->GetPlayerState<APWPlayerState>()) { PS->SaveProgress(); }
	}
	MoveHero(Player, Story->GetEntry(), Story->GetEntryRotation());
	Story->SetHeroInside(true);
	APWHUD::ShowPlaceCard(this, TEXT("The Infinite Archive"), TEXT("Customs, aboard the Survey lander"));
}

void APWGameMode::ArchiveMove(APWPlayerCharacter* Player, const FVector& Feet, float Yaw, const FString& Title, const FString& Under)
{
	if (!Player || !GetArchive())
	{
		return;
	}
	MoveHero(Player, Feet, FRotator(0.f, Yaw, 0.f));
	APWHUD::ShowPlaceCard(this, Title, Under);
}

void APWGameMode::ArchiveLeave(APWPlayerCharacter* Player)
{
	APWArchive* Story = GetArchive();
	if (!Player || !Story)
	{
		return;
	}
	Story->SetHeroInside(false);
	MoveHero(Player, ArchiveQuay, FRotator::ZeroRotator);
	if (UPWZoneSubsystem* Zones = UPWZoneSubsystem::Get(this))
	{
		Zones->ForgetDoor();
		if (const APWPlayerState* PS = Player->GetPlayerState<APWPlayerState>()) { PS->SaveProgress(); }
	}
	ShowMessage(TEXT("Back on the quay. Evi will take you up again whenever you like."), FLinearColor(1.f, 0.85f, 0.2f), 5.f);
}

APWMissionDoor* APWGameMode::FindDoorInRange(const AActor* Player) const
{
	if (ExitDoor.IsValid() && ExitDoor->IsInRange(Player))
	{
		return ExitDoor.Get();
	}
	return (StreetDoor.IsValid() && StreetDoor->IsInRange(Player)) ? StreetDoor.Get() : nullptr;
}

void APWGameMode::SpawnBreachContact()
{
	if (BreachContact.IsValid())
	{
		return;
	}
	const APWContactNPC* First = nullptr;
	for (TActorIterator<APWContactNPC> It(GetWorld()); It && !First; ++It)
	{
		First = *It;
	}
	FVector Best = FVector::ZeroVector;
	if (!First || !FindQuietSpot(First, WatchContact.Get(), Best))
	{
		return;
	}
	const FVector Where = Best + FVector(0.f, 0.f, 94.f);
	const FRotator Facing(0.f, (First->GetActorLocation() - Where).Rotation().Yaw, 0.f);
	APWContactNPC* Breach = GetWorld()->SpawnActorDeferred<APWContactNPC>(APWContactNPC::StaticClass(), FTransform(Facing, Where), this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Breach)
	{
		Breach->ContactName = FText::FromString(TEXT("Captain Oriel Dask"));
		Breach->bBreachContact = true;
		Breach->MinLevel = 2;
		Breach->PlaceholderColor = FLinearColor(0.35f, 0.5f, 0.95f);
		Breach->FinishSpawning(FTransform(Facing, Where));
		BreachContact = Breach;
	}
}

bool APWGameMode::FindDoorSpot(int32 Turn, const APWContactNPC* Near, FVector& OutSpot, FRotator& OutFacing) const
{
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	FNavLocation Home;
	if (!Near || !Nav || !Nav->ProjectPointToNavigation(Near->GetActorLocation(), Home, FVector(200.f, 200.f, 400.f)))
	{
		return false;
	}
	struct FPlace { FVector Spot; FRotator Facing; bool bWall; };
	TArray<FPlace> Places;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(PWDoorWall), false);
	const FCollisionObjectQueryParams Walls(ECC_WorldStatic);
	for (int32 Dir = 0; Dir < 16; ++Dir)
	{
		for (const float Distance : { 2200.f, 3400.f, 4600.f })
		{
			const FVector Probe = Near->GetActorLocation() + FRotator(0.f, Dir * 22.5f, 0.f).Vector() * Distance;
			FNavLocation OnNav;
			FVector Feet;
			// Street level, real open ground, and somewhere the hero can walk to from the contact.
			if (!Nav->ProjectPointToNavigation(Probe, OnNav, FVector(200.f, 200.f, 600.f)) || FMath::Abs(OnNav.Location.Z - Home.Location.Z) > 60.f || !IsOpenStreet(OnNav.Location, Feet))
			{
				continue;
			}
			const UNavigationPath* Route = UNavigationSystemV1::FindPathToLocationSynchronously(GetWorld(), Home.Location, OnNav.Location);
			if (!Route || !Route->IsValid() || Route->IsPartial())
			{
				continue;
			}
			FPlace Place;
			Place.Spot = Feet;
			Place.Facing = FRotator(0.f, (Home.Location - OnNav.Location).Rotation().Yaw, 0.f);
			Place.bWall = false;
			// The nearest wall round here: a door belongs in the side of a building.
			float BestDist = 2200.f;
			for (int32 Side = 0; Side < 8; ++Side)
			{
				const FVector Out = FRotator(0.f, Side * 45.f, 0.f).Vector();
				const FVector From = Feet + FVector(0.f, 0.f, 120.f);
				FHitResult Low, High, Ground;
				if (!GetWorld()->LineTraceSingleByObjectType(Low, From, From + Out * BestDist, Walls, Params) || FMath::Abs(Low.ImpactNormal.Z) > 0.2f || Low.Distance < 250.f)
				{
					continue;
				}
				// A wall, not a bench or a railing: it is still there well above head height.
				const FVector Up(0.f, 0.f, 220.f);
				if (!GetWorld()->LineTraceSingleByObjectType(High, From + Up, From + Up + Out * (Low.Distance + 80.f), Walls, Params) || FMath::Abs(High.Distance - Low.Distance) > 45.f)
				{
					continue;
				}
				// Room to stand in front of it, on the same ground.
				const FVector Normal = Low.ImpactNormal.GetSafeNormal2D();
				const FVector Before = Low.ImpactPoint + Normal * 150.f;
				FNavLocation Stand;
				if (Normal.IsNearlyZero() || !Nav->ProjectPointToNavigation(Before - FVector(0.f, 0.f, 120.f), Stand, FVector(70.f, 70.f, 160.f)) || FMath::Abs(Stand.Location.Z - OnNav.Location.Z) > 50.f
					|| !GetWorld()->LineTraceSingleByObjectType(Ground, Before, Before - FVector(0.f, 0.f, 400.f), Walls, Params))
				{
					continue;
				}
				BestDist = Low.Distance;
				Place.Spot = FVector(Low.ImpactPoint.X, Low.ImpactPoint.Y, Ground.ImpactPoint.Z) + Normal * 4.f;
				Place.Facing = FRotator(0.f, Normal.Rotation().Yaw, 0.f);
				Place.bWall = true;
			}
			Places.Add(Place);
		}
	}
	const TArray<FPlace> InWalls = Places.FilterByPredicate([](const FPlace& P) { return P.bWall; });
	const TArray<FPlace>& Pool = InWalls.Num() > 0 ? InWalls : Places;
	if (Pool.Num() == 0)
	{
		return false;
	}
	// A different door each time, the same ones in the same order every session.
	const FPlace& Chosen = Pool[(((Turn * 5) % Pool.Num()) + Pool.Num()) % Pool.Num()];
	OutSpot = Chosen.Spot;
	OutFacing = Chosen.Facing;
	return true;
}

FString APWGameMode::PrepareDoorMission(APWContactNPC* Contact, int32 HeroLevel)
{
	static const TCHAR* const ScrapNames[] = { TEXT("Piston Marrek"), TEXT("Warden Krull"), TEXT("Big Sal Ferro") };
	static const TCHAR* const GiltNames[] = { TEXT("Chancellor Veyl"), TEXT("Sister Aurum"), TEXT("The Assayer") };
	static const TCHAR* const HollowNames[] = { TEXT("The Nest Mother"), TEXT("Pale Gnawer"), TEXT("The Thing in the Vents") };
	static const TCHAR* const Citizens[] = { TEXT("Professor Wen Halloran"), TEXT("Officer Tobias Reyne"), TEXT("Mina Calder"), TEXT("Dr. Imre Solace"), TEXT("Councilwoman Adaeze Roth") };

	const int32 Kind = FMath::Abs(ForceDoorKind >= 0 ? ForceDoorKind : DoorJobsDone) % 3;
	bMissionInside = true;
	bInteriorPopulated = false;
	bMissionArcRift = false;
	MissionArcPart = 0;
	InsideLevel = HeroLevel;
	InsideFaction = static_cast<EPWFaction>((DoorJobsDone / 3 + Kind) % 3);
	LastMissionFaction = InsideFaction;

	const APWInterior* Inside = OpenInterior(ForceInterior >= 0 ? ForceInterior : DoorJobsDone);
	const FString Place = Inside ? Inside->GetPlaceName() : FString(TEXT("the back rooms"));

	// The door in the street.
	FVector Spot = FVector::ZeroVector;
	FRotator Facing = FRotator::ZeroRotator;
	if (!FindDoorSpot(DoorJobsDone, Contact, Spot, Facing))
	{
		// Nowhere better: a few steps from the contact.
		Facing = Contact ? FRotator(0.f, Contact->GetActorRotation().Yaw, 0.f) : FRotator::ZeroRotator;
		Spot = (Contact ? Contact->GetActorLocation() : FVector(InteriorSlot.X, InteriorSlot.Y, 200.f)) + Facing.RotateVector(FVector(0.f, 380.f, 0.f));
		FVector Feet;
		if (IsOpenStreet(Spot, Feet)) { Spot = Feet; }
	}
	if (APWMissionDoor* Door = GetWorld()->SpawnActor<APWMissionDoor>(APWMissionDoor::StaticClass(), FTransform(Facing, Spot)))
	{
		Door->Setup(Place, false);
		Door->SetOpen(false);
		StreetDoor = Door;
	}
	// Which street is that? The nearest gang hangout has a name.
	FString Street;
	float Nearest = TNumericLimits<float>::Max();
	for (TActorIterator<APWEnemySpawnGroup> It(GetWorld()); It; ++It)
	{
		const float Dist = FVector::DistSquared2D(It->GetActorLocation(), Spot);
		if (!It->IsIndoor() && !It->GetLocationName().IsEmpty() && Dist < Nearest)
		{
			Nearest = Dist;
			Street = It->GetLocationName().ToString();
		}
	}
	const FString WayIn = Street.IsEmpty() ? FString(TEXT("I have marked the way in.")) : FString::Printf(TEXT("I have marked the way in, over by %s."), *Street);
	UE_LOG(LogParagonWorld, Display, TEXT("Door mission %d: kind %d in %s, door at %s facing %.0f"), DoorJobsDone + 1, Kind, *Place, *Spot.ToCompactString(), Facing.Yaw);

	if (Kind == 1)
	{
		MissionType = EPWMissionType::Recover;
		RecoverTarget = 3; // (the real number is known once the inside has loaded)
		return FString::Printf(TEXT("Evidence. Cases of it, sitting inside %s while a gang decides what to burn first. %s Get in, search every case, and walk back out."), *Place, *WayIn);
	}
	if (Kind == 2)
	{
		MissionType = EPWMissionType::Rescue;
		InsideHostageName = Citizens[RescuesDone % UE_ARRAY_COUNT(Citizens)];
		return FString::Printf(TEXT("They are holding %s inside %s. If my unit storms that door, the hostage does not live through it. One hero might get them out. %s Deal with the guards, free them, and bring them back to me."), *InsideHostageName, *Place, *WayIn);
	}
	MissionType = EPWMissionType::BossHunt;
	const int32 Pick = DoorJobsDone / 3;
	MissionBossName = InsideFaction == EPWFaction::Gilt ? GiltNames[Pick % UE_ARRAY_COUNT(GiltNames)]
		: InsideFaction == EPWFaction::Hollow ? HollowNames[Pick % UE_ARRAY_COUNT(HollowNames)] : ScrapNames[Pick % UE_ARRAY_COUNT(ScrapNames)];
	if (InsideFaction == EPWFaction::Hollow)
	{
		return FString::Printf(TEXT("Something got loose inside %s and it has been nesting in there ever since. The people who got out call it %s. %s Go through, work your way to the back, and put it down."), *Place, *MissionBossName, *WayIn);
	}
	return FString::Printf(TEXT("%s has turned %s into a fortress, and my people cannot get past the door. You can. %s Go through, work your way to the back, and bring them down."), *MissionBossName, *Place, *WayIn);
}

void APWGameMode::PopulateInterior()
{
	if (!Interior || !Interior->IsReady() || bInteriorPopulated)
	{
		return;
	}
	bInteriorPopulated = true;

	const APWEnemySpawnGroup* Template = nullptr;
	for (TActorIterator<APWEnemySpawnGroup> It(GetWorld()); It && !Template; ++It)
	{
		if (!It->IsIndoor()) { Template = *It; }
	}
	// A bigger place holds more gangs. Someone who has to be walked out is kept where the way back is plain: no round
	// tunnels or tight doors between them and the way out.
	const int32 Wanted = FMath::Clamp(Interior->GetNumReachable() / 16, 3, 7);
	TArray<FVector> Spots = Interior->PickSpots(Wanted, 750.f, MissionType == EPWMissionType::Rescue);
	if (Spots.Num() == 0)
	{
		Spots.Add(Interior->GetEntry() + Interior->GetEntryRotation().Vector() * 800.f);
	}
	const FText Place = FText::FromString(Interior->GetPlaceName());
	InteriorGroups.Reset();
	for (const FVector& Spot : Spots)
	{
		const FTransform At(FRotator::ZeroRotator, Spot + FVector(0.f, 0.f, 20.f));
		APWEnemySpawnGroup* Group = Template ? GetWorld()->SpawnActorDeferred<APWEnemySpawnGroup>(Template->GetClass(), At, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn) : nullptr;
		if (Group)
		{
			Group->SetupIndoor(Template, Place, InsideFaction, 220.f);
			Group->FinishSpawning(At);
			InteriorGroups.Add(Group);
		}
	}
	// Nearest the door first; whoever or whatever the hero came for is at the far end.
	APWEnemySpawnGroup* Deepest = InteriorGroups.Num() > 0 ? InteriorGroups.Last().Get() : nullptr;
	for (const TWeakObjectPtr<APWEnemySpawnGroup>& Group : InteriorGroups)
	{
		if (Group.IsValid() && !(MissionType == EPWMissionType::BossHunt && Group.Get() == Deepest))
		{
			Group->SpawnGroup();
		}
	}
	if (MissionType == EPWMissionType::BossHunt && Deepest)
	{
		Deepest->BeginMission(InsideLevel, FText::FromString(MissionBossName), InsideFaction);
		MissionGroup = Deepest;
	}
	else if (MissionType == EPWMissionType::Recover)
	{
		for (int32 i = InteriorGroups.Num() - 1; i >= 0 && MissionObjects.Num() < 3; --i)
		{
			if (APWMissionObject* Case = InteriorGroups[i].IsValid() ? GetWorld()->SpawnActor<APWMissionObject>(APWMissionObject::StaticClass(), InteriorGroups[i]->GetCentreSpot(50.f), FRotator::ZeroRotator) : nullptr)
			{
				MissionObjects.Add(Case);
			}
		}
		RecoverTarget = MissionObjects.Num();
		RecoverCount = 0;
	}
	else if (MissionType == EPWMissionType::Rescue && Deepest)
	{
		if (APWHostage* Taken = GetWorld()->SpawnActor<APWHostage>(APWHostage::StaticClass(), Deepest->GetCentreSpot(88.f), FRotator::ZeroRotator))
		{
			Taken->Setup(InsideHostageName);
			Hostage = Taken;
			RescueGroup = Deepest;
		}
	}

	// The way back out, just behind where the hero comes in.
	const FRotator In = Interior->GetEntryRotation();
	// Against the nearest wall behind the hero if there is one, else well back: never between the camera and the hero.
	FVector DoorSpot = Interior->GetEntry() - In.Vector() * 560.f;
	FRotator DoorFacing = In;
	{
		const FCollisionQueryParams Params(SCENE_QUERY_STAT(PWExitWall), false);
		const FVector From = Interior->GetEntry() + FVector(0.f, 0.f, 120.f);
		float Best = 700.f;
		for (const float Turn : { 180.f, 150.f, 210.f })
		{
			const FVector Out = FRotator(0.f, In.Yaw + Turn, 0.f).Vector();
			FHitResult Wall;
			// (Straight behind counts for more than off to one side.)
			const float Reach = Turn == 180.f ? 700.f : Best * 0.7f;
			FHitResult High;
			const FVector Up(0.f, 0.f, 130.f);
			// A wall, not a desk or a rail: it is still there above head height, and far enough back to leave the hero room.
			if (GetWorld()->LineTraceSingleByObjectType(Wall, From, From + Out * Reach, FCollisionObjectQueryParams(ECC_WorldStatic), Params) && FMath::Abs(Wall.ImpactNormal.Z) < 0.2f && Wall.Distance > 200.f && Wall.Distance < Best
				&& GetWorld()->LineTraceSingleByObjectType(High, From + Up, From + Up + Out * (Wall.Distance + 60.f), FCollisionObjectQueryParams(ECC_WorldStatic), Params) && FMath::Abs(High.Distance - Wall.Distance) < 40.f)
			{
				Best = Wall.Distance;
				const FVector Normal = Wall.ImpactNormal.GetSafeNormal2D();
				DoorSpot = FVector(Wall.ImpactPoint.X, Wall.ImpactPoint.Y, Interior->GetEntry().Z) + Normal * 4.f;
				DoorFacing = FRotator(0.f, Normal.Rotation().Yaw, 0.f);
			}
		}
	}
	if (APWMissionDoor* Door = GetWorld()->SpawnActor<APWMissionDoor>(APWMissionDoor::StaticClass(), FTransform(DoorFacing, DoorSpot)))
	{
		Door->Setup(Interior->GetPlaceName(), true);
		ExitDoor = Door;
	}
	if (StreetDoor.IsValid())
	{
		StreetDoor->SetOpen(true);
	}
	int32 Villains = 0;
	for (const TWeakObjectPtr<APWEnemySpawnGroup>& Group : InteriorGroups) { Villains += Group.IsValid() ? Group->GetMembers().Num() : 0; }
	UE_LOG(LogParagonWorld, Display, TEXT("Door mission: %s holds %d groups, %d villains, %d cases%s"), *Interior->GetPlaceName(), InteriorGroups.Num(), Villains, MissionObjects.Num(), Hostage.IsValid() ? TEXT(", one hostage") : TEXT(""));

	// A mission with nothing behind the door must not be left standing (a level with no villains of its own, say).
	const bool bEmpty = (MissionType == EPWMissionType::BossHunt && !MissionGroup.IsValid()) || (MissionType == EPWMissionType::Recover && RecoverTarget == 0) || (MissionType == EPWMissionType::Rescue && !Hostage.IsValid());
	if (bEmpty && MissionState == EPWMissionState::Active)
	{
		ObjectiveDone(TEXT("The place was already empty"));
	}
}

void APWGameMode::MoveHero(APWPlayerCharacter* Player, const FVector& Feet, const FRotator& Facing)
{
	if (!Player)
	{
		return;
	}
	const FVector Before = Player->GetActorLocation();
	const float Half = Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	Player->GetCharacterMovement()->StopMovementImmediately();
	Player->SetActorLocation(Feet + FVector(0.f, 0.f, Half + 4.f), false, nullptr, ETeleportType::TeleportPhysics);
	Player->SetActorRotation(FRotator(0.f, Facing.Yaw, 0.f));
	Player->SetCurrentTarget(nullptr);
	if (APlayerController* PC = Cast<APlayerController>(Player->GetController()))
	{
		PC->SetControlRotation(FRotator(-8.f, Facing.Yaw, 0.f));
		// Out of the dark: a door, not a teleporter.
		if (PC->PlayerCameraManager) { PC->PlayerCameraManager->StartCameraFade(1.f, 0.f, 1.1f, FLinearColor::Black, false, false); }
	}
	// Whoever is with the hero comes through too.
	if (Hostage.IsValid() && Hostage->IsFollowing() && FVector::DistSquared(Hostage->GetActorLocation(), Before) < FMath::Square(3000.f))
	{
		Hostage->JumpTo(Feet - Facing.Vector() * 120.f + FVector(0.f, 0.f, 60.f));
	}
	int32 Beside = 0;
	for (TActorIterator<APWAllyCharacter> It(GetWorld()); It; ++It)
	{
		if (It->GetAllyOwner() == Player)
		{
			It->SetActorLocation(Feet + Facing.RotateVector(FVector(-60.f, (Beside++ % 2 == 0 ? 1.f : -1.f) * 130.f, Half + 4.f)), false, nullptr, ETeleportType::TeleportPhysics);
		}
	}
	// The heavy door falling to behind the hero (our older sound if that one is not there).
	if (!PWSound::Play2D(this, TEXT("DoorThrough"))) { PWSound::Play2D(this, TEXT("Teleport")); }
}

bool APWGameMode::EnterInterior(APWPlayerCharacter* Player)
{
	if (!Player || !Interior || !bInteriorPopulated)
	{
		return false;
	}
	// Which door this was: the way back out, also for a hero who stops playing while inside.
	if (UPWZoneSubsystem* Zones = UPWZoneSubsystem::Get(this))
	{
		Zones->RememberDoor(FName(*Interior->GetPlaceName()), StreetDoor.IsValid() ? StreetDoor->GetStandPoint() : Player->GetActorLocation());
		if (const APWPlayerState* PS = Player->GetPlayerState<APWPlayerState>()) { PS->SaveProgress(); }
	}
	MoveHero(Player, Interior->GetEntry(), Interior->GetEntryRotation());
	Interior->SetHeroInside(true);
	// The name of the place across the screen as the picture comes up, with what there is to do here under it.
	FString Place = Interior->GetPlaceName();
	Place.RemoveFromStart(TEXT("the "));
	APWHUD::ShowPlaceCard(this, Place, MissionState == EPWMissionState::Active ? GetPlainObjectiveText() : FString(TEXT("The way out is the lit door behind you")));
	ShowMessage(TEXT("The way out is the lit door behind you."), FLinearColor(1.f, 0.85f, 0.2f), 5.f);
	return true;
}

bool APWGameMode::LeaveInterior(APWPlayerCharacter* Player)
{
	if (!Player || !Interior)
	{
		return false;
	}
	FVector Feet = Player->GetActorLocation();
	FRotator Facing = Player->GetActorRotation();
	if (StreetDoor.IsValid())
	{
		Feet = StreetDoor->GetStandPoint();
		Facing = StreetDoor->GetStandRotation();
	}
	else if (const AActor* Start = FindPlayerStart(Player->GetController()))
	{
		Feet = Start->GetActorLocation() - FVector(0.f, 0.f, 90.f);
		Facing = Start->GetActorRotation();
	}
	Interior->SetHeroInside(false);
	MoveHero(Player, Feet, Facing);
	if (UPWZoneSubsystem* Zones = UPWZoneSubsystem::Get(this))
	{
		Zones->ForgetDoor();
		if (const APWPlayerState* PS = Player->GetPlayerState<APWPlayerState>()) { PS->SaveProgress(); }
	}
	return true;
}

void APWGameMode::UpdateDoors()
{
	if (!Interior)
	{
		return;
	}
	if (bMissionInside && !bInteriorPopulated && Interior->IsReady() && MissionState == EPWMissionState::Active)
	{
		PopulateInterior();
	}
	APWPlayerCharacter* Hero = Cast<APWPlayerCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Hero || !Interior->IsReady())
	{
		return;
	}
	const FVector At = Hero->GetActorLocation();
	if (Interior->IsHeroInside())
	{
		if (At.Z < Interior->GetBounds().Min.Z - 250.f && !Hero->IsDead())
		{
			// Through a gap in the floor of a map that was never meant to be played in: back to the way in.
			MoveHero(Hero, Interior->GetEntry(), Interior->GetEntryRotation());
			ShowMessage(TEXT("You fell through the floor. Back at the way in."), FLinearColor(1.f, 0.6f, 0.4f), 4.f);
		}
		else if (!Interior->Contains(At) && FMath::Abs(At.Z - Interior->GetActorLocation().Z) < 9000.f && !Hero->IsDead())
		{
			// Flew out through a gap in a wall or roof, or off the edge: there is nothing out there.
			MoveHero(Hero, Interior->GetEntry(), Interior->GetEntryRotation());
			ShowMessage(TEXT("There is nothing out there. Back at the way in."), FLinearColor(1.f, 0.6f, 0.4f), 4.f);
		}
		else if (!Interior->Contains(At))
		{
			// Defeated and back on the street.
			Interior->SetHeroInside(false);
		}
	}
	else if (Interior->Contains(At))
	{
		// (An Awaken inspiration puts the hero back on their feet where they fell.)
		Interior->SetHeroInside(true);
	}
}

void APWGameMode::EndDoorMission()
{
	if (Interior && Interior->IsHeroInside())
	{
		if (APWPlayerCharacter* Hero = Cast<APWPlayerCharacter>(UGameplayStatics::GetPlayerPawn(this, 0)))
		{
			LeaveInterior(Hero);
		}
	}
	for (const TWeakObjectPtr<APWEnemySpawnGroup>& Group : InteriorGroups)
	{
		if (!Group.IsValid())
		{
			continue;
		}
		const TArray<TWeakObjectPtr<APWEnemyCharacter>> Members = Group->GetMembers();
		for (const TWeakObjectPtr<APWEnemyCharacter>& Member : Members)
		{
			if (Member.IsValid()) { Member->Destroy(); }
		}
		Group->Destroy();
	}
	InteriorGroups.Reset();
	if (StreetDoor.IsValid()) { StreetDoor->Destroy(); }
	if (ExitDoor.IsValid()) { ExitDoor->Destroy(); }
	StreetDoor = nullptr;
	ExitDoor = nullptr;
	CloseInterior();
	bMissionInside = false;
	bInteriorPopulated = false;
}

// ---------------------------------------------------------------------------
// Messages
// ---------------------------------------------------------------------------

void APWGameMode::ShowMessage(const FString& Text, const FLinearColor& Color, float Duration)
{
	FPWHudMessage& Msg = Messages.AddDefaulted_GetRef();
	Msg.Text = Text;
	Msg.Color = Color;
	Msg.ExpireTime = GetWorld()->GetTimeSeconds() + Duration;

	const double Now = GetWorld()->GetTimeSeconds();
	Messages.RemoveAll([Now](const FPWHudMessage& M) { return M.ExpireTime < Now; });
	while (Messages.Num() > 5)
	{
		Messages.RemoveAt(0);
	}

	UE_LOG(LogParagonWorld, Log, TEXT("%s"), *Text);
}

// ---------------------------------------------------------------------------
// Combat events
// ---------------------------------------------------------------------------

void APWGameMode::OnEnemyKilled(APWEnemyCharacter* Enemy, AActor* Killer)
{
	if (!Enemy || Enemy->IsSummoned())
	{
		return;
	}

	// Single player: every villain defeat counts for the hero.
	if (APWPlayerState* PS = Cast<APWPlayerState>(UGameplayStatics::GetPlayerState(this, 0)))
	{
		PS->AddInfluence(Enemy->GetXPReward());
		PS->RecordDefeat(Enemy->GetRank() == EPWEnemyRank::Boss || Enemy->GetRank() == EPWEnemyRank::Monster, Enemy->GetRank() == EPWEnemyRank::Monster);
		if (Enemy->GetFaction() == EPWFaction::Hollow)
		{
			PS->RecordHollowDefeat();
		}
		const APWEnemyCharacter* Helper = Cast<APWEnemyCharacter>(Killer);
		if (Helper && Helper->IsSummoned())
		{
			PS->RecordFamiliarDefeat();
		}
		PS->AddXP(Enemy->GetXPReward());
	}

	MaybeDropInspiration(Enemy);
	MaybeDropEnhancement(Enemy);

	if (Enemy->GetRank() == EPWEnemyRank::Boss || Enemy->GetRank() == EPWEnemyRank::Monster)
	{
		if (APWCityLife* City = APWCityLife::Get(this)) { City->SetNews(Enemy->GetCharacterName().ToString()); }
	}

	if (MissionState != EPWMissionState::Active)
	{
		return;
	}
	if (MissionType == EPWMissionType::Sweep)
	{
		++SweepCount;
		if (SweepCount >= SweepTarget)
		{
			ObjectiveDone(TEXT("Streets cleared"));
		}
	}
	else if (Enemy->GetRank() == EPWEnemyRank::Boss && Enemy->GetSpawnGroup() && Enemy->GetSpawnGroup() == MissionGroup.Get())
	{
		ObjectiveDone(FString::Printf(TEXT("%s defeated"), *Enemy->GetCharacterName().ToString()));
	}
}

void APWGameMode::ObjectiveDone(const FString& What)
{
	if (MissionContact.IsValid())
	{
		MissionState = EPWMissionState::ReturnToContact;
		ShowMessage(FString::Printf(TEXT("%s! Return to %s."), *What, *MissionContact->GetContactName().ToString()), FLinearColor(1.f, 0.85f, 0.2f), 6.f);
	}
	else
	{
		CompleteMission(nullptr);
	}
}

float APWGameMode::EnhancementDropRollOverride = -1.f;

void APWGameMode::MaybeDropEnhancement(const APWEnemyCharacter* Enemy)
{
	APWPlayerState* PS = Cast<APWPlayerState>(UGameplayStatics::GetPlayerState(this, 0));
	if (!PS || !Enemy)
	{
		return;
	}
	float Chance = 0.03f;
	if (Enemy->GetRank() == EPWEnemyRank::Lieutenant) { Chance = 0.08f; }
	if (Enemy->GetRank() == EPWEnemyRank::Boss) { Chance = 0.30f; }
	if (Enemy->GetRank() == EPWEnemyRank::Monster) { Chance = 1.f; }
	const float Roll = EnhancementDropRollOverride >= 0.f ? EnhancementDropRollOverride : FMath::FRand();
	if (Roll < Chance)
	{
		PS->AddFreeEnhancements(1);
		PS->SaveProgress();
		PWSound::Play2D(this, TEXT("Pickup"), 1.2f, 0.85f);
		ShowMessage(FString::Printf(TEXT("%s dropped an enhancement! One free enhancement to slot (N)."), *Enemy->GetCharacterName().ToString()), FLinearColor(1.f, 0.6f, 0.25f), 5.f);
	}
}

void APWGameMode::MaybeDropInspiration(const APWEnemyCharacter* Enemy)
{
	APWPlayerState* PS = Cast<APWPlayerState>(UGameplayStatics::GetPlayerState(this, 0));
	if (!PS)
	{
		return;
	}
	float Chance = 0.12f;
	if (Enemy->GetRank() == EPWEnemyRank::Lieutenant) { Chance = 0.35f; }
	if (Enemy->GetRank() == EPWEnemyRank::Boss || Enemy->GetRank() == EPWEnemyRank::Monster) { Chance = 1.f; }
	if (FMath::FRand() <= Chance)
	{
		// Mostly the three basics; now and then one of the rarer two.
		const float Roll = FMath::FRand();
		// The Hollow often carry the cure for their own venom.
		const bool bPurge = Enemy->GetFaction() == EPWFaction::Hollow && FMath::FRand() < 0.4f;
		const EPWInspiration Type = bPurge ? EPWInspiration::Purge : Roll < 0.10f ? EPWInspiration::Awaken
			: Roll < 0.25f ? EPWInspiration::BreakFree
			: Roll < 0.35f ? EPWInspiration::LuckyBreak
			: Roll < 0.45f ? EPWInspiration::IronHide
			: static_cast<EPWInspiration>(FMath::RandRange(0, 2));
		PS->AddInspiration(Type);
	}
}

int32 APWGameMode::GetMissionsCompleted() const
{
	const APWPlayerState* PS = Cast<APWPlayerState>(UGameplayStatics::GetPlayerState(this, 0));
	return PS ? PS->GetMissionsCompleted() : 0;
}

void APWGameMode::OnPlayerDied(APWPlayerCharacter* Player)
{
	APWPlayerState* PS = Cast<APWPlayerState>(UGameplayStatics::GetPlayerState(this, 0));
	const bool bAwaken = PS && PS->ConsumeInspiration(EPWInspiration::Awaken);
	const FVector DeathLocation = Player ? Player->GetActorLocation() : FVector::ZeroVector;

	if (bAwaken)
	{
		ShowMessage(TEXT("Defeated... but your Awaken inspiration is getting you back on your feet."), FLinearColor(0.95f, 0.95f, 1.f), AwakenDelay + 2.f);
	}
	else
	{
		ShowMessage(TEXT("You have been defeated. Respawning..."), FLinearColor(1.f, 0.3f, 0.3f), RespawnDelay);
		if (PS)
		{
			const int32 Before = PS->GetXPDebt();
			PS->AddDefeatDebt();
			if (PS->GetXPDebt() > Before)
			{
				ShowMessage(FString::Printf(TEXT("XP debt: %d (half of the XP you earn pays it off)."), PS->GetXPDebt()), FLinearColor(1.f, 0.5f, 0.3f), 6.f);
			}
		}
	}

	AController* Controller = Player ? Player->GetController() : nullptr;
	if (!Controller)
	{
		return;
	}

	FTimerHandle Handle;
	TWeakObjectPtr<AController> WeakController(Controller);
	GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this, WeakController, bAwaken, DeathLocation]()
	{
		AController* C = WeakController.Get();
		if (!C)
		{
			return;
		}
		RespawnPlayer(C);
		APWPlayerCharacter* Hero = Cast<APWPlayerCharacter>(C->GetPawn());
		if (bAwaken && Hero)
		{
			// Back up where you fell, at half strength, and briefly safe from holds.
			Hero->SetActorLocation(DeathLocation + FVector(0.f, 0.f, 20.f), false, nullptr, ETeleportType::TeleportPhysics);
			Hero->GetAbilitySystemComponent()->SetNumericAttributeBase(UPWAttributeSet::GetHealthAttribute(), Hero->GetMaxHealth() * 0.5f);
			Hero->AddEndurance(-Hero->GetMaxEndurance() * 0.5f);
			Hero->BreakFree(10.f);
			APWPowerVisual::SpawnPulse(Hero, Hero->GetActorLocation(), 200.f, FLinearColor(0.95f, 0.95f, 1.f), 0.6f);
		}
	}), bAwaken ? AwakenDelay : RespawnDelay, false);
}

void APWGameMode::RespawnPlayer(AController* Controller)
{
	if (APawn* OldPawn = Controller->GetPawn())
	{
		Controller->UnPossess();
		OldPawn->Destroy();
	}
	RestartPlayer(Controller);
	// A few seconds of safety so nobody is shot the moment they are back.
	if (APWCharacterBase* Hero = Cast<APWCharacterBase>(Controller->GetPawn()))
	{
		Hero->AddDamageResistance(1.f, 5.f);
		if (APWPlayerCharacter* Player = Cast<APWPlayerCharacter>(Hero))
		{
			Player->QueueGesture(TEXT("Respawn")); // getting back up, once on the ground
		}
	}
}

// ---------------------------------------------------------------------------
// Mission
// ---------------------------------------------------------------------------

bool APWGameMode::IsOpenStreet(const FVector& Point, FVector& OutGround) const
{
	const FCollisionObjectQueryParams Solid(ECC_WorldStatic);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(OpenStreet), false);
	FHitResult Ground;
	if (!GetWorld()->LineTraceSingleByObjectType(Ground, Point + FVector(0.f, 0.f, 250.f), Point - FVector(0.f, 0.f, 250.f), Solid, Params) || FMath::Abs(Ground.ImpactPoint.Z - Point.Z) > 60.f)
	{
		return false; // a gap, a kerb-high wall or a roof
	}
	OutGround = Ground.ImpactPoint;
	FHitResult Roof;
	if (GetWorld()->LineTraceSingleByObjectType(Roof, OutGround + FVector(0.f, 0.f, 60.f), OutGround + FVector(0.f, 0.f, 6000.f), Solid, Params))
	{
		return false; // indoors, or under a bridge
	}
	return !GetWorld()->OverlapBlockingTestByChannel(OutGround + FVector(0.f, 0.f, 110.f), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(45.f, 90.f), Params);
}

void APWGameMode::SpawnExtraGangs()
{
	const APWContactNPC* First = nullptr;
	for (TActorIterator<APWContactNPC> It(GetWorld()); It && !First; ++It)
	{
		First = *It;
	}
	const APWEnemySpawnGroup* Template = nullptr;
	for (TActorIterator<APWEnemySpawnGroup> It(GetWorld()); It && !Template; ++It)
	{
		if (!It->IsMissionTarget() && !It->IsIndoor()) { Template = *It; }
	}
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	FNavLocation FirstOnNav;
	if (!First || !Template || !Nav || !Nav->ProjectPointToNavigation(First->GetActorLocation(), FirstOnNav, FVector(200.f, 200.f, 400.f)))
	{
		return;
	}

	// Several hangouts in the level share one place name, which makes the map and the mission briefings ambiguous:
	// every one after the first gets a name of its own.
	{
		static const TCHAR* const Spare[] = { TEXT("ASH COURT"), TEXT("HARBOR STREET"), TEXT("THE CROSSING"), TEXT("LANTERN ROW"), TEXT("MILLER'S YARD"), TEXT("THE ARCADE") };
		TSet<FString> Taken;
		int32 NextSpare = 0;
		for (TActorIterator<APWEnemySpawnGroup> It(GetWorld()); It; ++It)
		{
			const FString Key = It->GetLocationName().ToString().ToUpper();
			if ((Key.IsEmpty() || Taken.Contains(Key)) && NextSpare < UE_ARRAY_COUNT(Spare))
			{
				It->SetLocationName(FText::FromString(Spare[NextSpare++]));
			}
			Taken.Add(It->GetLocationName().ToString().ToUpper());
		}
	}

	static const TCHAR* const Names[] = { TEXT("SALT ROW"), TEXT("FOUNDRY LANE"), TEXT("STATION SQUARE"), TEXT("COPPER STREET") };
	for (const TCHAR* Name : Names)
	{
		// The walkable street-level spot farthest from every gang and contact there is so far.
		FVector Best = FVector::ZeroVector;
		float BestScore = 3000.f; // anything closer than 30 m to a neighbour is not worth a new hangout
		for (int32 Dir = 0; Dir < 16; ++Dir)
		{
			for (const float Distance : { 2500.f, 4000.f, 5500.f, 7000.f, 8500.f })
			{
				const FVector Probe = First->GetActorLocation() + FRotator(0.f, Dir * 22.5f, 0.f).Vector() * Distance;
				FNavLocation OnNav;
				if (!Nav->ProjectPointToNavigation(Probe, OnNav, FVector(200.f, 200.f, 600.f)) || FMath::Abs(OnNav.Location.Z - FirstOnNav.Location.Z) > 60.f)
				{
					continue;
				}
				const UNavigationPath* Route = UNavigationSystemV1::FindPathToLocationSynchronously(GetWorld(), FirstOnNav.Location, OnNav.Location);
				if (!Route || !Route->IsValid() || Route->IsPartial())
				{
					continue;
				}
				// Open, flat street all round: no hangouts on the lip of a gap in the level or hard against a wall.
				int32 OpenSides = 0;
				for (int32 Side = 0; Side < 8; ++Side)
				{
					FNavLocation Near;
					const FVector SidePoint = OnNav.Location + FRotator(0.f, Side * 45.f, 0.f).Vector() * 700.f;
					if (Nav->ProjectPointToNavigation(SidePoint, Near, FVector(120.f, 120.f, 150.f)) && FMath::Abs(Near.Location.Z - OnNav.Location.Z) < 60.f)
					{
						++OpenSides;
					}
				}
				if (OpenSides < 7)
				{
					continue;
				}
				// ...and really open, not just marked walkable: this city has hollow buildings and a level hidden under the terrain.
				FVector Feet;
				// The whole ring the gang stands on must be open; further out, half is enough (a street has two sides).
				bool bSolid = IsOpenStreet(OnNav.Location, Feet);
				int32 OuterOpen = 0;
				for (int32 Side = 0; Side < 8 && bSolid; ++Side)
				{
					const FVector Out = FRotator(0.f, Side * 45.f, 0.f).Vector();
					bSolid = IsOpenStreet(OnNav.Location + Out * 450.f, Feet);
					OuterOpen += IsOpenStreet(OnNav.Location + Out * 900.f, Feet) ? 1 : 0;
				}
				if (!bSolid || OuterOpen < 4)
				{
					continue;
				}
				float Nearest = TNumericLimits<float>::Max();
				for (TActorIterator<APWEnemySpawnGroup> It(GetWorld()); It; ++It)
				{
					Nearest = FMath::Min(Nearest, FVector::Dist2D(It->GetActorLocation(), OnNav.Location));
				}
				for (TActorIterator<APWContactNPC> It(GetWorld()); It; ++It)
				{
					Nearest = FMath::Min(Nearest, FVector::Dist2D(It->GetActorLocation(), OnNav.Location));
				}
				if (Nearest > BestScore)
				{
					BestScore = Nearest;
					Best = OnNav.Location;
				}
			}
		}
		if (Best.IsZero())
		{
			return; // the streets are full
		}
		const FTransform At(FRotator::ZeroRotator, FVector(Best.X, Best.Y, Template->GetActorLocation().Z - FirstOnNav.Location.Z + Best.Z));
		APWEnemySpawnGroup* Gang = GetWorld()->SpawnActorDeferred<APWEnemySpawnGroup>(Template->GetClass(), At, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!Gang)
		{
			return;
		}
		Gang->SetupFrom(Template, FText::FromString(Name));
		Gang->FinishSpawning(At);
		UE_LOG(LogParagonWorld, Display, TEXT("Gang hangout %s placed at %s (%.0f m from its nearest neighbour)"), Name, *Best.ToCompactString(), BestScore / 100.f);
	}
}

bool APWGameMode::FindQuietSpot(const APWContactNPC* First, const AActor* Avoid, FVector& Best) const
{
	// A walkable spot some way from the first contact, as far from the gangs' corners as the streets allow.
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	float BestScore = -1.f;
	for (int32 Dir = 0; Dir < 16; ++Dir)
	{
		for (const float Distance : { 3000.f, 4200.f, 5400.f })
		{
			const FVector Probe = First->GetActorLocation() + FRotator(0.f, Dir * 22.5f, 0.f).Vector() * Distance;
			FNavLocation OnNav;
			if (!Nav || !Nav->ProjectPointToNavigation(Probe, OnNav, FVector(200.f, 200.f, 600.f)))
			{
				continue;
			}
			// (Rooftops and ledges have navmesh too: stay at street level, where the hero can walk to from the first contact.)
			FNavLocation FirstOnNav;
			if (!Nav->ProjectPointToNavigation(First->GetActorLocation(), FirstOnNav, FVector(200.f, 200.f, 400.f)) || FMath::Abs(OnNav.Location.Z - FirstOnNav.Location.Z) > 60.f)
			{
				continue;
			}
			const UNavigationPath* Route = UNavigationSystemV1::FindPathToLocationSynchronously(GetWorld(), FirstOnNav.Location, OnNav.Location);
			if (!Route || !Route->IsValid() || Route->IsPartial())
			{
				continue;
			}
			float Nearest = TNumericLimits<float>::Max();
			for (TActorIterator<APWEnemySpawnGroup> It(GetWorld()); It; ++It)
			{
				Nearest = FMath::Min(Nearest, FVector::Dist2D(It->GetActorLocation(), OnNav.Location));
			}
			if (Avoid)
			{
				Nearest = FMath::Min(Nearest, FVector::Dist2D(Avoid->GetActorLocation(), OnNav.Location));
			}
			for (TActorIterator<APWContactNPC> It(GetWorld()); It; ++It)
			{
				if (*It != First) { Nearest = FMath::Min(Nearest, FVector::Dist2D(It->GetActorLocation(), OnNav.Location)); }
			}
			// (A corner at the edge of the map is quiet too, but has nothing behind it: a spot among buildings counts for far more.)
			const float Closed = 1.f - GetOpenSkyline(OnNav.Location);
			const float Score = Nearest * (0.15f + 0.85f * Closed * Closed);
			if (Score > BestScore)
			{
				BestScore = Score;
				Best = OnNav.Location;
			}
		}
	}
	return BestScore >= 0.f;
}

float APWGameMode::GetOpenSkyline(const FVector& Spot) const
{
	// How much of the view round a spot has no building in it within 60 m: 0 in a street, towards 1 at the edge of the map.
	const int32 NumRays = 16;
	int32 Open = 0;
	FCollisionQueryParams Params(FName(TEXT("PWSkyline")), false);
	for (TActorIterator<APawn> It(GetWorld()); It; ++It) { Params.AddIgnoredActor(*It); }
	for (int32 Ray = 0; Ray < NumRays; ++Ray)
	{
		// (Off the street grid's own lines, so a ray does not run down the middle of a street.)
		const FVector From = Spot + FVector(0.f, 0.f, 400.f);
		const FVector To = From + FRotator(0.f, 11.25f + Ray * 22.5f, 0.f).Vector() * 6000.f;
		FHitResult Hit;
		// (The far-off backdrop towers past the last street are scenery, not somewhere to stand among.)
		if (!GetWorld()->LineTraceSingleByChannel(Hit, From, To, ECC_Visibility, Params) || GetNameSafe(Hit.GetActor()).StartsWith(TEXT("BG_")))
		{
			++Open;
		}
	}
	return static_cast<float>(Open) / NumRays;
}

void APWGameMode::SpawnRiftContact()
{
	if (RiftContact.IsValid())
	{
		return;
	}
	const APWContactNPC* First = nullptr;
	for (TActorIterator<APWContactNPC> It(GetWorld()); It && !First; ++It)
	{
		First = *It;
	}
	if (!First)
	{
		return; // a level with no contact gets no second one either
	}

	FVector Best = FVector::ZeroVector;
	if (!FindQuietSpot(First, nullptr, Best))
	{
		return;
	}

	const FVector Where = Best + FVector(0.f, 0.f, 94.f);
	const FRotator Facing(0.f, (First->GetActorLocation() - Where).Rotation().Yaw, 0.f);
	APWContactNPC* Rift = GetWorld()->SpawnActorDeferred<APWContactNPC>(APWContactNPC::StaticClass(), FTransform(Facing, Where), this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Rift)
	{
		Rift->ContactName = FText::FromString(TEXT("Dr. Maren Okafor"));
		Rift->bRiftContact = true;
		Rift->MinLevel = 4;
		Rift->PlaceholderColor = FLinearColor(0.3f, 0.9f, 0.9f);
		Rift->FinishSpawning(FTransform(Facing, Where));
		RiftContact = Rift;
	}
}

void APWGameMode::SpawnWatchContact()
{
	if (WatchContact.IsValid())
	{
		return;
	}
	const APWContactNPC* First = nullptr;
	for (TActorIterator<APWContactNPC> It(GetWorld()); It && !First; ++It)
	{
		First = *It;
	}
	FVector Best = FVector::ZeroVector;
	if (!First || !FindQuietSpot(First, RiftContact.Get(), Best))
	{
		return;
	}
	const FVector Where = Best + FVector(0.f, 0.f, 94.f);
	const FRotator Facing(0.f, (First->GetActorLocation() - Where).Rotation().Yaw, 0.f);
	APWContactNPC* Watch = GetWorld()->SpawnActorDeferred<APWContactNPC>(APWContactNPC::StaticClass(), FTransform(Facing, Where), this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Watch)
	{
		Watch->ContactName = FText::FromString(TEXT("Aiyana Redhorse"));
		Watch->bWatchContact = true;
		Watch->MinLevel = 2;
		Watch->PlaceholderColor = FLinearColor(0.95f, 0.6f, 0.2f);
		Watch->FinishSpawning(FTransform(Facing, Where));
		WatchContact = Watch;
	}
}

APWContactNPC* APWGameMode::FindContactInRange(const AActor* Player) const
{
	for (TActorIterator<APWContactNPC> It(GetWorld()); It; ++It)
	{
		if (It->IsInRange(Player))
		{
			return *It;
		}
	}
	return nullptr;
}

APWEnemySpawnGroup* APWGameMode::FindMissionTargetGroup() const
{
	for (TActorIterator<APWEnemySpawnGroup> It(GetWorld()); It; ++It)
	{
		if (It->IsMissionTarget())
		{
			return *It;
		}
	}
	return nullptr;
}

APWMissionObject* APWGameMode::FindObjectInRange(const AActor* Player) const
{
	for (const TWeakObjectPtr<APWMissionObject>& Object : MissionObjects)
	{
		if (Object.IsValid() && Object->IsInRange(Player))
		{
			return Object.Get();
		}
	}
	return nullptr;
}

void APWGameMode::OnObjectRecovered(APWMissionObject* Object)
{
	MissionObjects.RemoveAll([Object](const TWeakObjectPtr<APWMissionObject>& O) { return !O.IsValid() || O.Get() == Object; });
	if (!IsObjectMission() || MissionState != EPWMissionState::Active)
	{
		return;
	}
	++RecoverCount;
	if (RecoverCount >= RecoverTarget)
	{
		GetWorldTimerManager().ClearTimer(MissionTimer);
		ObjectiveDone(MissionType == EPWMissionType::Defuse ? TEXT("All bombs defused") : TEXT("All crates recovered"));
	}
	else if (MissionType == EPWMissionType::Defuse)
	{
		ShowMessage(FString::Printf(TEXT("Bomb defused (%d / %d). Hurry to the next one!"), RecoverCount, RecoverTarget), FLinearColor(0.5f, 1.f, 0.6f), 5.f);
	}
	else
	{
		ShowMessage(FString::Printf(TEXT("Crate recovered (%d / %d). The marker shows the next one."), RecoverCount, RecoverTarget), FLinearColor(1.f, 0.85f, 0.2f), 5.f);
	}
}

// ---------------------------------------------------------------------------
// Exploration
// ---------------------------------------------------------------------------

void APWGameMode::SpawnExplorationMarkers()
{
	if (bPlacedExplorationMarkers)
	{
		return;
	}
	bPlacedExplorationMarkers = true;

	// The part of the city the game is played in: everything the level designer placed, plus a margin.
	FBox Area(ForceInit);
	float StreetZ = 0.f;
	bool bHaveStreet = false;
	FVector Start = FVector::ZeroVector;
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
	{
		Area += It->GetActorLocation();
		if (!bHaveStreet)
		{
			Start = It->GetActorLocation();
			StreetZ = Start.Z - 100.f;
			bHaveStreet = true;
		}
	}
	for (TActorIterator<APWEnemySpawnGroup> It(GetWorld()); It; ++It) { Area += It->GetActorLocation(); }
	for (TActorIterator<APWContactNPC> It(GetWorld()); It; ++It) { Area += It->GetActorLocation(); }
	if (!Area.IsValid || !bHaveStreet)
	{
		return;
	}
	Area = Area.ExpandBy(FVector(2500.f, 2500.f, 0.f));

	const FCollisionObjectQueryParams Scenery(ECC_WorldStatic);
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	struct FSpot { FVector Ground; bool bRoof; };
	TArray<FSpot> Spots;
	int32 Roofs = 0;

	auto GroundAt = [this, &Scenery, StreetZ](float X, float Y, FHitResult& Hit)
	{
		return GetWorld()->LineTraceSingleByObjectType(Hit, FVector(X, Y, StreetZ + 30000.f), FVector(X, Y, StreetZ - 2000.f), Scenery) && Hit.ImpactNormal.Z > 0.9f;
	};

	// Always the same dice, so a place found last week is still the same place today.
	FRandomStream Dice(20261211);
	for (int32 Try = 0; Try < 1200 && Spots.Num() < APWPlayerState::NumPlaces; ++Try)
	{
		const float X = Dice.FRandRange(Area.Min.X, Area.Max.X);
		const float Y = Dice.FRandRange(Area.Min.Y, Area.Max.Y);
		FHitResult Hit;
		if (!GroundAt(X, Y, Hit))
		{
			continue;
		}
		const FVector Ground = Hit.ImpactPoint;
		const float Height = Ground.Z - StreetZ;
		// Rooftops first (three of them, low enough to reach); streets fill the rest, and all of it late on.
		const bool bRoof = Height > 1200.f && Height < 7000.f && Roofs < 3;
		const bool bStreet = FMath::Abs(Height) < 200.f && (Spots.Num() - Roofs < APWPlayerState::NumPlaces - 3 || Try > 700);
		if (!bRoof && !bStreet)
		{
			continue;
		}
		// Room to stand, a flat patch around it, and not next door to the start or to another place.
		if (GetWorld()->OverlapAnyTestByObjectType(Ground + FVector(0.f, 0.f, 170.f), FQuat::Identity, Scenery, FCollisionShape::MakeSphere(120.f)))
		{
			continue;
		}
		bool bFlat = true;
		for (const FVector2D& Offset : { FVector2D(200.f, 0.f), FVector2D(-200.f, 0.f), FVector2D(0.f, 200.f), FVector2D(0.f, -200.f) })
		{
			FHitResult Side;
			bFlat &= GroundAt(X + Offset.X, Y + Offset.Y, Side) && FMath::Abs(Side.ImpactPoint.Z - Ground.Z) < 40.f;
		}
		bool bCrowded = FVector::Dist2D(Ground, Start) < 3000.f;
		for (const FSpot& Other : Spots)
		{
			bCrowded |= FVector::Dist2D(Ground, Other.Ground) < 2500.f;
		}
		if (!bFlat || bCrowded)
		{
			continue;
		}
		if (!bRoof)
		{
			FNavLocation OnNav;
			if (Nav && !Nav->ProjectPointToNavigation(Ground, OnNav, FVector(150.f, 150.f, 300.f)))
			{
				continue; // a street the hero cannot walk to is not much of a discovery
			}
		}
		Spots.Add({ Ground, bRoof });
		Roofs += bRoof ? 1 : 0;
	}

	static const TCHAR* const RoofNames[] = { TEXT("Skyline Perch"), TEXT("Pigeon's Rest"), TEXT("The High Ledge"), TEXT("Cloudwatch"), TEXT("Gargoyle's Seat") };
	static const TCHAR* const StreetNames[] = { TEXT("The Far Corner"), TEXT("Quiet Crossing"), TEXT("Lamplighter's Row"), TEXT("Old Tram Stop"), TEXT("Echo Alley") };
	const APWPlayerState* PS = Cast<APWPlayerState>(UGameplayStatics::GetPlayerState(this, 0));
	for (int32 i = 0; i < Spots.Num(); ++i)
	{
		if (PS && PS->HasPlace(i))
		{
			continue; // found on an earlier visit
		}
		if (APWExplorationMarker* Marker = GetWorld()->SpawnActor<APWExplorationMarker>(APWExplorationMarker::StaticClass(), Spots[i].Ground + FVector(0.f, 0.f, 300.f), FRotator::ZeroRotator))
		{
			Marker->Setup(i, Spots[i].bRoof, Spots[i].bRoof ? RoofNames[i % UE_ARRAY_COUNT(RoofNames)] : StreetNames[i % UE_ARRAY_COUNT(StreetNames)]);
			ExplorationMarkers.Add(Marker);
		}
	}
	UE_LOG(LogParagonWorld, Display, TEXT("Exploration: %d places chosen (%d rooftops), %d still to find"), Spots.Num(), Roofs, ExplorationMarkers.Num());
}

void APWGameMode::OnPlaceDiscovered(APWExplorationMarker* Marker)
{
	ExplorationMarkers.RemoveAll([Marker](const TWeakObjectPtr<APWExplorationMarker>& M) { return !M.IsValid() || M.Get() == Marker; });
	APWPlayerState* PS = Cast<APWPlayerState>(UGameplayStatics::GetPlayerState(this, 0));
	if (Marker && PS && PS->DiscoverPlace(Marker->GetPlaceIndex()))
	{
		ShowMessage(FString::Printf(TEXT("Place discovered: %s  (%d / %d)   +250 influence"), *Marker->GetPlaceName(), PS->GetPlaceCount(), APWPlayerState::NumPlaces), FLinearColor(0.4f, 0.95f, 1.f), 7.f);
	}
}

void APWGameMode::MasteryEvent(EPWMasteryEvent Event, FName Id)
{
	const UPWMasterySubsystem* Mastery = UPWMasterySubsystem::Get(this);
	const FPWMasteryZone* Zone = Mastery ? Mastery->Find(ZoneId) : nullptr;
	APWPlayerState* PS = Cast<APWPlayerState>(UGameplayStatics::GetPlayerState(this, 0));
	if (!Zone || !PS)
	{
		return;
	}
	FPWMasteryState State = PS->GetMastery();
	TArray<FString> Says;
	if (!UPWMasterySubsystem::Reduce(*Zone, State, Event, Id, Says))
	{
		return;
	}
	PS->SetMastery(State);
	PS->SaveProgress();
	// Everything one event earned, as one line.
	if (Says.Num() > 0) { ShowMessage(FString::Join(Says, TEXT("      ")), FLinearColor(0.4f, 0.95f, 1.f), 7.f); }
}

bool APWGameMode::StoryChoice(int32 Index)
{
	return StoryStage.IsValid() && !IsHeroInside() && StoryStage->Choose(Index);
}

void APWGameMode::MasterySignature(bool bDone)
{
	const UPWMasterySubsystem* Mastery = UPWMasterySubsystem::Get(this);
	if (const FPWMasteryZone* Zone = Mastery ? Mastery->Find(ZoneId) : nullptr)
	{
		MasteryEvent(bDone ? EPWMasteryEvent::SignatureCommitted : EPWMasteryEvent::SignatureResumed, Zone->Signature);
	}
}

void APWGameMode::ReconcileMastery()
{
	// What the saved stories already prove. Only the Infinite Archive is a signature story that can be played so far.
	const APWPlayerState* PS = Cast<APWPlayerState>(UGameplayStatics::GetPlayerState(this, 0));
	if (!PS || ZoneId != FName(TEXT("Xenolith")))
	{
		return;
	}
	const FString* Done = PS->GetStoryFacts().Find(FName(TEXT("XEN.IA.complete")));
	const FString* Node = PS->GetStoryFacts().Find(FName(TEXT("XEN.IA.node")));
	if (Done && *Done == TEXT("1")) { MasterySignature(true); }
	// (A saved checkpoint, not merely having stood at the door.)
	else if (Node && !Node->IsEmpty()) { MasterySignature(false); }
}

bool APWGameMode::CanStartSignature(FString& Why)
{
	ReconcileMastery();
	const UPWMasterySubsystem* Mastery = UPWMasterySubsystem::Get(this);
	const APWPlayerState* PS = Cast<APWPlayerState>(UGameplayStatics::GetPlayerState(this, 0));
	return !Mastery || !PS || UPWMasterySubsystem::CanStartSignature(Mastery->Find(ZoneId), PS->GetMastery(), Why);
}

void APWGameMode::SpawnPlaques()
{
	UPWMasterySubsystem* Mastery = UPWMasterySubsystem::Get(this);
	if (!Mastery || IsCityZone() || Plaques.Num() > 0 || !Mastery->Find(ZoneId))
	{
		return;
	}
	TArray<FString> Labels;
	for (const FPWZoneAnchor& Spot : ZoneAnchors)
	{
		if (Spot.Kind == EPWAnchorKind::Landmark && Spot.Tag == FName(TEXT("Hood"))) { Labels.Add(Spot.Label); }
	}
	Mastery->BindDistricts(ZoneId, Labels);
	const FPWMasteryZone* Zone = Mastery->Find(ZoneId);
	auto Stand = [this](const FVector& Middle, int32 Turn, FName Plaque, const FString& Site) -> bool
	{
		// A little off the middle of the neighbourhood, on ground a hero can stand on.
		for (int32 Try = 0; Try < 8; ++Try)
		{
			const FVector Near = Middle + FRotator(0.f, Turn * 97.f + Try * 45.f, 0.f).RotateVector(FVector(420.f + Try * 160.f, 0.f, 0.f));
			FVector Feet;
			if (!FindSolidGround(Near, Feet)) { continue; }
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (APWPlaque* Made = GetWorld()->SpawnActor<APWPlaque>(APWPlaque::StaticClass(), FTransform(FRotator(0.f, Turn * 97.f + Try * 45.f, 0.f), Feet), Params))
			{
				Made->Setup(ZoneId, Plaque, Site);
				Plaques.Add(Made);
				return true;
			}
		}
		return false;
	};
	bool bDesk = false;
	int32 Turn = 0;
	for (const FPWMasteryPlace& Place : Zone->Places)
	{
		const FPWZoneAnchor* Hood = Place.Anchor.IsEmpty() ? nullptr : ZoneAnchors.FindByPredicate([&Place](const FPWZoneAnchor& Spot) { return Spot.Kind == EPWAnchorKind::Landmark && Spot.Tag == FName(TEXT("Hood")) && Spot.Label == Place.Anchor; });
		if (!Hood) { continue; }
		if (!Stand(Hood->Location, Turn++, Place.Plaque, Place.Site)) { UE_LOG(LogParagonWorld, Warning, TEXT("Zone Mastery: no ground for plaque %s in %s"), *Place.Plaque.ToString(), *Place.Name); }
		// A desk in each district the zone names for one (its two recovery sites); in the first built, when it names none.
		if (Zone->Desks.Num() > 0 ? Zone->Desks.Contains(Place.District) : !bDesk) { bDesk = Stand(Hood->Location, Turn + 2, NAME_None, Zone->Recovery) || bDesk; }
	}
	UE_LOG(LogParagonWorld, Display, TEXT("Zone Mastery: %d plaques and desks stand in %s; signature gate %s"), Plaques.Num(), *ZoneId.ToString(), Zone->IsGateLive() ? TEXT("on") : TEXT("off"));
	ReconcileMastery();
}

APWPlaque* APWGameMode::FindPlaqueInReach(const AActor* Who) const
{
	APWPlaque* Best = nullptr;
	float BestSq = FMath::Square(330.f);
	for (const TWeakObjectPtr<APWPlaque>& Each : Plaques)
	{
		if (!Who || !Each.IsValid() || FMath::Abs(Each->GetFootLocation().Z - Who->GetActorLocation().Z) > 300.f) { continue; }
		const float Sq = FVector::DistSquared2D(Each->GetFootLocation(), Who->GetActorLocation());
		if (Sq < BestSq) { BestSq = Sq; Best = Each.Get(); }
	}
	return Best;
}

void APWGameMode::OpenPlaque(FName PlaqueId, bool bCopy, const FVector& Where)
{
	const UPWMasterySubsystem* Mastery = UPWMasterySubsystem::Get(this);
	const FPWMasteryZone* Zone = Mastery ? Mastery->Find(ZoneId) : nullptr;
	const FPWMasteryPlace* Place = Zone ? Zone->FindPlaque(PlaqueId) : nullptr;
	if (!Place)
	{
		return;
	}
	Reading = FPWReading();
	Reading.bOpen = true;
	Reading.bCounts = true;
	Reading.Id = PlaqueId;
	Reading.Title = Place->Site;
	Reading.Under = FString::Printf(TEXT("%s  -  %s%s"), *Place->Name, *Place->Date, bCopy ? TEXT("  -  public copy, from the desk") : TEXT(""));
	Reading.Body = Place->Reading;
	Reading.Where = Where;
	bReadingShown = false;
}

const FPWFieldRecord* APWGameMode::FindFieldRecord(FName FileId, const FString& LiveName) const
{
	const UPWFieldFileSubsystem* Files = UPWFieldFileSubsystem::Get(this);
	if (!Files)
	{
		return nullptr;
	}
	if (const FPWFieldRecord* ById = Files->FindByCanonical(FileId))
	{
		return ById;
	}
	const FPWFieldRecord* ByName = Files->FindByName(LiveName);
	// (The writer's apostrophe is a curled one.)
	return ByName && !ByName->Zone.IsEmpty() && ByName->Zone.Replace(TEXT("\u2019"), TEXT("'")).Equals(GetZoneName(), ESearchCase::IgnoreCase) ? ByName : nullptr;
}

void APWGameMode::OpenFile(FName FileId, const FString& LiveName, const FString& LiveUnder, const FVector& Where)
{
	const UPWMasterySubsystem* Mastery = UPWMasterySubsystem::Get(this);
	const FPWMasteryZone* Zone = Mastery ? Mastery->Find(ZoneId) : nullptr;
	const FPWMasteryFile* File = Zone ? Zone->FindFile(FileId) : nullptr;
	Reading = FPWReading();
	Reading.bOpen = true;
	Reading.bFile = true;
	Reading.Where = Where;
	if (File)
	{
		// The first, public tier: who they are and what they do. Nothing the story has not told yet.
		Reading.bCounts = true;
		Reading.Id = FileId;
		Reading.Title = File->Name;
		Reading.Under = FString::Printf(TEXT("Field File %s  -  %s"), *FileId.ToString(), *File->Role);
		Reading.Body = FString::Printf(TEXT("Identified. %s. More of this file opens as you see them at work and finish the stories they are part of."), *File->Role);
	}
	else
	{
		// Anyone else: what can be seen of them, and no credit.
		Reading.Title = LiveName;
		Reading.Under = LiveUnder;
		Reading.Body = TEXT("No Field File is kept on them yet. What you can see is what is known.");
	}
	const APWPlayerState* PS = Cast<APWPlayerState>(UGameplayStatics::GetPlayerState(this, 0));
	if (const FPWFieldRecord* Record = PS ? FindFieldRecord(File ? FileId : NAME_None, LiveName) : nullptr)
	{
		// A collectible file: the writer's words, as far as this hero's level goes. Reading it at all identifies them.
		const FPWFieldView View = UPWFieldFileSubsystem::Compose(*Record, FMath::Max(1, UPWFieldFileSubsystem::LevelOf(PS->GetMastery().Receipts, *Record)));
		Reading.bCounts = true;
		Reading.Record = Record->Canonical;
		Reading.Level = View.Level;
		Reading.Title = Record->Name;
		// How they stand to the hero is what it is now, never what the card was drawn with.
		Reading.Under = FString::Printf(TEXT("Field File %s  -  %s  -  %s"), *Record->Label.ToString(), *Record->Faction, LiveUnder.IsEmpty() ? TEXT("Public archive copy") : *LiveUnder);
		Reading.Rows = View.Rows;
		Reading.Body = View.Body;
		Reading.Intel = View.Intel;
		Reading.Sealed = View.Sealed;
		Reading.Signed = View.Signed;
	}
	bReadingShown = false;
}

void APWGameMode::InspectTarget(APWPlayerCharacter* Player)
{
	if (!Player || IsArriving())
	{
		return;
	}
	if (Reading.bOpen)
	{
		CloseReading();
		return;
	}
	const UPWMasterySubsystem* Mastery = UPWMasterySubsystem::Get(this);
	const FPWMasteryZone* Zone = Mastery ? Mastery->Find(ZoneId) : nullptr;
	FString Name, Under;
	FVector Where = Player->GetActorLocation();
	if (const APWCharacterBase* Target = Player->GetCurrentTarget())
	{
		Name = Target->GetCharacterName().ToString();
		const APWEnemyCharacter* Foe = Cast<APWEnemyCharacter>(Target);
		Under = Foe ? FString::Printf(TEXT("Hostile  -  %s"), *Foe->GetRankName()) : TEXT("Ally");
	}
	else if (bArchiveQuay && FVector::DistSquared2D(Player->GetActorLocation(), ArchiveQuay) < FMath::Square(700.f))
	{
		Name = TEXT("Evi");
		Under = TEXT("Contact");
	}
	else if (const FString Near = StoryStage.IsValid() ? StoryStage->FindNamedNear(Player, 700.f) : FString(); !Near.IsEmpty())
	{
		// Somebody of the zone's story, standing in front of the hero.
		Name = Near;
		Under = TEXT("Resident");
		// Until the story has introduced them they are nobody in particular: no name, no file and no credit.
		const UPWFieldFileSubsystem* Files = UPWFieldFileSubsystem::Get(this);
		const FPWFieldRecord* Theirs = Files ? Files->FindByName(Near) : nullptr;
		const APWPlayerState* Reader = Player->GetPlayerState<APWPlayerState>();
		if (Theirs && !Theirs->IntroducedAt.IsNone() && !StoryStage->HasReached(Theirs->IntroducedAt) && Reader && UPWFieldFileSubsystem::LevelOf(Reader->GetMastery().Receipts, *Theirs) == 0)
		{
			Reading = FPWReading();
			Reading.bOpen = true;
			Reading.bFile = true;
			Reading.Title = Theirs->Alias.IsEmpty() ? FString(TEXT("Unidentified contact")) : Theirs->Alias;
			Reading.Under = Under;
			Reading.Body = TEXT("You have not been introduced. Their file opens once the story brings you to them.");
			Reading.Where = Where;
			bReadingShown = false;
			return;
		}
	}
	else
	{
		ShowMessage(TEXT("Nobody to look up: select someone first, then press I."), FLinearColor(0.8f, 0.8f, 0.8f), 3.f);
		return;
	}
	// A character of the zone's manifest is known by the name on their file.
	const FPWMasteryFile* File = Zone ? Zone->Files.FindByPredicate([&Name](const FPWMasteryFile& F) { return F.Name == Name; }) : nullptr;
	OpenFile(File ? File->Id : NAME_None, Name, Under, Where);
}

void APWGameMode::UseDesk(APWPlayerCharacter* Player)
{
	const UPWMasterySubsystem* Mastery = UPWMasterySubsystem::Get(this);
	const FPWMasteryZone* Zone = Mastery ? Mastery->Find(ZoneId) : nullptr;
	const APWPlayerState* PS = Player ? Player->GetPlayerState<APWPlayerState>() : nullptr;
	if (!Zone || !PS)
	{
		return;
	}
	const TSet<FName>& Have = PS->GetMastery().Receipts;
	// A file's public copy is here once the story it belongs to is finished, however that story went.
	FName Earliest;
	for (const FPWMasteryFile& File : Zone->Files)
	{
		if (Have.Contains(UPWMasterySubsystem::Key(ZoneId, TEXT("File"), File.Id))) { continue; }
		if (Have.Contains(UPWMasterySubsystem::Key(ZoneId, TEXT("Arc"), File.DeskAfterArc)))
		{
			OpenFile(File.Id, FString(), FString(), Player->GetActorLocation());
			return;
		}
		if (Earliest.IsNone()) { Earliest = File.DeskAfterArc; }
	}
	// Plaque copies after the last story; a copy is the reading only, never the visit.
	if (Have.Contains(UPWMasterySubsystem::Key(ZoneId, TEXT("Arc"), Zone->Arcs.Last())))
	{
		for (const FPWMasteryPlace& Place : Zone->Places)
		{
			if (!Have.Contains(UPWMasterySubsystem::Key(ZoneId, TEXT("Read"), Place.Plaque)))
			{
				OpenPlaque(Place.Plaque, true, Player->GetActorLocation());
				return;
			}
		}
	}
	ShowMessage(Earliest.IsNone() ? TEXT("Recovery desk: you have every public copy kept here.")
		: *FString::Printf(TEXT("Recovery desk: no public copies for you yet. The first is released after the story %s."), *Earliest.ToString()), FLinearColor(0.5f, 0.85f, 1.f), 6.f);
}

void APWGameMode::TickMastery()
{
	if (!Reading.bOpen)
	{
		return;
	}
	// Only a card that was really on the screen counts, and only once.
	if (Reading.bCounts && bReadingShown)
	{
		Reading.bCounts = false;
		APWPlayerState* PS = Cast<APWPlayerState>(UGameplayStatics::GetPlayerState(this, 0));
		const UPWFieldFileSubsystem* Files = UPWFieldFileSubsystem::Get(this);
		if (const FPWFieldRecord* Record = PS && Files ? Files->FindByCanonical(Reading.Record) : nullptr)
		{
			// Identified, once for this hero however often the card is opened.
			FPWMasteryState Ledger = PS->GetMastery();
			const bool bKnew = UPWFieldFileSubsystem::LevelOf(Ledger.Receipts, *Record) > 0;
			if (UPWFieldFileSubsystem::Grant(Ledger.Receipts, *Record, 1))
			{
				PS->SetMastery(Ledger);
				PS->SaveProgress();
				if (!bKnew) { ShowMessage(FString::Printf(TEXT("%s  -  Field File %s identified"), *Record->Name, *Record->Label.ToString()), FLinearColor(0.5f, 0.85f, 1.f), 5.f); }
			}
		}
		if (!Reading.Id.IsNone() || !Reading.bFile) { MasteryEvent(Reading.bFile ? EPWMasteryEvent::FileViewed : EPWMasteryEvent::PlaqueViewed, Reading.Id); }
	}
	const APawn* Hero = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Hero || FVector::DistSquared(Hero->GetActorLocation(), Reading.Where) > FMath::Square(700.f)) { CloseReading(); }
}

float APWGameMode::GetMissionTimeLeft() const
{
	return FMath::Max(0.f, GetWorldTimerManager().GetTimerRemaining(MissionTimer));
}

void APWGameMode::ExpireMissionTimer()
{
	GetWorldTimerManager().ClearTimer(MissionTimer);
	if (MissionState != EPWMissionState::Active || MissionType != EPWMissionType::Defuse)
	{
		return;
	}
	// Boom. (The blast is for show: failing the mission is punishment enough.)
	for (const TWeakObjectPtr<APWMissionObject>& Bomb : MissionObjects)
	{
		if (Bomb.IsValid())
		{
			APWPowerVisual::SpawnPulse(this, Bomb->GetActorLocation(), 700.f, FLinearColor(1.f, 0.35f, 0.05f), 0.8f);
			PWFeel::Slam(this, Bomb->GetActorLocation(), 350.f, 1.f);
			APWPowerVisual::SpawnEffect(this, TEXT("MonsterSlam"), Bomb->GetActorLocation() - FVector(0.f, 0.f, 40.f));
			Bomb->Destroy();
		}
	}
	MissionObjects.Reset();
	RecoverTarget = 0;
	RecoverCount = 0;
	MissionState = EPWMissionState::NotStarted;
	bMissionFailed = true;
	ShowMessage(MissionContact.IsValid()
		? FString::Printf(TEXT("MISSION FAILED - the bombs went off. Talk to %s for another job."), *MissionContact->GetContactName().ToString())
		: FString(TEXT("MISSION FAILED - the bombs went off.")), FLinearColor(1.f, 0.3f, 0.2f), 8.f);
}

void APWGameMode::HoldMessages(float Seconds, const FString& Except)
{
	const double Began = GetWorld()->GetTimeSeconds() - Seconds;
	for (FPWHudMessage& Message : Messages)
	{
		if (Message.ExpireTime > Began && !Message.Text.StartsWith(Except)) { Message.ExpireTime += Seconds; }
	}
}

void APWGameMode::TryInteract(APWPlayerCharacter* Player)
{
	if (APWArchive* Story = GetArchive())
	{
		if (Story->TryInteract(Player))
		{
			return;
		}
	}
	if (Reading.bOpen)
	{
		CloseReading();
		return;
	}
	if (StoryStage.IsValid() && !IsHeroInside() && StoryStage->TryInteract(Player))
	{
		return;
	}
	if (IsAtArchiveQuay(Player) && !(Interior && Interior->IsHeroInside()))
	{
		// The signature story opens on the zone's four seals (where that lock is in force).
		FString Why;
		if (!CanStartSignature(Why))
		{
			ShowMessage(TEXT("Evi: \"Not yet. Learn the place first.\"   ") + Why, FLinearColor(1.f, 0.7f, 0.4f), 9.f);
			return;
		}
		if (Interior && !GetArchive())
		{
			ShowMessage(TEXT("Evi: \"Finish what you have behind that door first. The bed will wait.\""), FLinearColor(1.f, 0.7f, 0.4f), 5.f);
		}
		else if (APWArchive* Story = OpenArchive())
		{
			Story->Board(Player, ArchiveQuay);
		}
		return;
	}
	if (MissionState == EPWMissionState::Active && IsObjectMission())
	{
		if (APWMissionObject* Object = FindObjectInRange(Player))
		{
			Object->BeginSearch(Player);
			return;
		}
	}
	if (!IsHeroInside())
	{
		if (APWPlaque* Near = FindPlaqueInReach(Player))
		{
			if (Near->IsDesk()) { UseDesk(Player); }
			else { OpenPlaque(Near->GetPlaque(), false, Near->GetFootLocation()); }
			return;
		}
	}

	if (MissionState == EPWMissionState::Active && MissionType == EPWMissionType::Rescue && Hostage.IsValid() && Hostage->IsCaptive() && Hostage->IsInRange(Player))
	{
		const int32 Captors = GetCaptorsLeft();
		if (Captors > 0)
		{
			ShowMessage(FString::Printf(TEXT("%s: \"Not yet - they are still watching me!\"  (%d captor%s left)"), *Hostage->GetHostageName(), Captors, Captors == 1 ? TEXT("") : TEXT("s")), FLinearColor(1.f, 0.7f, 0.4f), 4.f);
			return;
		}
		Hostage->Free(Player);
		ShowMessage(FString::Printf(TEXT("%s: \"Thank you! I will stay right behind you.\""), *Hostage->GetHostageName()), FLinearColor(0.6f, 1.f, 0.7f), 6.f);
		ShowMessage(MissionContact.IsValid()
			? FString::Printf(TEXT("Lead %s back to %s."), *Hostage->GetHostageName(), *MissionContact->GetContactName().ToString())
			: FString::Printf(TEXT("%s is free."), *Hostage->GetHostageName()), FLinearColor(1.f, 0.85f, 0.2f), 6.f);
		if (!MissionContact.IsValid())
		{
			Hostage->MakeSafe();
			++RescuesDone;
			if (APWPlayerState* PS = Cast<APWPlayerState>(UGameplayStatics::GetPlayerState(this, 0)))
			{
				PS->RecordRescue();
			}
			ObjectiveDone(TEXT("Hostage rescued"));
		}
		return;
	}

	if (const APWTransitStop* Stop = FindStopInRange(Player))
	{
		TravelTo(Player, Stop->GetToZone(), Stop->GetToAnchor(), Stop->GetAnchorId());
		return;
	}

	if (APWMissionDoor* Door = FindDoorInRange(Player))
	{
		if (Door->IsExit())
		{
			LeaveInterior(Player);
		}
		else if (!EnterInterior(Player))
		{
			ShowMessage(TEXT("The way in is not clear yet. Give it a moment."), FLinearColor(1.f, 0.7f, 0.4f), 3.f);
		}
		return;
	}

	APWContactNPC* Contact = FindContactInRange(Player);
	if (!Contact)
	{
		return;
	}

	const FString Name = Contact->GetContactName().ToString();
	auto Say = [this, &Name, Contact, Player](const FString& Line)
	{
		Contact->Face(Player);
		Player->StartTalk(Contact, Name, Line);
		ShowMessage(FString::Printf(TEXT("%s: \"%s\""), *Name, *Line), FLinearColor(0.6f, 1.f, 0.7f), 7.f);
	};

	// Somebody with no jobs of their own, who knows which line has work.
	if (Contact->bReferral)
	{
		const APWPlayerState* ReferPS = Cast<APWPlayerState>(UGameplayStatics::GetPlayerState(this, 0));
		Say(Refer(Contact, ReferPS ? ReferPS->GetHeroLevel() : 1));
		return;
	}

	// {Boss} / {Location} in the contact's authored lines.
	const APWEnemySpawnGroup* Group = MissionGroup.IsValid() ? MissionGroup.Get() : FindMissionTargetGroup();
	FFormatNamedArguments LineArgs;
	LineArgs.Add(TEXT("Boss"), !MissionBossName.IsEmpty() ? FText::FromString(MissionBossName)
		: ((Group && !Group->GetBossName().IsEmpty()) ? Group->GetBossName() : FText::FromString(TEXT("Kragmaw the Crusher"))));
	LineArgs.Add(TEXT("Location"), (Group && !Group->GetLocationName().IsEmpty()) ? Group->GetLocationName() : FText::FromString(TEXT("the warehouse")));

	// A contact who does not know the hero yet, or who did not give out the job in hand.
	const APWPlayerState* TalkPS = Cast<APWPlayerState>(UGameplayStatics::GetPlayerState(this, 0));
	const bool bBetweenJobs = MissionState == EPWMissionState::NotStarted || MissionState == EPWMissionState::Complete;
	if (bBetweenJobs && TalkPS && TalkPS->GetHeroLevel() < Contact->MinLevel)
	{
		Say(FString::Printf(TEXT("I have read about you. But what I am working on would get a beginner killed. Come back when you are level %d."), Contact->MinLevel));
		return;
	}
	if (!bBetweenJobs && MissionContact.IsValid() && MissionContact.Get() != Contact)
	{
		Say(FString::Printf(TEXT("You are on a job for %s. Finish that first; I will still be here."), *MissionContact->GetContactName().ToString()));
		return;
	}

	switch (MissionState)
	{
	case EPWMissionState::NotStarted:
	case EPWMissionState::Complete:
	{
		// Finished one? The contact always has another job.
		MissionState = EPWMissionState::NotStarted;
		const FString Opening = bMissionFailed ? TEXT("We lost that one. Shake it off, hero - the city still needs you. ") : TEXT("");
		const FString Briefing = PrepareNextMission(Contact);
		Say(Opening + (MissionType == EPWMissionType::Authored ? FText::Format(Contact->MissionBriefing, LineArgs).ToString() : Briefing));
		AcceptMission(Contact);
		break;
	}
	case EPWMissionState::Active:
		if (Contact->bBreachContact)
		{
			Say(FString::Printf(TEXT("The way in to %s is marked. I cannot send my people through that door. It has to be you."), Interior ? *Interior->GetPlaceName() : TEXT("the place")));
		}
		else if (MissionType == EPWMissionType::Sweep)
		{
			Say(FString::Printf(TEXT("Keep at it. %d more to go."), FMath::Max(0, SweepTarget - SweepCount)));
		}
		else if (MissionType == EPWMissionType::BossHunt)
		{
			Say(FString::Printf(TEXT("%s is still out there. Follow the marker."), *MissionBossName));
		}
		else if (MissionType == EPWMissionType::Defuse)
		{
			Say(FString::Printf(TEXT("%d bombs are still ticking. Why are you talking to me? GO!"), FMath::Max(0, RecoverTarget - RecoverCount)));
		}
		else if (MissionType == EPWMissionType::Recover)
		{
			Say(FString::Printf(TEXT("%d crates are still out there. Follow the marker and search each one."), FMath::Max(0, RecoverTarget - RecoverCount)));
		}
		else if (MissionType == EPWMissionType::Rescue)
		{
			Say(Hostage.IsValid() && Hostage->IsFollowing()
				? FString::Printf(TEXT("Where is %s? Do not leave them behind out there."), *Hostage->GetHostageName())
				: FString(TEXT("They are still holding the hostage. Follow the marker, deal with the captors, and bring them back to me.")));
		}
		else
		{
			Say(FText::Format(Contact->MissionReminder, LineArgs).ToString());
		}
		break;
	case EPWMissionState::ReturnToContact:
		if (Contact->bBreachContact)
		{
			Say(MissionType == EPWMissionType::Recover ? FString(TEXT("Every case, and none of it burned. The prosecutor is going to enjoy this. Good work."))
				: MissionType == EPWMissionType::Rescue ? FString(TEXT("Out, and breathing. My whole unit could not have done that without losing them. Thank you, hero."))
				: FString::Printf(TEXT("%s is finished and the building is ours again. That was clean work. I will remember it."), *MissionBossName));
		}
		else if (MissionType == EPWMissionType::Sweep)
		{
			Say(TEXT("The streets are quieter already. Good work, hero."));
		}
		else if (MissionType == EPWMissionType::Recover)
		{
			Say(Contact->bWatchContact ? TEXT("Every crate, back where it belongs. The clinic opens on time tomorrow because of you.") : TEXT("Every core accounted for. The lab owes you one, hero."));
		}
		else if (MissionType == EPWMissionType::Defuse)
		{
			Say(TEXT("Not one of them went off. Whole blocks owe you their lives tonight, hero."));
		}
		else if (MissionType == EPWMissionType::Rescue)
		{
			Say(Contact->bWatchContact ? TEXT("Home. Sit down, breathe, we have you now. And you, hero: this street will remember what you did.") : TEXT("Safe and sound. I will see they get home. That is one family sleeping easier tonight, hero."));
		}
		else if (Contact->bRiftContact)
		{
			Say(FString::Printf(TEXT("%s is dead? Then the rift will close on its own. Bring me a claw next time; I have theories to test."), *MissionBossName));
		}
		else
		{
			Say(FText::Format(Contact->MissionDebrief, LineArgs).ToString());
		}
		CompleteMission(Contact);
		break;
	}
}

FString APWGameMode::PrepareNextMission(APWContactNPC* Contact)
{
	const int32 Done = GetMissionsCompleted();
	const APWPlayerState* PS = Cast<APWPlayerState>(UGameplayStatics::GetPlayerState(this, 0));
	const int32 HeroLevel = PS ? PS->GetHeroLevel() : 1;

	EndDoorMission();
	MissionGroup = nullptr;
	MissionBossName.Reset();
	MissionArcPart = 0;
	SweepTarget = 0;
	SweepCount = 0;
	RecoverTarget = 0;
	RecoverCount = 0;
	for (const TWeakObjectPtr<APWMissionObject>& Old : MissionObjects)
	{
		if (Old.IsValid())
		{
			Old->Destroy();
		}
	}
	MissionObjects.Reset();
	if (Hostage.IsValid() && !Hostage->IsSafe())
	{
		Hostage->Destroy();
	}
	Hostage = nullptr;
	RescueGroup = nullptr;
	// Later missions pay a good chunk of a level.
	CurrentReward = (Done == 0 || !PS) ? MissionXPReward : FMath::Max(MissionXPReward, FMath::RoundToInt(PS->GetXPForNextLevel() * 0.6f));

	// The rift researcher's jobs are all about the Hollow: a beast hunt, then a rescue, and round again.
	const bool bRift = Contact && Contact->bRiftContact;
	// The Lamplight Watch looks after its own streets: someone to bring home, then something stolen to fetch back. No story arc.
	const bool bWatch = Contact && Contact->bWatchContact;

	// A police-band job is always a small street sweep, outside the contacts' rotation and story arcs.
	bPoliceBandJob = bPoliceBandNext;
	if (bPoliceBandNext)
	{
		bPoliceBandNext = false;
		bMissionArcRift = false;
		MissionArcPart = 0;
		MissionType = EPWMissionType::Sweep;
		SweepTarget = FMath::Clamp(4 + HeroLevel / 4, 4, 8);
		CurrentReward = FMath::Max(1, CurrentReward / 2);
		return FString::Printf(TEXT("Police band: trouble on the streets near you. Defeat %d villains - the reward is paid when the last one drops."), SweepTarget);
	}

	// The breach unit's jobs are all behind a door.
	if (Contact && Contact->bBreachContact)
	{
		return PrepareDoorMission(Contact, HeroLevel);
	}

	// 1) The authored mission, the first time.
	if (Done == 0 && !bRift && !bWatch)
	{
		if (APWEnemySpawnGroup* Authored = FindMissionTargetGroup())
		{
			MissionType = EPWMissionType::Authored;
			MissionGroup = Authored;
			return FString();
		}
	}

	// 2) Then rotate: street sweep, boss hunt, recover the crates, street sweep, ...
	TArray<APWEnemySpawnGroup*> Groups;
	for (TActorIterator<APWEnemySpawnGroup> It(GetWorld()); It; ++It)
	{
		if (!It->IsIndoor()) { Groups.Add(*It); }
	}

	// Story arc: once started, the first contact's next missions are its parts, in order.
	// (Each contact has one: the first from the tenth mission on, the rift researcher from her third job on.)
	const int32 ArcDone = PS ? PS->GetArcParts(bRift) : StoryArcLength;
	const bool bArcOpen = bRift ? RiftJobsDone >= 2 : Done >= 10;
	const int32 ArcPart = (!bWatch && ArcDone < StoryArcLength && (ArcDone > 0 || bArcOpen || bForceArcNext)) ? ArcDone + 1 : 0;
	bMissionArcRift = bRift;
	bForceArcNext = false;
	MissionArcPart = ArcPart;
	const FString ArcTag = FString::Printf(TEXT("[%s, part %d of %d]  "), GetArcName(bRift), ArcPart, StoryArcLength);

	const int32 Turn = Done % 3;
	// Every other sweep slot is a bomb scare instead (but never straight after failing one).
	const bool bWantDefuse = ArcPart == 0 && !bRift && !bWatch && Turn == 1 && ((Done / 3) % 2) == 1 && !bMissionFailed && Groups.Num() > 0;
	const bool bWantSweep = ArcPart == 0 && !bRift && !bWatch && Turn == 1 && !bWantDefuse;
	auto MakeSweep = [this, Done]()
	{
		MissionType = EPWMissionType::Sweep;
		SweepTarget = FMath::Min(6 + 2 * (Done / 3), 20);
		return FString::Printf(TEXT("The scrap gangs are getting bold. Thin them out: defeat %d of them, anywhere in the city."), SweepTarget);
	};
	if (bWantSweep || Groups.Num() == 0)
	{
		return MakeSweep();
	}

	// Boss hunt: prefer a group that is not on the contact's doorstep and was not just used.
	TArray<APWEnemySpawnGroup*> Preferred;
	for (APWEnemySpawnGroup* Candidate : Groups)
	{
		const bool bFar = !Contact || FVector::DistSquared(Candidate->GetActorLocation(), Contact->GetActorLocation()) > FMath::Square(1500.f);
		if (bFar && Candidate != LastMissionGroup.Get())
		{
			Preferred.Add(Candidate);
		}
	}
	const TArray<APWEnemySpawnGroup*>& Pool = Preferred.Num() > 0 ? Preferred : Groups;

	// Rescue: every other "crate" slot from the seventh mission on, a gang has grabbed someone instead.
	if (ArcPart == 2 || (ArcPart == 0 && (bForceRescueNext || (bRift && (RiftJobsDone % 2) == 1) || (bWatch && (WatchJobsDone % 2) == 0) || (!bRift && !bWatch && Turn == 0 && Done >= 6 && ((Done / 3) % 2) == 0))))
	{
		bForceRescueNext = false;
		static const TCHAR* const Citizens[] = {
			TEXT("Dr. Imre Solace"), TEXT("Councilwoman Adaeze Roth"), TEXT("Mina Calder"), TEXT("Professor Wen Halloran"), TEXT("Officer Tobias Reyne"),
		};
		APWEnemySpawnGroup* Den = Pool[FMath::RandRange(0, Pool.Num() - 1)];
		if (Den == EventGroup.Get() && Pool.Num() > 1)
		{
			Den = Pool[(Pool.IndexOfByKey(Den) + 1) % Pool.Num()];
		}
		if (APWHostage* Taken = GetWorld()->SpawnActor<APWHostage>(APWHostage::StaticClass(), Den->GetCentreSpot(88.f), FRotator::ZeroRotator))
		{
			Taken->Setup(ArcPart == 2 ? (bRift ? TEXT("Tomas Edevane") : TEXT("Isolde Marrow")) : Citizens[RescuesDone % UE_ARRAY_COUNT(Citizens)]);
			// A hostage nobody is guarding is no rescue: if the hero already cleared this corner, the gang is back.
			// Guarding means standing near the hostage: members who are blocks away chasing something do not count.
			const FVector HeldAt = Taken->GetActorLocation();
			const bool bGuarded = Den->GetMembers().ContainsByPredicate([HeldAt](const TWeakObjectPtr<APWEnemyCharacter>& M)
				{ return M.IsValid() && !M->IsDead() && FVector::DistSquared(M->GetActorLocation(), HeldAt) < FMath::Square(2500.f); });
			if (!bGuarded)
			{
				const TArray<TWeakObjectPtr<APWEnemyCharacter>> Stragglers = Den->GetMembers();
				for (const TWeakObjectPtr<APWEnemyCharacter>& M : Stragglers)
				{
					if (M.IsValid() && !M->IsDead()) { M->Destroy(); }
				}
				Den->SpawnGroup();
			}
			Hostage = Taken;
			RescueGroup = Den;
			MissionType = EPWMissionType::Rescue;
			const FString Where = Den->GetLocationName().IsEmpty() ? TEXT("one of their hideouts") : Den->GetLocationName().ToString();
			if (ArcPart == 2 && bRift)
			{
				return ArcTag + FString::Printf(TEXT("The thing you killed had a tag in its hide: one of mine, from a survey team that went into a rift two years ago and never came out. And now my instruments have found one of them alive. %s is at %s, and he is not there by choice. Bring him back to me."), *Taken->GetHostageName(), *Where);
			}
			if (ArcPart == 2)
			{
				return ArcTag + FString::Printf(TEXT("The ledger is in a cipher, and only one person outside the Circle can read it: their old bookkeeper, %s. They know it too. She is being held at %s. Get her out and walk her back to me."), *Taken->GetHostageName(), *Where);
			}
			if (bWatch)
			{
				return FString::Printf(TEXT("My people saw a gang drag %s into %s. Nobody else is coming for them, so we are. Deal with the captors, get them loose, and walk them back here to me."), *Taken->GetHostageName(), *Where);
			}
			return FString::Printf(TEXT("A gang has grabbed %s and is holding them at %s. Deal with the captors, get them loose, and walk them back here to me."), *Taken->GetHostageName(), *Where);
		}
	}

	// Recover / defuse: crates or bombs hidden at up to three different hideouts.
	if ((ArcPart == 1 && !bRift) || (ArcPart == 0 && !bRift && (bWatch || (Turn == 0 && Done > 0) || bWantDefuse)))
	{
		TArray<APWEnemySpawnGroup*> Hideouts = Pool;
		for (int32 i = Hideouts.Num() - 1; i > 0; --i)
		{
			Hideouts.Swap(i, FMath::RandRange(0, i));
		}
		Hideouts.SetNum(FMath::Min(3, Hideouts.Num()));
		for (APWEnemySpawnGroup* Hideout : Hideouts)
		{
			if (Hideout == EventGroup.Get())
			{
				continue;
			}
			if (APWMissionObject* Crate = GetWorld()->SpawnActor<APWMissionObject>(APWMissionObject::StaticClass(), Hideout->GetCentreSpot(50.f), FRotator::ZeroRotator))
			{
				if (bWantDefuse)
				{
					Crate->MakeBomb();
				}
				MissionObjects.Add(Crate);
			}
		}
		if (bWantDefuse)
		{
			if (MissionObjects.Num() == 0)
			{
				return MakeSweep();
			}
			MissionType = EPWMissionType::Defuse;
			RecoverTarget = MissionObjects.Num();
			return FString::Printf(TEXT("No time for a briefing! The gangs have planted %s around the city and the clock is already running. Get to each one and defuse it before it blows."),
				RecoverTarget == 1 ? TEXT("a bomb") : *FString::Printf(TEXT("%d bombs"), RecoverTarget));
		}
		if (MissionObjects.Num() > 0)
		{
			MissionType = EPWMissionType::Recover;
			RecoverTarget = MissionObjects.Num();
			if (ArcPart == 1)
			{
				return ArcTag + FString::Printf(TEXT("The Gilt Circle pays for everything it does out of one set of books, and last night those books were moved. My source says the pages were split between %d crates at gang hideouts. Find them all: with the ledger, we can take the whole Circle apart."), RecoverTarget);
			}
			if (bWatch)
			{
				return FString::Printf(TEXT("The free clinic on my street was cleaned out last night. Every crate of medicine is gone, split between %d gang hideouts, and the people here cannot wait for an insurance cheque. Search each crate and bring it home."), RecoverTarget);
			}
			return FString::Printf(TEXT("A shipment of prototype shield cores was hijacked last night, and the gangs split the crates between %d hideouts. Search each crate and bring the cores home."), RecoverTarget);
		}
	}

	APWEnemySpawnGroup* Chosen = Pool[FMath::RandRange(0, Pool.Num() - 1)];

	static const TCHAR* const ScrapBosses[] = {
		TEXT("Ironjaw Vex"), TEXT("Brakka Stonehide"), TEXT("Gorehowl Dren"), TEXT("Mauler Thrix"), TEXT("Old Rivet"),
	};
	static const TCHAR* const GiltBosses[] = {
		TEXT("Aurelian Vance"), TEXT("High Templar Oryn"), TEXT("Lady Corvane"), TEXT("The Gilded Hand"),
	};
	static const TCHAR* const HollowBosses[] = {
		TEXT("The Maw"), TEXT("Broodmother Ysk"), TEXT("Old Hunger"), TEXT("The Skitterking"),
	};
	// Hunts go round the three factions: Scrap Gang, Gilt Circle, the Hollow.
	const int32 HuntIndex = bRift ? 2 + 3 * (RiftJobsDone / 2) : (Done + 1) / 3;
	// (In the First Nation's own country the one hunted is one of theirs.)
	static const TCHAR* const NationBosses[] = {
		TEXT("Warchief Hale Ironroot"), TEXT("Marshal Sable Ridgewatch"), TEXT("Old Thornwind"), TEXT("Captain Brannoch Dusk"),
	};
	const bool bNationHunt = !bRift && ArcPart == 0 && ZoneId == FName(TEXT("Canyon"));
	// (And in Neo Meridian, one of the Ghost Legion's commanders.)
	static const TCHAR* const GhostBosses[] = {
		TEXT("Commander Voss Calder"), TEXT("Major Ilse Rook"), TEXT("Captain Dray Mercer"), TEXT("Colonel Anton Vale"),
	};
	const bool bGhostHunt = !bRift && ArcPart == 0 && ZoneId == FName(TEXT("LumenRow"));
	const EPWFaction HuntFaction = bGhostHunt ? EPWFaction::GhostLegion : bNationHunt ? EPWFaction::FirstNation : bRift ? EPWFaction::Hollow : ArcPart == 3 ? EPWFaction::Gilt : (HuntIndex % 3) == 1 ? EPWFaction::Gilt : (HuntIndex % 3) == 2 ? EPWFaction::Hollow : EPWFaction::Scrap;
	MissionType = EPWMissionType::BossHunt;
	MissionGroup = Chosen;
	MissionBossName = bGhostHunt ? GhostBosses[HuntIndex % UE_ARRAY_COUNT(GhostBosses)] : bNationHunt ? NationBosses[HuntIndex % UE_ARRAY_COUNT(NationBosses)] : HuntFaction == EPWFaction::Gilt ? GiltBosses[(HuntIndex / 3) % UE_ARRAY_COUNT(GiltBosses)]
		: HuntFaction == EPWFaction::Hollow ? HollowBosses[(HuntIndex / 3) % UE_ARRAY_COUNT(HollowBosses)]
		: ScrapBosses[(HuntIndex / 3) % UE_ARRAY_COUNT(ScrapBosses)];
	if (ArcPart == 3)
	{
		MissionBossName = bRift ? TEXT("The First Hunger") : TEXT("The Ledgerkeeper");
	}
	else if (ArcPart == 1 && bRift)
	{
		MissionBossName = TEXT("The Burrower");
	}
	LastMissionFaction = HuntFaction;
	Chosen->BeginMission(HeroLevel, FText::FromString(MissionBossName), HuntFaction);
	if (ArcPart == 1 && bRift)
	{
		return ArcTag + FString::Printf(TEXT("I have been wrong about the rifts. They do not open at random: something on the other side is digging, and it has just broken through. The readings call for a name, so I gave it one: %s. I have marked where it surfaced. Kill it, and look closely at what it is carrying."), *MissionBossName);
	}
	if (ArcPart == 3 && bRift)
	{
		return ArcTag + FString::Printf(TEXT("Tomas talked all night. The Hollow are not animals: they are what is left of the people who went in, and something over there is still making more. He called it %s. It followed him out. I have marked the spot. Whatever it was once, end it."), *MissionBossName);
	}
	if (ArcPart == 3)
	{
		return ArcTag + FString::Printf(TEXT("She read it. Every bribe, every safehouse, every name, and one name signs them all: %s. The Circle knows we have the book and its master has come out to take it back. I have marked the spot. End this."), *MissionBossName);
	}
	if (bRift)
	{
		return FString::Printf(TEXT("My instruments have been screaming all morning. A rift opened and something came through: the survivors call it %s. I have marked where it nests. Put it down, and mind its bite."), *MissionBossName);
	}
	if (HuntFaction == EPWFaction::Hollow)
	{
		return FString::Printf(TEXT("Something big has crawled out of the rifts, and the smaller ones follow it. The reports call it %s. I have marked the spot. Mind its bite."), *MissionBossName);
	}
	if (HuntFaction == EPWFaction::Gilt)
	{
		return FString::Printf(TEXT("The Gilt Circle is making a move. %s is leading it in person. I have marked the spot."), *MissionBossName);
	}
	if (bGhostHunt)
	{
		return FString::Printf(TEXT("The Ghost Legion works for whoever pays, and this month somebody is paying them to hold these streets. %s runs the contract. I have marked where the squad is posted. Take the commander down and the rest lose their pay."), *MissionBossName);
	}
	if (bNationHunt)
	{
		return FString::Printf(TEXT("The First Nation holds this country camp by camp, and %s is the one giving the orders this week. My scouts have marked where the war band is resting. Break it."), *MissionBossName);
	}
	return FString::Printf(TEXT("%s has surfaced with a crew. I have marked the spot. Bring them down."), *MissionBossName);
}

void APWGameMode::AcceptMission(APWContactNPC* Contact)
{
	if (MissionState != EPWMissionState::NotStarted)
	{
		return;
	}
	// With work in hand, the word from the junction has done its part.
	if (UPWZoneSubsystem* Z = UPWZoneSubsystem::Get(this)) { Z->LeadZone = NAME_None; }

	// The no-contact fallback comes straight here.
	if (!MissionGroup.IsValid() && SweepTarget == 0 && RecoverTarget == 0 && !Hostage.IsValid() && !bMissionInside)
	{
		PrepareNextMission(Contact);
	}

	MissionContact = Contact;
	MissionState = EPWMissionState::Active;
	bMissionFailed = false;
	GetWorldTimerManager().ClearTimer(MissionTimer);
	if (MissionType == EPWMissionType::Defuse)
	{
		GetWorldTimerManager().SetTimer(MissionTimer, this, &APWGameMode::ExpireMissionTimer, 45.f + 60.f * RecoverTarget, false);
	}

	if (MissionType == EPWMissionType::Authored)
	{
		for (TActorIterator<APWEnemySpawnGroup> It(GetWorld()); It; ++It)
		{
			if (It->SpawnsOnMissionStart() && !It->HasSpawned())
			{
				It->SpawnGroup();
			}
		}
	}

	ShowMessage(FString::Printf(TEXT("Mission accepted: %s"), *GetMissionObjectiveText()), FLinearColor(1.f, 0.85f, 0.2f), 6.f);
}

void APWGameMode::CompleteMission(APWContactNPC* Contact)
{
	MissionState = EPWMissionState::Complete;

	// One line for the journal, written before the mission's details are cleared.
	{
		const FString Behind = (bMissionInside && Interior) ? FString::Printf(TEXT(" inside %s"), *Interior->GetPlaceName()) : FString();
		const FString For = Behind + (Contact ? FString::Printf(TEXT(" for %s"), *Contact->GetContactName().ToString()) : bPoliceBandJob ? FString(TEXT(" on a police-band call")) : FString());
		const APWEnemySpawnGroup* Where = MissionGroup.Get();
		FString Line;
		switch (MissionType)
		{
		case EPWMissionType::Sweep:    Line = FString::Printf(TEXT("Cleared %d villains off the streets%s."), SweepTarget, *For); break;
		case EPWMissionType::BossHunt: Line = FString::Printf(TEXT("Brought down %s%s."), *MissionBossName, *For); break;
		case EPWMissionType::Recover:  Line = FString::Printf(TEXT("Recovered %d stolen crates of shield cores%s."), RecoverTarget, *For); break;
		case EPWMissionType::Defuse:   Line = FString::Printf(TEXT("Defused %d bombs with the clock running%s."), RecoverTarget, *For); break;
		case EPWMissionType::Rescue:   Line = FString::Printf(TEXT("Walked %s home safe%s."), Hostage.IsValid() ? *Hostage->GetHostageName() : TEXT("a hostage"), *For); break;
		default:
			Line = FString::Printf(TEXT("Defeated %s at %s%s."), (Where && !Where->GetBossName().IsEmpty()) ? *Where->GetBossName().ToString() : TEXT("the boss"),
				(Where && !Where->GetLocationName().IsEmpty()) ? *Where->GetLocationName().ToString() : TEXT("the warehouse"), *For);
			break;
		}
		if (APWPlayerState* JournalPS = Cast<APWPlayerState>(UGameplayStatics::GetPlayerState(this, 0)))
		{
			if (MissionArcPart > 0)
			{
				Line = FString::Printf(TEXT("%s, part %d:  %s"), GetArcName(bMissionArcRift), MissionArcPart, *Line);
			}
			JournalPS->AddJournalEntry(Line);
			if (MissionArcPart > JournalPS->GetArcParts(bMissionArcRift))
			{
				JournalPS->SetArcParts(bMissionArcRift, MissionArcPart);
				if (MissionArcPart >= StoryArcLength)
				{
					// The arc's keepsake, and something useful to go with it.
					const int32 Bonus = 500 + 100 * JournalPS->GetHeroLevel();
					JournalPS->AddJournalEntry(bMissionArcRift
						? TEXT("SOUVENIR - a shard of rift glass. Hold it to the light and someone on the far side holds one up too.")
						: TEXT("SOUVENIR - a page of the Gilded Ledger, inked in real gold. The last entry is your own name."));
					JournalPS->AddInfluence(Bonus);
					JournalPS->AddFreeEnhancements(1);
					ShowMessage(FString::Printf(TEXT("Story arc complete: %s! Souvenir added to your journal (L). +%d influence and one free enhancement (N)."), GetArcName(bMissionArcRift), Bonus), FLinearColor(1.f, 0.85f, 0.2f), 10.f);
				}
			}
		}
	}
	PWSound::Play2D(this, TEXT("MissionDone"));
	ShowMessage(FString::Printf(TEXT("Mission complete! +%d XP, +%d influence"), CurrentReward, CurrentReward), FLinearColor(0.5f, 1.f, 0.5f), 6.f);

	if (APWEnemySpawnGroup* Group = MissionGroup.Get())
	{
		Group->Retire();
		LastMissionGroup = Group;
	}
	MissionGroup = nullptr;
	if (bMissionInside)
	{
		++DoorJobsDone;
		EndDoorMission();
	}

	if (APWPlayerState* PS = Cast<APWPlayerState>(UGameplayStatics::GetPlayerState(this, 0)))
	{
		PS->AddInfluence(CurrentReward);
		PS->AddXP(CurrentReward);
		PS->RecordMissionComplete();
		if (Contact && Contact->bRiftContact)
		{
			++RiftJobsDone;
		}
		if (Contact && Contact->bWatchContact)
		{
			++WatchJobsDone;
		}
		// Some jobs leave the hero with a little something to use later.
		if (MissionType == EPWMissionType::Defuse)
		{
			PS->RecordBombMission();
			PS->GrantTempPower(EPWTempPower::BlastCharge, 3);
		}
		else if (MissionType == EPWMissionType::Recover)
		{
			PS->GrantTempPower(EPWTempPower::ShieldCore, 3);
		}
	}
	// Now and then the gang you just humiliated comes looking for payback.
	if (PWRandomBehavioursEnabled() && MissionType != EPWMissionType::Sweep && GetMissionsCompleted() >= 3 && FMath::FRand() < 0.5f)
	{
		GetWorldTimerManager().SetTimer(AmbushTimer, this, &APWGameMode::SpringPendingAmbush, FMath::FRandRange(8.f, 14.f), false);
	}
	if (Contact)
	{
		ShowMessage(FString::Printf(TEXT("Talk to %s again for another mission."), *Contact->GetContactName().ToString()), FLinearColor(0.6f, 0.9f, 1.f), 6.f);
	}
}

FString APWGameMode::GetMissionObjectiveText() const
{
	FString Text = GetPlainObjectiveText();
	if (bMissionInside && Interior)
	{
		if (MissionState == EPWMissionState::Active && !Interior->IsHeroInside() && StreetDoor.IsValid() && GetObjectiveActor() == StreetDoor.Get())
		{
			Text += FString::Printf(TEXT("  - go in at the door of %s"), *Interior->GetPlaceName());
		}
		else if (MissionState == EPWMissionState::ReturnToContact && Interior->IsHeroInside())
		{
			Text = FString::Printf(TEXT("Leave by the door, then return to %s"), MissionContact.IsValid() ? *MissionContact->GetContactName().ToString() : TEXT("your contact"));
		}
	}
	return Text;
}

FString APWGameMode::GetPlainObjectiveText() const
{
	switch (MissionState)
	{
	case EPWMissionState::NotStarted:
	{
		// A safe place has nobody handing out work: the hero is sent on down a line.
		const FPWZoneDef* Here = UPWZoneSubsystem::Find(ZoneId);
		const FString Lead = GetLeadText();
		if (!bMissionFailed && !Lead.IsEmpty()) { return Lead; }
		if (!bMissionFailed && Here && Here->bSafe && !ZoneContact.IsValid() && !BreachContact.IsValid())
		{
			return Referrers.Num() > 0 ? TEXT("A safe place. Ask the Stationmaster where the work is") : TEXT("A safe place. Take a line out to find work");
		}
	}
		return bMissionFailed ? TEXT("Mission failed - talk to your contact") : TEXT("Talk to your contact");
	case EPWMissionState::Active:
		if (MissionType == EPWMissionType::Sweep)
		{
			return FString::Printf(TEXT("Defeat %d villains  (%d / %d)"), SweepTarget, SweepCount, SweepTarget);
		}
		if (MissionType == EPWMissionType::BossHunt)
		{
			return FString::Printf(TEXT("Defeat %s"), *MissionBossName);
		}
		if (MissionType == EPWMissionType::Recover)
		{
			return FString::Printf(TEXT("Recover the stolen crates  (%d / %d)"), RecoverCount, RecoverTarget);
		}
		if (MissionType == EPWMissionType::Rescue)
		{
			if (!Hostage.IsValid())
			{
				return TEXT("Rescue the hostage");
			}
			if (Hostage->IsCaptive())
			{
				const int32 Captors = GetCaptorsLeft();
				return Captors > 0 ? FString::Printf(TEXT("Rescue %s  (%d captor%s left)"), *Hostage->GetHostageName(), Captors, Captors == 1 ? TEXT("") : TEXT("s"))
					: FString::Printf(TEXT("Free %s"), *Hostage->GetHostageName());
			}
			return FString::Printf(TEXT("Lead %s back to %s"), *Hostage->GetHostageName(), MissionContact.IsValid() ? *MissionContact->GetContactName().ToString() : TEXT("safety"));
		}
		if (MissionType == EPWMissionType::Defuse)
		{
			const int32 Seconds = FMath::CeilToInt(GetMissionTimeLeft());
			return FString::Printf(TEXT("Defuse the bombs  (%d / %d)   %d:%02d left"), RecoverCount, RecoverTarget, Seconds / 60, Seconds % 60);
		}
		else
		{
			const APWEnemySpawnGroup* Group = MissionGroup.Get();
			const FString Where = Group ? Group->GetLocationName().ToString() : TEXT("the warehouse");
			return FString::Printf(TEXT("Defeat the boss in %s"), *Where);
		}
	case EPWMissionState::ReturnToContact:
		return MissionContact.IsValid()
			? FString::Printf(TEXT("Return to %s"), *MissionContact->GetContactName().ToString())
			: TEXT("Return to your contact");
	case EPWMissionState::Complete:
		return TEXT("Mission complete - talk to your contact for more");
	}
	return FString();
}

AActor* APWGameMode::GetObjectiveActor() const
{
	AActor* Target = FindObjectiveActor();
	if (!Interior || !bMissionInside)
	{
		return Target;
	}
	// A door mission: whatever is on the other side of the door is reached through the door.
	const bool bHeroIn = Interior->IsHeroInside();
	const bool bTargetIn = Target && Interior->Contains(Target->GetActorLocation());
	if (bHeroIn && !bTargetIn)
	{
		return ExitDoor.IsValid() ? ExitDoor.Get() : Target;
	}
	if (!bHeroIn && MissionState == EPWMissionState::Active && (bTargetIn || !Target || !bInteriorPopulated))
	{
		return StreetDoor.IsValid() ? StreetDoor.Get() : Target;
	}
	return Target;
}

AActor* APWGameMode::FindObjectiveActor() const
{
	switch (MissionState)
	{
	case EPWMissionState::NotStarted:
	case EPWMissionState::Complete:
	{
		if (AActor* Lead = FindLeadActor()) { return Lead; }
		if (Referrers.Num() > 0 && Referrers[0].IsValid()) { return Referrers[0].Get(); }
		TActorIterator<APWContactNPC> It(GetWorld());
		return It ? *It : nullptr;
	}
	case EPWMissionState::Active:
		if (MissionType == EPWMissionType::Rescue)
		{
			// To the hostage first, then home.
			return (Hostage.IsValid() && Hostage->IsCaptive()) ? static_cast<AActor*>(Hostage.Get()) : static_cast<AActor*>(MissionContact.Get());
		}
		if (IsObjectMission())
		{
			// The nearest crate or bomb still out there.
			const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
			AActor* Nearest = nullptr;
			float BestSq = TNumericLimits<float>::Max();
			for (const TWeakObjectPtr<APWMissionObject>& Object : MissionObjects)
			{
				const float DistSq = (Object.IsValid() && Pawn) ? FVector::DistSquared(Object->GetActorLocation(), Pawn->GetActorLocation()) : BestSq;
				if (Object.IsValid() && (!Nearest || DistSq < BestSq))
				{
					BestSq = DistSq;
					Nearest = Object.Get();
				}
			}
			return Nearest;
		}
		if (const APWEnemySpawnGroup* Group = MissionGroup.Get())
		{
			// Point at the boss itself once it has been pulled away from its spot.
			if (APWEnemyCharacter* Boss = Group->GetBoss())
			{
				return Boss;
			}
		}
		return MissionGroup.Get();
	case EPWMissionState::ReturnToContact:
		return MissionContact.Get();
	default:
		return nullptr;
	}
}

// ---------------------------------------------------------------------------
// Street events
// ---------------------------------------------------------------------------

bool APWGameMode::StartStreetEvent(APWEnemySpawnGroup* Group, float Duration)
{
	if (!Group || EventGroup.IsValid() || bRiftOpen || bRobbery || Group == MissionGroup.Get() || Group->IsCleared())
	{
		return false;
	}
	EventGroup = Group;
	EventEndTime = GetWorld()->GetTimeSeconds() + Duration;
	const FString Where = Group->GetLocationName().IsEmpty() ? FString(TEXT("nearby")) : FString::Printf(TEXT("at %s"), *Group->GetLocationName().ToString());
	ShowMessage(FString::Printf(TEXT("Police band: %s causing trouble %s. Stop them within %d seconds for a bonus! (orange marker on the radar)"),
		*APWEnemyCharacter::GetFactionName(Group->GetFaction()), *Where, FMath::RoundToInt(Duration)), FLinearColor(1.f, 0.6f, 0.2f), 8.f);
	return true;
}

bool APWGameMode::StartMonsterEvent(APWEnemySpawnGroup* Group, float Duration)
{
	const APWPlayerState* PS = Cast<APWPlayerState>(UGameplayStatics::GetPlayerState(this, 0));
	if (!Group || EventGroup.IsValid() || bRiftOpen || bRobbery || Group == MissionGroup.Get() || !PS)
	{
		return false;
	}
	APWEnemyCharacter* Monster = Group->SpawnMonster(PS->GetHeroLevel() + 1);
	if (!Monster)
	{
		return false;
	}
	EventGroup = Group;
	EventMonster = Monster;
	bMonsterEvent = true;
	EventEndTime = GetWorld()->GetTimeSeconds() + Duration;
	const FString Where = Group->GetLocationName().IsEmpty() ? FString(TEXT("in the city")) : FString::Printf(TEXT("at %s"), *Group->GetLocationName().ToString());
	ShowMessage(FString::Printf(TEXT("ALERT: the giant monster %s is rampaging %s! Bring it down within %d minutes for a big reward."),
		*Monster->GetCharacterName().ToString(), *Where, FMath::RoundToInt(Duration / 60.f)), FLinearColor(1.f, 0.35f, 0.15f), 10.f);
	return true;
}

void APWGameMode::SpawnRiftWave()
{
	const APWPlayerState* PS = Cast<APWPlayerState>(UGameplayStatics::GetPlayerState(this, 0));
	const APawn* Hero = UGameplayStatics::GetPlayerPawn(this, 0);
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	// Each wave is nastier than the last: the second brings a second brute.
	static const EPWEnemyRank First[] = { EPWEnemyRank::MeleeMinion, EPWEnemyRank::MeleeMinion, EPWEnemyRank::RangedMinion, EPWEnemyRank::Lieutenant };
	static const EPWEnemyRank Later[] = { EPWEnemyRank::MeleeMinion, EPWEnemyRank::RangedMinion, EPWEnemyRank::RangedMinion, EPWEnemyRank::Lieutenant, EPWEnemyRank::Lieutenant };
	const bool bFirst = RiftWave == 0;
	const int32 Count = bFirst ? UE_ARRAY_COUNT(First) : UE_ARRAY_COUNT(Later);
	++RiftWave;
	for (int32 i = 0; i < Count; ++i)
	{
		FVector Where = RiftLocation + FRotator(0.f, 360.f * i / Count, 0.f).Vector() * 260.f;
		FNavLocation OnNav;
		if (Nav && Nav->ProjectPointToNavigation(Where, OnNav, FVector(200.f, 200.f, 400.f)))
		{
			Where = OnNav.Location;
		}
		Where.Z += 110.f;
		const FRotator Facing = Hero ? FRotator(0.f, (Hero->GetActorLocation() - Where).Rotation().Yaw, 0.f) : FRotator::ZeroRotator;
		const FTransform Transform(Facing, Where);
		APWEnemyCharacter* Creature = GetWorld()->SpawnActorDeferred<APWEnemyCharacter>(
			APWEnemyCharacter::StaticClass(), Transform, this, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (Creature)
		{
			Creature->SetupEnemy(bFirst ? First[i] : Later[i], PS ? PS->GetHeroLevel() : 1, nullptr, FText::GetEmpty(), EPWFaction::Hollow);
			Creature->FinishSpawning(Transform);
			RiftCreatures.Add(Creature);
			APWPowerVisual::SpawnEffect(this, TEXT("SpawnIn"), Where - FVector(0.f, 0.f, Creature->GetSimpleCollisionHalfHeight()));
		}
	}
	APWPowerVisual::SpawnPulse(this, RiftLocation, 520.f, FLinearColor(0.5f, 1.f, 0.3f), 1.0f);
}

TArray<APWEnemyCharacter*> APWGameMode::SpawnNationPair(const FVector& Near, int32 Level, float Apart, EPWFaction PairFaction)
{
	TArray<APWEnemyCharacter*> Pair;
	APWPlayerCharacter* Hero = Cast<APWPlayerCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Hero)
	{
		return Pair;
	}
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	const FVector Away = (Near - Hero->GetActorLocation()).GetSafeNormal2D();
	const FVector Side(-Away.Y, Away.X, 0.f);
	// The archer stands back and to one side, the axe in front.
	static const EPWEnemyRank Ranks[2] = { EPWEnemyRank::RangedMinion, EPWEnemyRank::MeleeMinion };
	for (int32 i = 0; i < 2; ++i)
	{
		FVector Where = Near + (i == 0 ? Away * Apart + Side * 180.f : Side * -120.f);
		FNavLocation OnNav;
		if (Nav && Nav->ProjectPointToNavigation(Where, OnNav, FVector(300.f, 300.f, 500.f)))
		{
			Where = OnNav.Location;
		}
		Where.Z += 110.f;
		const FTransform Transform(FRotator(0.f, (Hero->GetActorLocation() - Where).Rotation().Yaw, 0.f), Where);
		APWEnemyCharacter* Warrior = GetWorld()->SpawnActorDeferred<APWEnemyCharacter>(
			APWEnemyCharacter::StaticClass(), Transform, this, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (Warrior)
		{
			Warrior->SetupEnemy(Ranks[i], FMath::Max(1, Level), nullptr, FText::GetEmpty(), PairFaction);
			Warrior->FinishSpawning(Transform);
			Pair.Add(Warrior);
		}
	}
	return Pair;
}

void APWGameMode::TickNationFight()
{
	APWPlayerCharacter* Hero = Cast<APWPlayerCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	const APWPlayerState* PS = Hero ? Hero->GetPlayerState<APWPlayerState>() : nullptr;
	if (!Hero || !PS || IsArriving() || IsHeroInside() || Hero->IsDead())
	{
		return;
	}
	int32 Standing = 0;
	for (const TWeakObjectPtr<APWEnemyCharacter>& Fighter : NationFighters)
	{
		Standing += (Fighter.IsValid() && !Fighter->IsDead()) ? 1 : 0;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (Standing > 0)
	{
		NationNextAt = Now + 8.0;
		return;
	}
	if (NationFighters.Num() > 0)
	{
		++NationFightsWon;
		NationFighters.Reset();
		APWHUD::AddCombatLog(this, FString::Printf(TEXT("%s test: pair %d defeated. Another comes in a moment."), *APWEnemyCharacter::GetFactionName(TestFightFaction), NationFightsWon), FLinearColor(1.f, 0.95f, 0.75f));
	}
	if (Now < NationNextAt)
	{
		return;
	}
	const FVector Ahead = Hero->GetActorLocation() + FRotator(0.f, Hero->GetControlRotation().Yaw, 0.f).Vector() * 1300.f;
	for (APWEnemyCharacter* Warrior : SpawnNationPair(Ahead, PS->GetHeroLevel(), 420.f, TestFightFaction))
	{
		NationFighters.Add(Warrior);
	}
	// (The Ghost Legion's officer comes with every third pair.)
	if (TestFightFaction == EPWFaction::GhostLegion && (NationFightsWon % 3) == 2)
	{
		const FVector Where = Ahead + FVector(0.f, 0.f, 120.f);
		const FTransform Transform(FRotator(0.f, (Hero->GetActorLocation() - Where).Rotation().Yaw, 0.f), Where);
		if (APWEnemyCharacter* Officer = GetWorld()->SpawnActorDeferred<APWEnemyCharacter>(APWEnemyCharacter::StaticClass(), Transform, this, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn))
		{
			Officer->SetupEnemy(EPWEnemyRank::Lieutenant, FMath::Max(1, PS->GetHeroLevel()), nullptr, FText::GetEmpty(), EPWFaction::GhostLegion);
			Officer->FinishSpawning(Transform);
			NationFighters.Add(Officer);
		}
	}
	// (Written to the log so that a launcher's run can be checked without watching it.)
	UE_LOG(LogTemp, Log, TEXT("First Nation test fight: %d warriors sent at the hero"), NationFighters.Num());
}

void APWGameMode::CancelEvents()
{
	for (const TWeakObjectPtr<APWEnemyCharacter>& C : RiftCreatures)
	{
		if (C.IsValid())
		{
			C->Destroy();
		}
	}
	RiftCreatures.Reset();
	bRiftOpen = false;
	if (EventMonster.IsValid())
	{
		EventMonster->Destroy();
	}
	EventMonster = nullptr;
	bMonsterEvent = false;
	EventGroup = nullptr;
	if (bRobbery)
	{
		for (const TWeakObjectPtr<APWEnemyCharacter>& C : RobberyCrew)
		{
			if (C.IsValid()) { C->Destroy(); }
		}
		if (Bagman.IsValid()) { Bagman->Destroy(); }
		RobberyCrew.Reset();
		Bagman = nullptr;
		bRobbery = false;
		bBagmanRunning = false;
	}
	NextEventTime = GetWorld()->GetTimeSeconds() + 60.f;
}

bool APWGameMode::StartRobberyEvent()
{
	const APawn* Hero = UGameplayStatics::GetPlayerPawn(this, 0);
	const APWPlayerState* PS = Cast<APWPlayerState>(UGameplayStatics::GetPlayerState(this, 0));
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!Hero || !PS || !Nav || EventGroup.IsValid() || bRiftOpen || bRobbery)
	{
		return false;
	}
	// The hold-up: open street a block or two from the hero, clear of gangs and contacts.
	bool bSite = false;
	FVector Site = FVector::ZeroVector;
	for (int32 Try = 0; Try < 40 && !bSite; ++Try)
	{
		FNavLocation Spot;
		FVector Feet;
		if (!Nav->GetRandomReachablePointInRadius(Hero->GetActorLocation(), 4500.f, Spot) || !IsOpenStreet(Spot.Location, Feet))
		{
			continue;
		}
		const float Dist = FVector::Dist2D(Spot.Location, Hero->GetActorLocation());
		bool bClear = Dist > 1800.f && FMath::Abs(Spot.Location.Z - Hero->GetActorLocation().Z) < 400.f;
		for (TActorIterator<APWEnemySpawnGroup> It(GetWorld()); It && bClear; ++It)
		{
			bClear = It->IsIndoor() || FVector::Dist2D(It->GetActorLocation(), Spot.Location) > 1200.f;
		}
		for (TActorIterator<APWContactNPC> It(GetWorld()); It && bClear; ++It)
		{
			bClear = FVector::Dist2D(It->GetActorLocation(), Spot.Location) > 1500.f;
		}
		if (bClear)
		{
			Site = Spot.Location;
			bSite = true;
		}
	}
	if (!bSite)
	{
		return false;
	}
	// The getaway: the farthest open spot he can run to, 50 to 80 m off and not where the hero is standing.
	float BestDist = 0.f;
	FVector Getaway = FVector::ZeroVector;
	for (int32 Try = 0; Try < 40; ++Try)
	{
		FNavLocation Spot;
		FVector Feet;
		if (!Nav->GetRandomReachablePointInRadius(Site, 8000.f, Spot) || !IsOpenStreet(Spot.Location, Feet))
		{
			continue;
		}
		const float Dist = FVector::Dist2D(Spot.Location, Site);
		if (Dist > 5000.f && Dist > BestDist && FVector::Dist2D(Spot.Location, Hero->GetActorLocation()) > 2500.f)
		{
			BestDist = Dist;
			Getaway = Spot.Location;
		}
	}
	if (BestDist <= 0.f)
	{
		return false;
	}

	const EPWFaction Faction = FMath::RandBool() ? EPWFaction::Scrap : EPWFaction::Gilt;
	static const EPWEnemyRank Crew[] = { EPWEnemyRank::Lieutenant, EPWEnemyRank::MeleeMinion, EPWEnemyRank::MeleeMinion, EPWEnemyRank::RangedMinion };
	RobberyCrew.Reset();
	Bagman = nullptr;
	for (int32 i = 0; i < UE_ARRAY_COUNT(Crew); ++i)
	{
		FVector Where = i == 0 ? Site : Site + FRotator(0.f, 120.f * i, 0.f).Vector() * 280.f;
		FNavLocation OnNav;
		if (Nav->ProjectPointToNavigation(Where, OnNav, FVector(200.f, 200.f, 400.f)))
		{
			Where = OnNav.Location;
		}
		Where.Z += 110.f;
		const FTransform Transform(FRotator(0.f, (Hero->GetActorLocation() - Where).Rotation().Yaw, 0.f), Where);
		APWEnemyCharacter* Robber = GetWorld()->SpawnActorDeferred<APWEnemyCharacter>(
			APWEnemyCharacter::StaticClass(), Transform, this, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (!Robber)
		{
			continue;
		}
		const FText Name = i == 0 ? FText::FromString(FString::Printf(TEXT("%s Bagman"), Faction == EPWFaction::Gilt ? TEXT("Gilt") : TEXT("Scrap"))) : FText::GetEmpty();
		Robber->SetupEnemy(Crew[i], PS->GetHeroLevel(), nullptr, Name, Faction);
		Robber->FinishSpawning(Transform);
		if (i == 0) { Bagman = Robber; } else { RobberyCrew.Add(Robber); }
	}
	if (!Bagman.IsValid())
	{
		for (const TWeakObjectPtr<APWEnemyCharacter>& C : RobberyCrew) { if (C.IsValid()) { C->Destroy(); } }
		RobberyCrew.Reset();
		return false;
	}
	bRobbery = true;
	bBagmanRunning = false;
	RobberySite = Site;
	GetawaySpot = Getaway;
	RobberyRunTime = GetWorld()->GetTimeSeconds() + 40.0;
	RobberyEndTime = RobberyRunTime + 90.0;
	ShowMessage(FString::Printf(TEXT("Police band: robbery in progress %d m away! The %s will run for it with the loot. Drop him before he gets away. (orange marker on the radar)"),
		FMath::RoundToInt(FVector::Dist(Site, Hero->GetActorLocation()) / 100.f), *Bagman->GetCharacterName().ToString()), FLinearColor(1.f, 0.6f, 0.2f), 9.f);
	return true;
}

bool APWGameMode::UpdateRobbery(double Now)
{
	if (!bRobbery)
	{
		return false;
	}
	RobberyCrew.RemoveAll([](const TWeakObjectPtr<APWEnemyCharacter>& C) { return !C.IsValid() || C->IsDead(); });
	APWEnemyCharacter* Runner = Bagman.Get();
	if (!Runner || Runner->IsDead())
	{
		EndRobbery(true);
		return false;
	}
	if (!bBagmanRunning)
	{
		// He bolts when the job is done, when he is hurt, or when his crew is down.
		if (Now >= RobberyRunTime || Runner->GetHealth() < Runner->GetMaxHealth() * 0.7f || RobberyCrew.Num() == 0)
		{
			if (APWEnemyAIController* AI = Cast<APWEnemyAIController>(Runner->GetController()))
			{
				AI->StartEscape(GetawaySpot, 330.f); // the loot is heavy: a hero can outrun him
			}
			bBagmanRunning = true;
			RobberyEndTime = Now + 90.0;
			ShowMessage(FString::Printf(TEXT("The %s is running for it with the loot! Stop him before he reaches his getaway (the gold light)."), *Runner->GetCharacterName().ToString()), FLinearColor(1.f, 0.6f, 0.2f), 6.f);
		}
		return true;
	}
	APWPowerVisual::SpawnPulse(this, GetawaySpot, 260.f, FLinearColor(1.f, 0.8f, 0.3f), 0.9f); // where he is heading
	if (FVector::Dist2D(Runner->GetActorLocation(), GetawaySpot) < 300.f || Now >= RobberyEndTime)
	{
		EndRobbery(false);
		return false;
	}
	return true;
}

void APWGameMode::EndRobbery(bool bFoiled)
{
	const double Now = GetWorld()->GetTimeSeconds();
	bRobbery = false;
	bBagmanRunning = false;
	NextEventTime = Now + FMath::FRandRange(90.f, 150.f);
	// Whoever is left of the crew drifts off once the fight is over (the same rule as ambushers).
	Ambushers.Append(RobberyCrew);
	AmbushEndTime = FMath::Max(AmbushEndTime, Now + 20.0);
	RobberyCrew.Reset();
	APWPlayerState* PS = Cast<APWPlayerState>(UGameplayStatics::GetPlayerState(this, 0));
	if (bFoiled)
	{
		++EventsCompleted;
		++RobberiesFoiled;
		if (PS) { PS->RecordRobberyFoiled(); }
		if (PS)
		{
			const int32 Influence = 2 * (100 + 40 * PS->GetHeroLevel());
			const int32 XP = PS->IsMaxLevel() ? 0 : FMath::RoundToInt(PS->GetXPForNextLevel() * 0.25f);
			ShowMessage(FString::Printf(TEXT("Robbery foiled - the loot is recovered! +%d XP, +%d influence"), XP, Influence), FLinearColor(0.5f, 1.f, 0.5f), 7.f);
			PS->AddInfluence(Influence);
			PS->AddXP(XP);
		}
	}
	else
	{
		if (APWEnemyCharacter* Runner = Bagman.Get())
		{
			APWPowerVisual::SpawnPulse(this, Runner->GetActorLocation(), 300.f, FLinearColor(1.f, 0.8f, 0.3f), 0.6f);
			Runner->Destroy();
		}
		ShowMessage(TEXT("The bagman got away with the loot. No bonus this time."), FLinearColor(1.f, 0.6f, 0.4f), 6.f);
	}
	Bagman = nullptr;
}

bool APWGameMode::StartRiftEvent(float Duration)
{
	const APawn* Hero = UGameplayStatics::GetPlayerPawn(this, 0);
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!Hero || !Nav || EventGroup.IsValid() || bRiftOpen || bRobbery)
	{
		return false;
	}
	// Somewhere the hero can walk to, a block or two away, and not on top of a gang or a contact.
	bool bFound = false;
	for (int32 Try = 0; Try < 12 && !bFound; ++Try)
	{
		FNavLocation Spot;
		if (!Nav->GetRandomReachablePointInRadius(Hero->GetActorLocation(), 4500.f, Spot))
		{
			continue;
		}
		const float Dist = FVector::Dist2D(Spot.Location, Hero->GetActorLocation());
		bool bClear = Dist > 1800.f && FMath::Abs(Spot.Location.Z - Hero->GetActorLocation().Z) < 400.f;
		for (TActorIterator<APWEnemySpawnGroup> It(GetWorld()); It && bClear; ++It)
		{
			bClear = It->IsIndoor() || FVector::Dist2D(It->GetActorLocation(), Spot.Location) > 1200.f;
		}
		for (TActorIterator<APWContactNPC> It(GetWorld()); It && bClear; ++It)
		{
			bClear = FVector::Dist2D(It->GetActorLocation(), Spot.Location) > 1500.f;
		}
		if (bClear)
		{
			RiftLocation = Spot.Location;
			bFound = true;
		}
	}
	if (!bFound)
	{
		return false;
	}
	bRiftOpen = true;
	RiftWave = 0;
	RiftEndTime = GetWorld()->GetTimeSeconds() + Duration;
	RiftCreatures.Reset();
	SpawnRiftWave();
	ShowMessage(FString::Printf(TEXT("Police band: a rift has torn open %d m away and Hollow creatures are pouring out! Close it within %d seconds for a bonus. (orange marker on the radar)"),
		FMath::RoundToInt(FVector::Dist(RiftLocation, Hero->GetActorLocation()) / 100.f), FMath::RoundToInt(Duration)), FLinearColor(0.5f, 1.f, 0.3f), 9.f);
	return true;
}

bool APWGameMode::UpdateRift(double Now)
{
	if (!bRiftOpen)
	{
		return false;
	}
	APWPlayerState* PS = Cast<APWPlayerState>(UGameplayStatics::GetPlayerState(this, 0));
	APWPowerVisual::SpawnPulse(this, RiftLocation, 220.f, FLinearColor(0.5f, 1.f, 0.3f), 0.9f); // the tear itself, shimmering
	RiftCreatures.RemoveAll([](const TWeakObjectPtr<APWEnemyCharacter>& C) { return !C.IsValid() || C->IsDead(); });

	if (RiftCreatures.Num() == 0)
	{
		if (RiftWave < RiftWaves)
		{
			SpawnRiftWave();
			ShowMessage(TEXT("The rift widens - more of them are coming through!"), FLinearColor(0.5f, 1.f, 0.3f), 5.f);
			return true;
		}
		bRiftOpen = false;
		++RiftsClosed;
		++EventsCompleted;
		NextEventTime = Now + FMath::FRandRange(120.f, 180.f);
		if (PS)
		{
			const int32 Influence = 2 * (100 + 40 * PS->GetHeroLevel());
			const int32 XP = PS->IsMaxLevel() ? 0 : FMath::RoundToInt(PS->GetXPForNextLevel() * 0.35f);
			ShowMessage(FString::Printf(TEXT("With nothing left to hold it open, the rift snaps shut! +%d XP, +%d influence"), XP, Influence), FLinearColor(0.5f, 1.f, 0.5f), 8.f);
			PS->AddInfluence(Influence);
			PS->AddXP(XP);
			PS->AddInspiration(EPWInspiration::Purge);
		}
	}
	else if (Now >= RiftEndTime)
	{
		for (const TWeakObjectPtr<APWEnemyCharacter>& C : RiftCreatures)
		{
			if (C.IsValid())
			{
				C->Destroy();
			}
		}
		RiftCreatures.Reset();
		bRiftOpen = false;
		NextEventTime = Now + FMath::FRandRange(90.f, 150.f);
		ShowMessage(TEXT("The rift drags its creatures back and seals itself. No bonus this time."), FLinearColor(1.f, 0.6f, 0.4f), 6.f);
	}
	return true;
}

FVector APWGameMode::GetEventLocation() const
{
	if (bRiftOpen)
	{
		return RiftLocation;
	}
	if (const APWEnemyCharacter* Monster = EventMonster.Get())
	{
		return Monster->GetActorLocation();
	}
	if (bRobbery)
	{
		return Bagman.IsValid() ? Bagman->GetActorLocation() : RobberySite; // the marker follows the loot
	}
	return EventGroup.IsValid() ? EventGroup->GetActorLocation() : FVector::ZeroVector;
}

void APWGameMode::SpringPendingAmbush()
{
	StartAmbush(LastMissionFaction);
}

bool APWGameMode::StartAmbush(EPWFaction Faction)
{
	APWPlayerCharacter* Hero = Cast<APWPlayerCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	const APWPlayerState* PS = Cast<APWPlayerState>(UGameplayStatics::GetPlayerState(this, 0));
	Ambushers.RemoveAll([](const TWeakObjectPtr<APWEnemyCharacter>& A) { return !A.IsValid() || A->IsDead(); });
	if (!Hero || Hero->IsDead() || !PS || Ambushers.Num() > 0 || IsHeroInside())
	{
		return false; // (nobody follows the hero through a mission door)
	}

	// They come from behind, or from a side street if there is no room there.
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	const FRotator Facing(0.f, Hero->GetControlRotation().Yaw, 0.f);
	static const float Angles[] = { 180.f, 135.f, 225.f, 90.f, 270.f, 45.f, 315.f, 0.f };
	static const float Distances[] = { 1500.f, 1100.f, 1900.f };
	FVector Spot = FVector::ZeroVector;
	bool bFound = false;
	// The city's navmesh is patchy, so villains often steer straight at the hero. A good spot is
	// therefore street-level ground with nothing solid between it and the hero.
	FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(AmbushSpot), false, Hero);
	const FCollisionObjectQueryParams Scenery(ECC_WorldStatic);
	const float FeetZ = Hero->GetActorLocation().Z - Hero->GetSimpleCollisionHalfHeight();
	for (int32 d = 0; d < UE_ARRAY_COUNT(Distances) && !bFound; ++d)
	{
		for (int32 i = 0; i < UE_ARRAY_COUNT(Angles) && !bFound; ++i)
		{
			const FVector Point = Hero->GetActorLocation() + (Facing + FRotator(0.f, Angles[i], 0.f)).Vector() * Distances[d];
			FHitResult Ground;
			if (!GetWorld()->LineTraceSingleByChannel(Ground, Point + FVector(0.f, 0.f, 250.f), Point - FVector(0.f, 0.f, 1200.f), ECC_Visibility, TraceParams)
				|| FMath::Abs(Ground.ImpactPoint.Z - FeetZ) > 200.f)
			{
				continue; // a rooftop, a pit, or nothing there at all
			}
			const FVector Chest = Ground.ImpactPoint + FVector(0.f, 0.f, 110.f);
			if (GetWorld()->OverlapAnyTestByObjectType(Chest + FVector(0.f, 0.f, 30.f), FQuat::Identity, Scenery, FCollisionShape::MakeSphere(120.f), TraceParams))
			{
				continue; // inside something
			}
			// Either a clear run at the hero, or a walking route that is not a huge detour.
			bool bCanReach = !GetWorld()->SweepTestByObjectType(Chest, Hero->GetActorLocation(), FQuat::Identity, Scenery, FCollisionShape::MakeSphere(45.f), TraceParams);
			FNavLocation NavLocation;
			if (!bCanReach && Nav && Nav->ProjectPointToNavigation(Ground.ImpactPoint, NavLocation, FVector(100.f, 100.f, 200.f)))
			{
				const UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(this, NavLocation.Location, Hero->GetActorLocation());
				bCanReach = Path && Path->IsValid() && !Path->IsPartial() && Path->GetPathLength() < Distances[d] * 2.2f;
			}
			if (!bCanReach)
			{
				continue;
			}
			Spot = Ground.ImpactPoint;
			bFound = true;
		}
	}
	if (!bFound)
	{
		return false;
	}

	const int32 Level = PS->GetHeroLevel() + APWPlayerState::GetNotorietyLevelBonus(PS->GetNotoriety());
	static const EPWEnemyRank Crew[] = { EPWEnemyRank::Lieutenant, EPWEnemyRank::MeleeMinion, EPWEnemyRank::MeleeMinion, EPWEnemyRank::RangedMinion };
	// Each of them needs open ground of their own around the spot, with a clear step back to its middle.
	TArray<FVector> Places;
	const FVector SpotChest = Spot + FVector(0.f, 0.f, 120.f);
	for (int32 Ring = 0; Ring < 2 && Places.Num() < UE_ARRAY_COUNT(Crew); ++Ring)
	{
		for (int32 Step = 0; Step < 8 && Places.Num() < UE_ARRAY_COUNT(Crew); ++Step)
		{
			const float Angle = (2.f * PI * Step) / 8.f + Ring * 0.4f;
			const FVector Chest = SpotChest + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * (190.f + Ring * 150.f);
			const bool bBlocked = GetWorld()->OverlapAnyTestByObjectType(Chest + FVector(0.f, 0.f, 20.f), FQuat::Identity, Scenery, FCollisionShape::MakeSphere(85.f), TraceParams)
				|| GetWorld()->SweepTestByObjectType(Chest, SpotChest, FQuat::Identity, Scenery, FCollisionShape::MakeSphere(40.f), TraceParams);
			bool bTaken = false;
			for (const FVector& Other : Places)
			{
				bTaken |= FVector::DistSquared2D(Other, Chest) < FMath::Square(170.f);
			}
			if (!bBlocked && !bTaken)
			{
				Places.Add(Chest);
			}
		}
	}
	for (int32 i = 0; i < UE_ARRAY_COUNT(Crew); ++i)
	{
		// (No room for everyone: the stragglers bunch up in the middle, which is known to be clear.)
		const FVector Location = Places.IsValidIndex(i) ? Places[i] : SpotChest + FVector(30.f * i, 0.f, 0.f);
		const FTransform Transform((Hero->GetActorLocation() - Location).GetSafeNormal2D().Rotation(), Location);
		APWEnemyCharacter* Enemy = GetWorld()->SpawnActorDeferred<APWEnemyCharacter>(
			APWEnemyCharacter::StaticClass(), Transform, this, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (!Enemy)
		{
			continue;
		}
		Enemy->SetupEnemy(Crew[i], Level, nullptr, FText::GetEmpty(), Faction);
		Enemy->FinishSpawning(Transform);
		Ambushers.Add(Enemy);
		APWPowerVisual::SpawnEffect(this, TEXT("SpawnIn"), Location - FVector(0.f, 0.f, Enemy->GetSimpleCollisionHalfHeight()));
		if (APWEnemyAIController* AI = Cast<APWEnemyAIController>(Enemy->GetController()))
		{
			AI->Aggro(Hero, false);
		}
	}
	if (Ambushers.Num() == 0)
	{
		return false;
	}
	++AmbushesSprung;
	AmbushEndTime = GetWorld()->GetTimeSeconds() + 90.0;
	Ambushers[0]->Bark(true);
	ShowMessage(FString::Printf(TEXT("AMBUSH! A %s crew has come looking for payback."), *APWEnemyCharacter::GetFactionName(Faction)), FLinearColor(1.f, 0.35f, 0.3f), 6.f);
	return true;
}

float APWGameMode::GetEventTimeRemaining() const
{
	if (bRiftOpen)
	{
		return FMath::Max(0.f, static_cast<float>(RiftEndTime - GetWorld()->GetTimeSeconds()));
	}
	if (bRobbery)
	{
		return FMath::Max(0.f, static_cast<float>((bBagmanRunning ? RobberyEndTime : RobberyRunTime) - GetWorld()->GetTimeSeconds()));
	}
	return EventGroup.IsValid() ? FMath::Max(0.f, static_cast<float>(EventEndTime - GetWorld()->GetTimeSeconds())) : 0.f;
}

FString APWGameMode::GetEventText() const
{
	if (bRiftOpen)
	{
		const int32 Left = FMath::CeilToInt(GetEventTimeRemaining());
		int32 Alive = 0;
		for (const TWeakObjectPtr<APWEnemyCharacter>& C : RiftCreatures) { Alive += (C.IsValid() && !C->IsDead()) ? 1 : 0; }
		return FString::Printf(TEXT("Close the rift: wave %d of %d, %d left  %d:%02d"), RiftWave, RiftWaves, Alive, Left / 60, Left % 60);
	}
	if (bRobbery)
	{
		if (!bBagmanRunning)
		{
			return FString::Printf(TEXT("Robbery: the bagman bolts in %d s"), FMath::CeilToInt(GetEventTimeRemaining()));
		}
		const float ToGo = Bagman.IsValid() ? FVector::Dist2D(Bagman->GetActorLocation(), GetawaySpot) / 100.f : 0.f;
		return FString::Printf(TEXT("Stop the bagman: %d m from his getaway"), FMath::RoundToInt(ToGo));
	}
	const APWEnemySpawnGroup* Group = EventGroup.Get();
	if (!Group)
	{
		return FString();
	}
	const int32 Seconds = FMath::CeilToInt(GetEventTimeRemaining());
	if (bMonsterEvent)
	{
		return FString::Printf(TEXT("Giant monster: %s  %d:%02d"), EventMonster.IsValid() ? *EventMonster->GetCharacterName().ToString() : TEXT("?"), Seconds / 60, Seconds % 60);
	}
	return FString::Printf(TEXT("Stop the %s  %d:%02d"), *APWEnemyCharacter::GetFactionName(Group->GetFaction()), Seconds / 60, Seconds % 60);
}

bool APWGameMode::CanStartPoliceBandJob() const
{
	// Between jobs, and only once a contact has vouched for the hero (the first mission is theirs).
	return (MissionState == EPWMissionState::NotStarted || MissionState == EPWMissionState::Complete) && GetMissionsCompleted() >= 1;
}

bool APWGameMode::StartPoliceBandJob()
{
	if (!CanStartPoliceBandJob())
	{
		ShowMessage(GetMissionsCompleted() < 1 ? TEXT("The police band is for heroes with a record. Do a job for your contact first.")
			: TEXT("Finish the mission you are on before taking a police-band job."), FLinearColor(1.f, 0.6f, 0.4f), 5.f);
		return false;
	}
	MissionState = EPWMissionState::NotStarted;
	bPoliceBandNext = true;
	const FString Briefing = PrepareNextMission(nullptr);
	ShowMessage(Briefing, FLinearColor(0.7f, 0.9f, 1.f), 7.f);
	AcceptMission(nullptr);
	return MissionState == EPWMissionState::Active;
}

void APWGameMode::AbandonMission()
{
	GetWorldTimerManager().ClearTimer(MissionTimer);
	if (APWEnemySpawnGroup* Group = MissionGroup.Get())
	{
		Group->Retire();
	}
	MissionGroup = nullptr;
	if (Hostage.IsValid() && !Hostage->IsSafe())
	{
		Hostage->Destroy();
	}
	Hostage = nullptr;
	MissionState = EPWMissionState::NotStarted;
	EndDoorMission();
}

int32 APWGameMode::GetCaptorsLeft() const
{
	int32 Count = 0;
	const APWEnemySpawnGroup* Den = RescueGroup.Get();
	if (Den && Hostage.IsValid())
	{
		for (const TWeakObjectPtr<APWEnemyCharacter>& Member : Den->GetMembers())
		{
			// A captor that has chased the hero three blocks away is no longer guarding anyone.
			if (Member.IsValid() && !Member->IsDead() && !Member->IsConfused()
				&& FVector::DistSquared(Member->GetActorLocation(), Hostage->GetActorLocation()) < FMath::Square(2500.f))
			{
				++Count;
			}
		}
	}
	return Count;
}

void APWGameMode::UpdateRescue()
{
	if (MissionState != EPWMissionState::Active || MissionType != EPWMissionType::Rescue)
	{
		return;
	}
	if (bMissionInside && !bInteriorPopulated)
	{
		return; // the hostage is put in place when the inside has loaded
	}
	if (!Hostage.IsValid())
	{
		// Nothing left to rescue (should not happen): do not leave the hero with a mission that cannot end.
		ObjectiveDone(TEXT("The hostage got away on their own"));
		return;
	}
	const APWContactNPC* Home = MissionContact.Get();
	if (Hostage->IsFollowing() && Home && FVector::DistSquared(Hostage->GetActorLocation(), Home->GetActorLocation()) < FMath::Square(650.f))
	{
		ShowMessage(FString::Printf(TEXT("%s: \"I thought I would never get out of there. Thank you, hero.\""), *Hostage->GetHostageName()), FLinearColor(0.6f, 1.f, 0.7f), 6.f);
		Hostage->MakeSafe();
		++RescuesDone;
		if (APWPlayerState* PS = Cast<APWPlayerState>(UGameplayStatics::GetPlayerState(this, 0)))
		{
			PS->RecordRescue();
		}
		ObjectiveDone(TEXT("Hostage safe"));
	}
}

void APWGameMode::UpdateStreetEvent()
{
	UpdateRescue();
	const double Now = GetWorld()->GetTimeSeconds();
	APWPlayerState* PS = Cast<APWPlayerState>(UGameplayStatics::GetPlayerState(this, 0));
	const bool bRiftBusy = UpdateRift(Now) | UpdateRobbery(Now);

	// Ambushers who lost the hero do not hang around a random street corner forever.
	if (Ambushers.Num() > 0 && Now >= AmbushEndTime)
	{
		for (int32 i = Ambushers.Num() - 1; i >= 0; --i)
		{
			APWEnemyCharacter* Enemy = Ambushers[i].Get();
			const APWEnemyAIController* AI = Enemy ? Cast<APWEnemyAIController>(Enemy->GetController()) : nullptr;
			if (!Enemy || Enemy->IsDead())
			{
				Ambushers.RemoveAt(i);
			}
			else if (!AI || AI->GetState() != EPWAIState::Combat)
			{
				Enemy->Destroy();
				Ambushers.RemoveAt(i);
			}
		}
	}

	if (bMonsterEvent && EventGroup.IsValid())
	{
		const APWEnemyCharacter* Monster = EventMonster.Get();
		if (!Monster || Monster->IsDead())
		{
			EventGroup = nullptr;
			EventMonster = nullptr;
			bMonsterEvent = false;
			++EventsCompleted;
			NextEventTime = Now + FMath::FRandRange(120.f, 180.f);
			if (PS)
			{
				const int32 Influence = 3 * (100 + 40 * PS->GetHeroLevel());
				const int32 XP = PS->IsMaxLevel() ? 0 : FMath::RoundToInt(PS->GetXPForNextLevel() * 0.5f);
				ShowMessage(FString::Printf(TEXT("The giant monster is down! +%d XP, +%d influence"), XP, Influence), FLinearColor(0.5f, 1.f, 0.5f), 8.f);
				PS->AddInfluence(Influence);
				PS->AddXP(XP);
			}
		}
		else if (Now >= EventEndTime)
		{
			ShowMessage(FString::Printf(TEXT("%s has had its fill and burrows back underground."), *Monster->GetCharacterName().ToString()), FLinearColor(1.f, 0.6f, 0.4f), 6.f);
			EventMonster->Destroy();
			EventGroup = nullptr;
			EventMonster = nullptr;
			bMonsterEvent = false;
			NextEventTime = Now + FMath::FRandRange(90.f, 150.f);
		}
		return;
	}

	if (APWEnemySpawnGroup* Group = EventGroup.Get())
	{
		if (Group->IsCleared())
		{
			EventGroup = nullptr;
			++EventsCompleted;
			NextEventTime = Now + FMath::FRandRange(90.f, 150.f);
			if (PS)
			{
				const int32 Influence = 100 + 40 * PS->GetHeroLevel();
				const int32 XP = PS->IsMaxLevel() ? 0 : FMath::RoundToInt(PS->GetXPForNextLevel() * 0.2f);
				ShowMessage(FString::Printf(TEXT("Street event cleared! +%d XP, +%d influence"), XP, Influence), FLinearColor(0.5f, 1.f, 0.5f), 6.f);
				PS->AddInfluence(Influence);
				PS->AddXP(XP);
			}
		}
		else if (Now >= EventEndTime)
		{
			EventGroup = nullptr;
			NextEventTime = Now + FMath::FRandRange(60.f, 120.f);
			ShowMessage(TEXT("Too late - the villains finished their business. No bonus this time."), FLinearColor(1.f, 0.6f, 0.4f), 5.f);
		}
		return;
	}

	// Time for a new one? (The self-test starts its own.)
	static const bool bRandomEvents = PWRandomBehavioursEnabled();
	const APawn* Hero = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!bRandomEvents || bRiftBusy || Now < NextEventTime || !Hero || IsHeroInside())
	{
		return;
	}
	NextEventTime = Now + 30.f; // try again soon if nothing suitable is found

	// From level 4, one event in four is a rift.
	if (PS && PS->GetHeroLevel() >= 4 && FMath::FRand() < 0.25f && StartRiftEvent())
	{
		return;
	}
	// From level 3, one in four of the rest is a robbery.
	if (PS && PS->GetHeroLevel() >= 3 && FMath::FRand() < 0.25f && StartRobberyEvent())
	{
		return;
	}

	TArray<APWEnemySpawnGroup*> Candidates;
	for (TActorIterator<APWEnemySpawnGroup> It(GetWorld()); It; ++It)
	{
		const float Dist = FVector::Dist(It->GetActorLocation(), Hero->GetActorLocation());
		if (*It != MissionGroup.Get() && !It->IsIndoor() && !It->IsMissionTarget() && !It->IsCleared() && Dist > 2500.f && Dist < 30000.f)
		{
			Candidates.Add(*It);
		}
	}
	if (Candidates.Num() > 0)
	{
		APWEnemySpawnGroup* Pick = Candidates[FMath::RandRange(0, Candidates.Num() - 1)];
		// Now and then it is something much bigger than a gang.
		if (EventsCompleted >= 1 && FMath::FRand() < 0.3f)
		{
			StartMonsterEvent(Pick);
		}
		else
		{
			StartStreetEvent(Pick);
		}
	}
}

void APWGameMode::StopLevelCinematics()
{
	for (TActorIterator<ALevelSequenceActor> It(GetWorld()); It; ++It)
	{
		It->PlaybackSettings.bAutoPlay = false;
		if (ULevelSequencePlayer* Player = It->GetSequencePlayer())
		{
			if (Player->IsPlaying() || Player->IsPaused())
			{
				UE_LOG(LogParagonWorld, Log, TEXT("Stopping level cinematic %s"), *It->GetName());
				Player->Stop();
			}
		}
	}

	// Make sure every player is looking through their own hero.
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (PC && PC->GetPawn() && PC->GetViewTarget() != PC->GetPawn())
		{
			PC->SetViewTarget(PC->GetPawn());
		}
	}
}

// ---------------------------------------------------------------------------
// Zones
// ---------------------------------------------------------------------------

FString APWGameMode::GetZoneName() const
{
	const FPWZoneDef* Def = UPWZoneSubsystem::Find(ZoneId);
	return Def ? Def->DisplayName : FString();
}

const FPWZoneAnchor* APWGameMode::FindZoneAnchor(FName AnchorId) const
{
	for (const FPWZoneAnchor& Spot : ZoneAnchors)
	{
		if (Spot.AnchorId == AnchorId)
		{
			return &Spot;
		}
	}
	return nullptr;
}

APWTransitStop* APWGameMode::FindStopInRange(const AActor* Player) const
{
	if (bArriving || bDeparting || IsHeroInside())
	{
		return nullptr;
	}
	for (const TWeakObjectPtr<APWTransitStop>& Stop : TransitStops)
	{
		if (Stop.IsValid() && Stop->IsInRange(Player))
		{
			return Stop.Get();
		}
	}
	return nullptr;
}

APWTransitStop* APWGameMode::FindStop(FName AnchorId) const
{
	for (const TWeakObjectPtr<APWTransitStop>& Stop : TransitStops)
	{
		if (Stop.IsValid() && Stop->GetAnchorId() == AnchorId)
		{
			return Stop.Get();
		}
	}
	return nullptr;
}

bool APWGameMode::FindSolidGround(const FVector& Near, FVector& OutFeet) const
{
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(PWZoneGround), false);
	// (Past anybody standing there: a hero's own head is not ground, and a dais set on it shuts them inside.)
	for (int32 Try = 0; Try < 6; ++Try)
	{
		if (!GetWorld()->LineTraceSingleByChannel(Hit, Near + FVector(0.f, 0.f, 200.f), Near - FVector(0.f, 0.f, 400.f), ECC_WorldStatic, Params)) { break; }
		if (Hit.GetActor() && Hit.GetActor()->IsA<APawn>())
		{
			Params.AddIgnoredActor(Hit.GetActor());
			continue;
		}
		OutFeet = Hit.ImpactPoint;
		return true;
	}
	OutFeet = Near;
	return false;
}

void APWGameMode::BeginZone(FName WantedAnchor)
{
	const FPWZoneDef* Def = UPWZoneSubsystem::Find(ZoneId);
	APWPowerVisual::PreloadEffects();
	PWSound::SetStreet(GetWorld());
	if (IConsoleVariable* MotionBlur = IConsoleManager::Get().FindConsoleVariable(TEXT("r.MotionBlurQuality")))
	{
		MotionBlur->Set(0, ECVF_SetByGameSetting);
	}

	bool bBuilt = Def && Def->Builder;
	for (int32 i = 0; Def && bBuilt && i < Def->RequiredPacks.Num(); ++i)
	{
		bBuilt = UPWZoneSubsystem::HasPack(Def->RequiredPacks[i]);
	}
	if (bBuilt)
	{
		ZoneBuilder = GetWorld()->SpawnActor<APWZoneBuilder>(Def->Builder, FTransform::Identity);
		bBuilt = ZoneBuilder.IsValid() && ZoneBuilder->Build(*Def);
	}
	if (bBuilt)
	{
		ZoneAnchors = ZoneBuilder->GetAnchors();
		ToneZoneLook(*Def);
		// One look for the whole game: the grade, the light on people and the F7 and F8 looks follow the hero here,
		// and the rooms behind a mission door are lit against it as they are in the city.
		if (APWCityLook* Ink = GetWorld()->SpawnActor<APWCityLook>(APWCityLook::StaticClass(), FTransform::Identity))
		{
			// (Tried from the command line with -PWInkSet=Name=Value,Name=Value.)
			FString Tweaks = Def->InkTweaks;
			FParse::Value(FCommandLine::Get(), TEXT("PWInkSet="), Tweaks, false);
			Ink->TuneInk(Tweaks);
		}
		// The insides of this zone's mission doors go far under its middle (or far over it), as the city's do.
		const FVector Middle = Def->Bounds.IsValid ? Def->Bounds.GetCenter() : FVector::ZeroVector;
		InteriorSlot = FVector(Middle.X, Middle.Y, -APWInterior::Depth);
		APWZoneBuilder::AddWalkable(GetWorld(), InteriorSlot, FVector(11000.f, 11000.f, 6500.f));
		APWZoneBuilder::AddWalkable(GetWorld(), FVector(Middle.X, Middle.Y, APWInterior::Height), FVector(11000.f, 11000.f, 6500.f));
		GetWorldTimerManager().SetTimer(DoorTimer, this, &APWGameMode::UpdateDoors, 0.25f, true);
		GetWorldTimerManager().SetTimer(MasteryTimer, this, &APWGameMode::TickMastery, 0.2f, true);
		SpawnZoneStops();
		// Villains step out once the ground has been worked out for walking.
		ZoneSettleStart = GetWorld()->GetTimeSeconds();
		GetWorldTimerManager().SetTimer(ZoneSettleTimer, this, &APWGameMode::SettleZone, 1.f, true, 4.f);
		GetWorldTimerManager().SetTimer(ZoneEdgeTimer, this, &APWGameMode::KeepInZone, 0.2f, true);
	}
	UE_LOG(LogParagonWorld, Display, TEXT("Zone %s built=%d anchors=%d stops=%d"), *ZoneId.ToString(), bBuilt ? 1 : 0, ZoneAnchors.Num(), TransitStops.Num());
	BeginArrival(WantedAnchor.IsNone() && Def ? Def->SafeArrival : WantedAnchor);
}

void APWGameMode::ToneZoneLook(const FPWZoneDef& Asked)
{
	// (Each can be tried from the command line: -PWSky= -PWHaze= -PWSun= -PWColour= -PWExpo=.)
	FPWZoneDef Def = Asked;
	FParse::Value(FCommandLine::Get(), TEXT("PWSky="), Def.SkyDim);
	FParse::Value(FCommandLine::Get(), TEXT("PWHaze="), Def.HazeDim);
	FParse::Value(FCommandLine::Get(), TEXT("PWSun="), Def.SunDim);
	FParse::Value(FCommandLine::Get(), TEXT("PWColour="), Def.Colour);
	FParse::Value(FCommandLine::Get(), TEXT("PWExpo="), Def.Exposure);
	if (Def.SkyDim >= 1.f && Def.HazeDim >= 1.f && Def.SunDim >= 1.f && Def.Colour >= 1.f && Def.Exposure == 0.f) { return; }
	// Towards grey by as much as the colours are turned down.
	auto Pale = [&Def](const FLinearColor& In)
	{
		const float Grey = In.GetLuminance();
		return FLinearColor(FMath::Lerp(Grey, In.R, Def.Colour), FMath::Lerp(Grey, In.G, Def.Colour), FMath::Lerp(Grey, In.B, Def.Colour), In.A);
	};
	int32 Hazes = 0, Skies = 0, Fills = 0, Grades = 0, Floods = 0;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (UExponentialHeightFogComponent* Haze = It->FindComponentByClass<UExponentialHeightFogComponent>())
		{
			// As thick as the level was made with (thinner, and every lit window behind it glares): only darker and
			// paler, so it is the signs and lamps that colour it.
			Haze->SetFogInscatteringColor(Pale(Haze->FogInscatteringLuminance) * Def.HazeDim);
			Haze->SetVolumetricFogAlbedo((Pale(FLinearColor(Haze->VolumetricFogAlbedo)) * Def.HazeDim).ToFColor(true));
			++Hazes;
		}
		if (UDirectionalLightComponent* Sun = It->FindComponentByClass<UDirectionalLightComponent>())
		{
			Sun->SetIntensity(Sun->Intensity * Def.SunDim);
			Sun->SetLightColor(Pale(Sun->GetLightColor()));
		}
		{
			// The lamps: what they throw into the haze goes down with the haze, and the wide floods that wash whole
			// streets in one colour go down with the sun, and paler. Signs and street lamps keep their own strength.
			TArray<ULocalLightComponent*> Local;
			It->GetComponents(Local);
			for (ULocalLightComponent* Lamp : Local)
			{
				Lamp->SetVolumetricScatteringIntensity(Lamp->VolumetricScatteringIntensity * Def.HazeDim);
				if (Lamp->AttenuationRadius > 6000.f)
				{
					Lamp->SetIntensity(Lamp->Intensity * Def.SunDim);
					Lamp->SetLightColor(Pale(Lamp->GetLightColor()));
					++Floods;
				}
			}
		}
		if (USkyAtmosphereComponent* Air = It->FindComponentByClass<USkyAtmosphereComponent>())
		{
			Air->SetSkyLuminanceFactor(Air->SkyLuminanceFactor * Def.SkyDim);
			++Skies;
		}
		if (USkyLightComponent* Fill = It->FindComponentByClass<USkyLightComponent>())
		{
			// (The fill from the sky is what paints every wall its colour: down with the sky, and paler.)
			// (One that pictures the sky as it goes has dimmed with the sky already.)
			if (!Fill->bRealTimeCapture) { Fill->SetIntensity(Fill->Intensity * Def.SkyDim); }
			Fill->SetLightColor(Pale(Fill->GetLightColor()));
			Fill->RecaptureSky();
			++Fills;
		}
		// The picture as a whole: on the zone's own volume, which outranks the level's and our city look's. (Its
		// brightness settles by itself here, so dimming a light only makes the rest glare: the stops come off the whole.)
		APostProcessVolume* Grade = Cast<APostProcessVolume>(*It);
		if (Grade && Grade->Priority >= 1000.f)
		{
			FPostProcessSettings& S = Grade->Settings;
			S.AutoExposureBias += Def.Exposure;
			const FVector4 Strength(1.f, 1.f, 1.f, Def.Colour);
			S.bOverride_ColorSaturationShadows = S.bOverride_ColorSaturationMidtones = S.bOverride_ColorSaturationHighlights = true;
			S.ColorSaturationShadows = S.ColorSaturationMidtones = S.ColorSaturationHighlights = Strength;
			++Grades;
		}
	}
	UE_LOG(LogParagonWorld, Display, TEXT("Zone %s toned down: sky %.2f, haze %.2f, sun and floods %.2f, colour %.2f, %.1f stops (%d hazes, %d skies, %d sky lights, %d grades, %d floods)"),
		*ZoneId.ToString(), Def.SkyDim, Def.HazeDim, Def.SunDim, Def.Colour, Def.Exposure, Hazes, Skies, Fills, Grades, Floods);
}

void APWGameMode::SpawnZoneStops()
{
	const FPWZoneDef* Def = UPWZoneSubsystem::Find(ZoneId);
	for (int32 i = 0; Def && i < Def->Connections.Num(); ++i)
	{
		const FPWZoneConnection& Way = Def->Connections[i];
		const FPWZoneAnchor* Spot = FindZoneAnchor(Way.FromAnchor);
		if (!Spot || FindStop(Way.FromAnchor))
		{
			continue;
		}
		// No stop for a place whose pack is not installed.
		const FPWZoneDef* To = UPWZoneSubsystem::Find(Way.ToZone);
		bool bThere = To != nullptr;
		for (int32 p = 0; To && bThere && p < To->RequiredPacks.Num(); ++p)
		{
			bThere = UPWZoneSubsystem::HasPack(To->RequiredPacks[p]);
		}
		if (!bThere)
		{
			continue;
		}
		// Beside the spot, not on it: the spot is where a hero arrives.
		// Where the lines are portals the stop is the ring behind the arriving hero, and has no post of its own.
		const bool bPortal = ZoneBuilder.IsValid() && ZoneBuilder->GetPortalCount() > 0;
		const FVector Where = Spot->Location + Spot->Facing.RotateVector(bPortal ? FVector(-230.f, 0.f, 0.f) : FVector(0.f, 190.f, 0.f));
		if (APWTransitStop* Stop = GetWorld()->SpawnActor<APWTransitStop>(APWTransitStop::StaticClass(), FTransform(Spot->Facing, Where)))
		{
			Stop->Setup(Way.FromAnchor, Way.ToZone, Way.ToAnchor);
			if (bPortal) { Stop->SetBare(); }
			TransitStops.Add(Stop);
		}
	}
}

void APWGameMode::SettleZone()
{
	const FPWZoneDef* Def = UPWZoneSubsystem::Find(ZoneId);
	if (!Def || !ZoneBuilder.IsValid() || !ZoneBuilder->Settle(*Def, static_cast<float>(GetWorld()->GetTimeSeconds() - ZoneSettleStart)))
	{
		return;
	}
	GetWorldTimerManager().ClearTimer(ZoneSettleTimer);
	ZoneAnchors = ZoneBuilder->GetAnchors();
	PlaceZoneGates();
	SpawnZoneGangs();
	bZoneSettled = true;
}

void APWGameMode::PlaceZoneGates()
{
	// Out in the zones the way back to the junction is a gate of the junction's own stone, when that kit is installed:
	// a hero arrives standing on its dais, as if stepping out of the ring behind them.
	if (ZoneBuilder.IsValid() && ZoneBuilder->GetPortalCount() > 0) { return; }
	for (const TWeakObjectPtr<APWTransitStop>& Held : TransitStops)
	{
		APWTransitStop* Stop = Held.Get();
		if (!Stop || Stop->IsGate() || Stop->GetToZone() != FName(TEXT("Junction"))) { continue; }
		const FPWZoneAnchor* Spot = FindZoneAnchor(Stop->GetAnchorId());
		if (!Spot)
		{
			Stop->SetGate(false, false);
			continue;
		}
		// The arrival spot is open ground for certain, so the pad goes there, and the ring hangs over it: the great one
		// where there is open sky for it, the smaller where a roof or a bough is in the way.
		FCollisionQueryParams Params(SCENE_QUERY_STAT(GateRoom), false);
		if (const APawn* Hero = UGameplayStatics::GetPlayerPawn(this, 0)) { Params.AddIgnoredActor(Hero); }
		Params.AddIgnoredActor(Stop);
		const float BestYaw = Spot->Facing.Yaw + 180.f;
		// (Never the great ring in the city, whose open ground is its streets.)
		const bool bGrand = !IsCityZone() && !GetWorld()->OverlapAnyTestByObjectType(Spot->Location + FVector(0.f, 0.f, 620.f), FQuat::Identity,
			FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllStaticObjects), FCollisionShape::MakeBox(FVector(560.f, 560.f, 420.f)), Params);
		// (On the ground under the spot: a level's own start point hangs at waist height.)
		FVector Feet = Spot->Location;
		FindSolidGround(Spot->Location, Feet);
		Stop->SetActorLocationAndRotation(Feet, FRotator(0.f, BestYaw - 90.f, 0.f));
		const FPWZoneDef* Here = UPWZoneSubsystem::Find(ZoneId);
		if (Stop->SetGate(bGrand, true, Here ? Here->GateGlow : 1.f))
		{
			// The dais is solid and has just risen where the hero stands: up onto it, never left inside it.
			if (ACharacter* Hero = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0)))
			{
				const float Half = Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
				const FVector At = Hero->GetActorLocation();
				const float Top = Feet.Z + APWTransitStop::CentredDaisTop;
				if (FVector::Dist2D(At, Feet) < Stop->GetDaisRadius() + 60.f && At.Z - Half < Top + 2.f && At.Z + Half > Feet.Z - 220.f)
				{
					Hero->SetActorLocation(FVector(At.X, At.Y, Top + Half + 4.f), false, nullptr, ETeleportType::TeleportPhysics);
				}
			}
		}
		UE_LOG(LogParagonWorld, Display, TEXT("Zone %s: the gate to the junction stands on the arrival spot, %s"),
			*ZoneId.ToString(), bGrand ? TEXT("at full size") : TEXT("with a smaller ring for want of sky"));
	}
}

FString APWGameMode::Refer(const APWContactNPC* Contact, int32 HeroLevel)
{
	UPWZoneSubsystem* Z = UPWZoneSubsystem::Get(this);
	if (!Z || !Contact) { return TEXT("Safe travels, hero."); }
	auto LineTo = [this](FName To) -> const APWTransitStop*
	{
		for (const TWeakObjectPtr<APWTransitStop>& Stop : TransitStops)
		{
			if (Stop.IsValid() && Stop->GetToZone() == To) { return Stop.Get(); }
		}
		return nullptr;
	};
	if (Contact->bBreachContact)
	{
		// Doors are the city's work: this hall is held, and nothing in it wants kicking in.
		if (!LineTo(UPWZoneSubsystem::CityId)) { return TEXT("My unit holds this hall, so there is no door here for you. Keep your eyes open on the lines, hero."); }
		Z->LeadZone = UPWZoneSubsystem::CityId;
		Z->bLeadBreach = true;
		return HeroLevel < 2
			? FString(TEXT("My unit holds this hall, so nothing here wants kicking in. Captain Oriel Dask runs the breach unit in the city. Get a little work behind you first, then take the city line and tell him Brandt sent you."))
			: FString(TEXT("My unit holds this hall, so nothing here wants kicking in. Captain Oriel Dask in the city has doors his people cannot go through. Take the city line and tell him Brandt sent you."));
	}
	// Every place on a line from here that is installed and has somebody giving out work, the best fit for this hero first.
	struct FChoice { const FPWZoneDef* Def; int32 Score; };
	TArray<FChoice> Choices;
	for (const FPWZoneDef& Def : UPWZoneSubsystem::All())
	{
		if (Def.bTestOnly || Def.bSafe || Def.ZoneId == ZoneId || !LineTo(Def.ZoneId)) { continue; }
		if (Def.ZoneId != UPWZoneSubsystem::CityId && Def.ContactName.IsEmpty()) { continue; }
		// The city takes anyone; the rest are best when the hero is inside their levels, nearest the top of them.
		const bool bCity = Def.ZoneId == UPWZoneSubsystem::CityId;
		const int32 Low = bCity ? 1 : Def.MinLevel;
		const int32 High = bCity ? 50 : Def.MaxLevel;
		const int32 Score = (HeroLevel >= Low && HeroLevel <= High) ? 1000 + Low : HeroLevel < Low ? 500 - (Low - HeroLevel) : 100 - (HeroLevel - High);
		Choices.Add({ &Def, Score });
	}
	if (Choices.Num() == 0) { return TEXT("Every line is quiet today, hero. Enjoy it while it lasts."); }
	Choices.Sort([](const FChoice& A, const FChoice& B) { return A.Score > B.Score; });
	// Asked again, she names the next best.
	const FChoice& Pick = Choices[ReferralTurn++ % Choices.Num()];
	Z->LeadZone = Pick.Def->ZoneId;
	Z->bLeadBreach = false;
	if (Pick.Def->ZoneId == UPWZoneSubsystem::CityId)
	{
		return TEXT("Every line passes through my hall, and I hear what comes down each one. For you, the city: its contacts always have something. The city portal is marked for you.");
	}
	const FString Who = Pick.Def->ContactName;
	if (HeroLevel < Pick.Def->MinLevel)
	{
		return FString::Printf(TEXT("%s is asking for heroes at %s, but it is hard country: level %d and up. Go if you are sure of yourself. The portal is marked."), *Who, *Pick.Def->DisplayName, Pick.Def->MinLevel);
	}
	if (HeroLevel > Pick.Def->MaxLevel)
	{
		return FString::Printf(TEXT("%s at %s would be glad of you, though it will be light work for a hero of your standing. The portal is marked."), *Who, *Pick.Def->DisplayName);
	}
	return FString::Printf(TEXT("Every line passes through my hall, and I hear what comes down each one. %s at %s is asking for a hero like you. The portal is marked: step through and find them."), *Who, *Pick.Def->DisplayName);
}

AActor* APWGameMode::FindLeadActor() const
{
	const UPWZoneSubsystem* Z = UPWZoneSubsystem::Get(this);
	if (!Z || Z->LeadZone.IsNone()) { return nullptr; }
	if (Z->LeadZone == ZoneId)
	{
		// Arrived: the one who was asking.
		if (Z->bLeadBreach) { return BreachContact.Get(); }
		if (ZoneContact.IsValid()) { return ZoneContact.Get(); }
		TActorIterator<APWContactNPC> It(GetWorld());
		return It ? *It : nullptr;
	}
	// On the way: the line there, or the line to the junction that every line meets at.
	AActor* ViaJunction = nullptr;
	for (const TWeakObjectPtr<APWTransitStop>& Stop : TransitStops)
	{
		if (!Stop.IsValid()) { continue; }
		if (Stop->GetToZone() == Z->LeadZone) { return Stop.Get(); }
		if (Stop->GetToZone() == FName(TEXT("Junction"))) { ViaJunction = Stop.Get(); }
	}
	return ViaJunction;
}

FString APWGameMode::GetLeadText() const
{
	const UPWZoneSubsystem* Z = UPWZoneSubsystem::Get(this);
	const FPWZoneDef* To = (Z && !Z->LeadZone.IsNone()) ? UPWZoneSubsystem::Find(Z->LeadZone) : nullptr;
	const AActor* Lead = To ? FindLeadActor() : nullptr;
	if (!Lead) { return FString(); }
	const FString Who = Z->bLeadBreach ? FString(TEXT("Captain Oriel Dask")) : To->ContactName.IsEmpty() ? FString(TEXT("a contact")) : To->ContactName;
	if (const APWContactNPC* Contact = Cast<APWContactNPC>(Lead)) { return FString::Printf(TEXT("Talk to %s"), *Contact->GetContactName().ToString()); }
	const APWTransitStop* Stop = Cast<APWTransitStop>(Lead);
	if (Stop && Stop->GetToZone() == Z->LeadZone) { return (Z->bLeadBreach || !To->ContactName.IsEmpty()) ? FString::Printf(TEXT("Take the line to %s: %s has work"), *To->DisplayName, *Who) : FString::Printf(TEXT("Take the line to %s: its contacts have work"), *To->DisplayName); }
	return FString::Printf(TEXT("Take the line to Kestrel Junction, then on to %s"), *To->DisplayName);
}

void APWGameMode::OpenSafeZoneForTest()
{
	const FPWZoneDef* Def = UPWZoneSubsystem::Find(ZoneId);
	if (Def && Def->bSafe && !bSafeZoneOpened)
	{
		bSafeZoneOpened = true;
		for (const TWeakObjectPtr<APWContactNPC>& Old : Referrers)
		{
			if (Old.IsValid()) { Old->Destroy(); }
		}
		Referrers.Reset();
		if (UPWZoneSubsystem* Z = UPWZoneSubsystem::Get(this)) { Z->LeadZone = NAME_None; }
		SpawnZoneGangs();
	}
}

void APWGameMode::SpawnZoneGangs()
{
	const FPWZoneDef* Def = UPWZoneSubsystem::Find(ZoneId);
	if (Def && Def->bSafe && !bSafeZoneOpened)
	{
		// A place to travel through: its corners stay empty, and travellers come and go by the lines out.
		TArray<FVector> Gates;
		for (const TWeakObjectPtr<APWTransitStop>& Stop : TransitStops)
		{
			if (Stop.IsValid()) { Gates.Add(Stop->GetActorLocation()); }
		}
		if (ZoneBuilder.IsValid() && ZoneBuilder->GetGatherings().Num() > 0)
		{
			ZoneCrowd = GetWorld()->SpawnActor<APWZoneCrowd>(APWZoneCrowd::StaticClass(), FTransform::Identity);
			if (ZoneCrowd.IsValid()) { ZoneCrowd->Setup(ZoneBuilder->GetGatherings(), Gates, FMath::Min(60, ZoneBuilder->GetGatherings().Num() * 3)); }
		}
		// The people who stood there before still do, with no fights of their own to hand out: they know which line has work.
		for (const FPWZoneAnchor& Spot : ZoneAnchors)
		{
			if (Spot.Kind != EPWAnchorKind::ContactSpot || Referrers.Num() >= 2) { continue; }
			const bool bBreach = Spot.Tag == FName(TEXT("Breach"));
			const FTransform At(Spot.Facing, Spot.Location + FVector(0.f, 0.f, 94.f));
			if (APWContactNPC* Contact = GetWorld()->SpawnActorDeferred<APWContactNPC>(APWContactNPC::StaticClass(), At, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
			{
				Contact->ContactName = FText::FromString(Spot.Label.IsEmpty() ? TEXT("The stationmaster") : Spot.Label);
				Contact->bReferral = true;
				Contact->bBreachContact = bBreach;
				Contact->PlaceholderColor = bBreach ? FLinearColor(0.35f, 0.5f, 0.95f) : FLinearColor(1.f, 0.48f, 0.1f);
				Contact->FinishSpawning(At);
				Referrers.Add(Contact);
			}
		}
		UE_LOG(LogParagonWorld, Display, TEXT("Zone %s is a safe place: no gangs, %d gates for its travellers, %d people who know where the work is"), *ZoneId.ToString(), Gates.Num(), Referrers.Num());
		return;
	}
	for (const FPWZoneAnchor& Spot : ZoneAnchors)
	{
		if (Spot.Kind == EPWAnchorKind::GangSpot)
		{
			// A street corner like the city's: the gang comes back after a while, and contacts send heroes after it.
			const EPWFaction Gang = Spot.Tag == FName(TEXT("Gilt")) ? EPWFaction::Gilt : Spot.Tag == FName(TEXT("Hollow")) ? EPWFaction::Hollow : Spot.Tag == FName(TEXT("FirstNation")) ? EPWFaction::FirstNation : Spot.Tag == FName(TEXT("GhostLegion")) ? EPWFaction::GhostLegion : EPWFaction::Scrap;
			const FTransform At(Spot.Facing, Spot.Location + FVector(0.f, 0.f, 20.f));
			if (APWEnemySpawnGroup* Group = GetWorld()->SpawnActorDeferred<APWEnemySpawnGroup>(APWEnemySpawnGroup::StaticClass(), At, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
			{
				Group->SetupStreet(FText::FromString(Spot.Label.IsEmpty() ? GetZoneName().ToUpper() : Spot.Label), Gang, 320.f);
				if (Spot.Level > 0) { Group->SetGroupLevel(Spot.Level); }
				// (In a place whose camps have levels of their own, the camps found by the gate are of its lowest.)
				else if (Def && Def->Builder && Def->Builder->IsChildOf(APWZoneXenolith::StaticClass())) { Group->SetGroupLevel(Def->MinLevel); }
				// (A zone big enough for its camps to have levels of their own has too many to keep them all moving.)
				if (Def && Def->Bounds.IsValid && (Def->Bounds.GetSize().X > 100000.f || Spot.Level > 0)) { Group->SetRestsFarOff(); }
				Group->FinishSpawning(At);
				Group->SpawnGroup();
				ZoneGangs.Add(Group);
			}
		}
		else if (Spot.Kind == EPWAnchorKind::ContactSpot)
		{
			// One who gives street jobs, and one whose jobs are behind a door: the same two kinds the city has.
			const bool bBreach = Spot.Tag == FName(TEXT("Breach"));
			if (bBreach ? BreachContact.IsValid() : ZoneContact.IsValid())
			{
				continue;
			}
			const FTransform At(Spot.Facing, Spot.Location + FVector(0.f, 0.f, 94.f));
			if (APWContactNPC* Contact = GetWorld()->SpawnActorDeferred<APWContactNPC>(APWContactNPC::StaticClass(), At, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
			{
				Contact->ContactName = FText::FromString(Spot.Label.IsEmpty() ? TEXT("The local contact") : Spot.Label);
				Contact->bBreachContact = bBreach;
				Contact->PlaceholderColor = bBreach ? FLinearColor(0.35f, 0.5f, 0.95f) : FLinearColor(1.f, 0.48f, 0.1f);
				Contact->FinishSpawning(At);
				(bBreach ? BreachContact : ZoneContact) = Contact;
			}
		}
	}
	SpawnPlaques();
	// Mercy's Reach: the Last Ferry landing and the first story told there (arc A01).
	if (ZoneId == FName(TEXT("Canyon")) && !StoryStage.IsValid())
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (APWCrossing* Stage = GetWorld()->SpawnActor<APWCrossing>(APWCrossing::StaticClass(), FTransform::Identity, Params))
		{
			// (Without its data, or without room for its set, the zone simply has no story yet.)
			if (Stage->Open(APWCrossing::DataDir(), TEXT("MR_A01_")))
			{
				StoryStage = Stage;
				Stage->Restore(Cast<APWPlayerState>(UGameplayStatics::GetPlayerState(this, 0)));
			}
			else { Stage->Destroy(); }
		}
	}
	// Xenolith: the quay by the gate where Evi waits with the empty bed (the way aboard the Infinite Archive).
	bArchiveQuay = false;
	if (const FPWZoneAnchor* Gate = ZoneId == FName(TEXT("Xenolith")) ? FindZoneAnchor(FName(TEXT("A01"))) : nullptr)
	{
		// (South of the gate, as far as the ground allows from the camps on either side.)
		ArchiveQuay = Gate->Location + FVector(200.f, -1900.f, 0.f);
		FHitResult Ground;
		if (GetWorld()->LineTraceSingleByChannel(Ground, ArchiveQuay + FVector(0.f, 0.f, 1500.f), ArchiveQuay - FVector(0.f, 0.f, 1500.f), ECC_Visibility))
		{
			ArchiveQuay.Z = Ground.ImpactPoint.Z;
		}
		bArchiveQuay = true;
		const TArray<FPWCostume>& Looks = UPWAssetSettings::Get()->CityLife.People;
		if (!QuayHand.IsValid() && Looks.Num() > 0 && Looks[1 % Looks.Num()].Mesh.LoadSynchronous())
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (APWPedestrian* Evi = GetWorld()->SpawnActor<APWPedestrian>(APWPedestrian::StaticClass(), FTransform(FRotator(0.f, 135.f, 0.f), ArchiveQuay + FVector(160.f, -160.f, 88.f)), Params))
			{
				Evi->Setup(Looks[1 % Looks.Num()], 1.f);
				QuayHand = Evi;
			}
		}
	}
	UE_LOG(LogParagonWorld, Display, TEXT("Zone %s gangs=%d villains=%d contact=%d"), *ZoneId.ToString(), ZoneGangs.Num(), CountZoneVillains(), ZoneContact.IsValid() ? 1 : 0);
}

const APWZoneBuilder* APWGameMode::GetZoneBuilder() const
{
	return ZoneBuilder.Get();
}

int32 APWGameMode::CountZoneVillains() const
{
	int32 Sum = 0;
	for (const TWeakObjectPtr<APWEnemySpawnGroup>& Group : ZoneGangs)
	{
		Sum += Group.IsValid() ? Group->GetMembers().Num() : 0;
	}
	return Sum;
}

void APWGameMode::SpawnCityStation()
{
	if (!IsCityZone() || FindZoneAnchor(UPWZoneSubsystem::CityStation))
	{
		return;
	}
	const APWContactNPC* First = nullptr;
	for (TActorIterator<APWContactNPC> It(GetWorld()); It && !First; ++It)
	{
		First = *It;
	}
	FPWZoneAnchor Station;
	Station.AnchorId = UPWZoneSubsystem::CityStation;
	Station.Kind = EPWAnchorKind::Station;
	FVector Quiet = FVector::ZeroVector;
	if (First && FindQuietSpot(First, BreachContact.Get(), Quiet))
	{
		Station.Location = Quiet;
		Station.Facing = FRotator(0.f, (First->GetActorLocation() - Quiet).Rotation().Yaw, 0.f);
	}
	else if (const FPWZoneAnchor* Start = FindZoneAnchor(UPWZoneSubsystem::CityStart))
	{
		// A level with no contact to measure from: a few steps from where heroes start.
		Station.Facing = Start->Facing;
		FindSolidGround(Start->Location + Start->Facing.RotateVector(FVector(500.f, 300.f, 0.f)), Station.Location);
	}
	else
	{
		return;
	}
	ZoneAnchors.Add(Station);
	SpawnZoneStops();
	PlaceZoneGates();
	UE_LOG(LogParagonWorld, Display, TEXT("Zone City station at %s stops=%d"), *Station.Location.ToCompactString(), TransitStops.Num());
}

void APWGameMode::ResumeSavedZone()
{
	UPWZoneSubsystem* Zones = UPWZoneSubsystem::Get(this);
	APWPlayerCharacter* Hero = Cast<APWPlayerCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Zones || Zones->bResumed || !IsCityZone())
	{
		return;
	}
	if (!Hero)
	{
		FTimerHandle Again;
		GetWorldTimerManager().SetTimer(Again, this, &APWGameMode::ResumeSavedZone, 0.3f, false);
		return;
	}
	Zones->bResumed = true;
	if (!Zones->bReadSave)
	{
		Zones->Zone = UPWZoneSubsystem::CityId;
		Zones->Anchor = UPWZoneSubsystem::CityStart;
		return;
	}
	const FName SavedZone = Zones->Zone;
	const FName SavedAnchor = Zones->Anchor;
	if (Zones->DoorZone == UPWZoneSubsystem::CityId && !Zones->DoorSpot.IsZero())
	{
		// Saved while inside: the job is not kept, so the hero is back at the door they went in by.
		FVector Feet;
		if (FindSolidGround(Zones->DoorSpot, Feet))
		{
			MoveHero(Hero, Feet, Hero->GetActorRotation());
			ShowMessage(TEXT("You are back at the door you went in by. Ask your contact for the job again."), FLinearColor(1.f, 0.85f, 0.2f), 7.f);
		}
		Zones->ForgetDoor();
	}
	else if (SavedZone != UPWZoneSubsystem::CityId && UPWZoneSubsystem::Find(SavedZone))
	{
		// Until the far end is reached the city stays the place to come back to.
		Zones->Zone = UPWZoneSubsystem::CityId;
		Zones->Anchor = UPWZoneSubsystem::CityStart;
		if (TravelTo(Hero, SavedZone, SavedAnchor))
		{
			return;
		}
	}
	Zones->Zone = UPWZoneSubsystem::CityId;
	Zones->Anchor = UPWZoneSubsystem::CityStart;
}

bool APWGameMode::TravelTo(APWPlayerCharacter* Player, FName ToZone, FName ToAnchor, FName ViaStation)
{
	UPWZoneSubsystem* Zones = UPWZoneSubsystem::Get(this);
	if (!Player || !Zones || bArriving || bDeparting)
	{
		return false;
	}
	if (MissionState == EPWMissionState::Active || MissionState == EPWMissionState::ReturnToContact)
	{
		// (Jobs belong to the zone they were given in and are not carried along yet.)
		ShowMessage(TEXT("Finish your current job before you travel."), FLinearColor(1.f, 0.7f, 0.4f), 5.f);
		return false;
	}
	FString Why;
	if (!Zones->Preflight(ToZone, ToAnchor, Why))
	{
		ShowMessage(Why, FLinearColor(1.f, 0.7f, 0.4f), 6.f);
		UE_LOG(LogParagonWorld, Display, TEXT("Zone trip to %s refused: %s"), *ToZone.ToString(), *Why);
		return false;
	}
	if (!ViaStation.IsNone())
	{
		Zones->LastStation = ViaStation;
	}
	StartTrip(ToZone, ToAnchor);
	return true;
}

void APWGameMode::SelfTestTrip(FName ToZone, FName ToAnchor)
{
	if (!bArriving && !bDeparting)
	{
		StartTrip(ToZone, ToAnchor);
	}
}

void APWGameMode::StartTrip(FName ToZone, FName ToAnchor)
{
	UPWZoneSubsystem* Zones = UPWZoneSubsystem::Get(this);
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	APWPlayerState* PS = PC ? PC->GetPlayerState<APWPlayerState>() : nullptr;
	if (!Zones || !PS)
	{
		return;
	}
	// Saved as they stand, here: the far end only counts once it has been reached.
	PS->SaveProgress();
	Zones->BeginTrip(ToZone, ToAnchor, PS->MakeSnapshot());
	const FPWZoneDef* Def = UPWZoneSubsystem::Find(ToZone);
	TravelTitle = Def ? Def->DisplayName : FString();
	TravelZone = ToZone;
	bDeparting = true;
	DepartStart = GetWorld()->GetTimeSeconds();
	if (APawn* Pawn = PC->GetPawn())
	{
		Pawn->DisableInput(PC);
	}
	PWSound::Play2D(this, TEXT("Teleport"));
	UE_LOG(LogParagonWorld, Display, TEXT("Zone trip %s -> %s at %s"), *ZoneId.ToString(), *ToZone.ToString(), *ToAnchor.ToString());
	GetWorldTimerManager().SetTimer(DepartTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		if (const UPWZoneSubsystem* Trip = UPWZoneSubsystem::Get(this))
		{
			UGameplayStatics::OpenLevel(this, FName(*Trip->GetTripMap()), true, Trip->GetTripOptions());
		}
	}), 0.7f, false);
}

float APWGameMode::GetTravelCover(FString& OutTitle) const
{
	OutTitle = TravelTitle;
	if (bArriving || bCardHeld)
	{
		return 1.f;
	}
	return bDeparting ? FMath::Clamp(static_cast<float>(GetWorld()->GetTimeSeconds() - DepartStart) / 0.45f, 0.f, 1.f) : 0.f;
}

void APWGameMode::HoldTravelCardForTest(FName Zone)
{
	const FPWZoneDef* Def = UPWZoneSubsystem::Find(Zone);
	bCardHeld = Def != nullptr;
	if (Def)
	{
		TravelZone = Zone;
		TravelTitle = Def->DisplayName;
	}
}

void APWGameMode::BeginArrival(FName WantedAnchor)
{
	bArriving = true;
	bHeroHeld = false;
	bTriedSafeArrival = false;
	ArrivalFallbacks = 0;
	ArrivalAnchor = WantedAnchor;
	ArrivalStart = GetWorld()->GetTimeSeconds();
	TravelTitle = GetZoneName();
	TravelZone = ZoneId;
	GetWorldTimerManager().SetTimer(ArrivalTimer, this, &APWGameMode::TickArrival, 0.05f, true);
}

void APWGameMode::TickArrival()
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	APWPlayerCharacter* Hero = PC ? Cast<APWPlayerCharacter>(PC->GetPawn()) : nullptr;
	const double Waited = GetWorld()->GetTimeSeconds() - ArrivalStart;
	if (!Hero)
	{
		// A pack's level may have no start point, and then the engine tries the middle of the world and finds it
		// solid: no hero at all. They are stood where the zone says heroes arrive instead.
		const FPWZoneAnchor* Arrive = (PC && Waited > 0.5 && ZoneBuilder.IsValid() && ZoneBuilder->IsBuilt()) ? FindZoneAnchor(ArrivalAnchor) : nullptr;
		if (Arrive)
		{
			RestartPlayerAtTransform(PC, FTransform(Arrive->Facing, Arrive->Location + FVector(0.f, 0.f, 120.f)));
		}
		return;
	}
	if (!bHeroHeld)
	{
		// Nothing moves, and nothing can be pressed, until there is ground to stand on.
		bHeroHeld = true;
		Hero->GetCharacterMovement()->StopMovementImmediately();
		Hero->GetCharacterMovement()->DisableMovement();
		Hero->DisableInput(PC);
	}
	if (!IsCityZone() && (!ZoneBuilder.IsValid() || !ZoneBuilder->IsBuilt()))
	{
		FailArrival(TEXT("the zone could not be built"));
		return;
	}
	const FPWZoneAnchor* Spot = FindZoneAnchor(ArrivalAnchor);
	if (!Spot)
	{
		// (The city's stops are placed a few seconds in, once its streets are known.)
		if (IsCityZone() && Waited < 12.)
		{
			return;
		}
		TrySafeArrival(TEXT("no such spot"));
		return;
	}
	FVector Feet;
	const float Half = Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float Radius = Hero->GetCapsuleComponent()->GetScaledCapsuleRadius();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(PWZoneArrive), false, Hero);
	const bool bGround = FindSolidGround(Spot->Location, Feet);
	const bool bFits = bGround && !GetWorld()->OverlapBlockingTestByChannel(Feet + FVector(0.f, 0.f, Half + 8.f), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(Radius, Half), Params);
	if (!bFits)
	{
		if (Waited < 3.)
		{
			return;
		}
		TrySafeArrival(bGround ? TEXT("the spot is blocked") : TEXT("no ground under the spot"));
		return;
	}
	// Villains need the ground worked out for walking; a hero does not, so this is waited for only so long.
	const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	FNavLocation OnNav;
	const bool bPaths = Nav && Nav->ProjectPointToNavigation(Feet, OnNav, FVector(300.f, 300.f, 300.f));
	if ((!bPaths && Waited < 6.) || Waited < 1.)
	{
		return;
	}
	UE_LOG(LogParagonWorld, Display, TEXT("Zone arrived zone=%s anchor=%s waited=%.1f paths=%d fallbacks=%d"), *ZoneId.ToString(), *Spot->AnchorId.ToString(), Waited, bPaths ? 1 : 0, ArrivalFallbacks);
	FinishArrival(Hero, *Spot, Feet);
	// Inside the editor the graphics card also holds the editor and the level open in it, and a pack's level on top of
	// those can fill it: say so, since the cure is not in the game.
	if (GetWorld()->WorldType == EWorldType::PIE)
	{
		ShowMessage(TEXT("Playing inside the Unreal editor: zones run far slower here. Close Unreal and use \"Play Paragon World\" on the desktop."), FLinearColor(1.f, 0.6f, 0.4f), 10.f);
	}
}

void APWGameMode::TrySafeArrival(const TCHAR* Why)
{
	const FPWZoneDef* Def = UPWZoneSubsystem::Find(ZoneId);
	UE_LOG(LogParagonWorld, Warning, TEXT("Zone %s arrival at %s: %s"), *ZoneId.ToString(), *ArrivalAnchor.ToString(), Why);
	if (Def && !bTriedSafeArrival && ArrivalAnchor != Def->SafeArrival)
	{
		bTriedSafeArrival = true;
		ArrivalFallbacks = 1;
		ArrivalAnchor = Def->SafeArrival;
		ArrivalStart = GetWorld()->GetTimeSeconds();
		return;
	}
	FailArrival(Why);
}

void APWGameMode::FailArrival(const TCHAR* Why)
{
	UPWZoneSubsystem* Zones = UPWZoneSubsystem::Get(this);
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	APWPlayerCharacter* Hero = PC ? Cast<APWPlayerCharacter>(PC->GetPawn()) : nullptr;
	UE_LOG(LogParagonWorld, Warning, TEXT("Zone %s arrival failed: %s"), *ZoneId.ToString(), Why);
	GetWorldTimerManager().ClearTimer(ArrivalTimer);
	if (IsCityZone() || !Zones || !Hero)
	{
		// The city's own start is always there: stand where the level put the hero.
		bArriving = false;
		if (Hero)
		{
			Hero->GetCharacterMovement()->SetDefaultMovementMode();
			Hero->EnableInput(PC);
		}
		if (Zones)
		{
			Zones->ConfirmArrival(UPWZoneSubsystem::CityId, UPWZoneSubsystem::CityStart);
		}
		ShowMessage(TEXT("The line was closed. You are back in the city."), FLinearColor(1.f, 0.7f, 0.4f), 7.f);
		return;
	}
	// Back to the last place the hero stood safely; if that was here, or has failed once already, the city.
	const bool bBack = !Zones->bRecovering && !Zones->Zone.IsNone() && Zones->Zone != ZoneId && UPWZoneSubsystem::Find(Zones->Zone);
	const FName ToZone = bBack ? Zones->Zone : UPWZoneSubsystem::CityId;
	const FName ToAnchor = bBack ? Zones->Anchor : UPWZoneSubsystem::CityStart;
	const APWPlayerState* PS = PC->GetPlayerState<APWPlayerState>();
	Zones->BeginTrip(ToZone, ToAnchor, PS ? PS->MakeSnapshot() : nullptr);
	Zones->bRecovering = true;
	UGameplayStatics::OpenLevel(this, FName(*Zones->GetTripMap()), true, Zones->GetTripOptions());
}

void APWGameMode::FinishArrival(APWPlayerCharacter* Hero, const FPWZoneAnchor& Spot, const FVector& Feet)
{
	GetWorldTimerManager().ClearTimer(ArrivalTimer);
	bArriving = false;
	Hero->GetCharacterMovement()->SetDefaultMovementMode();
	MoveHero(Hero, Feet, Spot.Facing);
	APlayerController* PC = Cast<APlayerController>(Hero->GetController());
	if (PC)
	{
		Hero->EnableInput(PC);
	}
	if (UPWZoneSubsystem* Zones = UPWZoneSubsystem::Get(this))
	{
		const bool bRecovered = Zones->bRecovering;
		Zones->ConfirmArrival(ZoneId, Spot.AnchorId);
		if (bRecovered)
		{
			ShowMessage(TEXT("The line was closed. You are back where you last stood safely."), FLinearColor(1.f, 0.7f, 0.4f), 7.f);
		}
	}
	if (UPWZoneSubsystem* Zones = UPWZoneSubsystem::Get(this))
	{
		// Saved while behind a door in this zone: the job is not kept, so the hero is back at the door they went in by.
		FVector AtDoor;
		if (!IsCityZone() && Zones->DoorZone == ZoneId && !Zones->DoorSpot.IsZero())
		{
			if (FindSolidGround(Zones->DoorSpot, AtDoor))
			{
				MoveHero(Hero, AtDoor, Hero->GetActorRotation());
				ShowMessage(TEXT("You are back at the door you went in by. Ask for the job again."), FLinearColor(1.f, 0.85f, 0.2f), 7.f);
			}
			Zones->ForgetDoor();
		}
	}
	if (const APWPlayerState* PS = PC ? PC->GetPlayerState<APWPlayerState>() : nullptr)
	{
		PS->SaveProgress();
	}
	APWHUD::ShowPlaceCard(this, GetZoneName(), FString());
}

void APWGameMode::KeepInZone()
{
	const FPWZoneDef* Def = UPWZoneSubsystem::Find(ZoneId);
	APWPlayerCharacter* Hero = Cast<APWPlayerCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (ZoneBuilder.IsValid())
	{
		ZoneBuilder->SetOutdoors(!IsHeroInside());
	}
	if (Def && Hero && !bArriving && !bDeparting && !IsHeroInside())
	{
		// Which neighbourhood the hero is in: the one they are deepest inside. Its name is shown on crossing into it.
		const FPWZoneAnchor* In = nullptr;
		float Depth = 1.f;
		int32 Lowest = 0;
		for (const FPWZoneAnchor& Spot : ZoneAnchors)
		{
			const float Far = Spot.Kind == EPWAnchorKind::Landmark && Spot.Tag == FName(TEXT("Hood")) ? FVector::Dist2D(Spot.Location, Hero->GetActorLocation()) / FMath::Max(Spot.ClearRadius, 1.f) : 2.f;
			if (Far < Depth) { Depth = Far; In = &Spot; }
		}
		if (In && In->AnchorId != CurrentHood)
		{
			for (const FPWZoneAnchor& Spot : ZoneAnchors)
			{
				if (Spot.Kind == EPWAnchorKind::GangSpot && Spot.Level > 0 && FVector::Dist2D(Spot.Location, In->Location) < In->ClearRadius) { Lowest = Lowest == 0 ? Spot.Level : FMath::Min(Lowest, Spot.Level); }
			}
			ShowMessage(Lowest > 0 ? FString::Printf(TEXT("%s  -  villains of level %d and up"), *In->Label.ToUpper(), Lowest) : In->Label.ToUpper(), FLinearColor(1.f, 0.62f, 0.3f), 5.f);
		}
		if (In) { CurrentHood = In->AnchorId; }
		if (In && In->Label != MasteryHood)
		{
			// Standing in a district is what counts as visiting it: not the map, not arriving in the zone.
			MasteryHood = In->Label;
			const UPWMasterySubsystem* Mastery = UPWMasterySubsystem::Get(this);
			const FPWMasteryZone* Zone = Mastery ? Mastery->Find(ZoneId) : nullptr;
			if (const FPWMasteryPlace* Place = Zone ? Zone->FindByAnchor(In->Label) : nullptr) { MasteryEvent(EPWMasteryEvent::DistrictEntered, Place->District); }
		}
	}
	// (Behind a mission door the hero is far outside the zone on purpose.)
	if (!Def || !Hero || bArriving || bDeparting || !Def->Bounds.IsValid || IsHeroInside())
	{
		return;
	}
	FVector At = Hero->GetActorLocation();
	// A zone that is one roofed building has nothing above the roof: a hero who gets there is under the world the other way up.
	const bool bOverRoof = ZoneBuilder.IsValid() && ZoneBuilder->IsUnderRoof() && At.Z > ZoneBuilder->GetRoofHeight();
	if (At.Z < Def->Bounds.Min.Z || bOverRoof)
	{
		// Under the world: back to the zone's safe spot.
		FVector Feet;
		const FPWZoneAnchor* Safe = FindZoneAnchor(Def->SafeArrival);
		if (Safe && FindSolidGround(Safe->Location, Feet))
		{
			MoveHero(Hero, Feet, Safe->Facing);
		}
		return;
	}
	FVector Kept = At;
	Kept.X = FMath::Clamp(Kept.X, Def->Bounds.Min.X + 60.f, Def->Bounds.Max.X - 60.f);
	Kept.Y = FMath::Clamp(Kept.Y, Def->Bounds.Min.Y + 60.f, Def->Bounds.Max.Y - 60.f);
	if (Def->FlightCeiling > 0.f)
	{
		FHitResult Below;
		const FCollisionQueryParams Params(SCENE_QUERY_STAT(PWZoneCeiling), false, Hero);
		const float Ground = GetWorld()->LineTraceSingleByChannel(Below, At, At - FVector(0.f, 0.f, 100000.f), ECC_WorldStatic, Params) ? Below.ImpactPoint.Z : 0.f;
		Kept.Z = FMath::Min(Kept.Z, Ground + Def->FlightCeiling);
	}
	if (!Kept.Equals(At, 1.f))
	{
		FVector Velocity = Hero->GetCharacterMovement()->Velocity;
		if (Kept.X != At.X) { Velocity.X = 0.f; }
		if (Kept.Y != At.Y) { Velocity.Y = 0.f; }
		if (Kept.Z != At.Z) { Velocity.Z = FMath::Min(Velocity.Z, 0.f); }
		Hero->GetCharacterMovement()->Velocity = Velocity;
		Hero->SetActorLocation(Kept, false, nullptr, ETeleportType::TeleportPhysics);
		const double Now = GetWorld()->GetTimeSeconds();
		if (Now - LastEdgeNote > 6.)
		{
			LastEdgeNote = Now;
			ShowMessage(FString::Printf(TEXT("This is as far as %s goes."), *GetZoneName()), FLinearColor(0.6f, 0.9f, 1.f), 3.f);
		}
	}
}
