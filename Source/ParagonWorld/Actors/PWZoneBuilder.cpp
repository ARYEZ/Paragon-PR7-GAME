#include "Actors/PWZoneBuilder.h"
#include "AI/NavigationSystemBase.h"
#include "Components/BrushComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Math/RandomStream.h"
#include "Components/MaterialBillboardComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SpotLightComponent.h"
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
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Engine/Texture.h"
#include "Materials/MaterialInterface.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "NavigationSystem.h"
#include "PhysicsEngine/BodySetup.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "NiagaraComponent.h"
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

UInstancedStaticMeshComponent* APWZoneBuilder::Kit(UStaticMesh* Shape)
{
	UInstancedStaticMeshComponent* Many = Shape ? NewObject<UInstancedStaticMeshComponent>(this) : nullptr;
	if (Many)
	{
		Many->SetStaticMesh(Shape);
		Many->SetMobility(EComponentMobility::Movable);
		Many->SetupAttachment(RootComponent);
		Many->SetCollisionProfileName(TEXT("NoCollision"));
		Many->SetCanEverAffectNavigation(false);
		Many->RegisterComponent();
	}
	return Many;
}

void APWZoneBuilder::Stand(UStaticMesh* Shape, const FTransform& Where)
{
	UStaticMeshComponent* Part = Shape ? NewObject<UStaticMeshComponent>(this) : nullptr;
	if (!Part)
	{
		return;
	}
	Part->SetStaticMesh(Shape);
	Part->SetMobility(EComponentMobility::Movable);
	Part->SetupAttachment(RootComponent);
	Part->SetWorldTransform(Where);
	Part->SetCollisionProfileName(TEXT("NoCollision"));
	Part->SetCanEverAffectNavigation(false);
	Part->SetCastShadow(false);
	Part->RegisterComponent();
	++Pieces;
}

void APWZoneBuilder::StandSolid(UStaticMesh* Shape, const FTransform& Where)
{
	UStaticMeshComponent* Part = Shape ? NewObject<UStaticMeshComponent>(this) : nullptr;
	if (!Part)
	{
		return;
	}
	// A pack's room often brings no simple shape to bump into: its own drawn shape is used, steps and all.
	if (UBodySetup* Body = Shape->GetBodySetup())
	{
		if (Body->AggGeom.GetElementCount() == 0)
		{
			Body->CollisionTraceFlag = CTF_UseComplexAsSimple;
		}
	}
	Part->SetStaticMesh(Shape);
	Part->SetMobility(EComponentMobility::Movable);
	Part->SetupAttachment(RootComponent);
	Part->SetWorldTransform(Where);
	Part->SetCollisionProfileName(TEXT("BlockAll"));
	Part->SetCanEverAffectNavigation(true);
	Part->RegisterComponent();
	++Pieces;
}

float APWZoneBuilder::FloorAt(float X, float Y, float From) const
{
	FHitResult Hit;
	return GetWorld()->LineTraceSingleByChannel(Hit, FVector(X, Y, From), FVector(X, Y, -600.f), ECC_Visibility) ? Hit.ImpactPoint.Z : 0.f;
}

