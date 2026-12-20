#include "Actors/PWZoneBuilder.h"
#include "AI/NavigationSystemBase.h"
#include "Components/BrushComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "ParagonWorld.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "NavigationSystem.h"
#include "PhysicsEngine/BodySetup.h"
#include "UObject/ConstructorHelpers.h"

// ---------------------------------------------------------------------------
// Builder
// ---------------------------------------------------------------------------

APWZoneBuilder::APWZoneBuilder()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> PlainMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	Cube = CubeMesh.Object;
	Plain = PlainMaterial.Object;
}

bool APWZoneBuilder::Build(const FPWZoneDef& Def)
{
	bBuilt = true;
	return true;
}

UStaticMeshComponent* APWZoneBuilder::Block(const FVector& Centre, const FVector& Size, const FLinearColor& Colour, bool bSolid)
{
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
	if (!Part)
	{
		return nullptr;
	}
	Part->SetStaticMesh(Cube);
	Part->SetMobility(EComponentMobility::Movable);
	Part->SetupAttachment(RootComponent);
	Part->SetWorldLocation(Centre);
	Part->SetWorldScale3D(Size / 100.f);
	Part->SetCollisionProfileName(bSolid ? TEXT("BlockAll") : TEXT("NoCollision"));
	Part->SetCanEverAffectNavigation(bSolid);
	Part->RegisterComponent();
	if (UMaterialInstanceDynamic* Paint = Part->CreateDynamicMaterialInstance(0, Plain))
	{
		Paint->SetVectorParameterValue(TEXT("Color"), Colour);
	}
	return Part;
}

void APWZoneBuilder::Mark(FName AnchorId, EPWAnchorKind Kind, const FVector& Feet, float Yaw, FName Tag, const FString& Label)
{
	FPWZoneAnchor& Spot = Anchors.AddDefaulted_GetRef();
	Spot.AnchorId = AnchorId;
	Spot.Kind = Kind;
	Spot.Location = Feet;
	Spot.Facing = FRotator(0.f, Yaw, 0.f);
	Spot.Tag = Tag;
	Spot.Label = Label;
}

void APWZoneBuilder::Walkable(const FVector& Centre, const FVector& HalfSize)
{
	AddWalkable(GetWorld(), Centre, HalfSize);
}

void APWZoneBuilder::AddWalkable(UWorld* World, const FVector& Centre, const FVector& HalfSize)
{
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	if (!Nav)
	{
		return;
	}
	// The empty map has no paths of its own to start from.
	Nav->GetDefaultNavDataInstance(FNavigationSystem::Create);
	ANavMeshBoundsVolume* Area = World->SpawnActor<ANavMeshBoundsVolume>(Centre, FRotator::ZeroRotator);
	UBrushComponent* Shape = Area ? Area->GetBrushComponent() : nullptr;
	if (!Shape)
	{
		return;
	}
	Shape->SetMobility(EComponentMobility::Movable);
	Shape->BrushBodySetup = NewObject<UBodySetup>(Shape);
	Shape->BrushBodySetup->AggGeom.BoxElems.Add(FKBoxElem(HalfSize.X * 2., HalfSize.Y * 2., HalfSize.Z * 2.));
	Shape->UpdateBounds();
	Nav->OnNavigationBoundsUpdated(Area);
}

void APWZoneBuilder::Daylight(const FRotator& SunAngle, float SunStrength, const FLinearColor& SunColour)
{
	UDirectionalLightComponent* Sun = NewObject<UDirectionalLightComponent>(this);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetupAttachment(RootComponent);
	Sun->SetWorldRotation(SunAngle);
	Sun->SetIntensity(SunStrength);
	Sun->SetLightColor(SunColour);
	Sun->SetAtmosphereSunLight(true);
	Sun->RegisterComponent();

	USkyAtmosphereComponent* Air = NewObject<USkyAtmosphereComponent>(this);
	Air->SetupAttachment(RootComponent);
	Air->RegisterComponent();

	USkyLightComponent* Sky = NewObject<USkyLightComponent>(this);
	Sky->SetMobility(EComponentMobility::Movable);
	Sky->SetupAttachment(RootComponent);
	Sky->bRealTimeCapture = true;
	Sky->SetIntensity(1.f);
	Sky->RegisterComponent();

	UExponentialHeightFogComponent* Haze = NewObject<UExponentialHeightFogComponent>(this);
	Haze->SetupAttachment(RootComponent);
	Haze->SetFogDensity(0.012f);
	Haze->SetFogHeightFalloff(0.2f);
	Haze->RegisterComponent();
	OutdoorAir = { Sun, Air, Sky, Haze };
	OpenExposure();
}

