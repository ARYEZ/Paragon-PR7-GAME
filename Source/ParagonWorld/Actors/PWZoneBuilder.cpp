#include "Actors/PWZoneBuilder.h"
#include "AI/NavigationSystemBase.h"
#include "Components/BrushComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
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

void APWZoneBuilder::Mark(FName AnchorId, EPWAnchorKind Kind, const FVector& Feet, float Yaw, FName Tag)
{
	FPWZoneAnchor& Spot = Anchors.AddDefaulted_GetRef();
	Spot.AnchorId = AnchorId;
	Spot.Kind = Kind;
	Spot.Location = Feet;
	Spot.Facing = FRotator(0.f, Yaw, 0.f);
	Spot.Tag = Tag;
}

void APWZoneBuilder::Walkable(const FVector& Centre, const FVector& HalfSize)
{
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!Nav)
	{
		return;
	}
	// The empty map has no paths of its own to start from.
	Nav->GetDefaultNavDataInstance(FNavigationSystem::Create);
	ANavMeshBoundsVolume* Area = GetWorld()->SpawnActor<ANavMeshBoundsVolume>(Centre, FRotator::ZeroRotator);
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

	// The project leaves exposure fixed unless a place asks otherwise, which suits the city's own lamps and nothing
	// else: a zone under an open sky lets the picture settle to what is in front of it, within limits.
	if (APostProcessVolume* Grade = GetWorld()->SpawnActor<APostProcessVolume>(FVector::ZeroVector, FRotator::ZeroRotator))
	{
		Grade->bUnbound = true;
		FPostProcessSettings& S = Grade->Settings;
		S.bOverride_AutoExposureMethod = true;
		S.AutoExposureMethod = AEM_Histogram;
		S.bOverride_AutoExposureBias = true;
		S.AutoExposureBias = 0.f;
		S.bOverride_AutoExposureSpeedUp = true;
		S.AutoExposureSpeedUp = 20.f;
		S.bOverride_AutoExposureSpeedDown = true;
		S.AutoExposureSpeedDown = 20.f;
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
	const FLinearColor Warm(1.f, 0.48f, 0.1f);

	// The yard: sixty metres square, walled, with a raised platform along its west side.
	Block(FVector(0.f, 0.f, -50.f), FVector(6000.f, 6000.f, 100.f), Ground);
	for (int32 Side = 0; Side < 4; ++Side)
	{
		const bool bAlongX = Side < 2;
		const float Far = (Side % 2 ? -1.f : 1.f) * 2950.f;
		Block(bAlongX ? FVector(0.f, Far, 250.f) : FVector(Far, 0.f, 250.f), bAlongX ? FVector(6000.f, 100.f, 500.f) : FVector(100.f, 6000.f, 500.f), Wall);
	}
	Block(FVector(-2300.f, 0.f, 20.f), FVector(900.f, 2800.f, 40.f), Steel);
	// The canopy over the platform and the posts that carry it.
	Block(FVector(-2300.f, 0.f, 470.f), FVector(1000.f, 3000.f, 30.f), Wall);
	for (const float Y : { -1350.f, -450.f, 450.f, 1350.f })
	{
		Block(FVector(-2700.f, Y, 250.f), FVector(40.f, 40.f, 420.f), Steel);
		Lamp(FVector(-2300.f, Y, 420.f), Warm, 120.f, 1100.f);
	}
	// Stacked goods for cover in the middle of the yard, and a signal mast to steer by.
	for (const FVector& At : { FVector(600.f, -900.f, 0.f), FVector(1100.f, 700.f, 0.f), FVector(-200.f, 1500.f, 0.f), FVector(1700.f, -1700.f, 0.f) })
	{
		Block(At + FVector(0.f, 0.f, 120.f), FVector(480.f, 240.f, 240.f), Crate);
		Block(At + FVector(40.f, 30.f, 340.f), FVector(240.f, 240.f, 200.f), Crate);
	}
	Block(FVector(2200.f, 2200.f, 600.f), FVector(60.f, 60.f, 1200.f), Steel);
	Block(FVector(2200.f, 2200.f, 1230.f), FVector(160.f, 160.f, 60.f), Warm, false);
	Lamp(FVector(2200.f, 2200.f, 1300.f), Warm, 2500.f, 2500.f);

	Daylight(FRotator(-38.f, 215.f, 0.f), 6.f, FLinearColor(1.f, 0.9f, 0.78f));
	Walkable(FVector(0.f, 0.f, 150.f), FVector(3000.f, 3000.f, 500.f));

	Mark(FName(TEXT("Platform")), EPWAnchorKind::Station, FVector(-2200.f, 0.f, 40.f), 0.f);
	Mark(FName(TEXT("Yard")), EPWAnchorKind::Recovery, FVector(-900.f, 0.f, 0.f), 0.f);
	Mark(FName(TEXT("YardGang")), EPWAnchorKind::GangSpot, FVector(1400.f, -300.f, 0.f), 180.f, FName(TEXT("Scrap")));
	Mark(FName(TEXT("SignalMast")), EPWAnchorKind::Landmark, FVector(2200.f, 2000.f, 0.f), 90.f, FName(TEXT("The signal mast")));

	bBuilt = true;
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
