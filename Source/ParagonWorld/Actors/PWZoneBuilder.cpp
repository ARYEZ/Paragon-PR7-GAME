#include "Actors/PWZoneBuilder.h"
#include "AI/NavigationSystemBase.h"
#include "Components/BrushComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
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
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeMesh(TEXT("/Engine/BasicShapes/Cone.Cone"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> BallMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	Cube = CubeMesh.Object;
	Plain = PlainMaterial.Object;
	Cylinder = CylinderMesh.Object;
	Cone = ConeMesh.Object;
	Ball = BallMesh.Object;
}

bool APWZoneBuilder::Build(const FPWZoneDef& Def)
{
	bBuilt = true;
	return true;
}

UStaticMeshComponent* APWZoneBuilder::Block(const FVector& Centre, const FVector& Size, const FLinearColor& Colour, bool bSolid)
{
	return Piece(Cube, Centre, Size, FRotator::ZeroRotator, Colour, EPWSurface::Plain, bSolid);
}

UStaticMeshComponent* APWZoneBuilder::Box(const FVector& Centre, const FVector& Size, const FLinearColor& Colour, EPWSurface Kind, bool bSolid, float Glow)
{
	return Piece(Cube, Centre, Size, FRotator::ZeroRotator, Colour, Kind, bSolid, Glow);
}

UStaticMeshComponent* APWZoneBuilder::Piece(UStaticMesh* Shape, const FVector& Centre, const FVector& Size, const FRotator& Turn, const FLinearColor& Colour, EPWSurface Kind, bool bSolid, float Glow)
{
	UStaticMeshComponent* Part = Shape ? NewObject<UStaticMeshComponent>(this) : nullptr;
	if (!Part)
	{
		return nullptr;
	}
	Part->SetStaticMesh(Shape);
	Part->SetMobility(EComponentMobility::Movable);
	Part->SetupAttachment(RootComponent);
	Part->SetWorldLocationAndRotation(Centre, Turn);
	Part->SetWorldScale3D(Size / 100.f);
	Part->SetCollisionProfileName(bSolid ? TEXT("BlockAll") : TEXT("NoCollision"));
	Part->SetCanEverAffectNavigation(bSolid);
	// A lit pane or a lamp's globe throws no shadow of its own.
	Part->SetCastShadow(Glow <= 0.f);
	Part->RegisterComponent();
	Paint(Part, Colour, Kind, Glow);
	++Pieces;
	return Part;
}

void APWZoneBuilder::Row(UStaticMesh* Shape, const FVector& First, const FVector& Step, int32 Count, const FVector& Size, const FLinearColor& Colour, EPWSurface Kind)
{
	UInstancedStaticMeshComponent* Many = Shape ? NewObject<UInstancedStaticMeshComponent>(this) : nullptr;
	if (!Many)
	{
		return;
	}
	Many->SetStaticMesh(Shape);
	Many->SetMobility(EComponentMobility::Movable);
	Many->SetupAttachment(RootComponent);
	Many->SetCollisionProfileName(TEXT("NoCollision"));
	Many->SetCanEverAffectNavigation(false);
	Many->RegisterComponent();
	for (int32 i = 0; i < Count; ++i)
	{
		Many->AddInstance(FTransform(FRotator::ZeroRotator, First + Step * i, Size / 100.f), true);
	}
	Paint(Many, Colour, Kind, 0.f);
	++Pieces;
}

void APWZoneBuilder::Paint(UPrimitiveComponent* Part, const FLinearColor& Colour, EPWSurface Kind, float Glow)
{
	UMaterialInstanceDynamic* Coat = Part ? Part->CreateDynamicMaterialInstance(0, Surface ? Surface.Get() : Plain.Get()) : nullptr;
	if (!Coat)
	{
		return;
	}
	Coat->SetVectorParameterValue(TEXT("Color"), Colour);
	if (Surface)
	{
		Coat->SetScalarParameterValue(TEXT("Kind"), static_cast<float>(Kind));
		Coat->SetScalarParameterValue(TEXT("Metal"), Kind == EPWSurface::Steel ? 0.85f : (Kind == EPWSurface::Sheet ? 0.6f : 0.f));
		Coat->SetScalarParameterValue(TEXT("Glow"), Glow);
	}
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
	Surface = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/PW/Zones/M_PW_ZoneSurface.M_PW_ZoneSurface"));
	const FLinearColor Ballast(0.085f, 0.08f, 0.076f);
	const FLinearColor Concrete(0.36f, 0.35f, 0.33f);
	const FLinearColor Brick(0.3f, 0.115f, 0.075f);
	const FLinearColor PaleBrick(0.42f, 0.33f, 0.24f);
	const FLinearColor Iron(0.035f, 0.07f, 0.065f);
	const FLinearColor Sheet(0.3f, 0.32f, 0.33f);
	const FLinearColor Timber(0.2f, 0.13f, 0.08f);
	const FLinearColor Cream(0.55f, 0.47f, 0.34f);
	const FLinearColor Crate(0.19f, 0.115f, 0.06f);
	const FLinearColor Shed(0.24f, 0.1f, 0.07f);
	const FLinearColor Warm(1.f, 0.48f, 0.1f);
	const FRotator Flat = FRotator::ZeroRotator;

	// The yard: a hundred and twenty metres square of ballast, walled in brick, with open ground far beyond it so
	// the horizon is never the edge of a box.
	Box(FVector(0.f, 0.f, -50.f), FVector(12000.f, 12000.f, 100.f), Ballast, EPWSurface::Gravel);
	Box(FVector(0.f, 0.f, -60.f), FVector(160000.f, 160000.f, 100.f), FLinearColor(0.1f, 0.095f, 0.08f), EPWSurface::Plain);
	// North, south and west walls whole; the east wall in four lengths, with a gateway for each track.
	Box(FVector(0.f, 5950.f, 250.f), FVector(12000.f, 100.f, 500.f), Brick, EPWSurface::Brick);
	Box(FVector(0.f, -5950.f, 250.f), FVector(12000.f, 100.f, 500.f), Brick, EPWSurface::Brick);
	Box(FVector(-5950.f, 0.f, 250.f), FVector(100.f, 12000.f, 500.f), Brick, EPWSurface::Brick);
	for (const FVector2D& Length : { FVector2D(-6000.f, -1400.f), FVector2D(-800.f, -300.f), FVector2D(300.f, 800.f), FVector2D(1400.f, 6000.f) })
	{
		Box(FVector(5950.f, (Length.X + Length.Y) * 0.5f, 250.f), FVector(100.f, Length.Y - Length.X, 500.f), Brick, EPWSurface::Brick);
	}
	for (const float Y : { -1100.f, 0.f, 1100.f })
	{
		// Plate gates, shut: the line goes on, the yard does not.
		Box(FVector(5950.f, Y, 230.f), FVector(50.f, 600.f, 460.f), Iron, EPWSurface::Steel);
		for (const float Side : { -1.f, 1.f })
		{
			Box(FVector(5950.f, Y + Side * 330.f, 290.f), FVector(150.f, 80.f, 580.f), Brick, EPWSurface::Brick);
			Box(FVector(5950.f, Y + Side * 330.f, 590.f), FVector(180.f, 110.f, 20.f), Concrete, EPWSurface::Slabs, false);
		}
	}
	// Coping stones along the wall tops and a pier every ten metres.
	for (const float Far : { -5950.f, 5950.f })
	{
		Box(FVector(0.f, Far, 510.f), FVector(12040.f, 140.f, 20.f), Concrete, EPWSurface::Slabs, false);
		Box(FVector(Far, 0.f, 510.f), FVector(140.f, 12040.f, 20.f), Concrete, EPWSurface::Slabs, false);
		const float In = Far > 0.f ? -65.f : 65.f;
		Row(Cube, FVector(-5500.f, Far + In, 250.f), FVector(1000.f, 0.f, 0.f), 12, FVector(90.f, 40.f, 500.f), Brick, EPWSurface::Brick);
		if (Far < 0.f)
		{
			Row(Cube, FVector(Far + In, -5500.f, 250.f), FVector(0.f, 1000.f, 0.f), 12, FVector(40.f, 90.f, 500.f), Brick, EPWSurface::Brick);
		}
	}

	// The platform along the west side, its edge marked, and a concrete apron in front of it.
	Box(FVector(-5200.f, 0.f, 20.f), FVector(1100.f, 3600.f, 40.f), Concrete, EPWSurface::Slabs);
	Box(FVector(-4690.f, 0.f, 40.5f), FVector(40.f, 3600.f, 1.f), FLinearColor(0.7f, 0.55f, 0.12f), EPWSurface::Plain, false);
	Box(FVector(-3850.f, 0.f, 1.f), FVector(1600.f, 4200.f, 2.f), FLinearColor(0.3f, 0.29f, 0.27f), EPWSurface::Slabs, false);
	// The station building against the wall: pale brick, lit windows, doors.
	Box(FVector(-5830.f, 0.f, 240.f), FVector(140.f, 3400.f, 400.f), PaleBrick, EPWSurface::Brick);
	Box(FVector(-5830.f, 0.f, 62.f), FVector(150.f, 3410.f, 44.f), FLinearColor(0.1f, 0.085f, 0.08f), EPWSurface::Brick, false);
	for (const float Y : { -1350.f, -950.f, -200.f, 200.f, 950.f, 1350.f })
	{
		Box(FVector(-5757.f, Y, 260.f), FVector(6.f, 150.f, 170.f), FLinearColor(1.f, 0.72f, 0.36f), EPWSurface::Plain, false, 5.f);
		Box(FVector(-5754.f, Y, 260.f), FVector(8.f, 8.f, 170.f), Iron, EPWSurface::Plain, false);
		Box(FVector(-5754.f, Y, 260.f), FVector(8.f, 150.f, 8.f), Iron, EPWSurface::Plain, false);
		Box(FVector(-5750.f, Y, 168.f), FVector(22.f, 176.f, 10.f), Concrete, EPWSurface::Slabs, false);
		Box(FVector(-5750.f, Y, 352.f), FVector(22.f, 176.f, 14.f), Concrete, EPWSurface::Slabs, false);
	}
	for (const float Y : { -1150.f, 0.f, 1150.f })
	{
		Box(FVector(-5756.f, Y, 150.f), FVector(8.f, 120.f, 220.f), Iron, EPWSurface::Planks, false);
		Box(FVector(-5752.f, Y, 268.f), FVector(20.f, 150.f, 14.f), Concrete, EPWSurface::Slabs, false);
	}
	// The canopy: sheet roof on iron beams and posts, a timber fascia round its edge, lamps under it.
	Box(FVector(-5180.f, 0.f, 470.f), FVector(1260.f, 3900.f, 14.f), Sheet, EPWSurface::Sheet, false);
	Box(FVector(-4555.f, 0.f, 452.f), FVector(18.f, 3900.f, 70.f), Cream, EPWSurface::Planks, false);
	for (const float Side : { -1.f, 1.f })
	{
		Box(FVector(-5180.f, Side * 1950.f, 452.f), FVector(1260.f, 18.f, 70.f), Cream, EPWSurface::Planks, false);
	}
	for (const float Y : { -1700.f, -570.f, 570.f, 1700.f })
	{
		Box(FVector(-5700.f, Y, 250.f), FVector(40.f, 40.f, 420.f), Iron, EPWSurface::Steel);
		Lamp(FVector(-5200.f, Y, 400.f), Warm, 120.f, 1100.f);
		Piece(Ball, FVector(-5200.f, Y, 425.f), FVector(30.f, 30.f, 30.f), Flat, FLinearColor(1.f, 0.75f, 0.4f), EPWSurface::Plain, false, 12.f);
		Box(FVector(-5200.f, Y, 450.f), FVector(4.f, 4.f, 26.f), Iron, EPWSurface::Plain, false);
	}
	for (const float Y : { -1900.f, -975.f, -325.f, 325.f, 975.f, 1900.f })
	{
		Box(FVector(-4640.f, Y, 250.f), FVector(26.f, 26.f, 420.f), Iron, EPWSurface::Steel);
		Box(FVector(-4640.f, Y, 48.f), FVector(44.f, 44.f, 16.f), Iron, EPWSurface::Steel, false);
		Box(FVector(-5180.f, Y, 448.f), FVector(1240.f, 14.f, 30.f), Iron, EPWSurface::Steel, false);
	}
	if (UTextRenderComponent* Name = NewObject<UTextRenderComponent>(this))
	{
		Name->SetupAttachment(RootComponent);
		Name->SetWorldLocation(FVector(-4544.f, 0.f, 452.f));
		Name->SetHorizontalAlignment(EHTA_Center);
		Name->SetVerticalAlignment(EVRTA_TextCenter);
		Name->SetWorldSize(58.f);
		Name->SetTextRenderColor(FColor(28, 24, 20));
		Name->SetText(FText::FromString(Def.DisplayName.ToUpper()));
		Name->RegisterComponent();
	}
	// Benches under the canopy, when our own props are there.
	if (UStaticMesh* Bench = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/PW/Props/SM_PropBench.SM_PropBench")))
	{
		for (const float Y : { -1135.f, 1135.f })
		{
			UStaticMeshComponent* Seat = NewObject<UStaticMeshComponent>(this);
			Seat->SetStaticMesh(Bench);
			Seat->SetMobility(EComponentMobility::Movable);
			Seat->SetupAttachment(RootComponent);
			Seat->SetWorldLocationAndRotation(FVector(-5690.f, Y, 40.f), FRotator(0.f, 0.f, 0.f));
			Seat->SetCollisionProfileName(TEXT("BlockAll"));
			Seat->SetCanEverAffectNavigation(false);
			Seat->RegisterComponent();
			if (UMaterialInstanceDynamic* Coat = Seat->CreateAndSetMaterialInstanceDynamic(0))
			{
				Coat->SetVectorParameterValue(TEXT("Color"), Timber);
				Coat->SetScalarParameterValue(TEXT("Rough"), 0.7f);
			}
			++Pieces;
		}
	}

	// Three tracks: the main line to the platform's end and a siding either side, each with wagons standing on it.
	Track(0.f, -4350.f, 5920.f);
	Track(-1100.f, -1700.f, 5920.f);
	Track(1100.f, -2600.f, 5920.f);
	Wagon(FVector(3650.f, -1100.f, 0.f), 0, FLinearColor(0.28f, 0.08f, 0.05f));
	Wagon(FVector(2700.f, -1100.f, 0.f), 0, FLinearColor(0.1f, 0.14f, 0.1f));
	Wagon(FVector(600.f, -1100.f, 0.f), 1, Timber);
	Wagon(FVector(2900.f, 1100.f, 0.f), 2, FLinearColor(0.05f, 0.05f, 0.055f));
	Wagon(FVector(-800.f, 1100.f, 0.f), 1, Timber);
	// A signal gantry over all three, near the gates.
	for (const float Side : { -1.f, 1.f })
	{
		Box(FVector(4700.f, Side * 1650.f, 320.f), FVector(30.f, 30.f, 640.f), Iron, EPWSurface::Steel);
	}
	Box(FVector(4700.f, 0.f, 640.f), FVector(30.f, 3330.f, 30.f), Iron, EPWSurface::Steel, false);
	Box(FVector(4700.f, 0.f, 600.f), FVector(8.f, 3300.f, 8.f), Iron, EPWSurface::Steel, false);
	for (const float Y : { -1100.f, 0.f, 1100.f })
	{
		Box(FVector(4700.f, Y, 720.f), FVector(22.f, 44.f, 120.f), FLinearColor(0.02f, 0.02f, 0.02f), EPWSurface::Plain, false);
		const bool bClear = Y == 0.f;
		Piece(Ball, FVector(4687.f, Y, 750.f), FVector(22.f, 22.f, 22.f), Flat, bClear ? FLinearColor(0.05f, 0.03f, 0.03f) : FLinearColor(1.f, 0.05f, 0.03f), EPWSurface::Plain, false, bClear ? 0.f : 14.f);
		Piece(Ball, FVector(4687.f, Y, 695.f), FVector(22.f, 22.f, 22.f), Flat, bClear ? FLinearColor(0.1f, 1.f, 0.3f) : FLinearColor(0.03f, 0.05f, 0.03f), EPWSurface::Plain, false, bClear ? 14.f : 0.f);
	}

	// Three places a gang can hold. The goods shed: two timber walls, a sheet roof on posts, a concrete floor.
	Box(FVector(2600.f, -3600.f, 300.f), FVector(1800.f, 120.f, 600.f), Shed, EPWSurface::Planks);
	Box(FVector(3500.f, -3000.f, 300.f), FVector(120.f, 1300.f, 600.f), Shed, EPWSurface::Planks);
	Box(FVector(2600.f, -3050.f, 615.f), FVector(2000.f, 1400.f, 16.f), Sheet, EPWSurface::Sheet, false);
	Box(FVector(2600.f, -3050.f, 1.f), FVector(1900.f, 1300.f, 2.f), Concrete, EPWSurface::Slabs, false);
	for (const FVector& Prop : { FVector(1720.f, -2440.f, 300.f), FVector(2600.f, -2440.f, 300.f), FVector(3480.f, -2440.f, 300.f), FVector(1720.f, -3540.f, 300.f) })
	{
		Box(Prop, FVector(30.f, 30.f, 600.f), Iron, EPWSurface::Steel);
	}
	Box(FVector(2600.f, -2440.f, 590.f), FVector(1800.f, 24.f, 40.f), Iron, EPWSurface::Steel, false);
	// The coal stage: a brick bank with a timber deck, a fence behind and coal heaped against it.
	Box(FVector(3200.f, 3400.f, 90.f), FVector(1400.f, 900.f, 180.f), FLinearColor(0.12f, 0.09f, 0.085f), EPWSurface::Brick);
	Box(FVector(3200.f, 3400.f, 181.f), FVector(1400.f, 900.f, 3.f), Timber, EPWSurface::Planks, false);
	Box(FVector(3200.f, 4100.f, 260.f), FVector(1400.f, 120.f, 520.f), Shed, EPWSurface::Planks);
	for (const FVector& Heap : { FVector(2750.f, 3800.f, 215.f), FVector(3250.f, 3830.f, 240.f), FVector(3680.f, 3790.f, 205.f), FVector(2300.f, 3750.f, 30.f), FVector(4150.f, 3850.f, 40.f) })
	{
		Piece(Cube, Heap, FVector(330.f, 300.f, 190.f), FRotator(22.f, Heap.X * 0.3f, 31.f), FLinearColor(0.012f, 0.012f, 0.014f), EPWSurface::Gravel);
	}
	// The turntable: a ring of kerb stones round a pit floor, with a deck and its rails across the middle.
	Piece(Cylinder, FVector(-800.f, 3600.f, 0.6f), FVector(1240.f, 1240.f, 1.2f), Flat, FLinearColor(0.2f, 0.195f, 0.185f), EPWSurface::Slabs, false);
	for (int32 i = 0; i < 12; ++i)
	{
		const FRotator Round(0.f, i * 30.f, 0.f);
		Piece(Cube, FVector(-800.f, 3600.f, 25.f) + Round.RotateVector(FVector(620.f, 0.f, 0.f)), FVector(120.f, 330.f, 50.f), Round, Concrete, EPWSurface::Slabs);
	}
	Box(FVector(-800.f, 3600.f, 3.f), FVector(1120.f, 260.f, 4.f), Timber, EPWSurface::Planks, false);
	for (const float Side : { -75.f, 75.f })
	{
		Box(FVector(-800.f, 3600.f + Side, 11.f), FVector(1120.f, 8.f, 12.f), FLinearColor(0.17f, 0.16f, 0.15f), EPWSurface::Steel, false);
	}
	// Crates for cover, banded in iron.
	int32 Nth = 0;
	for (const FVector& At : { FVector(1300.f, -2500.f, 0.f), FVector(2300.f, -1900.f, 0.f), FVector(1900.f, 2500.f, 0.f), FVector(4300.f, 2600.f, 0.f), FVector(-1900.f, 2800.f, 0.f),
		FVector(200.f, 2700.f, 0.f), FVector(-2200.f, -1500.f, 0.f), FVector(500.f, -700.f, 0.f), FVector(4400.f, -500.f, 0.f) })
	{
		const FLinearColor Wood = Crate * (0.8f + 0.1f * (Nth++ % 4));
		Box(At + FVector(0.f, 0.f, 120.f), FVector(480.f, 240.f, 240.f), Wood, EPWSurface::Planks);
		Box(At + FVector(40.f, 30.f, 340.f), FVector(240.f, 240.f, 200.f), Wood * 0.85f, EPWSurface::Planks);
		for (const float Band : { -170.f, 170.f })
		{
			Box(At + FVector(Band, 0.f, 120.f), FVector(14.f, 246.f, 246.f), Iron, EPWSurface::Steel, false);
		}
	}
	// A water tower in the north-west corner and a signal box in the south-west.
	for (const FVector2D& Leg : { FVector2D(-170.f, -170.f), FVector2D(170.f, -170.f), FVector2D(-170.f, 170.f), FVector2D(170.f, 170.f) })
	{
		Box(FVector(-3400.f + Leg.X, 4700.f + Leg.Y, 260.f), FVector(26.f, 26.f, 520.f), Iron, EPWSurface::Steel);
	}
	Box(FVector(-3400.f, 4700.f, 300.f), FVector(380.f, 14.f, 14.f), Iron, EPWSurface::Steel, false);
	Box(FVector(-3400.f, 4700.f, 300.f), FVector(14.f, 380.f, 14.f), Iron, EPWSurface::Steel, false);
	Piece(Cylinder, FVector(-3400.f, 4700.f, 670.f), FVector(470.f, 470.f, 300.f), Flat, Timber, EPWSurface::Planks, false);
	Piece(Cylinder, FVector(-3400.f, 4700.f, 600.f), FVector(480.f, 480.f, 14.f), Flat, Iron, EPWSurface::Steel, false);
	Piece(Cylinder, FVector(-3400.f, 4700.f, 760.f), FVector(480.f, 480.f, 14.f), Flat, Iron, EPWSurface::Steel, false);
	Piece(Cone, FVector(-3400.f, 4700.f, 880.f), FVector(520.f, 520.f, 120.f), Flat, FLinearColor(0.12f, 0.13f, 0.15f), EPWSurface::Slates, false);
	Box(FVector(-2600.f, -4800.f, 130.f), FVector(520.f, 360.f, 260.f), Brick, EPWSurface::Brick);
	Box(FVector(-2600.f, -4800.f, 360.f), FVector(560.f, 400.f, 200.f), Cream, EPWSurface::Planks);
	Box(FVector(-2600.f, -4599.f, 375.f), FVector(460.f, 6.f, 100.f), FLinearColor(1.f, 0.72f, 0.36f), EPWSurface::Plain, false, 4.f);
	Box(FVector(-2600.f, -4800.f, 470.f), FVector(660.f, 500.f, 20.f), FLinearColor(0.12f, 0.13f, 0.15f), EPWSurface::Slates, false);
	// Lamps about the yard, and the signal mast to steer by.
	for (const FVector& Foot : { FVector(-3200.f, -2600.f, 0.f), FVector(-3200.f, 2600.f, 0.f), FVector(-600.f, -4300.f, 0.f), FVector(700.f, 4800.f, 0.f), FVector(1700.f, -620.f, 0.f),
		FVector(1700.f, 620.f, 0.f), FVector(4900.f, -3300.f, 0.f), FVector(4900.f, 3900.f, 0.f) })
	{
		YardLamp(Foot);
	}
	Box(FVector(5200.f, 5200.f, 600.f), FVector(50.f, 50.f, 1200.f), Iron, EPWSurface::Steel);
	Box(FVector(5200.f, 5200.f, 40.f), FVector(160.f, 160.f, 80.f), Concrete, EPWSurface::Slabs);
	Box(FVector(5200.f, 5200.f, 1230.f), FVector(160.f, 160.f, 60.f), Warm, EPWSurface::Plain, false, 8.f);
	Lamp(FVector(5200.f, 5200.f, 1300.f), Warm, 600.f, 2500.f);
	Backdrop();

	Daylight(FRotator(-27.f, 215.f, 0.f), 5.5f, FLinearColor(1.f, 0.86f, 0.7f));
	Walkable(FVector(0.f, 0.f, 150.f), FVector(6000.f, 6000.f, 500.f));

	Mark(FName(TEXT("Platform")), EPWAnchorKind::Station, FVector(-5000.f, 0.f, 40.f), 0.f);
	Mark(FName(TEXT("PlatformNorth")), EPWAnchorKind::Station, FVector(-5000.f, 1300.f, 40.f), 0.f);
	Mark(FName(TEXT("PlatformSouth")), EPWAnchorKind::Station, FVector(-5000.f, -1300.f, 40.f), 0.f);
	// Three more lines out, to places that each need a pack: a stop is only stood here when its place can be opened.
	Mark(FName(TEXT("PlatformSand")), EPWAnchorKind::Station, FVector(-5000.f, 650.f, 40.f), 0.f);
	Mark(FName(TEXT("PlatformTemple")), EPWAnchorKind::Station, FVector(-5000.f, -650.f, 40.f), 0.f);
	Mark(FName(TEXT("PlatformNeon")), EPWAnchorKind::Station, FVector(-5450.f, 1650.f, 40.f), 0.f);
	Mark(FName(TEXT("PlatformSpire")), EPWAnchorKind::Station, FVector(-5450.f, -1650.f, 40.f), 0.f);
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

void APWZoneJunction::Track(float Y, float FromX, float ToX)
{
	const float Length = ToX - FromX;
	const float Mid = (FromX + ToX) * 0.5f;
	// A bed of lighter stone, sleepers every sixty-five centimetres, two rails, and a buffer stop where it ends.
	Box(FVector(Mid, Y, 1.5f), FVector(Length + 80.f, 330.f, 3.f), FLinearColor(0.125f, 0.118f, 0.11f), EPWSurface::Gravel, false);
	Row(Cube, FVector(FromX + 30.f, Y, 6.f), FVector(65.f, 0.f, 0.f), FMath::FloorToInt32((Length - 60.f) / 65.f) + 1, FVector(24.f, 250.f, 10.f), FLinearColor(0.075f, 0.055f, 0.045f), EPWSurface::Planks);
	for (const float Side : { -75.f, 75.f })
	{
		Box(FVector(Mid, Y + Side, 17.f), FVector(Length, 8.f, 14.f), FLinearColor(0.17f, 0.16f, 0.15f), EPWSurface::Steel, false);
	}
	Box(FVector(FromX - 20.f, Y, 95.f), FVector(30.f, 230.f, 36.f), FLinearColor(0.5f, 0.05f, 0.035f), EPWSurface::Plain);
	for (const float Side : { -75.f, 75.f })
	{
		Box(FVector(FromX - 20.f, Y + Side, 45.f), FVector(20.f, 16.f, 90.f), FLinearColor(0.04f, 0.04f, 0.045f), EPWSurface::Steel, false);
		Piece(Cube, FVector(FromX + 40.f, Y + Side, 50.f), FVector(150.f, 12.f, 12.f), FRotator(38.f, 0.f, 0.f), FLinearColor(0.04f, 0.04f, 0.045f), EPWSurface::Steel, false);
	}
}

void APWZoneJunction::Wagon(const FVector& At, int32 Sort, const FLinearColor& Colour)
{
	const FLinearColor Under(0.03f, 0.03f, 0.033f);
	Box(At + FVector(0.f, 0.f, 78.f), FVector(820.f, 230.f, 24.f), Under, EPWSurface::Steel, false);
	for (const float Along : { -270.f, 270.f })
	{
		for (const float Side : { -75.f, 75.f })
		{
			Piece(Cylinder, At + FVector(Along, Side, 70.f), FVector(92.f, 92.f, 12.f), FRotator(0.f, 0.f, 90.f), Under, EPWSurface::Steel, false);
		}
		Piece(Cylinder, At + FVector(Along, 0.f, 70.f), FVector(14.f, 14.f, 150.f), FRotator(0.f, 0.f, 90.f), Under, EPWSurface::Steel, false);
		Piece(Cylinder, At + FVector(Along < 0.f ? -425.f : 425.f, -85.f, 86.f), FVector(30.f, 30.f, 30.f), FRotator(90.f, 0.f, 0.f), Under, EPWSurface::Steel, false);
		Piece(Cylinder, At + FVector(Along < 0.f ? -425.f : 425.f, 85.f, 86.f), FVector(30.f, 30.f, 30.f), FRotator(90.f, 0.f, 0.f), Under, EPWSurface::Steel, false);
	}
	if (Sort == 0)
	{
		// A box van: plank sides, a door picked out, a curved-looking sheet roof.
		Box(At + FVector(0.f, 0.f, 205.f), FVector(780.f, 250.f, 230.f), Colour, EPWSurface::Planks);
		Box(At + FVector(0.f, 0.f, 205.f), FVector(170.f, 258.f, 200.f), Colour * 0.8f, EPWSurface::Planks, false);
		Box(At + FVector(0.f, 0.f, 327.f), FVector(820.f, 270.f, 14.f), FLinearColor(0.2f, 0.2f, 0.21f), EPWSurface::Sheet, false);
		Box(At + FVector(0.f, 0.f, 338.f), FVector(820.f, 150.f, 10.f), FLinearColor(0.2f, 0.2f, 0.21f), EPWSurface::Sheet, false);
	}
	else if (Sort == 1)
	{
		// A flat wagon with a load roped down on it.
		Box(At + FVector(0.f, 0.f, 100.f), FVector(800.f, 250.f, 20.f), Colour, EPWSurface::Planks);
		Box(At + FVector(-180.f, 0.f, 190.f), FVector(300.f, 200.f, 160.f), FLinearColor(0.2f, 0.125f, 0.07f), EPWSurface::Planks);
		Box(At + FVector(170.f, 10.f, 170.f), FVector(240.f, 190.f, 120.f), FLinearColor(0.25f, 0.27f, 0.2f), EPWSurface::Sheet);
	}
	else
	{
		// A tank wagon.
		Piece(Cylinder, At + FVector(0.f, 0.f, 200.f), FVector(210.f, 210.f, 700.f), FRotator(90.f, 0.f, 0.f), Colour, EPWSurface::Steel);
		Piece(Cylinder, At + FVector(0.f, 0.f, 312.f), FVector(60.f, 60.f, 30.f), FRotator::ZeroRotator, Colour, EPWSurface::Steel, false);
		for (const float Along : { -250.f, 250.f })
		{
			Box(At + FVector(Along, 0.f, 105.f), FVector(40.f, 200.f, 40.f), Under, EPWSurface::Steel, false);
		}
	}
}

void APWZoneJunction::YardLamp(const FVector& Foot)
{
	const FLinearColor Iron(0.035f, 0.07f, 0.065f);
	Box(Foot + FVector(0.f, 0.f, 280.f), FVector(14.f, 14.f, 560.f), Iron, EPWSurface::Steel);
	Box(Foot + FVector(0.f, 0.f, 20.f), FVector(34.f, 34.f, 40.f), Iron, EPWSurface::Steel, false);
	Box(Foot + FVector(35.f, 0.f, 556.f), FVector(90.f, 8.f, 8.f), Iron, EPWSurface::Steel, false);
	Box(Foot + FVector(70.f, 0.f, 540.f), FVector(50.f, 26.f, 12.f), Iron, EPWSurface::Plain, false);
	Box(Foot + FVector(70.f, 0.f, 532.f), FVector(40.f, 18.f, 4.f), FLinearColor(1.f, 0.7f, 0.35f), EPWSurface::Plain, false, 14.f);
	Lamp(Foot + FVector(70.f, 0.f, 500.f), FLinearColor(1.f, 0.6f, 0.25f), 260.f, 1500.f);
}

void APWZoneJunction::Backdrop()
{
	// The town the yard belongs to: warehouses and works beyond the walls, the same every time, and nothing a
	// villain can path to.
	FRandomStream Dice(4127);
	const FLinearColor Bricks[3] = { FLinearColor(0.2f, 0.09f, 0.065f), FLinearColor(0.13f, 0.1f, 0.09f), FLinearColor(0.27f, 0.2f, 0.15f) };
	for (int32 Side = 0; Side < 4; ++Side)
	{
		float Along = -9000.f;
		while (Along < 9000.f)
		{
			const float Wide = Dice.FRandRange(1500.f, 3400.f);
			const float Deep = Dice.FRandRange(1300.f, 2600.f);
			const float High = Dice.FRandRange(800.f, 2300.f);
			const float Out = 6100.f + Dice.FRandRange(500.f, 2600.f) + Deep * 0.5f;
			const FVector Spot = FRotator(0.f, Side * 90.f, 0.f).RotateVector(FVector(Out, Along + Wide * 0.5f, 0.f));
			const FVector Size = Side % 2 ? FVector(Wide, Deep, High) : FVector(Deep, Wide, High);
			const FLinearColor Tone = Bricks[Dice.RandRange(0, 2)];
			Box(Spot + FVector(0.f, 0.f, High * 0.5f - 10.f), Size, Tone, EPWSurface::Windows);
			Box(Spot + FVector(0.f, 0.f, High - 10.f + 12.f), Size + FVector(60.f, 60.f, -High + 24.f), FLinearColor(0.1f, 0.105f, 0.12f), Dice.FRand() < 0.5f ? EPWSurface::Slates : EPWSurface::Sheet, false);
			if (Dice.FRand() < 0.45f)
			{
				// A second, lower range against it.
				const FVector Lean = Side % 2 ? FVector(Wide * 0.6f, Deep * 0.8f, High * 0.55f) : FVector(Deep * 0.8f, Wide * 0.6f, High * 0.55f);
				Box(Spot + FRotator(0.f, Side * 90.f, 0.f).RotateVector(FVector(-Deep * 0.7f, 0.f, 0.f)) + FVector(0.f, 0.f, Lean.Z * 0.5f - 10.f), Lean, Bricks[Dice.RandRange(0, 2)], EPWSurface::Brick);
			}
			Along += Wide + Dice.FRandRange(150.f, 900.f);
		}
	}
	for (const FVector& Stack : { FVector(9800.f, -7400.f, 0.f), FVector(-9300.f, 9900.f, 0.f), FVector(11800.f, 6400.f, 0.f) })
	{
		Piece(Cylinder, Stack + FVector(0.f, 0.f, 2090.f), FVector(300.f, 300.f, 4200.f), FRotator::ZeroRotator, FLinearColor(0.2f, 0.09f, 0.065f), EPWSurface::Brick);
		Piece(Cylinder, Stack + FVector(0.f, 0.f, 4210.f), FVector(340.f, 340.f, 60.f), FRotator::ZeroRotator, FLinearColor(0.08f, 0.07f, 0.065f), EPWSurface::Brick, false);
	}
	Piece(Cylinder, FVector(-10500.f, -10200.f, 890.f), FVector(3200.f, 3200.f, 1800.f), FRotator::ZeroRotator, FLinearColor(0.16f, 0.2f, 0.19f), EPWSurface::Steel);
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

bool APWZoneMapBuilder::StartAmongDetail()
{
	// A city with a far backdrop: towers kilometres off put the middle of everything in empty air. The streets are
	// where the small things are (benches, fences, crates), so look where those stand thickest.
	const float Cell = 4000.f;
	TMap<FIntPoint, TArray<FVector>> Cells;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		TInlineComponentArray<UStaticMeshComponent*> Meshes(*It);
		for (const UStaticMeshComponent* Mesh : Meshes)
		{
			if (Mesh->IsCollisionEnabled() && Mesh->Bounds.SphereRadius < 1500.f)
			{
				const FVector At = Mesh->Bounds.Origin;
				Cells.FindOrAdd(FIntPoint(FMath::FloorToInt(At.X / Cell), FMath::FloorToInt(At.Y / Cell))).Add(At);
			}
		}
	}
	const TArray<FVector>* Thick = nullptr;
	for (const TPair<FIntPoint, TArray<FVector>>& Pair : Cells)
	{
		if (!Thick || Pair.Value.Num() > Thick->Num()) { Thick = &Pair.Value; }
	}
	if (!Thick || Thick->Num() < 20)
	{
		return false;
	}
	FVector Middle = FVector::ZeroVector;
	TArray<float> Heights;
	for (const FVector& At : *Thick) { Middle += At; Heights.Add(At.Z); }
	Middle /= Thick->Num();
	Heights.Sort();
	// Small things stand on the floor: the low end of their heights is about street level.
	const float Street = Heights[Heights.Num() / 10];
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(PWZoneMapDetail), false);
	const FCollisionShape Body = FCollisionShape::MakeCapsule(50.f, 110.f);
	float BestScore = TNumericLimits<float>::Max();
	for (int32 Try = 0; Try < 3000; ++Try)
	{
		const float Out = 150.f * FMath::Sqrt(static_cast<float>(Try));
		const FVector Want = Middle + FRotator(0.f, Try * 137.5f, 0.f).RotateVector(FVector(Out, 0.f, 0.f));
		FHitResult Hit;
		if (!GetWorld()->LineTraceSingleByChannel(Hit, FVector(Want.X, Want.Y, Street + 900.f), FVector(Want.X, Want.Y, Street - 900.f), ECC_WorldStatic, Params)
			|| Hit.bStartPenetrating || Hit.ImpactNormal.Z < 0.8f
			|| GetWorld()->OverlapBlockingTestByChannel(Hit.ImpactPoint + FVector(0.f, 0.f, 125.f), FQuat::Identity, ECC_Pawn, Body, Params))
		{
			continue;
		}
		// Level ground some steps every way: a street or a square, not a table top or a ledge.
		bool bFlat = true;
		for (int32 Side = 0; bFlat && Side < 8; ++Side)
		{
			const FVector Step = Hit.ImpactPoint + FRotator(0.f, Side * 45.f, 0.f).RotateVector(FVector(Side % 2 ? 350.f : 700.f, 0.f, 0.f));
			FHitResult Near;
			bFlat = GetWorld()->LineTraceSingleByChannel(Near, Step + FVector(0.f, 0.f, 150.f), Step - FVector(0.f, 0.f, 150.f), ECC_WorldStatic, Params)
				&& !Near.bStartPenetrating && FMath::Abs(Near.ImpactPoint.Z - Hit.ImpactPoint.Z) < 40.f;
		}
		if (!bFlat)
		{
			continue;
		}
		// Open sky is best, the street's own height next (not a roof), then room to see, near the middle last.
		FHitResult Roof;
		const bool bRoofed = GetWorld()->LineTraceSingleByChannel(Roof, Hit.ImpactPoint + FVector(0.f, 0.f, 20.f), Hit.ImpactPoint + FVector(0.f, 0.f, 6000.f), ECC_WorldStatic, Params);
		if (bRoofed && Roof.Distance < 320.f)
		{
			continue;
		}
		// Room to see: how far a hero can look each way at chest height, and which way is longest.
		float Shut = 0.f;
		float LongView = -1.f;
		float LongYaw = 0.f;
		for (int32 Side = 0; Side < 8; ++Side)
		{
			const FVector Chest = Hit.ImpactPoint + FVector(0.f, 0.f, 130.f);
			FHitResult Wall;
			const bool bWall = GetWorld()->LineTraceSingleByChannel(Wall, Chest, Chest + FRotator(0.f, Side * 45.f, 0.f).RotateVector(FVector(3000.f, 0.f, 0.f)), ECC_WorldStatic, Params);
			const float View = bWall ? Wall.Distance : 3000.f;
			Shut += 3000.f - View;
			if (View > LongView) { LongView = View; LongYaw = Side * 45.f; }
		}
		const float Score = (bRoofed ? 4000.f : 0.f) + FMath::Abs(Hit.ImpactPoint.Z - Street) * 4.f + Out * 0.25f + Shut * 0.2f;
		if (Score < BestScore)
		{
			BestScore = Score;
			Arrival = Hit.ImpactPoint + FVector(0.f, 0.f, 10.f);
			ArrivalYaw = LongYaw;
		}
	}
	return BestScore < TNumericLimits<float>::Max();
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
		if (!bStart)
		{
			bStart = StartAmongDetail();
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