void APWZoneBuilder::OpenExposure()
{
	if (OutdoorGrade.IsValid())
	{
		return;
	}
	// The project leaves exposure fixed unless a place asks otherwise, which suits the city's own lamps and nothing
	// else: a zone under an open sky lets the picture settle to what is in front of it, within limits. It outranks
	// whatever a pack's own level set, since those were made for a project that does this by itself.
	if (APostProcessVolume* Grade = GetWorld()->SpawnActor<APostProcessVolume>(FVector::ZeroVector, FRotator::ZeroRotator))
	{
		Grade->bUnbound = true;
		Grade->Priority = 1000.f;
		FPostProcessSettings& S = Grade->Settings;
		S.bOverride_AutoExposureMinBrightness = true;
		S.AutoExposureMinBrightness = 0.f;
		S.bOverride_AutoExposureMaxBrightness = true;
		S.AutoExposureMaxBrightness = 16.f;
		S.bOverride_AutoExposureMethod = true;
		S.AutoExposureMethod = AEM_Histogram;
		S.bOverride_AutoExposureBias = true;
		S.AutoExposureBias = 0.f;
		S.bOverride_AutoExposureSpeedUp = true;
		S.AutoExposureSpeedUp = 20.f;
		S.bOverride_AutoExposureSpeedDown = true;
		S.AutoExposureSpeedDown = 20.f;
		OutdoorGrade = Grade;
	}
}

void APWZoneBuilder::SetOutdoors(bool bOutdoors)
{
	if (OutdoorGrade.IsValid())
	{
		OutdoorGrade->bEnabled = bOutdoors;
	}
	for (const TWeakObjectPtr<USceneComponent>& Part : OutdoorAir)
	{
		if (Part.IsValid() && Part->IsVisible() != bOutdoors)
		{
			Part->SetVisibility(bOutdoors);
		}
	}
}

void APWZoneBuilder::Lamp(const FVector& Where, const FLinearColor& Colour, float Strength, float Reach)
{
	UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
	Light->SetMobility(EComponentMobility::Movable);
	Light->SetupAttachment(RootComponent);
	Light->SetWorldLocation(Where);
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetIntensity(Strength);
	Light->SetLightColor(Colour);
	Light->SetAttenuationRadius(Reach);
	Light->SetCastShadows(false);
	Light->RegisterComponent();
}

// ---------------------------------------------------------------------------
// Kestrel Junction
// ---------------------------------------------------------------------------