void APWZoneBuilder::Solid(const FVector& Centre, const FVector& Size, bool bRoof)
{
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
	Part->SetStaticMesh(Cube);
	Part->SetMobility(EComponentMobility::Movable);
	Part->SetupAttachment(RootComponent);
	Part->SetWorldLocation(Centre);
	Part->SetWorldScale3D(Size / 100.f);
	Part->SetCollisionProfileName(TEXT("BlockAll"));
	if (bRoof)
	{
		// A door is looked for on open street, which is ground with nothing solid and still above it: the roof of a
		// whole zone must stop a flying hero without making every floor under it "indoors" to that search.
		Part->SetCollisionObjectType(ECC_WorldDynamic);
	}
	Part->SetCanEverAffectNavigation(!bRoof);
	Part->SetVisibility(false);
	Part->SetCastShadow(false);
	Part->RegisterComponent();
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

void APWZoneBuilder::OpenExposure(float Bias)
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
		S.AutoExposureBias = Bias;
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

bool APWZoneBuilder::Ribbon(const TArray<FVector>& Line, float Top, float Flow, float Chop)
{
	UMaterialInterface* Water = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/PW/Zones/M_PW_Water.M_PW_Water"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	UStaticMesh* Flat = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	const int32 Last = Line.Num() - 1;
	if (!Water || !Flat || Last < 1) { return false; }
	// Where the water is cut across, and which way it heads there. Neighbours share a cut, so they meet exactly.
	auto Cut = [&Line, Last](int32 i)
	{
		const FVector Way = Line[FMath::Min(i + 1, Last)] - Line[FMath::Max(i - 1, 0)];
		return FLinearColor(float(Line[i].X), float(Line[i].Y), float(FMath::Atan2(Way.Y, Way.X)), float(Line[i].Z));
	};
	float Along = 0.f;
	for (int32 i = 0; i < Last; ++i)
	{
		const FVector2D From(Line[i]), To(Line[i + 1]);
		const float Length = float(FVector2D::Distance(From, To));
		if (Length < 1.f) { continue; }
		// (The plate is larger than what shows of it, for the bends and the wandering bank: the material trims it. Plates that lie over
		// each other are a few millimetres apart in height: at the very same height the wrong one is drawn when seen from straight above.)
		const float Wide = float(FMath::Max3(Line[i].Z, Line[i + 1].Z, 0.0)) + 200.f;
		const FVector2D Way = (To - From) / Length;
		UStaticMeshComponent* Plate = NewObject<UStaticMeshComponent>(this);
		Plate->SetStaticMesh(Flat);
		Plate->SetMobility(EComponentMobility::Movable);
		Plate->SetupAttachment(RootComponent);
		Plate->SetCollisionProfileName(TEXT("NoCollision"));
		Plate->SetCanEverAffectNavigation(false);
		Plate->SetCastShadow(false);
		Plate->RegisterComponent();
		Plate->SetWorldTransform(FTransform(FRotator(0.f, FMath::RadiansToDegrees(FMath::Atan2(Way.Y, Way.X)), 0.f),
			FVector((From + To) * 0.5f, Top + (i % 3) * 0.4f), FVector((Length + Wide * 1.2f) / 100.f, (Wide * 2.f + Length * 0.25f) / 100.f, 1.f)));
		if (UMaterialInstanceDynamic* Wet = UMaterialInstanceDynamic::Create(Water, Plate))
		{
			Wet->SetVectorParameterValue(TEXT("CutA"), Cut(i));
			Wet->SetVectorParameterValue(TEXT("CutB"), Cut(i + 1));
			Wet->SetVectorParameterValue(TEXT("Run"), FLinearColor(Along, Length, Flow, Chop));
			Plate->SetMaterial(0, Wet);
		}
		Along += Length;
		++WaterPieces;
	}
	return true;
}

// ---------------------------------------------------------------------------
// Kestrel Junction
// ---------------------------------------------------------------------------

bool APWZoneJunction::Build(const FPWZoneDef& Def)
{
	Surface = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/PW/Zones/M_PW_ZoneSurface.M_PW_ZoneSurface"));
	// Best first: the round hall of portals, which marks its own spots.
	if (BuildRotunda(Def))
	{
		bUnderRoof = true;
		bBuilt = true;
		return true;
	}
	bUnderRoof = BuildTerminal(Def);
	if (!bUnderRoof)
	{
		BuildYard(Def);
	}
	Walkable(FVector(0.f, 0.f, 150.f), FVector(6000.f, 6000.f, 500.f));

	// The same spots either way, so a saved hero and the lines in and out do not care which was built.
	Mark(FName(TEXT("Platform")), EPWAnchorKind::Station, FVector(-5000.f, 0.f, 40.f), 0.f);
	Mark(FName(TEXT("PlatformNorth")), EPWAnchorKind::Station, FVector(-5000.f, 1300.f, 40.f), 0.f);
	Mark(FName(TEXT("PlatformSouth")), EPWAnchorKind::Station, FVector(-5000.f, -1300.f, 40.f), 0.f);
	// More lines out, to places that each need a pack: a stop is only stood here when its place can be opened.
	Mark(FName(TEXT("PlatformSand")), EPWAnchorKind::Station, FVector(-5000.f, 650.f, 40.f), 0.f);
	Mark(FName(TEXT("PlatformTemple")), EPWAnchorKind::Station, FVector(-5000.f, -650.f, 40.f), 0.f);
	Mark(FName(TEXT("PlatformNeon")), EPWAnchorKind::Station, FVector(-5450.f, 1650.f, 40.f), 0.f);
	Mark(FName(TEXT("PlatformSpire")), EPWAnchorKind::Station, FVector(-5450.f, -1650.f, 40.f), 0.f);
	Mark(FName(TEXT("PlatformCanyon")), EPWAnchorKind::Station, FVector(-5450.f, 2000.f, 40.f), 0.f);
	Mark(FName(TEXT("PlatformStar")), EPWAnchorKind::Station, FVector(-5450.f, -2000.f, 40.f), 0.f);
	Mark(FName(TEXT("Yard")), EPWAnchorKind::Recovery, FVector(-3800.f, 0.f, 0.f), 0.f);
	Mark(FName(TEXT("Stationmaster")), EPWAnchorKind::ContactSpot, FVector(-4300.f, -500.f, 0.f), 45.f, NAME_None, TEXT("Stationmaster Odile Varn"));
	Mark(FName(TEXT("BreachSergeant")), EPWAnchorKind::ContactSpot, FVector(-4300.f, 500.f, 0.f), -45.f, FName(TEXT("Breach")), TEXT("Sergeant Ilse Brandt"));
	Mark(FName(TEXT("GoodsShed")), EPWAnchorKind::GangSpot, FVector(2500.f, -2900.f, 0.f), 180.f, FName(TEXT("Scrap")), bUnderRoof ? TEXT("THE CARGO WING") : TEXT("THE GOODS SHED"));
	Mark(FName(TEXT("CoalStage")), EPWAnchorKind::GangSpot, FVector(3200.f, 2600.f, 0.f), 180.f, FName(TEXT("Gilt")), bUnderRoof ? TEXT("THE FREIGHT HALL") : TEXT("THE COAL STAGE"));
	Mark(FName(TEXT("Turntable")), EPWAnchorKind::GangSpot, FVector(-800.f, 3600.f, 0.f), -90.f, FName(TEXT("Scrap")), bUnderRoof ? TEXT("THE SERVICE BAY") : TEXT("THE TURNTABLE"));
	// The junction is a safe place: the game leaves its corners and contact spots empty and fills it with travellers.
	for (const FVector& Where : { FVector(-4300.f, -500.f, 0.f), FVector(-4300.f, 500.f, 0.f), FVector(-3400.f, 0.f, 0.f), FVector(-2400.f, -900.f, 0.f), FVector(-2400.f, 900.f, 0.f),
		FVector(-1200.f, 0.f, 0.f), FVector(-600.f, -1500.f, 0.f), FVector(-600.f, 1500.f, 0.f), FVector(600.f, 0.f, 0.f), FVector(1500.f, -1200.f, 0.f), FVector(1500.f, 1200.f, 0.f),
		FVector(2500.f, -2900.f, 0.f), FVector(3200.f, 2600.f, 0.f), FVector(-800.f, 3600.f, 0.f) })
	{
		Gatherings.Add(Where);
	}
	if (bUnderRoof)
	{
		Mark(FName(TEXT("SignalMast")), EPWAnchorKind::Landmark, FVector(-600.f, 0.f, 0.f), 0.f, NAME_None, TEXT("The line board"));
	}
	else
	{
		Mark(FName(TEXT("SignalMast")), EPWAnchorKind::Landmark, FVector(5200.f, 5000.f, 0.f), 90.f, NAME_None, TEXT("The signal mast"));
	}

	bBuilt = true;
	return true;
}

void APWZoneJunction::Portal(const FVector& Centre, const FVector& Facing, float Radius, const FLinearColor& Tint, const FString& Name)
{
	// A disc across the ring, turning with light, and that light thrown on the floor in front of it.
	if (UStaticMeshComponent* Disc = NewObject<UStaticMeshComponent>(this))
	{
		Disc->SetStaticMesh(Cylinder);
		Disc->SetMobility(EComponentMobility::Movable);
		Disc->SetupAttachment(RootComponent);
		Disc->SetWorldLocationAndRotation(Centre, FRotationMatrix::MakeFromZ(Facing).Rotator());
		Disc->SetWorldScale3D(FVector(Radius / 50.f, Radius / 50.f, 0.1f));
		Disc->SetCollisionProfileName(TEXT("NoCollision"));
		Disc->SetCanEverAffectNavigation(false);
		Disc->SetCastShadow(false);
		UMaterialInterface* Energy = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/PW/Zones/M_PW_Portal.M_PW_Portal"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (UMaterialInstanceDynamic* Paint = Disc->CreateDynamicMaterialInstance(0, Energy ? Energy : Plain.Get()))
		{
			Paint->SetVectorParameterValue(TEXT("Tint"), Tint);
			Paint->SetVectorParameterValue(TEXT("Color"), Tint);
			Paint->SetScalarParameterValue(TEXT("Radius"), Radius);
		}
		Disc->RegisterComponent();
		++Pieces;
	}
	Lamp(Centre + Facing * 260.f, Tint, 420.f, 1500.f);
	if (UTextRenderComponent* Label = NewObject<UTextRenderComponent>(this))
	{
		Label->SetupAttachment(RootComponent);
		// The name on a dark plate over the ring: bare letters are lost against the gold behind them.
		const FVector Plate = Centre + Facing * 300.f + FVector(0.f, 0.f, Radius + 200.f);
		if (UStaticMeshComponent* Back = Box(Plate, FVector(24.f, 60.f + 40.f * Name.Len(), 96.f), FLinearColor(0.012f, 0.011f, 0.014f), EPWSurface::Plain, false))
		{
			Back->SetWorldRotation(Facing.Rotation());
		}
		Label->SetWorldLocationAndRotation(Plate + Facing * 14.f, Facing.Rotation());
		Label->SetHorizontalAlignment(EHTA_Center);
		Label->SetVerticalAlignment(EVRTA_TextCenter);
		Label->SetWorldSize(56.f);
		Label->SetTextRenderColor((Tint * 0.75f + FLinearColor(0.25f, 0.25f, 0.25f)).ToFColor(true));
		Label->SetText(FText::FromString(Name.ToUpper()));
		Label->RegisterComponent();
	}
	++Portals;
}

bool APWZoneJunction::BuildRotunda(const FPWZoneDef& Def)
{
	if (!UPWZoneSubsystem::HasPack(TEXT("/Game/Sun_Temple_Kit")))
	{
		return false;
	}
	auto Find = [](const TCHAR* Name) -> UStaticMesh*
	{
		// The kit keeps each kind of piece in a folder of its own.
		for (const TCHAR* Folder : { TEXT("Circular_module"), TEXT("Floor"), TEXT("Wall"), TEXT("Altar"), TEXT("Circle_Architecture"), TEXT("Pillar"), TEXT("Light_beam"), TEXT("Lamp"), TEXT("Throne") })
		{
			if (UStaticMesh* Found = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Sun_Temple_Kit/Meshes/Modules/%s/%s.%s"), Folder, Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet)) { return Found; }
		}
		return nullptr;
	};
	UStaticMesh* Room = Find(TEXT("SM_circular_room"));
	UStaticMesh* Floor = Find(TEXT("SM_floor_module_04"));
	UStaticMesh* Wall = Find(TEXT("SM_wall"));
	if (!Room || !Floor || !Wall)
	{
		return false;
	}
	UStaticMesh* Altar = Find(TEXT("SM_central_altar"));
	UStaticMesh* RingPillar = Find(TEXT("SM_circle_module_05"));
	UStaticMesh* GoldPillar = Find(TEXT("SM_pillar_04"));
	UStaticMesh* Beam = Find(TEXT("SM_light_beam_03"));

	// The kit's round room, half as big again, with its doorway turned to the east. Its rings stand eighteen metres
	// out from the middle of the room as the kit made it, every twenty degrees round the side away from the door.
	constexpr float K = 1.5f;
	const FVector C(-2136.f, 0.f, 0.f);
	StandSolid(Room, FTransform(FRotator(0.f, -90.f, 0.f), C, FVector(K)));
	RoofHeight = 3200.f;
	// Nothing flies out through the eye of the dome.
	Solid(FVector(0.f, 0.f, RoofHeight + 30.f), FVector(12400.f, 12400.f, 60.f), true);

	const FLinearColor Sun(1.f, 0.8f, 0.5f);
	// Daylight down through the eye onto the stone in the middle: the one light here that throws shadows.
	if (USpotLightComponent* Eye = NewObject<USpotLightComponent>(this))
	{
		Eye->SetMobility(EComponentMobility::Movable);
		Eye->SetupAttachment(RootComponent);
		Eye->SetWorldLocationAndRotation(C + FVector(0.f, 0.f, 3050.f), FRotator(-90.f, 0.f, 0.f));
		Eye->SetIntensityUnits(ELightUnits::Candelas);
		Eye->SetIntensity(90000.f);
		Eye->SetLightColor(Sun);
		Eye->SetAttenuationRadius(4200.f);
		Eye->SetInnerConeAngle(16.f);
		Eye->SetOuterConeAngle(34.f);
		Eye->SetCastShadows(true);
		Eye->RegisterComponent();
	}
	Piece(Cylinder, C + FVector(0.f, 0.f, 2080.f * K + 20.f), FVector(2300.f, 2300.f, 20.f), FRotator::ZeroRotator, Sun, EPWSurface::Plain, false, 30.f);
	Lamp(C + FVector(0.f, 0.f, 1500.f), Sun, 1500.f, 5200.f);
	if (Altar)
	{
		Stand(Altar, FTransform(FRotator(0.f, -90.f, 0.f), C + FVector(0.f, 0.f, 140.f * K), FVector(K)));
	}
	if (Beam)
	{
		Stand(Beam, FTransform(FRotator::ZeroRotator, C + FVector(0.f, 0.f, 300.f), FVector(9.f, 9.f, 1.5f)));
	}

	// A ring for each line, the city's straight across from the door. A ring whose place is not installed stays dark.
	struct FRing { const TCHAR* Anchor; float Angle; FLinearColor Tint; };
	static const FRing Rings[] = {
		{ TEXT("Platform"), 180.f, FLinearColor(1.f, 0.78f, 0.42f) },
		{ TEXT("PlatformNorth"), 140.f, FLinearColor(0.3f, 0.62f, 1.f) },
		{ TEXT("PlatformSouth"), 220.f, FLinearColor(0.25f, 1.f, 0.62f) },
		{ TEXT("PlatformSand"), 160.f, FLinearColor(1.f, 0.42f, 0.08f) },
		{ TEXT("PlatformTemple"), 200.f, FLinearColor(1.f, 0.2f, 0.5f) },
		{ TEXT("PlatformNeon"), 120.f, FLinearColor(0.62f, 0.3f, 1.f) },
		{ TEXT("PlatformSpire"), 240.f, FLinearColor(0.15f, 0.9f, 1.f) },
		{ TEXT("PlatformCanyon"), 100.f, FLinearColor(0.9f, 0.16f, 0.08f) },
		{ TEXT("PlatformStar"), 260.f, FLinearColor(0.45f, 1.f, 0.2f) },
	};
	for (const FRing& Ring : Rings)
	{
		const float Rad = FMath::DegreesToRadians(Ring.Angle);
		const FVector Out(FMath::Cos(Rad), FMath::Sin(Rad), 0.f);
		const FVector Feet = C + Out * (1330.f * K);
		Mark(FName(Ring.Anchor), EPWAnchorKind::Station, FVector(Feet.X, Feet.Y, FloorAt(Feet.X, Feet.Y)), Ring.Angle + 180.f);
		for (const FPWZoneConnection& Line : Def.Connections)
		{
			if (Line.FromAnchor != FName(Ring.Anchor)) { continue; }
			const FPWZoneDef* To = UPWZoneSubsystem::Find(Line.ToZone);
			bool bThere = To != nullptr;
			for (int32 p = 0; To && bThere && p < To->RequiredPacks.Num(); ++p) { bThere = UPWZoneSubsystem::HasPack(To->RequiredPacks[p]); }
			if (bThere)
			{
				Portal(C + Out * (1797.f * K) + FVector(0.f, 0.f, 280.f * K), -Out, 96.f * K, Ring.Tint, To->DisplayName);
				// As at every gate: a hero arrives on a disc of light, in a beam. (Only light: nothing to trip an arrival.)
				const FVector Lit(Feet.X, Feet.Y, FloorAt(Feet.X, Feet.Y));
				if (UStaticMeshComponent* Disc = NewObject<UStaticMeshComponent>(this))
				{
					Disc->SetStaticMesh(Cylinder);
					Disc->SetMobility(EComponentMobility::Movable);
					Disc->SetupAttachment(RootComponent);
					Disc->SetWorldLocation(Lit + FVector(0.f, 0.f, 3.f));
					Disc->SetWorldScale3D(FVector(3.2f, 3.2f, 0.02f));
					Disc->SetCollisionProfileName(TEXT("NoCollision"));
					Disc->SetCanEverAffectNavigation(false);
					Disc->SetCastShadow(false);
					UMaterialInterface* Energy = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/PW/Zones/M_PW_Portal.M_PW_Portal"), nullptr, LOAD_NoWarn | LOAD_Quiet);
					if (UMaterialInstanceDynamic* Paint = Disc->CreateDynamicMaterialInstance(0, Energy ? Energy : Plain.Get()))
					{
						Paint->SetVectorParameterValue(TEXT("Tint"), Ring.Tint);
						Paint->SetVectorParameterValue(TEXT("Color"), Ring.Tint);
						Paint->SetScalarParameterValue(TEXT("Radius"), 160.f);
						Paint->SetScalarParameterValue(TEXT("Strength"), 1.2f);
					}
					Disc->RegisterComponent();
					++Pieces;
				}
				if (Beam) { Stand(Beam, FTransform(FRotator::ZeroRotator, Lit, FVector(3.f, 3.f, 0.8f))); }
				++ArrivalLights;
			}
			break;
		}
	}

	// Through the door, a great hall the gangs have taken: forty metres by a hundred, thirty high.
	constexpr float H = 3000.f;
	const float Z = FloorAt(1900.f, 0.f);
	Solid(FVector(4000.f, 0.f, Z - 50.f), FVector(4000.f, 10000.f, 100.f));
	Solid(FVector(4000.f, 0.f, Z + H + 30.f), FVector(4300.f, 10300.f, 60.f), true);
	Solid(FVector(6075.f, 0.f, Z + H * 0.5f), FVector(150.f, 10300.f, H));
	Solid(FVector(4000.f, 5075.f, Z + H * 0.5f), FVector(4300.f, 150.f, H));
	Solid(FVector(4000.f, -5075.f, Z + H * 0.5f), FVector(4300.f, 150.f, H));
	Solid(FVector(1925.f, 2900.f, Z + H * 0.5f), FVector(150.f, 4200.f, H));
	Solid(FVector(1925.f, -2900.f, Z + H * 0.5f), FVector(150.f, 4200.f, H));
	const FVector Tall(1.f, 1.f, H / 2000.f);
	for (int32 i = 0; i < 2; ++i)
	{
		for (int32 j = 0; j < 5; ++j)
		{
			Stand(Floor, FTransform(FRotator::ZeroRotator, FVector(2000.f + 2000.f * i, -5000.f + 2000.f * j, Z)));
			Stand(Floor, FTransform(FRotator::ZeroRotator, FVector(2000.f + 2000.f * i, -5000.f + 2000.f * j, Z + H + 150.f)));
		}
		Stand(Wall, FTransform(FRotator::ZeroRotator, FVector(2000.f + 2000.f * i, 5000.f, Z), Tall));
		Stand(Wall, FTransform(FRotator::ZeroRotator, FVector(2000.f + 2000.f * i, -5150.f, Z), Tall));
	}
	for (int32 j = 0; j < 5; ++j)
	{
		Stand(Wall, FTransform(FRotator(0.f, 90.f, 0.f), FVector(6150.f, -5000.f + 2000.f * j, Z), Tall));
		if (j != 2)
		{
			Stand(Wall, FTransform(FRotator(0.f, 90.f, 0.f), FVector(2000.f, -5000.f + 2000.f * j, Z), Tall));
		}
	}
	// The kit's ring pillars down the walls, as in the round room, and two rows of gold ones that part the hall in three.
	if (RingPillar)
	{
		const FVector Big(1.9f);
		for (float Y = -4500.f; Y <= 4500.f; Y += 1000.f)
		{
			Stand(RingPillar, FTransform(FRotator(0.f, 90.f, 0.f), FVector(5650.f, Y, Z), Big));
			if (FMath::Abs(Y) > 1200.f)
			{
				Stand(RingPillar, FTransform(FRotator(0.f, 90.f, 0.f), FVector(2350.f, Y, Z), Big));
			}
		}
		for (float X = 2500.f; X <= 5500.f; X += 1000.f)
		{
			Stand(RingPillar, FTransform(FRotator::ZeroRotator, FVector(X, 4650.f, Z), Big));
			Stand(RingPillar, FTransform(FRotator::ZeroRotator, FVector(X, -4650.f, Z), Big));
		}
	}
	if (GoldPillar)
	{
		for (const float Y : { -1700.f, 1700.f })
		{
			for (const float X : { 3000.f, 4000.f, 5000.f })
			{
				Stand(GoldPillar, FTransform(FRotator(0.f, 90.f, 0.f), FVector(X, Y, Z), FVector(1.2f, 1.2f, H / 1465.f)));
				Solid(FVector(X, Y, Z + H * 0.5f), FVector(660.f, 340.f, H));
			}
		}
	}
	for (const float Y : { -4000.f, -2000.f, 0.f, 2000.f, 4000.f })
	{
		for (const float X : { 3000.f, 5000.f })
		{
			Lamp(FVector(X, Y, Z + 1900.f), Sun, 1000.f, 4200.f);
		}
	}
	OpenExposure(-0.6f);
	Walkable(FVector(0.f, 0.f, 150.f), FVector(6000.f, 6000.f, 500.f));

	// The same names as the yard and the terminal, so a saved hero and the lines in and out do not care which was built.
	auto Spot = [this](float X, float Y) { return FVector(X, Y, FloorAt(X, Y)); };
	Mark(FName(TEXT("Yard")), EPWAnchorKind::Recovery, Spot(C.X + 1000.f, 0.f), 180.f);
	Mark(FName(TEXT("Stationmaster")), EPWAnchorKind::ContactSpot, Spot(C.X - 900.f, -800.f), 205.f, NAME_None, TEXT("Stationmaster Odile Varn"));
	Mark(FName(TEXT("BreachSergeant")), EPWAnchorKind::ContactSpot, Spot(C.X - 900.f, 800.f), 155.f, FName(TEXT("Breach")), TEXT("Sergeant Ilse Brandt"));
	Mark(FName(TEXT("GoodsShed")), EPWAnchorKind::GangSpot, FVector(4000.f, -3600.f, Z), 90.f, FName(TEXT("Scrap")), TEXT("THE SOUTH GALLERY"));
	Mark(FName(TEXT("CoalStage")), EPWAnchorKind::GangSpot, FVector(4000.f, 3600.f, Z), -90.f, FName(TEXT("Gilt")), TEXT("THE NORTH GALLERY"));
	Mark(FName(TEXT("Turntable")), EPWAnchorKind::GangSpot, FVector(5000.f, 0.f, Z), 180.f, FName(TEXT("Scrap")), TEXT("THE GREAT HALL"));
	Mark(FName(TEXT("SignalMast")), EPWAnchorKind::Landmark, Spot(C.X + 300.f, 0.f), 0.f, NAME_None, TEXT("The sun stone"));
	// The junction is a safe place: the game leaves its corners and contact spots empty and fills it with travellers.
	// Round the sun stone, about the round hall, at the door, and through the great hall.
	for (const float Angle : { 0.f, 72.f, 144.f, 216.f, 288.f })
	{
		const FVector Out = FRotator(0.f, Angle, 0.f).RotateVector(FVector(1.f, 0.f, 0.f));
		Gatherings.Add(Spot(C.X + Out.X * 620.f, Out.Y * 620.f));
		Gatherings.Add(Spot(C.X + Out.X * 1500.f, Out.Y * 1500.f));
	}
	for (const FVector2D& At : { FVector2D(1300.f, 0.f), FVector2D(2700.f, -600.f), FVector2D(2700.f, 700.f), FVector2D(3500.f, 0.f), FVector2D(4500.f, -800.f), FVector2D(4500.f, 800.f),
		FVector2D(5400.f, 0.f), FVector2D(3500.f, -2700.f), FVector2D(3500.f, 2700.f), FVector2D(4600.f, -3600.f), FVector2D(4600.f, 3600.f), FVector2D(2900.f, -4200.f), FVector2D(2900.f, 4200.f) })
	{
		Gatherings.Add(Spot(At.X, At.Y));
	}
	return true;
}

bool APWZoneJunction::BuildTerminal(const FPWZoneDef& Def)
{
	const TCHAR* Root = TEXT("/Game/ModularSciFiEnv_I");
	if (!UPWZoneSubsystem::HasPack(Root))
	{
		return false;
	}
	auto Find = [](const TCHAR* Name) -> UStaticMesh*
	{
		for (const TCHAR* Folder : { TEXT("/Game/ModularSciFiEnv_I/Meshes"), TEXT("/Game/ModularSciFiEnv_I/StaticMeshes"), TEXT("/Game/ModularSciFiEnv_I/Mesh") })
		{
			if (UStaticMesh* Found = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("%s/%s.%s"), Folder, Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet)) { return Found; }
		}
		return nullptr;
	};
	UStaticMesh* FloorA = Find(TEXT("SM_Floor_C_4x4m_A"));
	UStaticMesh* FloorB = Find(TEXT("SM_Floor_CE_B_4x4m_A"));
	UStaticMesh* WallA = Find(TEXT("SM_Wall_4x4m_E"));
	UStaticMesh* WallB = Find(TEXT("SM_Wall_4x4m_EA"));
	UStaticMesh* RoofA = Find(TEXT("SM_Ceiling_C_4x2m_B"));
	UStaticMesh* RoofLamp = Find(TEXT("SM_Ceiling_C_4x1m_A"));
	UStaticMesh* DoorWall = Find(TEXT("SM_Wall_C_Door_B"));
	if (!FloorA || !WallA || !RoofA)
	{
		return false;
	}
	FloorB = FloorB ? FloorB : FloorA;
	WallB = WallB ? WallB : WallA;

	// The plan, in four-metre squares over the same hundred and twenty metres the yard had: an arrivals hall on the
	// west side where the lines come in, a concourse in the middle, and three wings the gangs have taken.
	constexpr int32 N = 30;
	constexpr float Cell = 400.f;
	constexpr float Tier = 420.f;
	constexpr int32 Tiers = 2;
	const float Top = Tier * Tiers;
	RoofHeight = Top;
	bool In[N][N] = {};
	struct FRoom { int32 X0, X1, Y0, Y1; };
	for (const FRoom& R : { FRoom{ 0, 8, 9, 21 }, FRoom{ 8, 19, 11, 19 }, FRoom{ 17, 27, 4, 11 }, FRoom{ 19, 28, 17, 26 }, FRoom{ 9, 17, 19, 28 } })
	{
		for (int32 i = R.X0; i < R.X1; ++i) { for (int32 j = R.Y0; j < R.Y1; ++j) { In[i][j] = true; } }
	}
	auto Inside = [&In](int32 i, int32 j) { return i >= 0 && j >= 0 && i < N && j < N && In[i][j]; };
	auto At = [Cell](float i, float j, float Z) { return FVector(-6000.f + i * Cell, -6000.f + j * Cell, Z); };

	// Each piece stands as a thing of its own: the kit's materials were not made to be drawn many-at-once.
	UStaticMesh* Floors = FloorA;
	UStaticMesh* Lanes = FloorB;
	UStaticMesh* Walls = WallA;
	UStaticMesh* WallsAlt = WallB;
	UStaticMesh* Roofs = RoofA;
	UStaticMesh* RoofLamps = RoofLamp;
	UStaticMesh* Gates = DoorWall;
	const FLinearColor Steel(0.05f, 0.055f, 0.065f);
	const FLinearColor Cyan(0.25f, 0.85f, 1.f);
	const FLinearColor Amber(1.f, 0.48f, 0.1f);
	const FLinearColor White(0.82f, 0.9f, 1.f);

	// One floor and one roof to stand on and be stopped by; the kit's pieces are only looked at.
	Solid(FVector(0.f, 0.f, -50.f), FVector(12400.f, 12400.f, 100.f));
	Solid(FVector(0.f, 0.f, Top + 30.f), FVector(12400.f, 12400.f, 60.f), true);
	// Where a line comes in, the west wall has a gate in place of a panel.
	TArray<int32> GateRows;
	for (const FPWZoneConnection& Line : Def.Connections)
	{
		const FPWZoneDef* To = UPWZoneSubsystem::Find(Line.ToZone);
		bool bThere = To != nullptr;
		for (int32 p = 0; To && bThere && p < To->RequiredPacks.Num(); ++p) { bThere = UPWZoneSubsystem::HasPack(To->RequiredPacks[p]); }
		static const TMap<FName, float> Rows = { { FName(TEXT("Platform")), 0.f }, { FName(TEXT("PlatformNorth")), 1300.f }, { FName(TEXT("PlatformSouth")), -1300.f }, { FName(TEXT("PlatformSand")), 650.f },
			{ FName(TEXT("PlatformTemple")), -650.f }, { FName(TEXT("PlatformNeon")), 1650.f }, { FName(TEXT("PlatformSpire")), -1650.f }, { FName(TEXT("PlatformCanyon")), 2000.f }, { FName(TEXT("PlatformStar")), -2000.f } };
		const float* Y = Rows.Find(Line.FromAnchor);
		if (!bThere || !Y) { continue; }
		GateRows.AddUnique(FMath::FloorToInt32((*Y + 6000.f) / Cell));
		// The name of the place over its gate, read from the hall.
		if (UTextRenderComponent* Name = NewObject<UTextRenderComponent>(this))
		{
			Name->SetupAttachment(RootComponent);
			Name->SetWorldLocationAndRotation(FVector(-5925.f, *Y, 470.f), FRotator(0.f, 0.f, 0.f));
			Name->SetHorizontalAlignment(EHTA_Center);
			Name->SetVerticalAlignment(EVRTA_TextCenter);
			Name->SetWorldSize(46.f);
			Name->SetTextRenderColor(FColor(255, 170, 70));
			Name->SetText(FText::FromString(To->DisplayName.ToUpper()));
			Name->RegisterComponent();
		}
		Box(FVector(-5935.f, *Y, 400.f), FVector(10.f, 380.f, 14.f), Amber, EPWSurface::Plain, false, 10.f);
	}

	for (int32 i = 0; i < N; ++i)
	{
		for (int32 j = 0; j < N; ++j)
		{
			if (!In[i][j]) { continue; }
			const bool bLane = (i % 4 == 2) || (j % 4 == 2);
			Stand(bLane ? Lanes : Floors, FTransform(FRotator::ZeroRotator, At(i + 0.5f, j + 0.5f, 0.f)));
			const bool bLit = (i % 4 == 1) && (j % 4 == 1);
			for (const float Side : { -100.f, 100.f })
			{
				Stand(Roofs, FTransform(FRotator::ZeroRotator, At(i + 0.5f, j + 0.5f, Top) + FVector(0.f, Side, 0.f)));
			}
			Pieces += 3;
			if (bLit)
			{
				// A light panel let into the roof, and the light it gives.
				Box(At(i + 0.5f, j + 0.5f, Top - 56.f), FVector(240.f, 240.f, 8.f), White, EPWSurface::Plain, false, 7.f);
				Lamp(At(i + 0.5f, j + 0.5f, Top - 140.f), White, 520.f, 2600.f);
				if (RoofLamps) { Stand(RoofLamps, FTransform(FRotator(0.f, 90.f, 0.f), At(i + 0.5f, j + 0.5f, Top - 4.f))); }
			}
			// A wall wherever the plan stops, facing in.
			struct FEdge { int32 Di, Dj; float Yaw; };
			for (const FEdge& E : { FEdge{ 0, 1, 0.f }, FEdge{ 0, -1, 180.f }, FEdge{ 1, 0, -90.f }, FEdge{ -1, 0, 90.f } })
			{
				if (Inside(i + E.Di, j + E.Dj)) { continue; }
				const FVector Mid = At(i + 0.5f + E.Di * 0.5f, j + 0.5f + E.Dj * 0.5f, 0.f);
				const bool bGate = Gates && i == 0 && E.Di == -1 && GateRows.Contains(j);
				for (int32 t = 0; t < Tiers; ++t)
				{
					UStaticMesh* Run = (t == 0 && bGate) ? Gates : ((i + j + t) % 5 == 0 ? WallsAlt : Walls);
					Stand(Run, FTransform(FRotator(0.f, E.Yaw, 0.f), Mid + FVector(0.f, 0.f, t * Tier)));
					++Pieces;
				}
				const FVector Out(E.Di, E.Dj, 0.f);
				Solid(Mid + Out * 20.f + FVector(0.f, 0.f, Top * 0.5f), FVector(E.Di ? 40.f : Cell, E.Dj ? 40.f : Cell, Top));
				// A line of light where wall meets floor, and an amber one where the two rows of panels meet.
				Box(Mid - Out * 30.f + FVector(0.f, 0.f, Tier), FVector(E.Di ? 5.f : Cell, E.Dj ? 5.f : Cell, 5.f), Amber, EPWSurface::Plain, false, 4.f);
				Box(Mid - Out * 28.f + FVector(0.f, 0.f, 6.f), FVector(E.Di ? 6.f : Cell, E.Dj ? 6.f : Cell, 6.f), Cyan, EPWSurface::Plain, false, 6.f);
			}
		}
	}
	// A post at every corner of the plan, covering the joins, and a row of pillars down the big rooms.
	for (int32 i = 0; i <= N; ++i)
	{
		for (int32 j = 0; j <= N; ++j)
		{
			const int32 Count = (Inside(i - 1, j - 1) ? 1 : 0) + (Inside(i, j - 1) ? 1 : 0) + (Inside(i - 1, j) ? 1 : 0) + (Inside(i, j) ? 1 : 0);
			const bool bCorner = Count == 1 || Count == 3;
			const bool bPillar = Count == 4 && i % 4 == 0 && j % 4 == 3 && i > 8;
			if (!bCorner && !bPillar) { continue; }
			const float Wide = bCorner ? 130.f : 90.f;
			Box(At(i, j, Top * 0.5f), FVector(Wide, Wide, Top), Steel, EPWSurface::Steel);
			if (bPillar)
			{
				for (const FVector2D& Face : { FVector2D(1.f, 0.f), FVector2D(-1.f, 0.f), FVector2D(0.f, 1.f), FVector2D(0.f, -1.f) })
				{
					Box(At(i, j, 330.f) + FVector(Face.X, Face.Y, 0.f) * 46.f, FVector(Face.X != 0.f ? 4.f : 22.f, Face.Y != 0.f ? 4.f : 22.f, 420.f), Cyan, EPWSurface::Plain, false, 8.f);
				}
			}
		}
	}
	// The line board: the junction's name hung where the arrivals hall opens into the concourse, read from the platforms.
	Box(FVector(-2800.f, 0.f, 640.f), FVector(60.f, 1500.f, 190.f), Steel, EPWSurface::Steel, false);
	Box(FVector(-2835.f, 0.f, 536.f), FVector(8.f, 1500.f, 10.f), Amber, EPWSurface::Plain, false, 10.f);
	for (const float Y : { -700.f, 700.f })
	{
		Box(FVector(-2800.f, Y, 790.f), FVector(20.f, 20.f, 110.f), Steel, EPWSurface::Steel, false);
	}
	if (UTextRenderComponent* Name = NewObject<UTextRenderComponent>(this))
	{
		Name->SetupAttachment(RootComponent);
		Name->SetWorldLocationAndRotation(FVector(-2834.f, 0.f, 650.f), FRotator(0.f, 180.f, 0.f));
		Name->SetHorizontalAlignment(EHTA_Center);
		Name->SetVerticalAlignment(EVRTA_TextCenter);
		Name->SetWorldSize(120.f);
		Name->SetTextRenderColor(FColor(140, 225, 255));
		Name->SetText(FText::FromString(Def.DisplayName.ToUpper()));
		Name->RegisterComponent();
	}
	// Desks for the two who work here, and freight left standing in the wings: cover in a fight.
	for (const float Y : { -760.f, 760.f })
	{
		Box(FVector(-4300.f, Y, 55.f), FVector(360.f, 90.f, 110.f), Steel, EPWSurface::Steel);
		Box(FVector(-4300.f, Y, 112.f), FVector(370.f, 100.f, 6.f), Cyan, EPWSurface::Plain, false, 5.f);
	}
	FRandomStream Lot(5519);
	for (const FVector& Bay : { FVector(2500.f, -2900.f, 0.f), FVector(3200.f, 2600.f, 0.f), FVector(-800.f, 3600.f, 0.f) })
	{
		for (int32 k = 0; k < 7; ++k)
		{
			const float Angle = k * 51.4f + Lot.FRandRange(-12.f, 12.f);
			const FVector Spot = Bay + FRotator(0.f, Angle, 0.f).Vector() * Lot.FRandRange(620.f, 1050.f);
			const float Size = Lot.FRandRange(150.f, 230.f);
			const FRotator Turn(0.f, Lot.FRandRange(0.f, 90.f), 0.f);
			Piece(Cube, Spot + FVector(0.f, 0.f, Size * 0.5f), FVector(Size, Size * 1.3f, Size), Turn, Steel, EPWSurface::Steel);
			Piece(Cube, Spot + FVector(0.f, 0.f, Size * 0.72f), FVector(Size + 4.f, Size * 1.3f + 4.f, 8.f), Turn, k % 2 ? Amber : Cyan, EPWSurface::Plain, false, 6.f);
		}
	}
	// Benches down the arrivals hall, when our own props are there.
	if (UStaticMesh* Bench = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/PW/Props/SM_PropBench.SM_PropBench")))
	{
		{
			UStaticMesh* Seats = Bench;
			for (const float Y : { -1900.f, -975.f, 975.f, 1900.f })
			{
				Stand(Seats, FTransform(FRotator(0.f, 90.f, 0.f), FVector(-3500.f, Y, 0.f)));
				++Pieces;
			}
		}
	}
	// No sun in here: the picture settles to the roof lights, held a little under so the lit lines and gates stand out.
	OpenExposure(-0.9f);
	return true;
}

void APWZoneJunction::BuildYard(const FPWZoneDef& Def)
{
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
	{
		// How much ground the level has, for choosing a zone's reach (sky domes and far backdrops left out).
		FBox Ground(ForceInit);
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			const FBox Box = It->GetComponentsBoundingBox(false);
			if (Box.IsValid && Box.GetSize().GetMax() < 300000.f && FMath::Abs(Box.GetCenter().Z - Arrival.Z) < 20000.f) { Ground += Box; }
		}
		UE_LOG(LogParagonWorld, Display, TEXT("Zone %s: the level's ground spans %.0f by %.0f m, the arrival spot %.0f and %.0f m from its west and south edges"), *Def.ZoneId.ToString(),
			Ground.GetSize().X / 100.f, Ground.GetSize().Y / 100.f, (Arrival.X - Ground.Min.X) / 100.f, (Arrival.Y - Ground.Min.Y) / 100.f);
		if (FParse::Param(FCommandLine::Get(), TEXT("PWGroundMap")))
		{
			// A map of the level's ground in letters, north at the top, 50 m a letter: '.' flat floor, 1-9 height in
			// steps of five metres above the lowest ground, '#' higher, ' ' nothing, 'A' the arrival spot.
			FCollisionObjectQueryParams Solid;
			Solid.AddObjectTypesToQuery(ECC_WorldStatic);
			const FVector Mid = Ground.GetCenter();
			float Low = BIG_NUMBER;
			TArray<TArray<float>> Rows;
			for (int32 Row = 0; Row < 49; ++Row)
			{
				TArray<float>& Line = Rows.AddDefaulted_GetRef();
				for (int32 Col = 0; Col < 49; ++Col)
				{
					const FVector At(Mid.X + (Col - 24) * 5000.f, Mid.Y + (24 - Row) * 5000.f, 0.f);
					FHitResult Hit;
					const bool bHit = GetWorld()->LineTraceSingleByObjectType(Hit, At + FVector(0.f, 0.f, 60000.f), At - FVector(0.f, 0.f, 20000.f), Solid);
					Line.Add(bHit ? Hit.ImpactPoint.Z : -BIG_NUMBER);
					if (bHit) { Low = FMath::Min(Low, Hit.ImpactPoint.Z); }
				}
			}
			UE_LOG(LogParagonWorld, Display, TEXT("GROUNDMAP middle %s lowest %.0f"), *Mid.ToCompactString(), Low);
			for (int32 Row = 0; Row < 49; ++Row)
			{
				FString Text;
				for (int32 Col = 0; Col < 49; ++Col)
				{
					const float Z = Rows[Row][Col];
					const bool bHere = FMath::Abs(Mid.X + (Col - 24) * 5000.f - Arrival.X) < 2500.f && FMath::Abs(Mid.Y + (24 - Row) * 5000.f - Arrival.Y) < 2500.f;
					const int32 Step = FMath::FloorToInt32((Z - Low) / 500.f);
					Text += bHere ? TEXT("A") : Z < -1e8f ? TEXT(" ") : Step <= 0 ? TEXT(".") : Step > 9 ? TEXT("#") : *FString::FromInt(Step);
				}
				UE_LOG(LogParagonWorld, Display, TEXT("GROUNDMAP %s"), *Text);
			}
			// Where a hero can walk to from the arrival spot: 2.5 m squares, a step of 1.8 m or less between neighbours.
			{
				const int32 N = 520;
				const float Cell = 250.f;
				TArray<float> High;
				High.SetNumUninitialized(N * N);
				for (int32 Y = 0; Y < N; ++Y)
				{
					for (int32 X = 0; X < N; ++X)
					{
						const FVector At(Arrival.X + (X - N / 2) * Cell, Arrival.Y + (Y - N / 2) * Cell, 0.f);
						FHitResult Hit;
						High[Y * N + X] = GetWorld()->LineTraceSingleByObjectType(Hit, At + FVector(0.f, 0.f, 60000.f), At - FVector(0.f, 0.f, 20000.f), Solid) ? Hit.ImpactPoint.Z : -BIG_NUMBER;
					}
				}
				TArray<int32> Came;
				Came.Init(-2, N * N);
				TArray<int32> Open;
				const int32 Start = (N / 2) * N + N / 2;
				Came[Start] = -1;
				Open.Add(Start);
				int32 Lowest = Start, Reached = 0;
				for (int32 Head = 0; Head < Open.Num(); ++Head)
				{
					const int32 At = Open[Head];
					++Reached;
					if (High[At] < High[Lowest]) { Lowest = At; }
					if (High[At] < Low + 60.f) { Lowest = At; break; }
					const int32 X = At % N, Y = At / N;
					const int32 Next[4] = { X > 0 ? At - 1 : -1, X < N - 1 ? At + 1 : -1, Y > 0 ? At - N : -1, Y < N - 1 ? At + N : -1 };
					for (int32 To : Next)
					{
						if (To >= 0 && Came[To] == -2 && High[To] > -1e8f && FMath::Abs(High[To] - High[At]) <= 180.f)
						{
							Came[To] = At;
							Open.Add(To);
						}
					}
				}
				UE_LOG(LogParagonWorld, Display, TEXT("GROUNDWALK from the arrival spot (height %.0f): %d squares looked at, lowest ground reached %.0f at X %.0f Y %.0f (the floor is %.0f)"),
					High[Start], Reached, High[Lowest], Arrival.X + (Lowest % N - N / 2) * Cell, Arrival.Y + (Lowest / N - N / 2) * Cell, Low);
				// The way down, a point every fifty metres.
				TArray<int32> Way;
				for (int32 At = Lowest; At >= 0; At = Came[At]) { Way.Add(At); }
				for (int32 i = Way.Num() - 1; i >= 0; i -= 20)
				{
					UE_LOG(LogParagonWorld, Display, TEXT("GROUNDWALK way X %.0f Y %.0f Z %.0f"), Arrival.X + (Way[i] % N - N / 2) * Cell, Arrival.Y + (Way[i] / N - N / 2) * Cell, High[Way[i]]);
				}
				UE_LOG(LogParagonWorld, Display, TEXT("GROUNDWALK way is %.0f m long"), Way.Num() * Cell / 100.f);
				// Floor joined on the flat to the open plain south of the rock, and the roomy spots of it nearest the arrival.
				TArray<uint8> Joined;
				Joined.Init(0, N * N);
				TArray<int32> Flat;
				for (int32 X = 0; X < N; ++X)
				{
					if (High[X] > -1e8f && High[X] < Low + 60.f) { Joined[X] = 1; Flat.Add(X); }
				}
				for (int32 Head = 0; Head < Flat.Num(); ++Head)
				{
					const int32 At = Flat[Head], X = At % N, Y = At / N;
					const int32 Next[4] = { X > 0 ? At - 1 : -1, X < N - 1 ? At + 1 : -1, Y > 0 ? At - N : -1, Y < N - 1 ? At + N : -1 };
					for (int32 To : Next)
					{
						if (To >= 0 && !Joined[To] && High[To] > -1e8f && High[To] < Low + 60.f) { Joined[To] = 1; Flat.Add(To); }
					}
				}
				for (int32 Room = 3; Room <= 8; Room += 5)
				{
					int32 Best = -1;
					float BestFar = BIG_NUMBER;
					for (int32 At : Flat)
					{
						const int32 X = At % N, Y = At / N;
						bool bRoomy = X >= Room && Y >= Room && X < N - Room && Y < N - Room;
						for (int32 DY = -Room; bRoomy && DY <= Room; ++DY) { for (int32 DX = -Room; bRoomy && DX <= Room; ++DX) { bRoomy = Joined[(Y + DY) * N + X + DX] != 0; } }
						const float Far = FVector2D((X - N / 2) * Cell, (Y - N / 2) * Cell).Size();
						if (bRoomy && Far < BestFar) { BestFar = Far; Best = At; }
					}
					UE_LOG(LogParagonWorld, Display, TEXT("GROUNDWALK floor joined to the plain: %d squares; nearest with %.0f m clear every way is %.0f m from the arrival at X %.0f Y %.0f"),
						Flat.Num(), Room * Cell / 100.f, BestFar / 100.f, Best >= 0 ? Arrival.X + (Best % N - N / 2) * Cell : 0.f, Best >= 0 ? Arrival.Y + (Best / N - N / 2) * Cell : 0.f);
				}
				// A map of it, 25 m a letter, north at the top: '.' floor joined to the plain, 'o' other floor, '#' rock, 'A' arrival.
				for (int32 Y = N - 5; Y >= 0; Y -= 10)
				{
					FString Text;
					for (int32 X = 5; X < N; X += 10)
					{
						const int32 At = Y * N + X;
						Text += (FMath::Abs(X - N / 2) <= 5 && FMath::Abs(Y - N / 2) <= 5) ? TEXT("A") : Joined[At] ? TEXT(".") : High[At] < Low + 60.f ? TEXT("o") : TEXT("#");
					}
					UE_LOG(LogParagonWorld, Display, TEXT("GROUNDWALK %s"), *Text);
				}
			}
		}
	}
	bBuilt = true;
	return true;
}

bool APWZoneCanyon::Build(const FPWZoneDef& Def)
{
	if (!Super::Build(Def))
	{
		return false;
	}
	// The level's own start is a ledge in the rock that nobody can walk off (measured: half a hectare, 21 m and more
	// above everything round it). Heroes arrive at the foot of the rock, on the plain, in an alcove of its south face;
	// the ledges above keep their camps.
	const FVector Foot(19000.f, -21500.f, 100.f);
	FVector Feet;
	if (GroundUnder(Foot + FVector(0.f, 0.f, 300.f), Feet) && Feet.Z < 200.f)
	{
		CampsRound = Arrival;
		Arrival = Feet;
		ArrivalYaw = -90.f;
		for (FPWZoneAnchor& Spot : Anchors)
		{
			if (Spot.AnchorId == FName(TEXT("Arrive"))) { Spot.Location = Arrival; Spot.Facing = FRotator(0.f, ArrivalYaw, 0.f); }
		}
		Walkable(Arrival + FVector(0.f, 0.f, 500.f), FVector(12000.f, 12000.f, 2500.f));
	}
	Dress();
	return true;
}

void APWZoneCanyon::Dress()
{
	// The pack's level is a massif on a flat floor (the floor's top is at 100): everything here stands on that floor.
	const float Floor = 100.f;
	static const TCHAR* const RockNames[] = { TEXT("SM_rock_01"), TEXT("SM_rock_02"), TEXT("SM_rock_03"), TEXT("SM_rock_04"), TEXT("SM_rock_05"), TEXT("SM_rock_06"), TEXT("SM_rock_07") };
	TArray<UStaticMesh*> RockMesh;
	TArray<UHierarchicalInstancedStaticMeshComponent*> RockKit;
	auto Many = [this](UStaticMesh* Shape, bool bSolid) -> UHierarchicalInstancedStaticMeshComponent*
	{
		UHierarchicalInstancedStaticMeshComponent* Kit = Shape ? NewObject<UHierarchicalInstancedStaticMeshComponent>(this) : nullptr;
		if (Kit)
		{
			Kit->SetStaticMesh(Shape);
			Kit->SetMobility(EComponentMobility::Movable);
			Kit->SetupAttachment(RootComponent);
			Kit->SetCollisionProfileName(bSolid ? TEXT("BlockAll") : TEXT("NoCollision"));
			Kit->SetCanEverAffectNavigation(bSolid);
			Kit->RegisterComponent();
		}
		return Kit;
	};
	for (const TCHAR* Name : RockNames)
	{
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Canyon_Desert_biome/Meshes/Cliff/%s.%s"), Name, Name));
		RockMesh.Add(Mesh);
		RockKit.Add(Many(Mesh, true));
	}
	if (!RockMesh[6] || !RockMesh[4])
	{
		return;
	}
	FRandomStream Dice(4127);
	FCollisionObjectQueryParams Solid;
	Solid.AddObjectTypesToQuery(ECC_WorldStatic);
	// What stands at a place before anything of ours: the floor, or the pack's own massif.
	auto OnFloor = [this, &Solid, Floor](float X, float Y)
	{
		FHitResult Hit;
		return GetWorld()->LineTraceSingleByObjectType(Hit, FVector(X, Y, 60000.f), FVector(X, Y, -2000.f), Solid, FCollisionQueryParams(NAME_None, false, this)) && Hit.ImpactPoint.Z < Floor + 60.f;
	};
	// Sort 1 to 7 as the pack numbers them. Sink is how much of the rock's height is under the floor.
	auto Rock = [this, &RockMesh, &RockKit, Floor](int32 Sort, float X, float Y, float Scale, float Yaw, float Sink)
	{
		UStaticMesh* Mesh = RockMesh.IsValidIndex(Sort - 1) ? RockMesh[Sort - 1] : nullptr;
		if (!Mesh || !RockKit[Sort - 1])
		{
			return;
		}
		const FBox Box = Mesh->GetBoundingBox();
		const float Z = Floor - Scale * Box.Min.Z - Sink * Scale * (Box.Max.Z - Box.Min.Z);
		RockKit[Sort - 1]->AddInstance(FTransform(FRotator(0.f, Yaw, 0.f), FVector(X, Y, Z), FVector(Scale)), true);
		++Rocks;
	};

	// The camps and the open ground kept clear of rocks: X, Y, clear radius.
	struct FCamp { float X; float Y; const TCHAR* Label; int32 Level; float Yaw; };
	static const FCamp Camps[] = {
		{ 2000.f, -50000.f, TEXT("THE STONE GATE"), 20, 90.f }, { 30000.f, -55000.f, TEXT("THE NEEDLES"), 26, 120.f },
		// Northbank, Juniper Flats and Copper Ridge: the near country.
		{ -27000.f, -44500.f, TEXT("THE CINEMA LOT"), 19, 60.f },
		{ -47000.f, -23000.f, TEXT("THE FLATS"), 21, 0.f }, { -37000.f, -37500.f, TEXT("THE BACK ROW"), 22, -120.f },
		{ -48000.f, 6000.f, TEXT("THE PALM WELLS"), 22, -30.f }, { -60000.f, -9000.f, TEXT("THE FORD"), 23, -60.f },
		// Blackglass Station, Ironwood and The Old Works.
		{ 48000.f, -41500.f, TEXT("THE FREIGHT YARD"), 24, 150.f }, { 33500.f, -42000.f, TEXT("THE SIGNAL BOX"), 25, 60.f },
		{ -57000.f, -62500.f, TEXT("THE STRIP"), 26, 90.f }, { -65000.f, -40500.f, TEXT("THE SEED SHEDS"), 27, -60.f },
		{ 14000.f, -76000.f, TEXT("THE FOUNDRY"), 27, 90.f }, { 23000.f, -82000.f, TEXT("THE PUMP HALL"), 28, 120.f },
		// The Narrows, The Drowned Mile and Mercy Dam.
		{ -29000.f, -65000.f, TEXT("THE NARROWS"), 28, 60.f }, { -47000.f, -81000.f, TEXT("THE ECHO BEND"), 29, 0.f },
		{ -13000.f, -79500.f, TEXT("THE WATERLINE"), 30, -60.f }, { 5500.f, -92500.f, TEXT("THE LOW STREET"), 31, 120.f },
		{ -57750.f, -84700.f, TEXT("THE SPILLWAY"), 32, 45.f },
		// Crown Mesa, the volunteers' own ground.
		{ 40000.f, -70000.f, TEXT("THE MUSTER YARD"), 34, -60.f }, { 52000.f, -70500.f, TEXT("THE FLIGHT LINE"), 35, -120.f }, { 47000.f, -82000.f, TEXT("THE ARMOURY"), 36, 90.f },
	};
	auto NearCamp = [](float X, float Y, float Within)
	{
		for (const FCamp& Camp : Camps)
		{
			if (FMath::Square(Camp.X - X) + FMath::Square(Camp.Y - Y) < FMath::Square(Within)) { return true; }
		}
		return false;
	};
	// The trails (drawn in step 7), known from the start so nothing solid is set down across one.
	static const FVector2D TrailA[] = { FVector2D(19000.f, -23500.f), FVector2D(12000.f, -29000.f), FVector2D(4000.f, -36000.f), FVector2D(2000.f, -47000.f) };
	static const FVector2D TrailB[] = { FVector2D(2000.f, -47000.f), FVector2D(16000.f, -56000.f), FVector2D(30000.f, -60000.f), FVector2D(44000.f, -62000.f), FVector2D(50000.f, -76000.f) };
	static const FVector2D TrailC[] = { FVector2D(2000.f, -47000.f), FVector2D(-8000.f, -48000.f), FVector2D(-18000.f, -50000.f) };
	static const FVector2D TrailD[] = { FVector2D(4000.f, -36000.f), FVector2D(-12000.f, -33000.f), FVector2D(-28000.f, -30000.f), FVector2D(-40000.f, -28000.f), FVector2D(-47000.f, -16000.f), FVector2D(-52000.f, -8000.f) };
	static const FVector2D TrailE[] = { FVector2D(-40000.f, -28000.f), FVector2D(-54000.f, -34000.f), FVector2D(-66000.f, -44000.f) };
	// (And to the districts built since: the Old Works, Blackglass Station, Crown Mesa, the Drowned Mile, the drive-in.)
	static const FVector2D TrailF[] = { FVector2D(2000.f, -47000.f), FVector2D(8000.f, -60000.f), FVector2D(15500.f, -68000.f) };
	static const FVector2D TrailG[] = { FVector2D(19000.f, -23500.f), FVector2D(28500.f, -27500.f), FVector2D(36000.f, -33000.f) };
	static const FVector2D TrailH[] = { FVector2D(44000.f, -42500.f), FVector2D(40000.f, -52000.f), FVector2D(44000.f, -62000.f), FVector2D(45000.f, -65000.f) };
	static const FVector2D TrailI[] = { FVector2D(8500.f, -79000.f), FVector2D(5000.f, -83500.f), FVector2D(2500.f, -86500.f) };
	static const FVector2D TrailJ[] = { FVector2D(-40000.f, -28000.f), FVector2D(-41500.f, -33000.f), FVector2D(-43500.f, -37000.f) };
	struct FTrail { const FVector2D* Points; int32 Count; };
	static const FTrail Trails[] = { { TrailA, UE_ARRAY_COUNT(TrailA) }, { TrailB, UE_ARRAY_COUNT(TrailB) }, { TrailC, UE_ARRAY_COUNT(TrailC) }, { TrailD, UE_ARRAY_COUNT(TrailD) }, { TrailE, UE_ARRAY_COUNT(TrailE) },
		{ TrailF, UE_ARRAY_COUNT(TrailF) }, { TrailG, UE_ARRAY_COUNT(TrailG) }, { TrailH, UE_ARRAY_COUNT(TrailH) }, { TrailI, UE_ARRAY_COUNT(TrailI) }, { TrailJ, UE_ARRAY_COUNT(TrailJ) } };
	auto NearTrail = [](float X, float Y, float Within)
	{
		for (const FTrail& Trail : Trails)
		{
			for (int32 Leg = 0; Leg + 1 < Trail.Count; ++Leg)
			{
				if (FMath::PointDistToSegment(FVector(X, Y, 0.f), FVector(Trail.Points[Leg].X, Trail.Points[Leg].Y, 0.f), FVector(Trail.Points[Leg + 1].X, Trail.Points[Leg + 1].Y, 0.f)) < Within) { return true; }
			}
		}
		return false;
	};
	// The built places, which rocks keep out of: the town, the mill and the ford.
	auto NearPlace = [](float X, float Y)
	{
		return IsBuiltOn(X, Y, 0.f) || FVector2D::Distance(FVector2D(X, Y), FVector2D(8000.f, -33000.f)) < 9500.f || FVector2D::Distance(FVector2D(X, Y), FVector2D(-40000.f, -31000.f)) < 9000.f || FVector2D::Distance(FVector2D(X, Y), FVector2D(-53000.f, -2000.f)) < 13000.f;
	};

	// 1. The rim: cliffs shoulder to shoulder round the country (about a kilometre across, south and west of the pack's
	// massif, which is its north-east wall), and mountains standing behind them so the eye never reaches bare floor.
	{
		static const FVector2D Wall[] = { FVector2D(-33000.f, 22000.f), FVector2D(-72000.f, 22000.f), FVector2D(-72000.f, -100000.f), FVector2D(62000.f, -100000.f), FVector2D(62000.f, -22000.f) };
		// (The mountains are the canyon's own tall butte at four and five times the size: another pack's mountains do not
		// take this rock, the wide cliffs break into shards that large, and anything that tall throws a shadow across the
		// whole country, so these throw none.)
		UStaticMesh* Mountain = RockMesh[6];
		UHierarchicalInstancedStaticMeshComponent* Range = Many(Mountain, false);
		if (Range) { Range->SetCastShadow(false); }
		for (int32 Side = 0; Side + 1 < UE_ARRAY_COUNT(Wall); ++Side)
		{
			const FVector2D Along = (Wall[Side + 1] - Wall[Side]);
			const float Length = Along.Size();
			const FVector2D Dir = Along / Length, Outward(-Dir.Y, Dir.X);
			const float WallYaw = FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X));
			for (float At = 0.f; At < Length; At += Dice.FRandRange(3400.f, 4400.f))
			{
				const FVector2D Spot = Wall[Side] + Dir * At + Outward * Dice.FRandRange(-900.f, 900.f);
				const int32 Sort = Dice.FRand() < 0.25f ? 7 : Dice.FRand() < 0.5f ? 6 : 5;
				Rock(Sort, Spot.X, Spot.Y, Sort == 7 ? Dice.FRandRange(1.5f, 2.1f) : Dice.FRandRange(2.6f, 3.6f), WallYaw + Dice.FRandRange(-25.f, 25.f) + (Dice.FRand() < 0.5f ? 180.f : 0.f), 0.12f);
			}
			for (float At = 4000.f; Range && At < Length + 8000.f; At += Dice.FRandRange(8000.f, 12000.f))
			{
				const float Scale = Dice.FRandRange(3.6f, 5.6f);
				const FVector2D Spot = Wall[Side] + Dir * At + Outward * Dice.FRandRange(13000.f, 26000.f);
				const FBox Box = Mountain->GetBoundingBox();
				Range->AddInstance(FTransform(FRotator(0.f, Dice.FRandRange(0.f, 360.f), 0.f), FVector(Spot.X, Spot.Y, Floor - Scale * Box.Min.Z - 0.15f * Scale * (Box.Max.Z - Box.Min.Z)), FVector(Scale, Scale, Scale * Dice.FRandRange(0.55f, 0.85f))), true);
				++Mountains;
			}
		}
	}

	// 2. The Standing Stones: tall buttes alone on the flat, each with broken rock at its foot.
	{
		static const FVector2D Buttes[] = { FVector2D(22000.f, -49000.f), FVector2D(41000.f, -47000.f), FVector2D(56000.f, -52000.f), FVector2D(43000.f, -71000.f), FVector2D(57000.f, -79000.f),
			FVector2D(17000.f, -69000.f), FVector2D(26000.f, -91000.f), FVector2D(8000.f, -88000.f), FVector2D(48000.f, -92000.f) };
		for (const FVector2D& Butte : Buttes)
		{
			// (Not where a district has since been built.)
			if (IsBuiltOn(Butte.X, Butte.Y, 3500.f)) { continue; }
			Rock(7, Butte.X, Butte.Y, Dice.FRandRange(2.f, 3.f), Dice.FRandRange(0.f, 360.f), 0.08f);
			if (Dice.FRand() < 0.6f)
			{
				const float Turn = Dice.FRandRange(0.f, 360.f);
				Rock(7, Butte.X + FMath::Cos(FMath::DegreesToRadians(Turn)) * 3400.f, Butte.Y + FMath::Sin(FMath::DegreesToRadians(Turn)) * 3400.f, Dice.FRandRange(1.6f, 2.3f), Dice.FRandRange(0.f, 360.f), 0.1f);
			}
			for (int32 i = 0; i < 7; ++i)
			{
				const float Turn = Dice.FRandRange(0.f, 360.f), Out = Dice.FRandRange(3400.f, 5600.f);
				const float X = Butte.X + FMath::Cos(FMath::DegreesToRadians(Turn)) * Out, Y = Butte.Y + FMath::Sin(FMath::DegreesToRadians(Turn)) * Out;
				if (!NearCamp(X, Y, 3000.f) && !NearTrail(X, Y, 900.f) && !IsBuiltOn(X, Y, 0.f)) { Rock(Dice.FRand() < 0.5f ? 4 : 3, X, Y, Dice.FRandRange(1.3f, 2.3f), Dice.FRandRange(0.f, 360.f), 0.35f); }
			}
		}
	}

	// 3. The Stone Gate: two great pillars either side of the way south from the massif.
	Rock(7, -6000.f, -44000.f, 2.2f, 20.f, 0.08f);
	Rock(7, 10000.f, -44500.f, 2.4f, 200.f, 0.08f);
	Rock(4, -10500.f, -46000.f, 2.f, 70.f, 0.3f);
	Rock(4, 14500.f, -47000.f, 2.2f, 140.f, 0.3f);

	// 4. The Long Draw: a winding canyon with a wall each side, shut at its far end.
	{
		static const FVector2D Path[] = { FVector2D(-18000.f, -50000.f), FVector2D(-30000.f, -58000.f), FVector2D(-28000.f, -72000.f), FVector2D(-40000.f, -82000.f), FVector2D(-54000.f, -80000.f), FVector2D(-62000.f, -90000.f) };
		for (int32 Leg = 0; Leg + 1 < UE_ARRAY_COUNT(Path); ++Leg)
		{
			const FVector2D Along = Path[Leg + 1] - Path[Leg];
			const float Length = Along.Size();
			const FVector2D Dir = Along / Length, Across(-Dir.Y, Dir.X);
			const float WallYaw = FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X));
			for (float At = 0.f; At < Length; At += 3300.f)
			{
				for (int32 Side = -1; Side <= 1; Side += 2)
				{
					const FVector2D Spot = Path[Leg] + Dir * At + Across * (Side * Dice.FRandRange(4700.f, 5800.f));
					bool bInWay = false;
					for (int32 Other = 0; Other + 1 < UE_ARRAY_COUNT(Path); ++Other)
					{
						bInWay |= FMath::PointDistToSegment(FVector(Spot.X, Spot.Y, 0.f), FVector(Path[Other].X, Path[Other].Y, 0.f), FVector(Path[Other + 1].X, Path[Other + 1].Y, 0.f)) < 4200.f;
					}
					if (bInWay || !OnFloor(Spot.X, Spot.Y)) { continue; }
					const int32 Sort = Dice.FRand() < 0.45f ? 6 : Dice.FRand() < 0.6f ? 5 : 4;
					Rock(Sort, Spot.X, Spot.Y, Sort == 4 ? Dice.FRandRange(2.1f, 2.7f) : Dice.FRandRange(1.7f, 2.4f), WallYaw + Dice.FRandRange(-20.f, 20.f) + (Dice.FRand() < 0.5f ? 180.f : 0.f), 0.12f);
				}
			}
		}
		Rock(6, -66000.f, -94500.f, 2.4f, 120.f, 0.12f);
		Rock(5, -63500.f, -97000.f, 2.4f, 30.f, 0.12f);
	}

	// 5. Red Ford: palms about a hollow, with low rock round its north side.
	{
		const FVector2D Ford(-53000.f, -2000.f);
		static const TCHAR* const PalmNames[] = { TEXT("SM_palm_tree_01"), TEXT("SM_palm_tree_02"), TEXT("SM_palm_tree_03"), TEXT("SM_palm_tree_04"), TEXT("SM_palm_tree_05"), TEXT("SM_palm_tree_06") };
		for (const TCHAR* Name : PalmNames)
		{
			UHierarchicalInstancedStaticMeshComponent* Palms = Many(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Canyon_Desert_biome/Meshes/Tree/%s.%s"), Name, Name)), false);
			for (int32 i = 0; Palms && i < 13; ++i)
			{
				const float Turn = Dice.FRandRange(0.f, 360.f), Out = FMath::Sqrt(Dice.FRand()) * 8500.f;
				const float X = Ford.X + FMath::Cos(FMath::DegreesToRadians(Turn)) * Out, Y = Ford.Y + FMath::Sin(FMath::DegreesToRadians(Turn)) * Out;
				if (NearCamp(X, Y, 1500.f)) { continue; }
				Palms->AddInstance(FTransform(FRotator(0.f, Dice.FRandRange(0.f, 360.f), 0.f), FVector(X, Y, Floor - 10.f), FVector(Dice.FRandRange(0.9f, 1.5f))), true);
				++Plants;
			}
		}
		static const TCHAR* const GrassNames[] = { TEXT("Grass/SM_grass_Clamp"), TEXT("Grass/SM_plant_01_Group"), TEXT("Flowers/SM_flower_clamp"), TEXT("Flowers/SM_flower_clamp_02") };
		for (const TCHAR* Name : GrassNames)
		{
			const FString Short = FPaths::GetCleanFilename(Name);
			UHierarchicalInstancedStaticMeshComponent* Grass = Many(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Canyon_Desert_biome/Meshes/%s.%s"), Name, *Short)), false);
			if (Grass) { Grass->SetCastShadow(false); }
			for (int32 i = 0; Grass && i < 260; ++i)
			{
				const float Turn = Dice.FRandRange(0.f, 360.f), Out = FMath::Sqrt(Dice.FRand()) * 10000.f;
				Grass->AddInstance(FTransform(FRotator(0.f, Dice.FRandRange(0.f, 360.f), 0.f), FVector(Ford.X + FMath::Cos(FMath::DegreesToRadians(Turn)) * Out, Ford.Y + FMath::Sin(FMath::DegreesToRadians(Turn)) * Out, Floor), FVector(Dice.FRandRange(1.2f, 2.4f))), true);
				++Plants;
			}
		}
		for (int32 i = 0; i < 9; ++i)
		{
			const float Turn = 20.f + i * 19.f;
			Rock(i % 3 == 0 ? 5 : i % 3 == 1 ? 3 : 4, Ford.X + FMath::Cos(FMath::DegreesToRadians(Turn)) * 12000.f, Ford.Y + FMath::Sin(FMath::DegreesToRadians(Turn)) * 12000.f, Dice.FRandRange(1.4f, 2.2f), Turn + 90.f + Dice.FRandRange(-20.f, 20.f), 0.25f);
		}
	}

	// 6. Loose rock about the open flat, so no stretch of it is bare. Clear of the camps and of the pack's own massif.
	for (int32 i = 0; i < 520; ++i)
	{
		const float X = Dice.FRandRange(-70000.f, 60000.f), Y = Dice.FRandRange(-98000.f, 20000.f);
		if (NearCamp(X, Y, 2600.f) || NearTrail(X, Y, 700.f) || NearPlace(X, Y) || FVector::Dist2D(FVector(X, Y, 0.f), Arrival) < 4000.f || !OnFloor(X, Y)) { continue; }
		const bool bBig = (i % 6) == 0;
		Rock(bBig ? 4 : Dice.FRand() < 0.5f ? 1 : 3, X, Y, bBig ? Dice.FRandRange(1.f, 1.7f) : Dice.FRandRange(0.5f, 1.4f), Dice.FRandRange(0.f, 360.f), 0.3f);
	}
	{
		static const TCHAR* const StoneNames[] = { TEXT("SM_stone_01"), TEXT("SM_stone_02"), TEXT("SM_stone_03") };
		for (const TCHAR* Name : StoneNames)
		{
			UHierarchicalInstancedStaticMeshComponent* Stones = Many(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Canyon_Desert_biome/Meshes/Stones/%s.%s"), Name, Name)), false);
			if (Stones) { Stones->SetCastShadow(false); }
			for (int32 i = 0; Stones && i < 900; ++i)
			{
				const float X = Dice.FRandRange(-71000.f, 61000.f), Y = Dice.FRandRange(-99000.f, 21000.f);
				Stones->AddInstance(FTransform(FRotator(0.f, Dice.FRandRange(0.f, 360.f), 0.f), FVector(X, Y, Floor - 4.f), FVector(Dice.FRandRange(1.5f, 4.f))), true);
			}
		}
	}

	// 7. Trails: a track seven metres wide between two lines of stones, from the gate to each neighbourhood, with a
	// cairn where trails meet. (The floor cannot be cut or painted, so the stones are the road.)
	{
		UHierarchicalInstancedStaticMeshComponent* Kerb[2] = {
			Many(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Canyon_Desert_biome/Meshes/Stones/SM_stone_01.SM_stone_01")), false),
			Many(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Canyon_Desert_biome/Meshes/Stones/SM_stone_02.SM_stone_02")), false) };
		for (const FTrail& Trail : Trails)
		{
			for (int32 Leg = 0; Leg + 1 < Trail.Count; ++Leg)
			{
				const FVector2D Along = Trail.Points[Leg + 1] - Trail.Points[Leg];
				const float Length = Along.Size();
				const FVector2D Dir = Along / Length, Across(-Dir.Y, Dir.X);
				for (float At = 0.f; At < Length; At += Dice.FRandRange(200.f, 320.f))
				{
					for (int32 Side = -1; Side <= 1; Side += 2)
					{
						const FVector2D Spot = Trail.Points[Leg] + Dir * (At + Dice.FRandRange(-90.f, 90.f)) + Across * (Side * Dice.FRandRange(340.f, 400.f));
						UHierarchicalInstancedStaticMeshComponent* Stones = Kerb[Dice.FRand() < 0.5f ? 0 : 1];
						if (Stones && OnFloor(Spot.X, Spot.Y))
						{
							Stones->AddInstance(FTransform(FRotator(0.f, Dice.FRandRange(0.f, 360.f), 0.f), FVector(Spot.X, Spot.Y, Floor - 3.f), FVector(Dice.FRandRange(1.6f, 3.2f))), true);
							++TrailStones;
						}
					}
				}
			}
			// A cairn at each end: three rocks, one on another.
			for (int32 End = 0; End < 2; ++End)
			{
				const FVector2D Spot = Trail.Points[End ? Trail.Count - 1 : 0] + FVector2D(650.f, 250.f);
				if (!RockKit[0] || !OnFloor(Spot.X, Spot.Y)) { continue; }
				const FBox Box = RockMesh[0]->GetBoundingBox();
				float Top = Floor;
				for (int32 Stone = 0; Stone < 3; ++Stone)
				{
					const float Scale = 0.34f - 0.09f * Stone;
					RockKit[0]->AddInstance(FTransform(FRotator(0.f, Dice.FRandRange(0.f, 360.f), 0.f), FVector(Spot.X, Spot.Y, Top - Scale * Box.Min.Z - 25.f), FVector(Scale, Scale * 1.6f, Scale)), true);
					Top += Scale * (Box.Max.Z - Box.Min.Z) - 50.f;
				}
				++Cairns;
			}
		}
	}

	// 8. Mesas and broken rock inside the country, wherever there is open floor clear of camps, trails and the built places.
	for (int32 i = 0; i < 70; ++i)
	{
		const float X = Dice.FRandRange(-68000.f, 58000.f), Y = Dice.FRandRange(-96000.f, 18000.f);
		bool bOpen = !NearCamp(X, Y, 6000.f) && !NearTrail(X, Y, 3600.f) && !NearPlace(X, Y);
		for (int32 Side = 0; bOpen && Side < 8; ++Side)
		{
			bOpen = OnFloor(X + FMath::Cos(Side * UE_PI / 4.f) * 3000.f, Y + FMath::Sin(Side * UE_PI / 4.f) * 3000.f);
		}
		if (!bOpen) { continue; }
		const bool bTall = (i % 3) == 0;
		Rock(bTall ? 7 : (i % 3) == 1 ? 6 : 4, X, Y, bTall ? Dice.FRandRange(1.2f, 2.2f) : Dice.FRandRange(1.2f, 2.2f), Dice.FRandRange(0.f, 360.f), bTall ? 0.08f : 0.2f);
		for (int32 Scree = 0; Scree < 4; ++Scree)
		{
			const float Turn = Dice.FRandRange(0.f, 2.f * UE_PI), Out = Dice.FRandRange(2400.f, 4200.f);
			const float SX = X + FMath::Cos(Turn) * Out, SY = Y + FMath::Sin(Turn) * Out;
			if (OnFloor(SX, SY) && !NearTrail(SX, SY, 1200.f)) { Rock(Dice.FRand() < 0.5f ? 3 : 1, SX, SY, Dice.FRandRange(0.7f, 1.5f), Dice.FRandRange(0.f, 360.f), 0.35f); }
		}
	}

	// 9. Ground cover: scrub, grass, flowers and small stones in clumps over the whole country, thickest by the trails.
	// Nothing here is solid or casts a shadow, and none of it is drawn from far off.
	{
		static const TCHAR* const CoverNames[] = { TEXT("Grass/SM_grass_Clamp"), TEXT("Grass/SM_plant_01_Group"), TEXT("Grass/SM_grass_01"), TEXT("Flowers/SM_flower_clamp"), TEXT("Flowers/SM_flower_clamp_02"),
			TEXT("Stones/SM_stone_04"), TEXT("Stones/SM_stone_05") };
		TArray<UHierarchicalInstancedStaticMeshComponent*> Cover;
		for (const TCHAR* Name : CoverNames)
		{
			const FString Short = FPaths::GetCleanFilename(Name);
			UHierarchicalInstancedStaticMeshComponent* Kit = Many(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Canyon_Desert_biome/Meshes/%s.%s"), Name, *Short)), false);
			if (Kit) { Kit->SetCastShadow(false); Kit->SetCullDistances(11000, 16000); Cover.Add(Kit); }
		}
		for (int32 Clump = 0; Cover.Num() > 0 && Clump < 1500; ++Clump)
		{
			float X = Dice.FRandRange(-70000.f, 60000.f), Y = Dice.FRandRange(-98000.f, 20000.f);
			// (Two clumps in three are pulled to within thirty metres of a trail.)
			if ((Clump % 3) != 0)
			{
				const FTrail& Trail = Trails[Dice.RandRange(0, UE_ARRAY_COUNT(Trails) - 1)];
				const int32 Leg = Dice.RandRange(0, Trail.Count - 2);
				const FVector2D On = FMath::Lerp(Trail.Points[Leg], Trail.Points[Leg + 1], Dice.FRand());
				const float Turn = Dice.FRandRange(0.f, 2.f * UE_PI), Out = Dice.FRandRange(500.f, 3000.f);
				X = On.X + FMath::Cos(Turn) * Out; Y = On.Y + FMath::Sin(Turn) * Out;
			}
			if (!OnFloor(X, Y)) { continue; }
			const int32 Count = Dice.RandRange(6, 14);
			const int32 Main = Dice.RandRange(0, Cover.Num() - 1);
			for (int32 i = 0; i < Count; ++i)
			{
				const float Turn = Dice.FRandRange(0.f, 2.f * UE_PI), Out = FMath::Sqrt(Dice.FRand()) * 900.f;
				const float PX = X + FMath::Cos(Turn) * Out, PY = Y + FMath::Sin(Turn) * Out;
				if (NearTrail(PX, PY, 330.f)) { continue; }
				UHierarchicalInstancedStaticMeshComponent* Kit = Cover[Dice.FRand() < 0.6f ? Main : Dice.RandRange(0, Cover.Num() - 1)];
				Kit->AddInstance(FTransform(FRotator(0.f, Dice.FRandRange(0.f, 360.f), 0.f), FVector(PX, PY, Floor - 2.f), FVector(Dice.FRandRange(1.f, 1.7f))), true);
				++Plants;
			}
		}
		// A shade tree here and there (the pack's one broad tree: a wood of them shuts out the sky).
		if (UHierarchicalInstancedStaticMeshComponent* Shade = Many(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Canyon_Desert_biome/Meshes/Tree/SM_Tree_Bush.SM_Tree_Bush")), false))
		{
			for (int32 i = 0; i < 40; ++i)
			{
				const float X = Dice.FRandRange(-68000.f, 58000.f), Y = Dice.FRandRange(-96000.f, 18000.f);
				if (OnFloor(X, Y) && !NearTrail(X, Y, 1200.f) && !NearCamp(X, Y, 3000.f)) { Shade->AddInstance(FTransform(FRotator(0.f, Dice.FRandRange(0.f, 360.f), 0.f), FVector(X, Y, Floor - 10.f), FVector(Dice.FRandRange(0.7f, 1.f))), true); ++Plants; }
			}
		}
		// Palms in threes and fours where the ground is open.
		UHierarchicalInstancedStaticMeshComponent* Palm[2] = {
			Many(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Canyon_Desert_biome/Meshes/Tree/SM_palm_tree_02.SM_palm_tree_02")), false),
			Many(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Canyon_Desert_biome/Meshes/Tree/SM_palm_tree_05.SM_palm_tree_05")), false) };
		for (int32 Stand = 0; Stand < 45; ++Stand)
		{
			const float X = Dice.FRandRange(-68000.f, 58000.f), Y = Dice.FRandRange(-96000.f, 18000.f);
			if (!OnFloor(X, Y) || NearTrail(X, Y, 900.f) || NearCamp(X, Y, 2200.f)) { continue; }
			for (int32 i = 0; i < 4; ++i)
			{
				UHierarchicalInstancedStaticMeshComponent* Kit = Palm[i % 2];
				const float PX = X + Dice.FRandRange(-700.f, 700.f), PY = Y + Dice.FRandRange(-700.f, 700.f);
				if (Kit && OnFloor(PX, PY)) { Kit->AddInstance(FTransform(FRotator(0.f, Dice.FRandRange(0.f, 360.f), 0.f), FVector(PX, PY, Floor - 10.f), FVector(Dice.FRandRange(0.8f, 1.4f))), true); ++Plants; }
			}
		}
	}

	// 10. The camps: tents in a ring about each one, with stores and a table between them. (Cave camp pack; without it a
	// camp is villains on bare ground, as before.)
	{
		static const TCHAR* const TentNames[] = { TEXT("SM_tent_01"), TEXT("SM_tent_02"), TEXT("SM_tent_06"), TEXT("SM_tent_09"), TEXT("SM_tent_11"), TEXT("SM_tent_13") };
		static const TCHAR* const StoreNames[] = { TEXT("SM_crate_group_01"), TEXT("SM_barrel_02"), TEXT("SM_crate_02"), TEXT("SM_barrel_01"), TEXT("SM_table_group_04") };
		TArray<UHierarchicalInstancedStaticMeshComponent*> TentKit, StoreKit;
		for (const TCHAR* Name : TentNames) { if (UHierarchicalInstancedStaticMeshComponent* Kit = Many(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Cave_Camp/Meshes/Props_02/%s.%s"), Name, Name)), true)) { TentKit.Add(Kit); } }
		for (const TCHAR* Name : StoreNames) { if (UHierarchicalInstancedStaticMeshComponent* Kit = Many(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Cave_Camp/Meshes/Props_02/%s.%s"), Name, Name)), true)) { StoreKit.Add(Kit); } }
		for (const FCamp& Camp : Camps)
		{
			const float Start = Dice.FRandRange(0.f, 360.f);
			for (int32 i = 0; TentKit.Num() > 0 && i < 6; ++i)
			{
				// (A gap in the ring on the side the camp faces, so there is a way in.)
				const float Turn = FMath::DegreesToRadians(Start + i * 60.f + Dice.FRandRange(-12.f, 12.f)), Out = Dice.FRandRange(1250.f, 1600.f);
				const float X = Camp.X + FMath::Cos(Turn) * Out, Y = Camp.Y + FMath::Sin(Turn) * Out;
				if (i == 0 || !OnFloor(X, Y) || NearTrail(X, Y, 700.f)) { continue; }
				TentKit[Dice.RandRange(0, TentKit.Num() - 1)]->AddInstance(FTransform(FRotator(0.f, FMath::RadiansToDegrees(Turn) + 90.f + Dice.FRandRange(-15.f, 15.f), 0.f), FVector(X, Y, Floor), FVector(1.25f)), true);
				++Tents;
				if (StoreKit.Num() > 0)
				{
					const float Side = Turn + 0.33f;
					StoreKit[Dice.RandRange(0, StoreKit.Num() - 1)]->AddInstance(FTransform(FRotator(0.f, Dice.FRandRange(0.f, 360.f), 0.f), FVector(Camp.X + FMath::Cos(Side) * (Out - 250.f), Camp.Y + FMath::Sin(Side) * (Out - 250.f), Floor), FVector(1.f)), true);
				}
			}
		}
	}

	// 11. Thornwind Canyon, the town by the gate: round timber houses either side of the trail, with stores and fences.
	// (Forest village pack.) No camp stands here: it is the safe end of the zone.
	{
		const FVector2D Town(8000.f, -33000.f);
		static const TCHAR* const HouseNames[] = { TEXT("SM_round_house02"), TEXT("SM_small_wood_building"), TEXT("SM_small_circular_building") };
		TArray<UHierarchicalInstancedStaticMeshComponent*> HouseKit;
		for (const TCHAR* Name : HouseNames) { if (UHierarchicalInstancedStaticMeshComponent* Kit = Many(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Forest_village/Meshes/Kit/%s.%s"), Name, Name)), true)) { HouseKit.Add(Kit); } }
		UHierarchicalInstancedStaticMeshComponent* Stores = Many(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Forest_village/Meshes/Door/SM_crate_group.SM_crate_group")), true);
		for (int32 i = 0; HouseKit.Num() > 0 && i < 14; ++i)
		{
			const float Turn = FMath::DegreesToRadians(i * 360.f / 14.f + Dice.FRandRange(-8.f, 8.f)), Out = (i % 2) ? Dice.FRandRange(2600.f, 3600.f) : Dice.FRandRange(5200.f, 7000.f);
			const float X = Town.X + FMath::Cos(Turn) * Out, Y = Town.Y + FMath::Sin(Turn) * Out;
			if (!OnFloor(X, Y) || NearTrail(X, Y, 1500.f)) { continue; }
			// (The big round house on the outer ring, the small buildings inside it.)
			UHierarchicalInstancedStaticMeshComponent* Kit = HouseKit[(i % 2) ? FMath::Min(HouseKit.Num() - 1, 1 + (i / 2) % 2) : 0];
			Kit->AddInstance(FTransform(FRotator(0.f, FMath::RadiansToDegrees(Turn) + 180.f, 0.f), FVector(X, Y, Floor), FVector((i % 2) ? 1.3f : 1.f)), true);
			++Houses;
			if (Stores) { Stores->AddInstance(FTransform(FRotator(0.f, Dice.FRandRange(0.f, 360.f), 0.f), FVector(Town.X + FMath::Cos(Turn + 0.2f) * (Out - 900.f), Town.Y + FMath::Sin(Turn + 0.2f) * (Out - 900.f), Floor), FVector(1.f)), true); }
		}
	}

	// 12. Windmill Flats: the mill itself (the pack's own assembled one), and Red Ford's water.
	{
		UWorld* World = GetWorld();
		FActorSpawnParameters How;
		How.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		UClass* MillClass = LoadClass<AActor>(nullptr, TEXT("/Game/Old_Windmill/Blueprint/BPP_L_PLA_Mill.BPP_L_PLA_Mill_C"));
		if (MillClass && World && World->SpawnActor<AActor>(MillClass, FVector(-38000.f, -30000.f, Floor), FRotator(0.f, 30.f, 0.f), How)) { ++Mills; UE_LOG(LogParagonWorld, Display, TEXT("Zone Canyon: the assembled mill is in")); }
		UClass* SailClass = LoadClass<AActor>(nullptr, TEXT("/Game/Old_Windmill/Blueprint/BP_windmill.BP_windmill_C"));
		if (SailClass && World && World->SpawnActor<AActor>(SailClass, FVector(-44000.f, -35000.f, Floor), FRotator(0.f, -40.f, 0.f), How)) { ++Mills; }
		if (UStaticMesh* Water = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Old_Windmill/Meshes/Water/SM_water_plane.SM_water_plane")))
		{
			UStaticMeshComponent* Pool = NewObject<UStaticMeshComponent>(this);
			Pool->SetStaticMesh(Water);
			Pool->SetMobility(EComponentMobility::Movable);
			Pool->SetupAttachment(RootComponent);
			Pool->SetCollisionProfileName(TEXT("NoCollision"));
			Pool->SetCanEverAffectNavigation(false);
			Pool->SetCastShadow(false);
			Pool->RegisterComponent();
			Pool->SetWorldTransform(FTransform(FRotator::ZeroRotator, FVector(-53000.f, -2000.f, Floor + 6.f), FVector(0.55f, 0.42f, 1.f)));
			++Pools;
		}
	}

	// 13. The districts round Thornwind Canyon (PWZoneReach.cpp).
	Districts([this, &NearCamp, &NearTrail, &NearPlace](float X, float Y, float Room)
	{
		// (And the open plain the Last Ferry landing is set down on, with its river and far bank: PWCrossing.cpp.)
		return NearCamp(X, Y, 2600.f + Room) || NearTrail(X, Y, 700.f + Room) || NearPlace(X, Y) || IsBuiltOn(X, Y, Room) || FVector::Dist2D(FVector(X, Y, 0.f), Arrival) < 4000.f + Room
			|| FVector2D::Distance(FVector2D(X, Y), FVector2D(20500.f, -31800.f)) < 8000.f + Room;
	});

	// The camps, each on ground villains can find their way about.
	for (int32 i = 0; i < UE_ARRAY_COUNT(Camps); ++i)
	{
		const FCamp& Camp = Camps[i];
		Mark(FName(*FString::Printf(TEXT("Camp%d"), i + 1)), EPWAnchorKind::GangSpot, FVector(Camp.X, Camp.Y, Floor), Camp.Yaw, FName(TEXT("FirstNation")), Camp.Label);
		Anchors.Last().Level = Camp.Level;
		Walkable(FVector(Camp.X, Camp.Y, Floor + 500.f), FVector(9000.f, 9000.f, 2500.f));
	}

	// The neighbourhoods: a name on the map, and the ground it covers.
	struct FHood { const TCHAR* Name; float X; float Y; float Radius; };
	const FHood Hoods[] = {
		// The twelve districts of Mercy's Reach, by the names Zone Mastery knows them (Config/ZoneMastery.json).
		// (The rock itself, with the ledges the level's own start is on.)
		{ TEXT("Stormbreak Peak"), float(CampsRound.IsZero() ? Arrival.X : CampsRound.X), float(CampsRound.IsZero() ? Arrival.Y : CampsRound.Y), 30000.f },
		// (Where heroes arrive, and where the town stands: the plain between the rock's south face and the Stone Gate.)
		{ TEXT("Thornwind Canyon"), 9000.f, -31000.f, 15500.f },
		{ TEXT("Northbank"), -18000.f, -39000.f, 11000.f },
		{ TEXT("Juniper Flats"), -42000.f, -31000.f, 13000.f },
		{ TEXT("Copper Ridge"), -54000.f, -4000.f, 17000.f },
		{ TEXT("Blackglass Station"), 44000.f, -38000.f, 12000.f },
		{ TEXT("Ironwood"), -60000.f, -51500.f, 11000.f },
		{ TEXT("The Old Works"), 17500.f, -78500.f, 12000.f },
		{ TEXT("The Narrows"), -34000.f, -68000.f, 15000.f },
		{ TEXT("The Drowned Mile"), -5000.f, -87000.f, 11500.f },
		{ TEXT("Mercy Dam"), -59000.f, -87000.f, 9500.f },
		{ TEXT("Crown Mesa"), 46000.f, -74000.f, 13000.f },
	};
	for (int32 i = 0; i < UE_ARRAY_COUNT(Hoods); ++i)
	{
		Mark(FName(*FString::Printf(TEXT("Hood%d"), i + 1)), EPWAnchorKind::Landmark, FVector(Hoods[i].X, Hoods[i].Y, i == 0 ? float(Arrival.Z) : Floor), 0.f, FName(TEXT("Hood")), Hoods[i].Name);
		Anchors.Last().ClearRadius = Hoods[i].Radius;
	}
	// Places to look at it from (no name, so no pin on the map): where, and which way.
	static const float Views[][3] = { { 15000.f, -25500.f, -150.f }, { 9000.f, -28500.f, -110.f }, { 4000.f, -40000.f, -90.f }, { 6000.f, -53000.f, -20.f }, { 22000.f, -57000.f, -10.f }, { 40000.f, -58000.f, -100.f },
		{ 46000.f, -70000.f, 60.f }, { 30000.f, -84000.f, 30.f }, { -14000.f, -49000.f, -160.f }, { -29000.f, -60000.f, -90.f }, { -44000.f, -80000.f, 180.f },
		{ -58000.f, -86000.f, -135.f }, { -33000.f, -34000.f, 150.f }, { -40000.f, -22000.f, -100.f }, { -47000.f, -9000.f, 120.f }, { -53000.f, -7000.f, 80.f }, { 0.f, -80000.f, 180.f }, { -20000.f, -92000.f, 90.f },
		// (The districts: Northbank's street, the drive-in, the fences, the strip, the works, the station, the drowned street, the dam, the mesa.)
		{ -6500.f, -38000.f, 180.f }, { -20000.f, -34500.f, -110.f }, { -44000.f, -36500.f, -90.f }, { -52300.f, -10500.f, -90.f }, { -61000.f, -41000.f, -90.f }, { -52500.f, -49500.f, -150.f },
		{ 16000.f, -66500.f, -80.f }, { 6500.f, -76000.f, -30.f }, { 36000.f, -42500.f, 55.f }, { 52500.f, -34500.f, -150.f }, { 3500.f, -87000.f, 180.f }, { -15500.f, -84000.f, -15.f },
		{ -54500.f, -82000.f, -130.f }, { 46000.f, -62500.f, -90.f }, { 37500.f, -79500.f, 30.f } };
	for (int32 i = 0; i < UE_ARRAY_COUNT(Views); ++i)
	{
		Mark(FName(*FString::Printf(TEXT("View%d"), i + 1)), EPWAnchorKind::Landmark, FVector(Views[i][0], Views[i][1], Floor), Views[i][2]);
	}
	Pieces += Rocks;
	// Plants are marked for the comic look, ours and the level's own: full black outlines round every blade turn a
	// thicket into scribble, so the ink draws them as faintly as it does tree leaves (stencil 7, read by M_PW_Ink).
	int32 Leafy = 0;
	for (TObjectIterator<UStaticMeshComponent> It; It; ++It)
	{
		const FString Path = (It->GetWorld() == GetWorld() && It->GetStaticMesh()) ? It->GetStaticMesh()->GetPathName() : FString();
		if (Path.Contains(TEXT("/Meshes/Tree/")) || Path.Contains(TEXT("/Meshes/Grass/")) || Path.Contains(TEXT("/Meshes/Flowers/")))
		{
			It->SetRenderCustomDepth(true);
			It->SetCustomDepthStencilValue(7);
			++Leafy;
		}
	}
	UE_LOG(LogParagonWorld, Display, TEXT("Zone Canyon: %d kinds of plant marked for the comic look"), Leafy);
	UE_LOG(LogParagonWorld, Display, TEXT("Zone Canyon: dressed with %d rocks and %d plants, %d trail stones and %d cairns, %d tents, %d houses, %d mills, %d pools and %d mountains, %d camps of our own and %d neighbourhoods"), Rocks, Plants, TrailStones, Cairns, Tents, Houses, Mills, Pools, Mountains, int32(UE_ARRAY_COUNT(Camps)), int32(UE_ARRAY_COUNT(Hoods)));
}

// ---------------------------------------------------------------------------
// Xenolith
// ---------------------------------------------------------------------------

bool APWZoneXenolith::Build(const FPWZoneDef& Def)
{
	if (!Super::Build(Def))
	{
		return false;
	}
	Dress();
	return true;
}

void APWZoneXenolith::Dress()
{
	const FString Kit = TEXT("/Game/Monolith_megastructure/Meshes/");
	auto Shape = [&Kit](const TCHAR* Folder, const TCHAR* Name)
	{
		return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("%s%s/%s.%s"), *Kit, Folder, Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	};
	TMap<UStaticMesh*, UHierarchicalInstancedStaticMeshComponent*> Kits;
	auto Many = [this, &Kits](UStaticMesh* Mesh, bool bSolid) -> UHierarchicalInstancedStaticMeshComponent*
	{
		if (!Mesh) { return nullptr; }
		if (UHierarchicalInstancedStaticMeshComponent** Have = Kits.Find(Mesh)) { return *Have; }
		UHierarchicalInstancedStaticMeshComponent* Made = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
		Made->SetStaticMesh(Mesh);
		Made->SetMobility(EComponentMobility::Movable);
		Made->SetupAttachment(RootComponent);
		Made->SetCollisionProfileName(bSolid ? TEXT("BlockAll") : TEXT("NoCollision"));
		Made->SetCanEverAffectNavigation(bSolid);
		Made->RegisterComponent();
		Kits.Add(Mesh, Made);
		return Made;
	};
	UStaticMesh* Tall[] = { Shape(TEXT("Modules"), TEXT("SM_tall_module_01")), Shape(TEXT("Modules"), TEXT("SM_tall_module_02")), Shape(TEXT("Modules"), TEXT("SM_tall_module_03")), Shape(TEXT("Modules"), TEXT("SM_tall_module_04")) };
	UStaticMesh* Large[] = { Shape(TEXT("Modules"), TEXT("SM_large_module_01")), Shape(TEXT("Modules"), TEXT("SM_large_module_02")), Shape(TEXT("Modules"), TEXT("SM_large_module_03")), Shape(TEXT("Modules"), TEXT("SM_large_module_04")),
		Shape(TEXT("Modules"), TEXT("SM_large_module_05")), Shape(TEXT("Modules"), TEXT("SM_large_module_06")) };
	UStaticMesh* Stub[] = { Shape(TEXT("Pillars"), TEXT("SM_pillar_01")), Shape(TEXT("Pillars"), TEXT("SM_pillar_02")), Shape(TEXT("Pillars"), TEXT("SM_pillar_03")), Shape(TEXT("Pillars"), TEXT("SM_pillar_04")) };
	UStaticMesh* Red[] = { Shape(TEXT("Red_modules"), TEXT("SM_module_red_01")), Shape(TEXT("Red_modules"), TEXT("SM_module_red_02")), Shape(TEXT("Red_modules"), TEXT("SM_module_red_03")) };
	UStaticMesh* Stone[] = { Shape(TEXT("Stones"), TEXT("SM_stone_01")), Shape(TEXT("Stones"), TEXT("SM_stone_02")), Shape(TEXT("Stones"), TEXT("SM_stone_03")) };
	UStaticMesh* Patch[] = { Shape(TEXT("Ground_detail"), TEXT("SM_ground_detail_01")), Shape(TEXT("Ground_detail"), TEXT("SM_ground_detail_02")), Shape(TEXT("Ground_detail"), TEXT("SM_ground_detail_03")) };
	UStaticMesh* Arch = Shape(TEXT("Pillars"), TEXT("SM_large_arch_pillar"));
	UStaticMesh* Gate = Shape(TEXT("Red_modules"), TEXT("SM_entrance"));
	UStaticMesh* RoundBig = Shape(TEXT("Modules"), TEXT("SM_round_wall_big"));
	UStaticMesh* Round = Shape(TEXT("Modules"), TEXT("SM_round_wall"));
	UStaticMesh* Generator = Shape(TEXT("Generator"), TEXT("SM_generator"));
	UStaticMesh* Support = Shape(TEXT("Generator"), TEXT("SM_generator_support"));
	UStaticMesh* Beam = Shape(TEXT("Light_beam"), TEXT("SM_light_beam_04"));
	if (!Tall[0] || !Large[0] || !Stub[0] || !Stone[0])
	{
		return;
	}
	FRandomStream Dice(7151);
	FCollisionObjectQueryParams Static;
	Static.AddObjectTypesToQuery(ECC_WorldStatic);
	// The dunes under a place, and only the dunes: nothing of ours stands on the megastructure or off the edge of the world.
	auto Dune = [this, &Static](float X, float Y, float& OutZ)
	{
		FHitResult Hit;
		if (!GetWorld()->LineTraceSingleByObjectType(Hit, FVector(X, Y, 60000.f), FVector(X, Y, -6000.f), Static, FCollisionQueryParams(NAME_None, false, this))) { return false; }
		const AActor* On = Hit.GetActor();
		OutZ = Hit.ImpactPoint.Z;
		return On && On->GetClass()->GetName().StartsWith(TEXT("Landscape"));
	};

	// The camps: where, what it is called, its villains' level, who they are.
	struct FCamp { float X; float Y; const TCHAR* Label; int32 Level; float Yaw; const TCHAR* Tag; };
	static const FCamp Camps[] = {
		{ 19500.f, 500.f, TEXT("THE SPINE CUTTERS' ROW"), 13, -100.f, TEXT("Hollow") }, { 22000.f, 4500.f, TEXT("THE SINGING SPINES"), 13, -120.f, TEXT("Hollow") },
		{ 13500.f, 11500.f, TEXT("THE HATCH WATCH"), 15, -80.f, TEXT("Hollow") }, { 19500.f, 16500.f, TEXT("THE ROCKING SUITS"), 15, -110.f, TEXT("Hollow") },
		{ 5500.f, 19500.f, TEXT("THE TUNERS' SHELF"), 15, 0.f, TEXT("Hollow") }, { -6000.f, 19500.f, TEXT("THE LAST NOTE"), 16, 0.f, TEXT("Hollow") },
		{ -12500.f, 9500.f, TEXT("THE LISTENING RIM"), 16, -45.f, TEXT("Hollow") }, { -17000.f, 4000.f, TEXT("THE FOURTH TRAIL"), 17, 0.f, TEXT("Hollow") },
		{ -14000.f, -9500.f, TEXT("THE DRILL CASING"), 14, 30.f, TEXT("Hollow") }, { -19500.f, -13500.f, TEXT("THE SAMPLE YARD"), 14, 45.f, TEXT("Hollow") },
		{ -14500.f, -20500.f, TEXT("THE DRY RIM"), 16, 60.f, TEXT("Hollow") }, { -19000.f, -21500.f, TEXT("THE CRUSHED SKID"), 17, 20.f, TEXT("Hollow") },
		{ -9200.f, -13200.f, TEXT("THE CANAL LOCK"), 14, 90.f, TEXT("Hollow") }, { -19500.f, 15000.f, TEXT("THE OUTER TERRACE"), 17, -60.f, TEXT("Hollow") },
	};
	// The neighbourhoods: a name on the map, and the ground it covers. The megastructure is one of them.
	struct FHood { const TCHAR* Name; float X; float Y; float Radius; };
	// (Codex's twelve places of Namar, N01 to N12, set on the ground that suits each.)
	const FHood Hoods[] = {
		{ TEXT("Lander Gate"), float(Arrival.X), float(Arrival.Y), 3000.f },
		{ TEXT("Six Prints"), float(Arrival.X) + 2400.f, float(Arrival.Y) + 800.f, 2000.f },
		{ TEXT("Needle Field"), 20500.f, 2500.f, 5500.f },
		{ TEXT("Last Apron"), 17500.f, -3300.f, 2800.f },
		{ TEXT("Bore Nine"), -16500.f, -11500.f, 6000.f },
		{ TEXT("The White Orchard"), -9400.f, -16500.f, 3600.f },
		{ TEXT("Singing Rib"), -500.f, 19500.f, 8500.f },
		{ TEXT("The Red Nursery"), 16500.f, 14000.f, 7000.f },
		{ TEXT("Spore Well"), -17000.f, -21000.f, 5000.f },
		{ TEXT("The Long Stair"), 0.f, -15000.f, 7000.f },
		{ TEXT("Blue Hollow"), -16500.f, 5000.f, 8000.f },
		{ TEXT("Bed Street"), -19500.f, 15000.f, 4500.f },
	};
	// The story's six anchors, A01 to A06: where its chapters are staged.
	static const float Story[][2] = { { 0.f, 0.f }, { 20500.f, 2500.f }, { -16500.f, -11500.f }, { 8000.f, 17000.f }, { -17000.f, -21000.f }, { -16500.f, 5000.f } };
	auto NearCamp = [this](float X, float Y, float Within)
	{
		if (FMath::Square(Arrival.X - X) + FMath::Square(Arrival.Y - Y) < FMath::Square(Within + 1200.f)) { return true; }
		for (const FCamp& Camp : Camps)
		{
			if (FMath::Square(Camp.X - X) + FMath::Square(Camp.Y - Y) < FMath::Square(Within)) { return true; }
		}
		return false;
	};
	// One piece on the dunes, sunk a little so no edge floats on a slope. Nothing lands on a camp's own ground.
	auto Set = [this, &Many, &Dune, &NearCamp](UStaticMesh* Mesh, float X, float Y, const FRotator& Turn, const FVector& Size, float Sink, bool bSolid, float KeepOff)
	{
		float Z = 0.f;
		UHierarchicalInstancedStaticMeshComponent* Kit = Many(Mesh, bSolid);
		if (!Kit || NearCamp(X, Y, KeepOff) || !Dune(X, Y, Z)) { return false; }
		Kit->AddInstance(FTransform(Turn, FVector(X, Y, Z - Sink), Size), true);
		return true;
	};

	// 1. The Silent Columns: a henge of the tallest monoliths, two rings, with fallen and leaning ones between.
	for (int32 i = 0; i < 12; ++i)
	{
		const float A = i * (2.f * PI / 12.f);
		Monoliths += Set(Tall[i % 4], -16500.f + 5200.f * FMath::Cos(A), 5000.f + 5200.f * FMath::Sin(A), FRotator(0.f, FMath::RadiansToDegrees(A), 0.f), FVector(1.f, 1.f, 0.55f + 0.1f * (i % 3)), 300.f, true, 1500.f) ? 1 : 0;
	}
	for (int32 i = 0; i < 7; ++i)
	{
		const float A = i * (2.f * PI / 7.f) + 0.3f;
		Monoliths += Set(Large[i % 2], -16500.f + 2400.f * FMath::Cos(A), 5000.f + 2400.f * FMath::Sin(A), FRotator(0.f, FMath::RadiansToDegrees(A) + 90.f, 0.f), FVector(0.8f, 0.8f, 0.5f), 200.f, true, 1300.f) ? 1 : 0;
	}
	// 2. The Pillar Walk: an avenue of great arches running east to west, north of the megastructure.
	for (int32 i = 0; i < 9; ++i)
	{
		const float X = -15000.f + i * 3300.f;
		Monoliths += Set(Arch, X, 17300.f, FRotator(0.f, 90.f, 0.f), FVector(0.6f), 150.f, true, 900.f) ? 1 : 0;
		Monoliths += Set(Arch, X, 21900.f, FRotator(0.f, -90.f, 0.f), FVector(0.6f), 150.f, true, 900.f) ? 1 : 0;
	}
	// 3. The Red Quarter: streets of red wall, standing and broken, behind a great gate.
	Monoliths += Set(Gate, 13000.f, 14000.f, FRotator(0.f, 90.f, 0.f), FVector(0.45f), 100.f, true, 0.f) ? 1 : 0;
	for (int32 Street = 0; Street < 4; ++Street)
	{
		for (int32 i = 0; i < 9; ++i)
		{
			if (Dice.FRand() < 0.28f) { continue; }
			const float X = 14500.f + i * 1000.f + Dice.FRandRange(-60.f, 60.f);
			const float Y = 9500.f + Street * 2900.f;
			Ruins += Set(Red[Dice.RandRange(0, 2)], X, Y, FRotator(0.f, Dice.FRand() < 0.2f ? Dice.FRandRange(-25.f, 25.f) : 0.f, Dice.FRand() < 0.15f ? Dice.FRandRange(-18.f, 18.f) : 0.f),
				FVector(1.f, 1.f, Dice.FRandRange(0.45f, 1.f)), 40.f, true, 700.f) ? 1 : 0;
		}
	}
	// 4. The Glass Shore: low round walls like tide pools, each with a beam of light standing in it.
	for (int32 i = 0; i < 9; ++i)
	{
		const float X = 20500.f + Dice.FRandRange(-4200.f, 3800.f), Y = 2500.f + Dice.FRandRange(-4200.f, 4200.f);
		const float Yaw = Dice.FRandRange(0.f, 360.f);
		bool bStood = false;
		for (int32 Quarter = 0; Quarter < 4; ++Quarter) { bStood |= Set(Round, X, Y, FRotator(0.f, Yaw + Quarter * 90.f, 0.f), FVector(1.f, 1.f, 0.35f), 60.f, true, 1100.f); }
		if (bStood) { ++Ruins; Beams += Set(Beam, X, Y, FRotator::ZeroRotator, FVector(4.f, 4.f, 3.f), 0.f, false, 0.f) ? 1 : 0; }
	}
	// 5. The Humming Field: machines on their stands, each under a beam, ringed by stubs of pillar.
	static const float Coils[][2] = { { -16500.f, -11500.f }, { -20500.f, -9000.f }, { -12500.f, -14000.f }, { -18500.f, -16000.f }, { -21500.f, -12500.f } };
	for (const float* Coil : Coils)
	{
		if (Set(Support, Coil[0], Coil[1], FRotator::ZeroRotator, FVector(0.5f), 80.f, true, 1300.f))
		{
			float Z = 0.f;
			Dune(Coil[0], Coil[1], Z);
			if (UHierarchicalInstancedStaticMeshComponent* Top = Many(Generator, true)) { Top->AddInstance(FTransform(FRotator::ZeroRotator, FVector(Coil[0], Coil[1], Z + 2100.f), FVector(0.5f)), true); }
			if (UHierarchicalInstancedStaticMeshComponent* Light = Many(Beam, false)) { Light->AddInstance(FTransform(FRotator::ZeroRotator, FVector(Coil[0], Coil[1], Z + 3300.f), FVector(6.f, 6.f, 8.f)), true); ++Beams; }
			Lamp(FVector(Coil[0], Coil[1], Z + 1500.f), FLinearColor(0.35f, 1.f, 0.55f), 2600.f, 4500.f);
			++Machines;
			for (int32 i = 0; i < 8; ++i)
			{
				const float A = i * (2.f * PI / 8.f);
				Ruins += Set(Stub[i % 4], Coil[0] + 1700.f * FMath::Cos(A), Coil[1] + 1700.f * FMath::Sin(A), FRotator(0.f, FMath::RadiansToDegrees(A) + 90.f, 0.f), FVector(1.4f), 30.f, true, 600.f) ? 1 : 0;
			}
		}
	}
	// 6. The Sunken Vault: a drum of great curved wall with one way in, and monoliths standing guard at it.
	for (int32 Quarter = 0; Quarter < 4; ++Quarter)
	{
		if (Quarter == 0) { continue; }
		Monoliths += Set(RoundBig, -19000.f, -21500.f, FRotator(0.f, Quarter * 90.f + 45.f, 0.f), FVector(0.75f, 0.75f, 0.5f), 150.f, true, 0.f) ? 1 : 0;
	}
	Monoliths += Set(Large[2], -15800.f, -19000.f, FRotator(0.f, 20.f, 0.f), FVector(0.8f), 150.f, true, 0.f) ? 1 : 0;
	Monoliths += Set(Large[3], -13200.f, -22300.f, FRotator(0.f, -30.f, 0.f), FVector(0.8f), 150.f, true, 0.f) ? 1 : 0;
	Lamp(FVector(-19000.f, -21500.f, 900.f), FLinearColor(1.f, 0.25f, 0.2f), 3000.f, 5000.f);

	// 7. The country between: lone monoliths, some leaning; broken pillars; boulders; and ground the same as the megastructure's.
	for (int32 Try = 0; Try < 400 && Monoliths < 85; ++Try)
	{
		const float X = Dice.FRandRange(-24000.f, 24000.f), Y = Dice.FRandRange(-24000.f, 24000.f);
		const bool bLean = Dice.FRand() < 0.3f;
		Monoliths += Set(Large[Dice.RandRange(2, 5)], X, Y, FRotator(bLean ? Dice.FRandRange(-14.f, 14.f) : 0.f, Dice.FRandRange(0.f, 360.f), bLean ? Dice.FRandRange(-10.f, 10.f) : 0.f),
			FVector(Dice.FRandRange(0.35f, 0.75f)), 250.f, true, 2200.f) ? 1 : 0;
	}
	for (int32 Try = 0; Try < 900 && Ruins < 330; ++Try)
	{
		const float X = Dice.FRandRange(-24500.f, 24500.f), Y = Dice.FRandRange(-24500.f, 24500.f);
		Ruins += Set(Stub[Dice.RandRange(0, 3)], X, Y, FRotator(Dice.FRandRange(-20.f, 20.f), Dice.FRandRange(0.f, 360.f), Dice.FRandRange(-12.f, 12.f)), FVector(Dice.FRandRange(0.8f, 2.2f)), 40.f, true, 1000.f) ? 1 : 0;
	}
	for (int32 Try = 0; Try < 2600 && Boulders < 900; ++Try)
	{
		const float X = Dice.FRandRange(-25000.f, 25000.f), Y = Dice.FRandRange(-25000.f, 25000.f);
		const float Scale = Dice.FRand() < 0.15f ? Dice.FRandRange(14.f, 26.f) : Dice.FRandRange(4.f, 11.f);
		Boulders += Set(Stone[Dice.RandRange(0, 2)], X, Y, FRotator(0.f, Dice.FRandRange(0.f, 360.f), 0.f), FVector(Scale, Scale, Scale * Dice.FRandRange(1.f, 1.8f)), Scale * 2.f, true, 700.f) ? 1 : 0;
	}
	int32 Patches = 0;
	for (int32 Try = 0; Try < 1200 && Patches < 420 && Patch[0]; ++Try)
	{
		const float X = Dice.FRandRange(-25000.f, 25000.f), Y = Dice.FRandRange(-25000.f, 25000.f);
		Patches += Set(Patch[Dice.RandRange(0, 2)], X, Y, FRotator(0.f, Dice.FRandRange(0.f, 360.f), 0.f), FVector(Dice.FRandRange(1.5f, 3.5f)), 4.f, false, 0.f) ? 1 : 0;
	}
	// Thin beams of light standing here and there on the plain, to steer by.
	for (int32 Try = 0; Try < 200 && Beams < 60 && Beam; ++Try)
	{
		const float X = Dice.FRandRange(-24000.f, 24000.f), Y = Dice.FRandRange(-24000.f, 24000.f);
		Beams += Set(Beam, X, Y, FRotator::ZeroRotator, FVector(2.f, 2.f, Dice.FRandRange(2.f, 5.f)), 0.f, false, 600.f) ? 1 : 0;
	}

	// 8. What lives here (the alien biomass pack; the stone stands without it): pods, stalks and mounds of growth round
	// every camp of the Hollow and in blooms across the dunes, curtains of it hanging on the henge, and spores in the air.
	{
		auto Grown = [](const TCHAR* Number) { return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Alien_Biomass/Meshes/Alien_organism/SM_alien_organism_%s.SM_alien_organism_%s"), Number, Number), nullptr, LOAD_NoWarn | LOAD_Quiet); };
		UStaticMesh* Pod[] = { Grown(TEXT("07")), Grown(TEXT("08")), Grown(TEXT("13")), Grown(TEXT("12")) };
		UStaticMesh* Stalk[] = { Grown(TEXT("11")), Grown(TEXT("10")) };
		UStaticMesh* Mound = Grown(TEXT("06"));
		UStaticMesh* Curtain[] = { Grown(TEXT("02")), Grown(TEXT("04")), Grown(TEXT("05")), Grown(TEXT("09")) };
		UNiagaraSystem* Spores = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/Alien_Biomass/FX/NS_spores.NS_spores"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		// (Fine-meshed things: not drawn from far across the plain, where the haze hides them anyway.)
		auto Near = [&Many](UStaticMesh* Mesh)
		{
			if (UHierarchicalInstancedStaticMeshComponent* Made = Many(Mesh, false)) { Made->SetCullDistances(0, 16000); }
		};
		for (UStaticMesh* Mesh : Pod) { Near(Mesh); }
		for (UStaticMesh* Mesh : Stalk) { Near(Mesh); }
		for (UStaticMesh* Mesh : Curtain) { Near(Mesh); }
		Near(Mound);
		auto Bloom = [this, &Set, &Dice, &Pod, &Stalk, Mound](float X, float Y, float Spread, int32 Pods, bool bBig)
		{
			for (int32 i = 0; i < Pods; ++i)
			{
				const float A = Dice.FRandRange(0.f, 2.f * PI), R = Spread * FMath::Sqrt(Dice.FRand());
				const float Size = Dice.FRandRange(1.2f, 3.2f);
				Growths += Set(Pod[Dice.RandRange(0, 3)], X + R * FMath::Cos(A), Y + R * FMath::Sin(A), FRotator(0.f, Dice.FRandRange(0.f, 360.f), 0.f), FVector(Size), -60.f * Size, false, 0.f) ? 1 : 0;
			}
			const float Height = Dice.FRandRange(1.5f, 3.f);
			Growths += Set(Stalk[bBig ? 1 : 0], X, Y, FRotator(0.f, Dice.FRandRange(0.f, 360.f), 0.f), FVector(Height), (bBig ? -300.f : -180.f) * Height, false, 0.f) ? 1 : 0;
			if (bBig) { Growths += Set(Mound, X + Spread * 0.5f, Y - Spread * 0.4f, FRotator(0.f, Dice.FRandRange(0.f, 360.f), 0.f), FVector(Dice.FRandRange(0.8f, 1.4f)), -40.f, false, 0.f) ? 1 : 0; }
		};
		if (Pod[0] && Stalk[0])
		{
			int32 Clouds = 0;
			for (const FCamp& Camp : Camps)
			{
				if (FCString::Strcmp(Camp.Tag, TEXT("Hollow")) != 0) { continue; }
				for (int32 i = 0; i < 5; ++i)
				{
					const float A = i * (2.f * PI / 5.f) + Dice.FRand();
					Bloom(Camp.X + 1500.f * FMath::Cos(A), Camp.Y + 1500.f * FMath::Sin(A), 450.f, 6, i == 0);
				}
				float Z = 0.f;
				if (Spores && Dune(Camp.X, Camp.Y, Z)) { UNiagaraFunctionLibrary::SpawnSystemAttached(Spores, RootComponent, NAME_None, FVector(Camp.X, Camp.Y, Z + 250.f), FRotator::ZeroRotator, FVector(4.f), EAttachLocation::KeepRelativeOffset, false, ENCPoolMethod::None); ++Clouds; }
			}
			for (int32 Try = 0; Try < 300 && Growths < 900; ++Try)
			{
				const float X = Dice.FRandRange(-24000.f, 24000.f), Y = Dice.FRandRange(-24000.f, 24000.f);
				if (NearCamp(X, Y, 1900.f)) { continue; }
				Bloom(X, Y, Dice.FRandRange(300.f, 800.f), Dice.RandRange(4, 9), Dice.FRand() < 0.2f);
			}
			// The henge: a curtain down the inner and the outer face of every other column.
			for (int32 i = 0; i < 12; i += 2)
			{
				const float A = i * (2.f * PI / 12.f);
				const float Half = (i % 4 == 0 ? 829.f : 1173.f) + 12.f;
				float Z = 0.f;
				const FVector2D Foot(-16500.f + 5200.f * FMath::Cos(A), 5000.f + 5200.f * FMath::Sin(A));
				if (!Dune(Foot.X - 2600.f * FMath::Cos(A), Foot.Y - 2600.f * FMath::Sin(A), Z)) { continue; }
				for (int32 Side = -1; Side <= 1; Side += 2)
				{
					if (UHierarchicalInstancedStaticMeshComponent* Hung = Many(Curtain[(i / 2 + (Side > 0 ? 1 : 0)) % 4], false))
					{
						Hung->AddInstance(FTransform(FRotator(0.f, FMath::RadiansToDegrees(A), 0.f), FVector(Foot.X + Side * Half * FMath::Cos(A), Foot.Y + Side * Half * FMath::Sin(A), Z + 1700.f + 300.f * (i % 3)), FVector(1.f, 2.6f, 2.6f)), true);
						++Growths;
					}
				}
			}
			UE_LOG(LogParagonWorld, Display, TEXT("Zone Xenolith: %d growths of the alien biomass, %d clouds of spores"), Growths, Clouds);
		}
		// Rocks of that pack's own, pitted and pale, among ours.
		UStaticMesh* Pitted[] = { LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Alien_Biomass/Meshes/rocks/SM_rock_01.SM_rock_01"), nullptr, LOAD_NoWarn | LOAD_Quiet), LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Alien_Biomass/Meshes/rocks/SM_rock_02.SM_rock_02"), nullptr, LOAD_NoWarn | LOAD_Quiet) };
		for (int32 Try = 0, Stood = 0; Try < 300 && Stood < 70 && Pitted[0] && Pitted[1]; ++Try)
		{
			const float Size = Dice.FRandRange(0.8f, 2.4f);
			if (Set(Pitted[Try % 2], Dice.FRandRange(-24500.f, 24500.f), Dice.FRandRange(-24500.f, 24500.f), FRotator(0.f, Dice.FRandRange(0.f, 360.f), 0.f), FVector(Size), -200.f * Size, true, 900.f)) { ++Stood; ++Boulders; }
		}
	}

	// 9. The survey outpost at The Landing (other packs' pieces, each left out without its pack): what people from our
	// world have set down beside the gate. The same gear, taken, stands in the salvagers' camps.
	{
		auto Other = [](const TCHAR* Path) { return LoadObject<UStaticMesh>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet); };
		UStaticMesh* Container = Other(TEXT("/Game/Sci_Fi_Grassland/Meshes/Container/SM_large_container.SM_large_container"));
		UStaticMesh* Crate[] = { Other(TEXT("/Game/Sci_Fi_Grassland/Meshes/Crates/SM_crate_01.SM_crate_01")), Other(TEXT("/Game/Sci_Fi_Grassland/Meshes/Crates/SM_crate_02.SM_crate_02")), Other(TEXT("/Game/Mountain_base/Meshes/Crates_props/SM_crate_group_02.SM_crate_group_02")) };
		UStaticMesh* Mast[] = { Other(TEXT("/Game/Mountain_base/Meshes/Exterior_module/SM_antenna.SM_antenna")), Other(TEXT("/Game/Sci_Fi_Grassland/Meshes/Antenna/SM_antenna_03.SM_antenna_03")), Other(TEXT("/Game/Space_cantina/Meshes/Antenna/SM_antenna_01.SM_antenna_01")) };
		UStaticMesh* Scanner = Other(TEXT("/Game/Mountain_base/Meshes/IRM/SM_IRM_02.SM_IRM_02"));
		UStaticMesh* Power = Other(TEXT("/Game/Space_cantina/Meshes/Generator/SM_generator_01.SM_generator_01"));
		UStaticMesh* Console = Other(TEXT("/Game/Mountain_base/Meshes/Computer/SM_computer_03.SM_computer_03"));
		UStaticMesh* Bench[] = { Other(TEXT("/Game/Alien_Biomass/Meshes/Tables/SM_table_03.SM_table_03")), Other(TEXT("/Game/Alien_Biomass/Meshes/Tables/SM_table_01.SM_table_01")) };
		// Where from the gate (east and north of it, away from the megastructure), which way, which piece.
		struct FGear { UStaticMesh* Mesh; float X; float Y; float Yaw; };
		const FGear Gear[] = {
			{ Container, 2000.f, -1000.f, 8.f }, { Container, 2050.f, -480.f, 8.f }, { Container, 2900.f, 1000.f, 96.f }, { Container, 1500.f, 1900.f, -24.f },
			{ Scanner, 2800.f, -150.f, 180.f }, { Power, 3300.f, 2100.f, 30.f }, { Console, 1650.f, 350.f, -90.f }, { Console, 2300.f, 1500.f, 150.f },
			{ Bench[0], 2150.f, 500.f, 0.f }, { Bench[1], 2150.f, 950.f, 90.f }, { Bench[0], 2550.f, 650.f, 180.f },
			{ Mast[0], 3500.f, 500.f, 0.f }, { Mast[1], 1300.f, 2500.f, 0.f }, { Mast[2], 2500.f, 2800.f, 0.f }, { Mast[1], 3400.f, -1100.f, 0.f },
			{ Crate[2], 1500.f, -500.f, 20.f }, { Crate[2], 2700.f, 1700.f, -40.f }, { Crate[0], 1750.f, 1200.f, 15.f }, { Crate[1], 1850.f, 1300.f, 70.f }, { Crate[0], 2450.f, -700.f, -30.f },
			{ Crate[1], 3050.f, 300.f, 45.f }, { Crate[0], 3120.f, 420.f, 10.f }, { Crate[2], 1250.f, 1350.f, 100.f },
		};
		for (const FGear& Piece : Gear)
		{
			Outpost += Set(Piece.Mesh, float(Arrival.X) + Piece.X, float(Arrival.Y) + Piece.Y, FRotator(0.f, Piece.Yaw, 0.f), FVector(1.f), 4.f, true, 0.f) ? 1 : 0;
		}
		if (Outpost > 0)
		{
			Lamp(Arrival + FVector(2300.f, 700.f, 450.f), FLinearColor(1.f, 0.72f, 0.4f), 2200.f, 3600.f);
			Lamp(Arrival + FVector(2900.f, 1900.f, 450.f), FLinearColor(1.f, 0.72f, 0.4f), 1500.f, 3000.f);
		}
		for (const FCamp& Camp : Camps)
		{
			if (Camp.Level != 14) { continue; } // the Earth crew's gear, left where they were drilling
			Set(Container, Camp.X + 1300.f, Camp.Y + 300.f, FRotator(0.f, 35.f, 0.f), FVector(1.f), 4.f, true, 0.f);
			Set(Container, Camp.X - 900.f, Camp.Y + 1200.f, FRotator(0.f, -50.f, 6.f), FVector(1.f), 30.f, true, 0.f);
			Set(Crate[2], Camp.X + 1000.f, Camp.Y - 900.f, FRotator(0.f, 10.f, 0.f), FVector(1.f), 4.f, true, 0.f);
			Set(Crate[2], Camp.X - 1200.f, Camp.Y - 500.f, FRotator(0.f, 80.f, 0.f), FVector(1.f), 4.f, true, 0.f);
			Set(Mast[1], Camp.X - 1300.f, Camp.Y + 300.f, FRotator(8.f, 0.f, 0.f), FVector(1.f), 10.f, true, 0.f);
		}
	}

	// 10. Water on The Glass Shore: still pools on the flat between its rings, and one wide enough to be a shore.
	{
		UStaticMesh* Water = nullptr;
		for (const TCHAR* Path : { TEXT("/Game/Abandonned_Brutalist/Meshes/Water/SM_water_plane.SM_water_plane"), TEXT("/Game/Sci_Fi_Grassland/Meshes/Water/SM_water_plane.SM_water_plane"), TEXT("/Game/Old_Windmill/Meshes/Water/SM_water_plane.SM_water_plane") })
		{
			if (!Water) { Water = LoadObject<UStaticMesh>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet); }
		}
		static const float Pond[][3] = { { 23200.f, -1700.f, 0.42f }, { 18300.f, 3300.f, 0.16f }, { 21200.f, 2300.f, 0.2f }, { 23300.f, 6000.f, 0.24f }, { 17700.f, -900.f, 0.14f }, { 20300.f, 5800.f, 0.13f }, { 22900.f, 1900.f, 0.1f } };
		for (const float* One : Pond)
		{
			float Z = 0.f;
			UHierarchicalInstancedStaticMeshComponent* Sheet = Many(Water, false);
			if (!Sheet || !Dune(One[0], One[1], Z)) { continue; }
			Sheet->SetCastShadow(false);
			Sheet->AddInstance(FTransform(FRotator::ZeroRotator, FVector(One[0], One[1], Z + 7.f), FVector(One[2], One[2], 1.f)), true);
			++Pools;
			// (The water is a square sheet: stones along its edge make a shore of it.)
			const float Half = One[2] * 5000.f;
			for (int32 Edge = 0; Edge < 4; ++Edge)
			{
				for (float Along = -Half; Along <= Half; Along += Dice.FRandRange(170.f, 260.f))
				{
					const float In = Half + Dice.FRandRange(-90.f, 60.f);
					const float X = One[0] + (Edge == 0 ? In : Edge == 1 ? -In : Along), Y = One[1] + (Edge == 2 ? In : Edge == 3 ? -In : Along);
					const float Size = Dice.FRandRange(4.f, 9.f);
					Set(Stone[Dice.RandRange(0, 2)], X, Y, FRotator(0.f, Dice.FRandRange(0.f, 360.f), 0.f), FVector(Size, Size, Size * 1.4f), Size * 2.f, true, 0.f);
				}
			}
		}
	}

	// 11. What grows (Codex's story of the place: blue lichen where the ground has stopped moving, fans of violet fungus
	// by the hot places, and an orchard gone white). Plants from three other packs, tinted; none of it there without them.
	{
		auto Other = [](const TCHAR* Path) { return LoadObject<UStaticMesh>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet); };
		// (These packs' leaves are their picture turned round the colour wheel, times a tint; the leaf's outline is a picture
		// of its own. So a turn makes green blue or violet, and a blank picture under a pale tint makes a tree white.)
		UTexture* Blank = LoadObject<UTexture>(nullptr, TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture"));
		auto Tinted = [this, &Many, Blank](UStaticMesh* Mesh, const FLinearColor& Tint, float Hue, int32 SeenFrom, bool bBlank = false) -> UHierarchicalInstancedStaticMeshComponent*
		{
			UHierarchicalInstancedStaticMeshComponent* Made = Many(Mesh, false);
			if (!Made) { return nullptr; }
			for (int32 Slot = 0; Slot < Mesh->GetStaticMaterials().Num(); ++Slot)
			{
				if (UMaterialInstanceDynamic* Coloured = UMaterialInstanceDynamic::Create(Mesh->GetMaterial(Slot), this))
				{
					Coloured->SetVectorParameterValue(TEXT("Base Color_1"), Tint);
					if (bBlank && Blank) { Coloured->SetTextureParameterValue(TEXT("Color"), Blank); }
					Coloured->SetScalarParameterValue(TEXT("Hue Color"), Hue);
					Made->SetMaterial(Slot, Coloured);
				}
			}
			Made->SetCullDistances(0, SeenFrom);
			Made->SetCastShadow(false);
			return Made;
		};
		float LichenHue = 0.28f, FanHue = 0.44f;
		FParse::Value(FCommandLine::Get(), TEXT("PWLichenHue="), LichenHue);
		FParse::Value(FCommandLine::Get(), TEXT("PWFanHue="), FanHue);
		const FLinearColor Blue(0.9f, 1.1f, 1.7f), Violet(1.3f, 0.9f, 1.5f), Bleached(0.8f, 0.8f, 0.74f);
		UStaticMesh* Lichen[] = { Other(TEXT("/Game/Abandonned_Brutalist/Meshes/Grass/SM_plant_ground.SM_plant_ground")), Other(TEXT("/Game/Tropcial_Island_Biome/Meshes/Plants/SM_Plant_03.SM_Plant_03")),
			Other(TEXT("/Game/Tropcial_Island_Biome/Meshes/Grasss_02/SM_grass_Clamp.SM_grass_Clamp")), Other(TEXT("/Game/Abandonned_Brutalist/Meshes/Grass/SM_grass_01.SM_grass_01")) };
		UStaticMesh* Fan[] = { Other(TEXT("/Game/Tropcial_Island_Biome/Meshes/Plants/SM_Plant_02.SM_Plant_02")), Other(TEXT("/Game/Tropcial_Island_Biome/Meshes/Plants/SM_Plant_05.SM_Plant_05")),
			Other(TEXT("/Game/Tropcial_Island_Biome/Meshes/Plants/SM_Plant_01.SM_Plant_01")) };
		UStaticMesh* Fruit[] = { Other(TEXT("/Game/Tropcial_Island_Biome/Meshes/Tree/SM_palm_tree_03.SM_palm_tree_03")), Other(TEXT("/Game/Tropcial_Island_Biome/Meshes/Tree/SM_palm_tree_01.SM_palm_tree_01")) };
		UStaticMesh* Lily[] = { Other(TEXT("/Game/Sci_Fi_Grassland/Meshes/Water_lily/SM_water_lily_03.SM_water_lily_03")), Other(TEXT("/Game/Sci_Fi_Grassland/Meshes/Water_lily/SM_water_lily_04.SM_water_lily_04")) };
		for (UStaticMesh* Mesh : Lichen) { Tinted(Mesh, Blue, LichenHue, 14000); }
		for (UStaticMesh* Mesh : Fan) { Tinted(Mesh, Violet, FanHue, 18000); }
		for (UStaticMesh* Mesh : Fruit) { Tinted(Mesh, Bleached, 0.f, 40000, true); }
		auto Grow = [this, &Many, &Dune](UStaticMesh* Mesh, float X, float Y, float Size, float Yaw)
		{
			float Z = 0.f;
			UHierarchicalInstancedStaticMeshComponent* Bed = Many(Mesh, false);
			if (!Bed || !Dune(X, Y, Z)) { return 0; }
			Bed->AddInstance(FTransform(FRotator(0.f, Yaw, 0.f), FVector(X, Y, Z - 4.f), FVector(Size)), true);
			return 1;
		};
		// Lichen: drifts of it over the settled ground, thickest by the gate and round every neighbourhood's middle,
		// and in a trail from the gate to each of them (the way to walk that will not give under you).
		auto Drift = [&Grow, &Dice, &Lichen, this](float X, float Y, float Spread, int32 Count)
		{
			for (int32 i = 0; i < Count; ++i)
			{
				const float A = Dice.FRandRange(0.f, 2.f * PI), R = Spread * FMath::Sqrt(Dice.FRand());
				Plants += Grow(Lichen[Dice.RandRange(0, 3)], X + R * FMath::Cos(A), Y + R * FMath::Sin(A), Dice.FRandRange(0.7f, 1.5f), Dice.FRandRange(0.f, 360.f));
			}
		};
		if (Lichen[0] && Lichen[3])
		{
			Drift(float(Arrival.X), float(Arrival.Y), 3200.f, 220);
			for (const FHood& Hood : Hoods)
			{
				Drift(Hood.X, Hood.Y, Hood.Radius * 0.6f, 150);
				const FVector2D From(Arrival.X, Arrival.Y), To(Hood.X, Hood.Y);
				const int32 Steps = FMath::CeilToInt32(FVector2D::Distance(From, To) / 700.f);
				for (int32 Step = 1; Step < Steps; ++Step)
				{
					const FVector2D At = FMath::Lerp(From, To, float(Step) / Steps);
					Drift(At.X, At.Y, 420.f, 7);
				}
			}
			for (int32 i = 0; i < 90; ++i) { Drift(Dice.FRandRange(-24000.f, 24000.f), Dice.FRandRange(-24000.f, 24000.f), Dice.FRandRange(600.f, 1500.f), Dice.RandRange(14, 30)); }
		}
		// Fans: stands of them by the machines, the pools and the vault, and in clumps out on the dunes.
		auto Stand = [&Grow, &Dice, &Fan, this](float X, float Y, float Spread, int32 Count)
		{
			for (int32 i = 0; i < Count; ++i)
			{
				const float A = Dice.FRandRange(0.f, 2.f * PI), R = Spread * FMath::Sqrt(Dice.FRand());
				Plants += Grow(Fan[Dice.RandRange(0, 2)], X + R * FMath::Cos(A), Y + R * FMath::Sin(A), Dice.FRandRange(0.6f, 1.4f), Dice.FRandRange(0.f, 360.f));
			}
		};
		if (Fan[0] && Fan[2])
		{
			for (const float* Coil : Coils) { Stand(Coil[0], Coil[1], 2600.f, 26); }
			static const float Wet[][2] = { { 23200.f, -1700.f }, { 18300.f, 3300.f }, { 21200.f, 2300.f }, { 23300.f, 6000.f }, { 17700.f, -900.f }, { 20300.f, 5800.f }, { -17000.f, -21000.f }, { -14500.f, -20000.f } };
			for (const float* Pool : Wet) { Stand(Pool[0], Pool[1], 2200.f, 22); }
			for (int32 i = 0; i < 70; ++i) { Stand(Dice.FRandRange(-24000.f, 24000.f), Dice.FRandRange(-24000.f, 24000.f), Dice.FRandRange(300.f, 900.f), Dice.RandRange(4, 10)); }
		}
		// The white orchard: rows of pale trees on the open ground south-east of the megastructure, a place of its own.
		if (Fruit[0] && Fruit[1])
		{
			for (int32 Row = 0; Row < 6; ++Row)
			{
				for (int32 i = 0; i < 9; ++i)
				{
					if (Dice.FRand() < 0.12f) { continue; }
					Orchard += Grow(Fruit[(Row + i) % 2], -12600.f + i * 800.f + Dice.FRandRange(-60.f, 60.f), -14400.f - Row * 800.f + Dice.FRandRange(-60.f, 60.f), Dice.FRandRange(0.8f, 1.15f), Dice.FRandRange(0.f, 360.f));
				}
			}
			if (Orchard > 0) { Drift(-9400.f, -16500.f, 3400.f, 260); }
		}
		for (int32 i = 0; i < 60 && Lily[0] && Lily[1] && Pools > 0; ++i)
		{
			static const float Pond[][3] = { { 23200.f, -1700.f, 2000.f }, { 18300.f, 3300.f, 700.f }, { 21200.f, 2300.f, 900.f }, { 23300.f, 6000.f, 1100.f }, { 17700.f, -900.f, 600.f }, { 20300.f, 5800.f, 550.f } };
			const float* On = Pond[i % 6];
			float Z = 0.f;
			const float X = On[0] + Dice.FRandRange(-On[2], On[2]), Y = On[1] + Dice.FRandRange(-On[2], On[2]);
			if (UHierarchicalInstancedStaticMeshComponent* Pads = Many(Lily[i % 2], false))
			{
				if (Dune(On[0], On[1], Z)) { Pads->AddInstance(FTransform(FRotator(0.f, Dice.FRandRange(0.f, 360.f), 0.f), FVector(X, Y, Z + 7.f + 90.f * 1.6f), FVector(1.6f)), true); }
			}
		}
		UE_LOG(LogParagonWorld, Display, TEXT("Zone Xenolith: %d plants of lichen and fan, %d orchard trees"), Plants, Orchard);
	}

	// The camps, each on ground villains can find their way about, with a lamp of the zone's own colour over it.
	for (int32 i = 0; i < UE_ARRAY_COUNT(Camps); ++i)
	{
		const FCamp& Camp = Camps[i];
		// (Where something of the level's own stands on the spot, the camp is set down beside it.)
		static const float Beside[][2] = { { 0.f, 0.f }, { 1200.f, 0.f }, { -1200.f, 0.f }, { 0.f, 1200.f }, { 0.f, -1200.f }, { 2200.f, 2200.f }, { -2200.f, -2200.f } };
		float X = Camp.X, Y = Camp.Y, Z = 0.f;
		bool bGround = false;
		for (int32 Step = 0; Step < UE_ARRAY_COUNT(Beside) && !bGround; ++Step)
		{
			X = Camp.X + Beside[Step][0];
			Y = Camp.Y + Beside[Step][1];
			bGround = Dune(X, Y, Z);
		}
		if (!bGround) { continue; }
		Mark(FName(*FString::Printf(TEXT("Camp%d"), i + 1)), EPWAnchorKind::GangSpot, FVector(X, Y, Z), Camp.Yaw, FName(Camp.Tag), Camp.Label);
		Anchors.Last().Level = Camp.Level;
		Walkable(FVector(X, Y, Z + 500.f), FVector(5000.f, 5000.f, 2500.f));
		Lamp(FVector(X, Y, Z + 700.f), FLinearColor(0.3f, 0.85f, 1.f), 900.f, 2600.f);
	}
	for (int32 i = 0; i < UE_ARRAY_COUNT(Hoods); ++i)
	{
		float Z = float(Arrival.Z);
		Dune(Hoods[i].X, Hoods[i].Y, Z);
		Mark(FName(*FString::Printf(TEXT("Hood%d"), i + 1)), EPWAnchorKind::Landmark, FVector(Hoods[i].X, Hoods[i].Y, Z), 0.f, FName(TEXT("Hood")), Hoods[i].Name);
		Anchors.Last().ClearRadius = Hoods[i].Radius;
	}
	// Places to look at it from (no name, so no pin on the map): where, and which way.
	// (No name, so no pin on the map.)
	for (int32 i = 0; i < UE_ARRAY_COUNT(Story); ++i)
	{
		float Z = float(Arrival.Z);
		const float X = i == 0 ? float(Arrival.X) : Story[i][0], Y = i == 0 ? float(Arrival.Y) : Story[i][1];
		Dune(X, Y, Z);
		Mark(FName(*FString::Printf(TEXT("A%02d"), i + 1)), EPWAnchorKind::Landmark, FVector(X, Y, Z), 0.f, FName(TEXT("Story")));
	}
	static const float Views[][3] = { { 16500.f, -4000.f, 60.f }, { 17500.f, 2500.f, 30.f }, { 11500.f, 14000.f, 0.f }, { 17000.f, 12000.f, 90.f }, { 11000.f, 19600.f, 180.f }, { 0.f, 19600.f, 180.f },
		{ -9500.f, 12500.f, -140.f }, { -16500.f, 5000.f, 45.f }, { -10500.f, -8000.f, -150.f }, { -16500.f, -8500.f, -90.f }, { -12000.f, -18500.f, -150.f }, { -17500.f, -20500.f, -140.f },
		{ 21000.f, -12000.f, 170.f }, { -22000.f, 16000.f, -50.f }, { 14900.f, -8900.f, 20.f }, { 20600.f, -3600.f, 40.f }, { 21500.f, 4300.f, -110.f }, { -13400.f, -13600.f, -40.f }, { 17000.f, -5200.f, 200.f } };
	for (int32 i = 0; i < UE_ARRAY_COUNT(Views); ++i)
	{
		float Z = 0.f;
		if (Dune(Views[i][0], Views[i][1], Z)) { Mark(FName(*FString::Printf(TEXT("View%d"), i + 1)), EPWAnchorKind::Landmark, FVector(Views[i][0], Views[i][1], Z), Views[i][2]); }
	}
	Pieces += Monoliths + Ruins + Boulders + Machines;
	UE_LOG(LogParagonWorld, Display, TEXT("Zone Xenolith: %d pieces of the survey outpost and %d pools"), Outpost, Pools);
	UE_LOG(LogParagonWorld, Display, TEXT("Zone Xenolith: dressed with %d monoliths and arches, %d ruins, %d boulders, %d machines, %d beams and %d ground patches, %d camps of our own and %d neighbourhoods"),
		Monoliths, Ruins, Boulders, Machines, Beams, Patches, int32(UE_ARRAY_COUNT(Camps)), int32(UE_ARRAY_COUNT(Hoods)));
}

bool APWZoneMapBuilder::Settle(const FPWZoneDef& Def, float Waited)
{
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	// Gang corners: ground a villain can walk to from the arrival spot, well away from it and from each other.
	TArray<FVector> Corners;
	const float Apart = Def.GangApart > 0.f ? Def.GangApart : FMath::Max(2200.f, Def.Reach * 0.22f);
	const FVector Middle = CampsRound.IsZero() ? Arrival : CampsRound;
	// (The contacts stand by the arrival spot: wait for the walking ground there too, which in a big country is not the
	// first to be worked out.)
	FNavLocation AtArrival;
	if (Nav && Waited < 40.f && !Nav->ProjectPointToNavigation(Arrival, AtArrival, FVector(300.f, 300.f, 400.f)))
	{
		return false;
	}
	for (int32 Try = 0; Nav && Try < 400 && Corners.Num() < Def.AutoGangs; ++Try)
	{
		FNavLocation Spot;
		// (Every other try anywhere, where the zone allows it: the rest still prefer ground joined to the arrival spot.)
		const bool bAnywhere = Def.bCampsAnywhere && (Try % 2) == 1;
		if (bAnywhere ? !Nav->GetRandomPointInNavigableRadius(Middle, Def.Reach * 0.95f, Spot) : !Nav->GetRandomReachablePointInRadius(Middle, Def.Reach * 0.95f, Spot))
		{
			continue;
		}
		// (Where the camps are searched for round another place than the gate, none stands within ninety metres of it: that plain is the town's.)
		bool bGood = FVector::Dist2D(Spot.Location, Arrival) > (CampsRound.IsZero() ? Apart : FMath::Max(Apart, 9000.f)) && FVector::Dist2D(Spot.Location, Middle) > (CampsRound.IsZero() ? 0.f : 1500.f);
		for (const FVector& Other : Corners) { bGood &= FVector::Dist2D(Spot.Location, Other) > Apart; }
		// Not on a ledge or in a crack: there has to be walkable ground a few metres every way.
		for (int32 Side = 0; bGood && Side < 4; ++Side)
		{
			FNavLocation Near;
			bGood = Nav->ProjectPointToNavigation(Spot.Location + FRotator(0.f, Side * 90.f, 0.f).RotateVector(FVector(280.f, 0.f, 0.f)), Near, FVector(80.f, 80.f, 150.f));
		}
		// Ground on its own has to be a proper shelf: six metres of it every way, under open sky.
		for (int32 Side = 0; bGood && bAnywhere && Side < 8; ++Side)
		{
			FNavLocation Near;
			bGood = Nav->ProjectPointToNavigation(Spot.Location + FRotator(0.f, Side * 45.f, 0.f).RotateVector(FVector(600.f, 0.f, 0.f)), Near, FVector(100.f, 100.f, 200.f));
		}
		FVector Under;
		bGood = bGood && (!bAnywhere || GroundUnder(Spot.Location, Under));
		if (bGood && bAnywhere)
		{
			// (Under an overhang or inside a rock is walkable ground too, and no place for a camp.)
			FHitResult Roof;
			FCollisionObjectQueryParams Solid;
			Solid.AddObjectTypesToQuery(ECC_WorldStatic);
			bGood = !GetWorld()->LineTraceSingleByObjectType(Roof, Spot.Location + FVector(0.f, 0.f, 150.f), Spot.Location + FVector(0.f, 0.f, 20000.f), Solid);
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

void APWTransitStop::SetBare()
{
	TInlineComponentArray<USceneComponent*> Parts(this);
	for (USceneComponent* Part : Parts)
	{
		if (Part != RootComponent)
		{
			Part->SetVisibility(false);
		}
	}
	Post->SetCollisionProfileName(TEXT("NoCollision"));
}

bool APWTransitStop::SetGate(bool bGrand, bool bCentred, float Glow)
{
	GateGlow = Glow;
	if (!UPWZoneSubsystem::HasPack(TEXT("/Game/Sun_Temple_Kit"))) { return false; }
	auto Find = [](const TCHAR* Folder, const TCHAR* Name)
	{
		return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Sun_Temple_Kit/Meshes/Modules/%s/%s.%s"), Folder, Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	};
	UStaticMesh* Ring = Find(TEXT("Circle_Architecture"), TEXT("SM_circle_module_05"));
	UStaticMesh* Drum = Find(TEXT("Circular_module"), TEXT("SM_circular_module_02"));
	UStaticMesh* Beam = Find(TEXT("Light_beam"), TEXT("SM_light_beam_03"));
	UStaticMesh* Round = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (!Ring || !Round) { return false; }
	SetBare();
	const FLinearColor Gold(1.f, 0.78f, 0.42f);
	UMaterialInterface* Plain = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	UMaterialInterface* Energy = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/PW/Zones/M_PW_Portal.M_PW_Portal"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	UMaterialInterface* Field = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/PW/Zones/M_PW_GateField.M_PW_GateField"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	auto Part = [this](UStaticMesh* Mesh, const FVector& At, const FRotator& Turn, const FVector& Scale, bool bSolid)
	{
		UStaticMeshComponent* Made = NewObject<UStaticMeshComponent>(this);
		Made->SetStaticMesh(Mesh);
		Made->SetMobility(EComponentMobility::Movable);
		Made->SetupAttachment(RootComponent);
		Made->SetRelativeLocationAndRotation(At, Turn);
		Made->SetRelativeScale3D(Scale);
		Made->SetCollisionProfileName(bSolid ? TEXT("BlockAll") : TEXT("NoCollision"));
		Made->SetCanEverAffectNavigation(false);
		Made->RegisterComponent();
		return Made;
	};
	auto Light = [Energy, Plain, Gold, Glow](UStaticMeshComponent* Disc, float Radius)
	{
		Disc->SetCastShadow(false);
		if (UMaterialInstanceDynamic* Paint = Disc->CreateDynamicMaterialInstance(0, Energy ? Energy : Plain))
		{
			Paint->SetVectorParameterValue(TEXT("Tint"), Gold);
			Paint->SetVectorParameterValue(TEXT("Color"), Gold);
			Paint->SetScalarParameterValue(TEXT("Radius"), Radius);
			// Out of doors the picture is set for daylight: the junction's strength would be a white disc.
			Paint->SetScalarParameterValue(TEXT("Strength"), 0.7f * Glow);
		}
	};
	// A raised pad to stand on and a ring hanging over it, light falling from the one to the other. Out in the zones the
	// pad is the arrival spot itself and both are as big as there is sky for; in the city they are smaller.
	DaisRadius = bGrand ? 300.f : bCentred ? 240.f : 150.f;
	const float DaisTop = bCentred ? CentredDaisTop : 26.f;
	const FVector Dais(0.f, bCentred ? 0.f : 120.f, 0.f);
	const float Sunk = bCentred ? 200.f : 40.f;
	if (Drum) { Part(Drum, Dais, FRotator::ZeroRotator, FVector(DaisRadius / 1688.f, DaisRadius / 1688.f, DaisTop / 530.f), false); }
	// (A low step a hero walks up onto; the kit's own pieces have nothing to stand on. It goes well into the ground, for a slope.)
	UStaticMeshComponent* Step = Part(Round, Dais + FVector(0.f, 0.f, (DaisTop - Sunk) * 0.5f - 1.f), FRotator::ZeroRotator, FVector(DaisRadius / 50.f, DaisRadius / 50.f, (DaisTop + Sunk) / 100.f), true);
	if (UMaterialInstanceDynamic* Paint = Step->CreateDynamicMaterialInstance(0, Plain)) { Paint->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.05f, 0.045f, 0.04f)); }
	Light(Part(Round, Dais + FVector(0.f, 0.f, DaisTop + 1.f), FRotator::ZeroRotator, FVector((DaisRadius - 22.f) / 50.f, (DaisRadius - 22.f) / 50.f, 0.01f), false), DaisRadius - 22.f);
	if (Beam)
	{
		const float Up = bGrand ? 1.6f : 1.f;
		// (In a dark place one narrower beam: three wide ones are a wall of white there.)
		const bool bDim = Glow < 0.5f;
		Part(Beam, Dais + FVector(0.f, 0.f, DaisTop), FRotator::ZeroRotator, FVector((bDim ? 1.6f : 3.f) * Up, (bDim ? 1.6f : 3.f) * Up, 1.1f * Up), false)->SetCastShadow(false);
		if (!bDim)
		{
			Part(Beam, Dais + FVector(60.f, -40.f, DaisTop) * Up, FRotator::ZeroRotator, FVector(Up, Up, 0.9f * Up), false)->SetCastShadow(false);
			Part(Beam, Dais + FVector(-55.f, 50.f, DaisTop) * Up, FRotator::ZeroRotator, FVector(Up, Up, 0.8f * Up), false)->SetCastShadow(false);
		}
	}
	// A wall of rising light round the dais, and a wider, fainter one beyond it.
	if (Field)
	{
		struct FWall { float Radius; float Height; float Strength; };
		for (const FWall& Wall : { FWall{ DaisRadius + 14.f, bGrand ? 900.f : 520.f, 0.55f }, FWall{ DaisRadius * 1.7f, bGrand ? 420.f : 240.f, 0.25f } })
		{
			UStaticMeshComponent* Shell = Part(Round, Dais + FVector(0.f, 0.f, Wall.Height * 0.5f), FRotator::ZeroRotator, FVector(Wall.Radius / 50.f, Wall.Radius / 50.f, Wall.Height / 100.f), false);
			Shell->SetCastShadow(false);
			if (UMaterialInstanceDynamic* Paint = Shell->CreateDynamicMaterialInstance(0, Field))
			{
				Paint->SetVectorParameterValue(TEXT("Tint"), Gold);
				Paint->SetScalarParameterValue(TEXT("Radius"), Wall.Height);
				Paint->SetScalarParameterValue(TEXT("Strength"), Wall.Strength * Glow);
			}
		}
	}
	// Mist about the dais: pale puffs of our own that only add light (the kit's smoke is brown out of its temple), and
	// the kit's motes of light in it.
	const float Mist = bGrand ? 0.7f : 0.35f;
	if (UMaterialInterface* Puff = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/PW/Zones/M_PW_GateMist.M_PW_GateMist"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		const float Big = bGrand ? 1.5f : 1.f;
		int32 n = 0;
		for (const float Angle : { 15.f, 70.f, 125.f, 185.f, 240.f, 300.f, 345.f, 100.f, 215.f })
		{
			// Seven low and wide round the foot of the dais, two higher and fainter over it.
			const bool bHigh = n >= 7;
			const float Out = DaisRadius * (bHigh ? 0.5f : 1.15f + 0.45f * ((n * 37) % 10) / 10.f);
			const float Wide = (bHigh ? 300.f : 330.f + 22.f * ((n * 53) % 7)) * Big, Tall = (bHigh ? 260.f : 135.f) * Big;
			UMaterialBillboardComponent* Sprite = NewObject<UMaterialBillboardComponent>(this);
			Sprite->SetMobility(EComponentMobility::Movable);
			Sprite->SetupAttachment(RootComponent);
			Sprite->SetRelativeLocation(Dais + FRotator(0.f, Angle, 0.f).RotateVector(FVector(Out, 0.f, 0.f)) + FVector(0.f, 0.f, DaisTop + (bHigh ? 330.f * Big : Tall * 0.55f)));
			Sprite->SetCollisionProfileName(TEXT("NoCollision"));
			Sprite->SetCastShadow(false);
			UMaterialInstanceDynamic* Paint = UMaterialInstanceDynamic::Create(Puff, Sprite);
			Paint->SetScalarParameterValue(TEXT("Seed"), n * 1.37f);
			Paint->SetScalarParameterValue(TEXT("Strength"), (bHigh ? 0.16f : 0.42f) * Glow);
			Paint->SetVectorParameterValue(TEXT("Tint"), FLinearColor(1.f, 0.9f, 0.72f));
			Sprite->AddElement(Paint, nullptr, false, Wide, Tall, nullptr);
			Sprite->RegisterComponent();
			++MistCount;
			++n;
		}
	}
	if (UNiagaraSystem* Motes = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/Sun_Temple_Kit/FX/NS_light_particules_01.NS_light_particules_01"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		UNiagaraFunctionLibrary::SpawnSystemAttached(Motes, RootComponent, NAME_None, Dais + FVector(0.f, 0.f, 200.f), FRotator::ZeroRotator, FVector(Mist), EAttachLocation::KeepRelativeOffset, false, ENCPoolMethod::None);
	}
	// The ring lies flat overhead, its hole over the middle of the pad. (Nothing to walk or fly into: it is out of reach
	// of anyone on foot, and a flying hero passes through.)
	const float RingScale = bGrand ? 2.2f : 1.5f;
	const float RingHigh = bGrand ? 820.f : 500.f;
	const FRotator Flat(0.f, 0.f, 90.f);
	const FVector Middle = Dais + FVector(0.f, 0.f, RingHigh);
	// (Squashed along its own depth: the kit's ring is a length of tunnel, and whole it hangs there like a barrel.)
	Part(Ring, Middle - Flat.RotateVector(FVector(0.f, 0.f, 280.f * RingScale)), Flat, FVector(RingScale, RingScale * 0.3f, RingScale), false);
	const float Hole = 86.f * RingScale;
	Light(Part(Round, Middle, FRotator::ZeroRotator, FVector(Hole / 50.f, Hole / 50.f, 0.1f), false), Hole);
	if (UPointLightComponent* Shine = NewObject<UPointLightComponent>(this))
	{
		Shine->SetupAttachment(RootComponent);
		Shine->SetRelativeLocation(Dais + FVector(0.f, 0.f, 240.f));
		Shine->SetIntensityUnits(ELightUnits::Candelas);
		Shine->SetIntensity((bGrand ? 240.f : 90.f) * Glow);
		Shine->SetLightColor(Gold);
		Shine->SetAttenuationRadius(bGrand ? 2600.f : 1400.f);
		Shine->SetCastShadows(false);
		// What lights the mist up.
		Shine->SetVolumetricScatteringIntensity(2.f * Glow);
		Shine->RegisterComponent();
	}
	bGate = true;
	bGrandGate = bGrand;
	return true;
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