bool APWZoneJunction::Build(const FPWZoneDef& Def)
{
	const FLinearColor Ground(0.085f, 0.085f, 0.09f);
	const FLinearColor Wall(0.16f, 0.13f, 0.12f);
	const FLinearColor Steel(0.22f, 0.24f, 0.27f);
	const FLinearColor Crate(0.33f, 0.2f, 0.1f);
	const FLinearColor Shed(0.2f, 0.11f, 0.09f);
	const FLinearColor Warm(1.f, 0.48f, 0.1f);

	// The yard: a hundred and twenty metres square, walled, with a raised platform along its west side.
	Block(FVector(0.f, 0.f, -50.f), FVector(12000.f, 12000.f, 100.f), Ground);
	for (int32 Side = 0; Side < 4; ++Side)
	{
		const bool bAlongX = Side < 2;
		const float Far = (Side % 2 ? -1.f : 1.f) * 5950.f;
		Block(bAlongX ? FVector(0.f, Far, 250.f) : FVector(Far, 0.f, 250.f), bAlongX ? FVector(12000.f, 100.f, 500.f) : FVector(100.f, 12000.f, 500.f), Wall);
	}
	Block(FVector(-5200.f, 0.f, 20.f), FVector(1100.f, 3600.f, 40.f), Steel);
	// The canopy over the platform and the posts that carry it.
	Block(FVector(-5200.f, 0.f, 470.f), FVector(1200.f, 3800.f, 30.f), Wall);
	for (const float Y : { -1700.f, -570.f, 570.f, 1700.f })
	{
		Block(FVector(-5700.f, Y, 250.f), FVector(40.f, 40.f, 420.f), Steel);
		Lamp(FVector(-5200.f, Y, 420.f), Warm, 120.f, 1100.f);
	}
	// Two rails across the yard, low enough to step over.
	for (const float Y : { -75.f, 75.f })
	{
		Block(FVector(700.f, Y, 6.f), FVector(10200.f, 14.f, 12.f), Steel, false);
	}
	// Three places a gang can hold: a goods shed, a coal stage and a turntable pit's edge, each with cover round it.
	Block(FVector(2600.f, -3600.f, 300.f), FVector(1800.f, 120.f, 600.f), Shed);
	Block(FVector(3500.f, -3000.f, 300.f), FVector(120.f, 1300.f, 600.f), Shed);
	Block(FVector(2600.f, -3050.f, 615.f), FVector(1900.f, 1300.f, 30.f), Shed, false);
	Block(FVector(3200.f, 3400.f, 90.f), FVector(1400.f, 900.f, 180.f), Steel);
	Block(FVector(3200.f, 4100.f, 260.f), FVector(1400.f, 120.f, 520.f), Wall);
	for (int32 i = 0; i < 12; ++i)
	{
		const FRotator Round(0.f, i * 30.f, 0.f);
		Block(FVector(-800.f, 3600.f, 25.f) + Round.RotateVector(FVector(620.f, 0.f, 0.f)), FVector(120.f, 330.f, 50.f), Steel);
	}
	for (const FVector& At : { FVector(1300.f, -2500.f, 0.f), FVector(2300.f, -1900.f, 0.f), FVector(1900.f, 2500.f, 0.f), FVector(4300.f, 2600.f, 0.f), FVector(-1900.f, 2800.f, 0.f),
		FVector(200.f, 2700.f, 0.f), FVector(-2200.f, -1500.f, 0.f), FVector(500.f, -700.f, 0.f), FVector(4400.f, -500.f, 0.f) })
	{
		Block(At + FVector(0.f, 0.f, 120.f), FVector(480.f, 240.f, 240.f), Crate);
		Block(At + FVector(40.f, 30.f, 340.f), FVector(240.f, 240.f, 200.f), Crate);
	}
	// A signal mast to steer by.
	Block(FVector(5200.f, 5200.f, 600.f), FVector(60.f, 60.f, 1200.f), Steel);
	Block(FVector(5200.f, 5200.f, 1230.f), FVector(160.f, 160.f, 60.f), Warm, false);
	Lamp(FVector(5200.f, 5200.f, 1300.f), Warm, 600.f, 2500.f);

	Daylight(FRotator(-38.f, 215.f, 0.f), 6.f, FLinearColor(1.f, 0.9f, 0.78f));
	Walkable(FVector(0.f, 0.f, 150.f), FVector(6000.f, 6000.f, 500.f));

	Mark(FName(TEXT("Platform")), EPWAnchorKind::Station, FVector(-5000.f, 0.f, 40.f), 0.f);
	Mark(FName(TEXT("PlatformNorth")), EPWAnchorKind::Station, FVector(-5000.f, 1300.f, 40.f), 0.f);
	Mark(FName(TEXT("PlatformSouth")), EPWAnchorKind::Station, FVector(-5000.f, -1300.f, 40.f), 0.f);
	// Three more lines out, to places that each need a pack: a stop is only stood here when its place can be opened.
	Mark(FName(TEXT("PlatformSand")), EPWAnchorKind::Station, FVector(-5000.f, 650.f, 40.f), 0.f);
	Mark(FName(TEXT("PlatformTemple")), EPWAnchorKind::Station, FVector(-5000.f, -650.f, 40.f), 0.f);
	Mark(FName(TEXT("PlatformNeon")), EPWAnchorKind::Station, FVector(-5450.f, 1650.f, 40.f), 0.f);
	Mark(FName(TEXT("Yard")), EPWAnchorKind::Recovery, FVector(-3800.f, 0.f, 0.f), 0.f);
	Mark(FName(TEXT("Stationmaster")), EPWAnchorKind::ContactSpot, FVector(-4300.f, -500.f, 0.f), 45.f, NAME_None, TEXT("Stationmaster Odile Varn"));
	Mark(FName(TEXT("BreachSergeant")), EPWAnchorKind::ContactSpot, FVector(-4300.f, 500.f, 0.f), -45.f, FName(TEXT("Breach")), TEXT("Sergeant Ilse Brandt"));
	Mark(FName(TEXT("GoodsShed")), EPWAnchorKind::GangSpot, FVector(2500.f, -2900.f, 0.f), 180.f, FName(TEXT("Scrap")), TEXT("THE GOODS SHED"));
	Mark(FName(TEXT("CoalStage")), EPWAnchorKind::GangSpot, FVector(3200.f, 2600.f, 0.f), 180.f, FName(TEXT("Gilt")), TEXT("THE COAL STAGE"));
	Mark(FName(TEXT("Turntable")), EPWAnchorKind::GangSpot, FVector(-800.f, 3600.f, 0.f), -90.f, FName(TEXT("Scrap")), TEXT("THE TURNTABLE"));
	Mark(FName(TEXT("SignalMast")), EPWAnchorKind::Landmark, FVector(5200.f, 5000.f, 0.f), 90.f, NAME_None, TEXT("The signal mast"));

	bBuilt = true;
	return true;
}

// ---------------------------------------------------------------------------
// A pack's own level as a zone
// ---------------------------------------------------------------------------

bool APWZoneMapBuilder::GroundUnder(const FVector& Near, FVector& OutFeet) const
{
	FHitResult Hit;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(PWZoneMapGround), false);
	if (GetWorld()->LineTraceSingleByChannel(Hit, Near + FVector(0.f, 0.f, 300.f), Near - FVector(0.f, 0.f, 20000.f), ECC_WorldStatic, Params))
	{
		OutFeet = Hit.ImpactPoint;
		return true;
	}
	OutFeet = Near;
	return false;
}

bool APWZoneMapBuilder::Build(const FPWZoneDef& Def)
{
	// Where the level's maker meant a player to start.
	bool bStart = Def.bHasStart;
	Arrival = Def.Start;
	ArrivalYaw = Def.StartYaw;
	for (TActorIterator<APlayerStart> It(GetWorld()); It && !bStart; ++It)
	{
		Arrival = It->GetActorLocation();
		ArrivalYaw = It->GetActorRotation().Yaw;
		bStart = true;
		break;
	}
	FVector Feet;
	if (!bStart)
	{
		// A showcase level with no start point: the middle of what stands in it, or the nearest ground to that with room for a hero.
		FBox All(ForceInit);
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			TInlineComponentArray<UStaticMeshComponent*> Meshes(*It);
			for (const UStaticMeshComponent* Mesh : Meshes)
			{
				if (Mesh->IsCollisionEnabled() && Mesh->Bounds.SphereRadius < 20000.f) { All += Mesh->Bounds.GetBox(); }
			}
		}
		const FCollisionShape Body = FCollisionShape::MakeCapsule(50.f, 110.f);
		for (int32 Try = 0; All.IsValid && !bStart && Try < 200; ++Try)
		{
			const float Out = 150.f * FMath::Sqrt(static_cast<float>(Try));
			const FVector Want = All.GetCenter() + FRotator(0.f, Try * 137.5f, 0.f).RotateVector(FVector(Out, 0.f, 0.f));
			FHitResult Hit;
			const FCollisionQueryParams Params(SCENE_QUERY_STAT(PWZoneMapStart), false);
			if (GetWorld()->LineTraceSingleByChannel(Hit, FVector(Want.X, Want.Y, All.Max.Z + 500.f), FVector(Want.X, Want.Y, All.Min.Z - 500.f), ECC_WorldStatic, Params) && Hit.ImpactNormal.Z > 0.8f
				&& !GetWorld()->OverlapBlockingTestByChannel(Hit.ImpactPoint + FVector(0.f, 0.f, 125.f), FQuat::Identity, ECC_Pawn, Body, Params))
			{
				// Open sky is not asked for, but a good deal of headroom is: not on a roof beam, not under a table.
				FHitResult Roof;
				const bool bLow = GetWorld()->LineTraceSingleByChannel(Roof, Hit.ImpactPoint + FVector(0.f, 0.f, 20.f), Hit.ImpactPoint + FVector(0.f, 0.f, 320.f), ECC_WorldStatic, Params);
				if (!bLow) { Arrival = Hit.ImpactPoint + FVector(0.f, 0.f, 10.f); ArrivalYaw = 0.f; bStart = true; }
			}
		}
	}
	if (!bStart || !GroundUnder(Arrival, Feet))
	{
		UE_LOG(LogParagonWorld, Warning, TEXT("Zone %s: the level has no start point with ground under it"), *Def.ZoneId.ToString());
		return false;
	}
	Arrival = Feet;
	Mark(FName(TEXT("Arrive")), EPWAnchorKind::Station, Arrival, ArrivalYaw);
	Walkable(Arrival, FVector(Def.Reach, Def.Reach, 6000.f));
	// A level with no sun of its own gets ours.
	bool bSun = false;
	for (TActorIterator<ADirectionalLight> It(GetWorld()); It; ++It) { bSun = true; break; }
	if (!bSun)
	{
		Daylight(FRotator(-42.f, 200.f, 0.f), 6.f, FLinearColor(1.f, 0.93f, 0.82f));
	}
	// With its own sun the level was lit for a picture that adjusts itself: one of them came out almost white without.
	OpenExposure();
	// A pack's showcase level is shipped without its lighting built; the engine says so in red on every frame.
	GAreScreenMessagesEnabled = false;
	UE_LOG(LogParagonWorld, Display, TEXT("Zone %s: level start at %s, own sun %d"), *Def.ZoneId.ToString(), *Arrival.ToCompactString(), bSun ? 1 : 0);
	bBuilt = true;
	return true;
}

bool APWZoneMapBuilder::Settle(const FPWZoneDef& Def, float Waited)
{
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	// Gang corners: ground a villain can walk to from the arrival spot, well away from it and from each other.
	TArray<FVector> Corners;
	const float Apart = FMath::Max(2200.f, Def.Reach * 0.22f);
	for (int32 Try = 0; Nav && Try < 400 && Corners.Num() < Def.AutoGangs; ++Try)
	{
		FNavLocation Spot;
		if (!Nav->GetRandomReachablePointInRadius(Arrival, Def.Reach * 0.95f, Spot))
		{
			continue;
		}
		bool bGood = FVector::Dist2D(Spot.Location, Arrival) > Apart;
		for (const FVector& Other : Corners) { bGood &= FVector::Dist2D(Spot.Location, Other) > Apart; }
		// Not on a ledge or in a crack: there has to be walkable ground a few metres every way.
		for (int32 Side = 0; bGood && Side < 4; ++Side)
		{
			FNavLocation Near;
			bGood = Nav->ProjectPointToNavigation(Spot.Location + FRotator(0.f, Side * 90.f, 0.f).RotateVector(FVector(280.f, 0.f, 0.f)), Near, FVector(80.f, 80.f, 150.f));
		}
		if (bGood) { Corners.Add(Spot.Location); }
	}
	// The walking ground of a big level takes a while: ask again, but not for ever.
	if (Corners.Num() < Def.AutoGangs && Waited < 40.f)
	{
		return false;
	}
	for (int32 i = 0; i < Corners.Num(); ++i)
	{
		const FName Tag = Def.GangTags.IsValidIndex(i) ? Def.GangTags[i] : FName(TEXT("Scrap"));
		const float Yaw = (Arrival - Corners[i]).Rotation().Yaw;
		Mark(FName(*FString::Printf(TEXT("Corner%d"), i + 1)), EPWAnchorKind::GangSpot, Corners[i], Yaw, Tag, Def.GangLabels.IsValidIndex(i) ? Def.GangLabels[i] : FString());
	}
	// The contacts stand a few steps from where heroes arrive, on ground of their own.
	const FString Names[2] = { Def.ContactName, Def.BreachName };
	for (int32 i = 0; i < 2; ++i)
	{
		if (Names[i].IsEmpty()) { continue; }
		for (int32 Try = 0; Try < 12; ++Try)
		{
			const FRotator Round(0.f, ArrivalYaw + (i == 0 ? -70.f : 70.f) + Try * 30.f, 0.f);
			const FVector Want = Arrival + Round.RotateVector(FVector(520.f + 60.f * Try, 0.f, 0.f));
			FNavLocation OnNav;
			FVector Feet;
			if (Nav && Nav->ProjectPointToNavigation(Want, OnNav, FVector(150.f, 150.f, 300.f)) && GroundUnder(OnNav.Location, Feet))
			{
				Mark(FName(i == 0 ? TEXT("Contact") : TEXT("Breach")), EPWAnchorKind::ContactSpot, Feet, (Arrival - Feet).Rotation().Yaw, i == 0 ? NAME_None : FName(TEXT("Breach")), Names[i]);
				break;
			}
		}
	}
	UE_LOG(LogParagonWorld, Display, TEXT("Zone %s: settled after %.0f s with %d of %d gang corners, %d spots in all"), *Def.ZoneId.ToString(), Waited, Corners.Num(), Def.AutoGangs, Anchors.Num());
	return true;
}

// ---------------------------------------------------------------------------
// Transit stop
// ---------------------------------------------------------------------------

APWTransitStop::APWTransitStop()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	Post = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Post"));
	Post->SetupAttachment(RootComponent);
	Post->SetStaticMesh(CubeMesh.Object);
	Post->SetRelativeLocation(FVector(0.f, 0.f, 150.f));
	Post->SetRelativeScale3D(FVector(0.14f, 0.14f, 3.f));
	Post->SetCollisionProfileName(TEXT("BlockAll"));
	Post->SetCanEverAffectNavigation(false);
	Sign = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Sign"));
	Sign->SetupAttachment(RootComponent);
	Sign->SetStaticMesh(CubeMesh.Object);
	Sign->SetRelativeLocation(FVector(0.f, 0.f, 330.f));
	Sign->SetRelativeScale3D(FVector(0.1f, 1.2f, 0.5f));
	Sign->SetCollisionProfileName(TEXT("NoCollision"));
	UPointLightComponent* Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(RootComponent);
	Glow->SetRelativeLocation(FVector(60.f, 0.f, 330.f));
	Glow->SetIntensityUnits(ELightUnits::Candelas);
	Glow->SetIntensity(90.f);
	Glow->SetLightColor(FLinearColor(1.f, 0.48f, 0.1f));
	Glow->SetAttenuationRadius(700.f);
	Glow->SetCastShadows(false);
}

void APWTransitStop::Setup(FName InAnchor, FName InToZone, FName InToAnchor)
{
	AnchorId = InAnchor;
	ToZone = InToZone;
	ToAnchor = InToAnchor;
	UMaterialInterface* Plain = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (UMaterialInstanceDynamic* Paint = Post->CreateDynamicMaterialInstance(0, Plain))
	{
		Paint->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.05f, 0.04f, 0.05f));
	}
	if (UMaterialInstanceDynamic* Paint = Sign->CreateDynamicMaterialInstance(0, Plain))
	{
		Paint->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.48f, 0.1f));
	}
}

bool APWTransitStop::IsInRange(const AActor* Player) const
{
	return Player && FVector::DistSquared2D(Player->GetActorLocation(), GetActorLocation()) < FMath::Square(320.f)
		&& FMath::Abs(Player->GetActorLocation().Z - GetActorLocation().Z) < 400.f;
}

FString APWTransitStop::GetDestinationName() const
{
	const FPWZoneDef* Def = UPWZoneSubsystem::Find(ToZone);
	return Def ? Def->DisplayName : FString(TEXT("the end of the line"));
}
