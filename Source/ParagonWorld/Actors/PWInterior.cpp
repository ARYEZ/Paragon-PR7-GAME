#include "Actors/PWInterior.h"
#include "ParagonWorld.h"
#include "Actors/PWCityLook.h"
#include "Components/BillboardComponent.h"
#include "Components/BrushComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/LightComponentBase.h"
#include "Components/LocalLightComponent.h"
#include "Components/ShapeComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Engine/Level.h"
#include "Engine/LevelStreamingDynamic.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/MeshComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"
#include "Actors/PWPowerVisual.h"
#include "GameFramework/WorldSettings.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "NavigationSystem.h"
#include "NavMesh/RecastNavMesh.h"
#include "AI/Navigation/NavigationTypes.h"
#include "UObject/ConstructorHelpers.h"

bool APWInterior::bForceBare = false;

APWInterior::APWInterior()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (Cube.Succeeded())
	{
		BlockMesh = Cube.Object;
	}
	Fill = CreateDefaultSubobject<UPointLightComponent>(TEXT("Fill"));
	Fill->SetupAttachment(RootComponent);
	Fill->SetMobility(EComponentMobility::Movable);
	Fill->SetCastShadows(false);
	// The same on a wall four metres off as on the hero's shoulders: a glow about them, not a torch.
	Fill->bUseInverseSquaredFalloff = false;
	Fill->LightFalloffExponent = 2.2f;
	Fill->SetAttenuationRadius(1200.f);
	Fill->SetLightColor(FLinearColor(0.82f, 0.9f, 1.f));
	Fill->SetIntensity(0.f);
	Fill->SetVisibility(false);

	// The light for people only: it is on a channel of its own that only people are given.
	KeyLamp = CreateDefaultSubobject<UPointLightComponent>(TEXT("Key"));
	KeyLamp->SetupAttachment(RootComponent);
	KeyLamp->SetMobility(EComponentMobility::Movable);
	KeyLamp->SetCastShadows(false);
	KeyLamp->bUseInverseSquaredFalloff = false;
	KeyLamp->LightFalloffExponent = 1.6f;
	KeyLamp->SetAttenuationRadius(2200.f);
	KeyLamp->SetLightColor(FLinearColor(1.f, 0.96f, 0.9f));
	KeyLamp->SetLightingChannels(false, true, false);
	KeyLamp->SetIntensity(0.f);
	KeyLamp->SetVisibility(false);

	Haze = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Haze"));
	Haze->SetupAttachment(RootComponent);
	Haze->SetVisibility(false);
}

bool APWInterior::IsMoodOn() const
{
	return Mood && Mood->bEnabled;
}

bool APWInterior::IsHazeOn() const
{
	return Haze && Haze->IsVisible();
}

void APWInterior::UpdateMood()
{
	const bool bOn = bHeroInside && !bBare;
	if (!Mood && bOn)
	{
		// Over the look of the city and over any grade the map brings. (The comic ink only adds its outline, so it is not in the way.)
		Mood = GetWorld()->SpawnActor<APostProcessVolume>(APostProcessVolume::StaticClass(), FTransform::Identity);
		if (Mood)
		{
			Mood->bUnbound = true;
			Mood->Priority = 100000.f;
			Mood->BlendWeight = 1.f;
			Mood->bEnabled = false;
			// The world keeps these in the order of their priority at the time they were added: add it again, now that it has one.
			GetWorld()->RemovePostProcessVolume(Mood);
			GetWorld()->InsertPostProcessVolume(Mood);
		}
	}
	if (!Mood)
	{
		return;
	}
	if (bOn != (Mood->bEnabled != 0))
	{
		UE_LOG(LogParagonWorld, Display, TEXT("Interior %s: mood %s (exposure %+.2f, haze %.2f)"), *Def.Name, bOn ? TEXT("on") : TEXT("off"), Def.Exposure, Def.Haze);
	}
	Mood->bEnabled = bOn;
	// The city's own fog is on in a place under the open sky; two fogs would fight.
	const bool bHaze = bOn && Def.Haze > 0.f && !Def.bOpenAir;
	if (Haze->IsVisible() != bHaze)
	{
		Haze->SetVisibility(bHaze);
		if (bHaze)
		{
			Haze->SetWorldLocation(Entry);
			Haze->SetFogDensity(0.04f * Def.Haze);
			Haze->SetFogHeightFalloff(0.001f);
			Haze->SetFogMaxOpacity(0.7f);
			Haze->SetStartDistance(150.f);
			Haze->SetFogInscatteringColor(Def.HazeColor * 0.02f);
			Haze->SetVolumetricFog(true);
			Haze->SetVolumetricFogDistance(5000.f);
			Haze->SetVolumetricFogScatteringDistribution(0.55f);
			Haze->SetVolumetricFogAlbedo(Def.HazeColor.ToFColor(true));
			Haze->SetVolumetricFogExtinctionScale(1.f);
		}
	}
	if (!bOn)
	{
		return;
	}
	// Whatever look the city is in (F8 changes it), this place is that look, shifted. A map that brings a grade of its own
	// has the last word on what it sets, so there the shift starts from the map's.
	const APWCityLook* Look = APWCityLook::Get(this);
	const APostProcessVolume* City = Look ? Look->GetGrade() : nullptr;
	FPostProcessSettings Base = City && City->bEnabled ? City->Settings : FPostProcessSettings();
	for (const APostProcessVolume* Own : SkyGrades)
	{
		if (!Own || !Own->bEnabled) { continue; }
		const FPostProcessSettings& O = Own->Settings;
		if (O.bOverride_AutoExposureBias) { Base.bOverride_AutoExposureBias = true; Base.AutoExposureBias = O.AutoExposureBias; }
		if (O.bOverride_ColorContrast) { Base.bOverride_ColorContrast = true; Base.ColorContrast = O.ColorContrast; }
		if (O.bOverride_ColorSaturation) { Base.bOverride_ColorSaturation = true; Base.ColorSaturation = O.ColorSaturation; }
		if (O.bOverride_ColorGain) { Base.bOverride_ColorGain = true; Base.ColorGain = O.ColorGain; }
		if (O.bOverride_ColorGainShadows) { Base.bOverride_ColorGainShadows = true; Base.ColorGainShadows = O.ColorGainShadows; }
		if (O.bOverride_BloomIntensity) { Base.bOverride_BloomIntensity = true; Base.BloomIntensity = O.BloomIntensity; }
		if (O.bOverride_VignetteIntensity) { Base.bOverride_VignetteIntensity = true; Base.VignetteIntensity = O.VignetteIntensity; }
		if (O.bOverride_IndirectLightingIntensity) { Base.bOverride_IndirectLightingIntensity = true; Base.IndirectLightingIntensity = O.IndirectLightingIntensity; }
	}
	FPostProcessSettings& S = Mood->Settings;
	S = FPostProcessSettings();
	// Only what this place asks to change is touched.
	if (Def.Exposure != 0.f)
	{
		S.bOverride_AutoExposureBias = true;
		S.AutoExposureBias = (Base.bOverride_AutoExposureBias ? Base.AutoExposureBias : 0.f) + Def.Exposure;
	}
	if (Def.Contrast != 1.f)
	{
		S.bOverride_ColorContrast = true;
		S.ColorContrast = Base.bOverride_ColorContrast ? Base.ColorContrast : FVector4(1.f, 1.f, 1.f, 1.f);
		S.ColorContrast.W *= Def.Contrast;
	}
	if (Def.Saturation != 1.f)
	{
		S.bOverride_ColorSaturation = true;
		S.ColorSaturation = Base.bOverride_ColorSaturation ? Base.ColorSaturation : FVector4(1.f, 1.f, 1.f, 1.f);
		S.ColorSaturation.W *= Def.Saturation;
	}
	if (Def.Tint != FLinearColor::White)
	{
		const FVector4 Gain = Base.bOverride_ColorGain ? Base.ColorGain : FVector4(1.f, 1.f, 1.f, 1.f);
		S.bOverride_ColorGain = true;
		S.ColorGain = FVector4(Gain.X * Def.Tint.R, Gain.Y * Def.Tint.G, Gain.Z * Def.Tint.B, Gain.W);
	}
	if (Def.ShadowTint != FLinearColor::White)
	{
		const FVector4 Dark = Base.bOverride_ColorGainShadows ? Base.ColorGainShadows : FVector4(1.f, 1.f, 1.f, 1.f);
		S.bOverride_ColorGainShadows = true;
		S.ColorGainShadows = FVector4(Dark.X * Def.ShadowTint.R, Dark.Y * Def.ShadowTint.G, Dark.Z * Def.ShadowTint.B, Dark.W);
	}
	if (Def.Bloom != 1.f)
	{
		S.bOverride_BloomIntensity = true;
		S.BloomIntensity = (Base.bOverride_BloomIntensity ? Base.BloomIntensity : 0.675f) * Def.Bloom;
	}
	if (Def.Vignette != 1.f)
	{
		S.bOverride_VignetteIntensity = true;
		S.VignetteIntensity = (Base.bOverride_VignetteIntensity ? Base.VignetteIntensity : 0.4f) * Def.Vignette;
	}
	if (Def.Bounce != 1.f)
	{
		S.bOverride_IndirectLightingIntensity = true;
		S.IndirectLightingIntensity = (Base.bOverride_IndirectLightingIntensity ? Base.IndirectLightingIntensity : 1.f) * Def.Bounce;
	}
}

float APWInterior::GetFillLight() const
{
	return Fill && Fill->IsVisible() ? Fill->Intensity : 0.f;
}

void APWInterior::Open(const FPWInteriorSettings& InDef)
{
	Def = InDef;
	StateTime = 0.f;
	const FString Package = Def.Map.GetLongPackageName();
	if (!bForceBare && !Package.IsEmpty() && FPackageName::DoesPackageExist(Package) && !FParse::Param(FCommandLine::Get(), TEXT("PWBareInteriors")))
	{
		bool bStarted = false;
		Streaming = ULevelStreamingDynamic::LoadLevelInstance(this, Package, GetActorLocation(), GetActorRotation(), bStarted);
		if (bStarted && Streaming)
		{
			State = EPWInteriorState::Loading;
			UE_LOG(LogParagonWorld, Display, TEXT("Interior %s: loading %s"), *Def.Name, *Package);
			return;
		}
	}
	UE_LOG(LogParagonWorld, Display, TEXT("Interior %s: map %s is not there, building plain rooms"), *Def.Name, *Package);
	BuildBare();
	State = EPWInteriorState::Settling;
}

void APWInterior::SetLightTracing(bool bLighter)
{
	// A place under the open sky hangs over the city, and both are lit at once. Bounced light traced on the graphics card
	// then has two cities to trace through, and on a big picture the game slows to a crawl. While the hero is up there the
	// lighter way of working out bounced light is used; it goes back as they leave.
	static IConsoleVariable* Tracing = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Lumen.HardwareRayTracing"));
	if (!Tracing || bLighter == bLightTracing)
	{
		return;
	}
	if (bLighter)
	{
		SavedTracing = Tracing->GetInt();
		Tracing->Set(0, ECVF_SetByCode);
	}
	else
	{
		Tracing->Set(SavedTracing, ECVF_SetByCode);
	}
	bLightTracing = bLighter;
}

void APWInterior::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SetLightTracing(false);
	if (bHeroInside)
	{
		SetHeroInside(false);
	}
	if (Streaming && EndPlayReason == EEndPlayReason::Destroyed)
	{
		Streaming->SetIsRequestingUnloadAndRemoval(true);
	}
	if (Mood) { Mood->Destroy(); Mood = nullptr; }
	Streaming = nullptr;
	Super::EndPlay(EndPlayReason);
}

float APWInterior::GetKeyLight() const
{
	return KeyLamp && KeyLamp->IsVisible() ? KeyLamp->Intensity : 0.f;
}

void APWInterior::UpdateFill()
{
	const bool bKey = bHeroInside && Def.KeyLight > 0.f && !bBare;
	if (KeyLamp->IsVisible() != bKey)
	{
		KeyLamp->SetVisibility(bKey);
		KeyLamp->SetIntensity(bKey ? 1.1f * Def.KeyLight : 0.f);
		KeyTime = 0.f;
	}
	if (bKey)
	{
		const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
		const APawn* Lit = UGameplayStatics::GetPlayerPawn(this, 0);
		if (Camera && Lit)
		{
			// Over the camera's right shoulder: light from the front and a little to one side gives a face its shape.
			const FRotator View(0.f, Camera->GetCameraRotation().Yaw, 0.f);
			KeyLamp->SetWorldLocation(Lit->GetActorLocation() - View.Vector() * 320.f + FRotationMatrix(View).GetUnitAxis(EAxis::Y) * 220.f + FVector(0.f, 0.f, 190.f));
		}
		// Whoever is in here is put on that light's channel, now and then (villains come and go).
		KeyTime -= GetWorld()->GetDeltaSeconds();
		if (KeyTime <= 0.f)
		{
			KeyTime = 0.5f;
			for (TActorIterator<AActor> It(GetWorld()); It; ++It)
			{
				if (!APWCityLook::IsPerson(*It) || !Contains(It->GetActorLocation())) { continue; }
				TInlineComponentArray<UMeshComponent*> Meshes(*It);
				bool bNew = false;
				for (UMeshComponent* Mesh : Meshes)
				{
					if (!Mesh->LightingChannels.bChannel1)
					{
						Mesh->SetLightingChannels(Mesh->LightingChannels.bChannel0, true, Mesh->LightingChannels.bChannel2);
						bNew = true;
					}
				}
				NumKeyLit += bNew ? 1 : 0;
			}
		}
	}
	const APawn* Hero = bHeroInside && Def.FillLight > 0.f && !bBare ? UGameplayStatics::GetPlayerPawn(this, 0) : nullptr;
	if (Fill->IsVisible() != (Hero != nullptr))
	{
		Fill->SetVisibility(Hero != nullptr);
		Fill->SetIntensity(Hero ? 0.22f * Def.FillLight : 0.f);
	}
	if (Hero)
	{
		Fill->SetWorldLocation(Hero->GetActorLocation() + FVector(0.f, 0.f, 150.f));
	}
}

void APWInterior::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	StateTime += DeltaSeconds;
	UpdateFill();
	if (bHeroInside) { UpdateMood(); }

	if (State == EPWInteriorState::Loading)
	{
		if (Streaming && Streaming->GetLoadedLevel() && Streaming->IsLevelVisible())
		{
			OnMapIn();
			State = EPWInteriorState::Settling;
			StateTime = 0.f;
		}
		else if (StateTime > 90.f)
		{
			// A map that will not load must not leave the mission stuck behind a door that never opens.
			UE_LOG(LogParagonWorld, Warning, TEXT("Interior %s: the map did not load, building plain rooms"), *Def.Name);
			if (Streaming) { Streaming->SetIsRequestingUnloadAndRemoval(true); Streaming = nullptr; }
			BuildBare();
			State = EPWInteriorState::Settling;
			StateTime = 0.f;
		}
	}
	else if (State == EPWInteriorState::Settling)
	{
		UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
		if ((StateTime > 2.f && (!Nav || !Nav->IsNavigationBuildInProgress())) || StateTime > 40.f)
		{
			FindFloor();
			DressWalls();
			State = EPWInteriorState::Ready;
			UE_LOG(LogParagonWorld, Display, TEXT("Interior %s ready after %.1f s: %d pieces of floor, %d reachable, way in at %s"), *Def.Name, StateTime, Floor.Num(), NumReachable, *Entry.ToCompactString());
		}
	}
}

void APWInterior::OnMapIn()
{
	ULevel* Level = Streaming ? Streaming->GetLoadedLevel() : nullptr;
	if (!Level)
	{
		return;
	}
	Bounds = FBox(ForceInit);
	const TArray<AActor*> Actors = Level->Actors;
	for (AActor* Actor : Actors)
	{
		if (!Actor)
		{
			continue;
		}
		// The hero must never come back to life inside a demo map's own start point.
		if (Actor->IsA<APlayerStart>())
		{
			Actor->Destroy();
			continue;
		}

		// These maps were made for lighting that is worked out ahead of time and stored with the map. This game lights
		// everything as it goes, and then a lamp that is not marked as movable gives no light at all.
		TInlineComponentArray<ULightComponentBase*> Lights(Actor);
		for (ULightComponentBase* Light : Lights)
		{
			if (Light->Mobility != EComponentMobility::Movable)
			{
				Light->SetMobility(EComponentMobility::Movable);
				++NumLampsFreed;
			}
			// Small lamps are only there for colour: no shadows from those, to keep the picture quick to draw.
			const ULocalLightComponent* Local = Cast<ULocalLightComponent>(Light);
			if (Local && Local->AttenuationRadius < 450.f && Light->CastShadows)
			{
				Light->SetCastShadows(false);
			}
			++NumLamps;
		}
		// A mirror pool or a screen that films the place draws the whole place a second time, every frame: on a big picture
		// that alone brings the game to a crawl. They are switched off; the water keeps its ordinary reflections.
		TInlineComponentArray<USceneCaptureComponent*> Captures(Actor);
		for (USceneCaptureComponent* Capture : Captures)
		{
			Capture->bCaptureEveryFrame = false;
			Capture->bCaptureOnMovement = false;
			Capture->SetVisibility(false, false);
			Capture->Deactivate();
			++NumCapturesOff;
		}
		// Markers that only mean something in the editor.
		TInlineComponentArray<UPrimitiveComponent*> Prims(Actor);
		for (UPrimitiveComponent* Prim : Prims)
		{
			if (Prim->IsA<UShapeComponent>() || Prim->IsA<UBrushComponent>() || Prim->IsA<UBillboardComponent>())
			{
				Prim->SetVisibility(false, false);
				Prim->SetHiddenInGame(true, false);
			}
		}

		// The map's own sky: everything that would also light or cover the city above.
		const FString ClassName = Actor->GetClass()->GetName();
		const FBox Box = Actor->GetComponentsBoundingBox(false);
		const bool bHuge = Box.IsValid && Box.GetExtent().GetMax() > 30000.f;
		if (APostProcessVolume* Grade = Cast<APostProcessVolume>(Actor))
		{
			if (Grade->bEnabled) { SkyGrades.Add(Grade); }
			continue;
		}
		const bool bSky = bHuge || ClassName.Contains(TEXT("Sky")) || ClassName.Contains(TEXT("Fog"))
			|| Actor->FindComponentByClass<UDirectionalLightComponent>() || Actor->FindComponentByClass<USkyLightComponent>()
			|| Actor->FindComponentByClass<UExponentialHeightFogComponent>() || Actor->FindComponentByClass<USkyAtmosphereComponent>()
			|| Actor->FindComponentByClass<UVolumetricCloudComponent>();
		if (bSky)
		{
			TInlineComponentArray<USceneComponent*> Pieces(Actor);
			for (USceneComponent* Piece : Pieces)
			{
				if (Piece->IsVisible()) { SkyPieces.Add(Piece); }
			}
			continue;
		}
		if (Box.IsValid && !ClassName.Contains(TEXT("Landscape")) && !ClassName.Contains(TEXT("Foliage")))
		{
			Bounds += Box;
		}
	}
	if (!Bounds.IsValid)
	{
		Bounds = FBox::BuildAABB(GetActorLocation(), FVector(3000.f));
	}
	UE_LOG(LogParagonWorld, Display, TEXT("Interior %s: map in, %d actors, %s wide, %d sky pieces, %d lamps (%d made movable)"), *Def.Name, Actors.Num(), *Bounds.GetSize().ToCompactString(), GetNumSkyPieces(), NumLamps, NumLampsFreed);

	// Nothing down here may fall out of the world.
	if (AWorldSettings* Settings = GetWorld()->GetWorldSettings())
	{
		if (Settings->KillZ > Bounds.Min.Z - 5000.f)
		{
			UE_LOG(LogParagonWorld, Display, TEXT("Interior %s: the bottom of the world moved from %.0f to %.0f"), *Def.Name, Settings->KillZ, Bounds.Min.Z - 5000.f);
			Settings->KillZ = Bounds.Min.Z - 5000.f;
		}
	}

	bHeroInside = true;
	SetHeroInside(false);
}

UStaticMeshComponent* APWInterior::AddBlock(const FVector& Centre, const FVector& Size, const FLinearColor& Color)
{
	UStaticMeshComponent* Block = NewObject<UStaticMeshComponent>(this);
	Block->SetStaticMesh(BlockMesh);
	Block->SetMobility(EComponentMobility::Movable);
	Block->SetupAttachment(RootComponent);
	Block->SetRelativeLocation(Centre);
	Block->SetRelativeScale3D(Size / 100.f);
	Block->SetCollisionProfileName(TEXT("BlockAll"));
	Block->SetCanEverAffectNavigation(true);
	Block->RegisterComponent();
	if (UMaterialInstanceDynamic* Paint = Block->CreateAndSetMaterialInstanceDynamic(0))
	{
		Paint->SetVectorParameterValue(TEXT("Color"), Color);
	}
	return Block;
}

UStaticMeshComponent* APWInterior::AddGlow(const FVector& Centre, const FVector& Size, const FLinearColor& Color)
{
	// A lit panel: seen, never bumped into.
	UStaticMeshComponent* Block = NewObject<UStaticMeshComponent>(this);
	Block->SetStaticMesh(BlockMesh);
	Block->SetMobility(EComponentMobility::Movable);
	Block->SetupAttachment(RootComponent);
	Block->SetRelativeLocation(Centre);
	Block->SetRelativeScale3D(Size / 100.f);
	Block->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Block->SetCanEverAffectNavigation(false);
	Block->SetCastShadow(false);
	Block->RegisterComponent();
	APWPowerVisual::ApplyGlow(Block, Color, 1.f);
	return Block;
}

UStaticMeshComponent* APWInterior::AddProp(const TCHAR* Name, const FTransform& At, const FLinearColor& Color, float Shine, bool bSolid)
{
	UStaticMesh* Shape = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/PW/Props/SM_Prop%s.SM_Prop%s"), Name, Name));
	if (!Shape)
	{
		return nullptr;
	}
	UStaticMeshComponent* Prop = NewObject<UStaticMeshComponent>(this);
	Prop->SetStaticMesh(Shape);
	Prop->SetMobility(EComponentMobility::Movable);
	Prop->SetupAttachment(RootComponent);
	Prop->SetUsingAbsoluteLocation(true);
	Prop->SetUsingAbsoluteRotation(true);
	Prop->SetUsingAbsoluteScale(true);
	Prop->SetWorldTransform(At);
	// It stands tighter to the wall than anyone's path runs, so paths need not know about it.
	Prop->SetCollisionProfileName(bSolid ? TEXT("BlockAll") : TEXT("NoCollision"));
	Prop->SetCanEverAffectNavigation(false);
	Prop->SetCastShadow(Shine <= 0.f);
	Prop->RegisterComponent();
	if (UMaterialInstanceDynamic* Paint = Prop->CreateAndSetMaterialInstanceDynamic(0))
	{
		Paint->SetVectorParameterValue(TEXT("Color"), Color);
		if (Shine > 0.f) { Paint->SetScalarParameterValue(TEXT("Strength"), Shine); }
		else { Paint->SetScalarParameterValue(TEXT("Rough"), -Shine); }
	}
	return Prop;
}

void APWInterior::DressWalls()
{
	Dressing.Reset();
	if (bBare || Def.Dressing <= 0)
	{
		return;
	}
	FCollisionQueryParams Params(FName(TEXT("PWDressWalls")), false, this);
	// A flat, upright wall, at least Reach wide and Top high, with nothing standing in front of it.
	auto WallAt = [&](const FVector& Foot, const FVector& Dir, float HalfWidth, float Top, FVector& OutFoot, FVector& OutNormal)
	{
		FHitResult Mid;
		const FVector Eye = Foot + FVector(0.f, 0.f, 150.f);
		if (!GetWorld()->LineTraceSingleByChannel(Mid, Eye, Eye + Dir * 1100.f, ECC_WorldStatic, Params) || FMath::Abs(Mid.ImpactNormal.Z) > 0.08f || Mid.Distance < 90.f)
		{
			return false;
		}
		const FVector Normal = FVector(Mid.ImpactNormal.X, Mid.ImpactNormal.Y, 0.f).GetSafeNormal();
		const FVector Side = FVector::CrossProduct(Normal, FVector::UpVector);
		const FVector Out = Mid.ImpactPoint + Normal * 100.f;
		for (const float Across : { -HalfWidth, 0.f, HalfWidth })
		{
			for (const float Up : { -110.f, 60.f, Top - 150.f })
			{
				FHitResult Hit;
				const FVector From = Out + Side * Across + FVector(0.f, 0.f, Up);
				if (!GetWorld()->LineTraceSingleByChannel(Hit, From, From - Normal * 140.f, ECC_WorldStatic, Params)
					|| FMath::Abs(Hit.Distance - 100.f) > 12.f || FVector::DotProduct(Hit.ImpactNormal, Normal) < 0.95f)
				{
					return false;
				}
			}
		}
		// The floor runs on under it to both sides (not the top of a stair, not a ledge).
		for (const float Across : { -HalfWidth, HalfWidth })
		{
			FHitResult Hit;
			const FVector From = Mid.ImpactPoint + Normal * 35.f + Side * Across;
			if (!GetWorld()->LineTraceSingleByChannel(Hit, From, From - FVector(0.f, 0.f, 260.f), ECC_WorldStatic, Params)
				|| FMath::Abs(Hit.ImpactPoint.Z - Foot.Z) > 25.f)
			{
				return false;
			}
		}
		OutFoot = FVector(Mid.ImpactPoint.X, Mid.ImpactPoint.Y, Foot.Z);
		OutNormal = Normal;
		return true;
	};

	const FLinearColor Steel(0.07f, 0.075f, 0.085f);
	const FLinearColor Stone(0.34f, 0.33f, 0.3f);
	const FLinearColor Cloth = Def.DressingColor;
	const FLinearColor Mark(0.9f, 0.62f, 0.2f);
	const FLinearColor Warm(1.f, 0.62f, 0.25f);
	int32 Lamps = 0;
	for (const FPWInteriorSpot& Spot : Floor)
	{
		if (Dressing.Num() >= Def.Dressing)
		{
			break;
		}
		if (Spot.Walk < 0.f || FVector::DistSquared2D(Spot.Location, Entry) < FMath::Square(300.f))
		{
			continue;
		}
		// The floor's own height here (a piece of path floats a little over it).
		FHitResult Ground;
		if (!GetWorld()->LineTraceSingleByChannel(Ground, Spot.Location + FVector(0.f, 0.f, 80.f), Spot.Location - FVector(0.f, 0.f, 200.f), ECC_WorldStatic, Params))
		{
			continue;
		}
		for (int32 Turn = 0; Turn < 16 && Dressing.Num() < Def.Dressing; ++Turn)
		{
			const FVector Dir = FRotator(0.f, Turn * 22.5f, 0.f).Vector();
			// What goes here: banners where the wall is tall, a lamp or a bench where it is not.
			// 0 banner, 1 lamp, 2 bench, 3 planter (under the sky) or switch cabinet (indoors), 4 pipes (indoors; a banner under the sky).
			int32 Kind = Dressing.Num() % 5;
			const bool bPlanter = Kind == 3 && Def.bOpenAir;
			const bool bCabinet = Kind == 3 && !Def.bOpenAir;
			const bool bPipes = Kind == 4 && !Def.bOpenAir;
			if (Kind == 4 && Def.bOpenAir) { Kind = 0; }
			FVector Foot, Normal;
			// On a wall tall enough, a banner half as big again.
			const bool bGrand = Kind == 0 && WallAt(Ground.ImpactPoint, Dir, 105.f, 820.f, Foot, Normal);
			if (!bGrand && !WallAt(Ground.ImpactPoint, Dir, (Kind == 2 || bPlanter || bPipes) ? 125.f : 70.f, Kind == 0 ? 540.f : bCabinet ? 350.f : 320.f, Foot, Normal))
			{
				continue;
			}
			bool bCrowded = false;
			for (const FVector& Other : Dressing) { bCrowded |= FVector::DistSquared(Other, Foot) < FMath::Square(Kind == 0 ? 650.f : 520.f); }
			if (bCrowded)
			{
				continue;
			}
			const FTransform At(Normal.Rotation(), Foot, FVector(bGrand ? 1.5f : 1.f));
			bool bPut = false;
			if (Kind == 0)
			{
				bPut = AddProp(TEXT("BannerRod"), At, Steel, -0.45f, false) != nullptr;
				AddProp(TEXT("BannerCloth"), At, Cloth, -0.95f, false);
				AddProp(TEXT("BannerMark"), At, Mark, -0.6f, false);
			}
			else if (Kind == 1)
			{
				bPut = AddProp(TEXT("WallLamp"), At, Steel, -0.45f, false) != nullptr;
				AddProp(TEXT("WallLampGlow"), At, Warm, 6.f, false);
				// Only some give real light: they are for the shade under the overhangs, and each one costs.
				if (bPut && Lamps < 14)
				{
					UPointLightComponent* Lamp = NewObject<UPointLightComponent>(this);
					Lamp->SetMobility(EComponentMobility::Movable);
					Lamp->SetupAttachment(RootComponent);
					Lamp->SetUsingAbsoluteLocation(true);
					Lamp->SetWorldLocation(Foot + Normal * 45.f + FVector(0.f, 0.f, 255.f));
					Lamp->SetIntensityUnits(ELightUnits::Unitless);
					Lamp->bUseInverseSquaredFalloff = false;
					Lamp->SetLightFalloffExponent(2.4f);
					Lamp->SetIntensity(1.6f);
					Lamp->SetAttenuationRadius(520.f);
					Lamp->SetLightColor(Warm);
					Lamp->SetCastShadows(false);
					Lamp->RegisterComponent();
					++Lamps;
				}
			}
			else if (bPlanter)
			{
				bPut = AddProp(TEXT("Planter"), At, Stone, -0.8f, true) != nullptr;
				AddProp(TEXT("PlanterLeaf"), At, FLinearColor(0.035f, 0.11f, 0.03f), -0.9f, false);
			}
			else if (bCabinet)
			{
				bPut = AddProp(TEXT("Cabinet"), At, FLinearColor(0.1f, 0.11f, 0.12f), -0.5f, true) != nullptr;
				AddProp(TEXT("CabinetGlow"), At, FLinearColor(0.2f, 1.f, 0.55f), 5.f, false);
			}
			else if (bPipes)
			{
				bPut = AddProp(TEXT("Pipes"), At, FLinearColor(0.16f, 0.12f, 0.08f), -0.4f, false) != nullptr;
			}
			else
			{
				bPut = AddProp(TEXT("Bench"), At, Stone, -0.8f, true) != nullptr;
				AddProp(TEXT("BenchGlow"), At, Warm, 4.f, false);
			}
			if (!bPut)
			{
				// Our models are not there: nothing to dress with.
				return;
			}
			Dressing.Add(Foot);
		}
	}
	UE_LOG(LogParagonWorld, Display, TEXT("Interior %s: %d pieces of wall dressing, %d of them lamps that give light"), *Def.Name, Dressing.Num(), Lamps);
}

void APWInterior::BuildBare()
{
	bBare = true;
	// Three rooms in a row, joined by wide doorways that are not in line, with a lamp in each.
	const float Long = 5400.f, Wide = 3000.f, High = 480.f, Thick = 60.f;
	const FLinearColor FloorColor(0.05f, 0.052f, 0.06f), WallColor(0.2f, 0.2f, 0.21f), TrimColor(0.5f, 0.12f, 0.08f);
	const FLinearColor DadoColor(0.07f, 0.075f, 0.09f), CrateColor(0.22f, 0.15f, 0.07f), SteelColor(0.1f, 0.11f, 0.13f);
	const FLinearColor White(1.f, 0.93f, 0.8f), Amber(1.f, 0.45f, 0.1f), Red(1.f, 0.12f, 0.08f);
	AddBlock(FVector(0.f, 0.f, -Thick * 0.5f), FVector(Long, Wide, Thick), FloorColor);
	AddBlock(FVector(0.f, 0.f, High + Thick * 0.5f), FVector(Long, Wide, Thick), WallColor);
	AddBlock(FVector(0.f, Wide * 0.5f, High * 0.5f), FVector(Long, Thick, High), WallColor);
	AddBlock(FVector(0.f, -Wide * 0.5f, High * 0.5f), FVector(Long, Thick, High), WallColor);
	AddBlock(FVector(Long * 0.5f, 0.f, High * 0.5f), FVector(Thick, Wide, High), WallColor);
	AddBlock(FVector(-Long * 0.5f, 0.f, High * 0.5f), FVector(Thick, Wide, High), WallColor);
	const float Door = 420.f;
	for (int32 i = 0; i < 2; ++i)
	{
		const float X = (i == 0 ? -1.f : 1.f) * Long / 6.f;
		const float DoorY = (i == 0 ? -1.f : 1.f) * Wide * 0.22f;
		const float LeftEnd = DoorY - Door * 0.5f, RightStart = DoorY + Door * 0.5f;
		AddBlock(FVector(X, (-Wide * 0.5f + LeftEnd) * 0.5f, High * 0.5f), FVector(Thick, LeftEnd + Wide * 0.5f, High), WallColor);
		AddBlock(FVector(X, (Wide * 0.5f + RightStart) * 0.5f, High * 0.5f), FVector(Thick, Wide * 0.5f - RightStart, High), WallColor);
		AddBlock(FVector(X, DoorY, High - 40.f), FVector(Thick + 10.f, Door, 80.f), TrimColor);
	}
	// A back-of-house look: a dark band along the foot of the long walls with a line of light over it, pillars against
	// the walls, a painted line on the floor from door to door, and a lit panel under every lamp.
	for (const float Side : { -1.f, 1.f })
	{
		const float Y = Side * (Wide * 0.5f - Thick * 0.5f - 6.f);
		AddBlock(FVector(0.f, Y, 55.f), FVector(Long - Thick, 12.f, 110.f), DadoColor)->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		AddGlow(FVector(0.f, Y - Side * 2.f, 116.f), FVector(Long - Thick * 2.f, 6.f, 5.f), Amber * 0.5f);
		for (int32 p = 0; p < 6; ++p)
		{
			const float PX = -Long * 0.5f + (p + 0.5f) * Long / 6.f + (p % 2 == 0 ? -260.f : 260.f);
			AddBlock(FVector(PX, Side * (Wide * 0.5f - Thick * 0.5f - 35.f), High * 0.5f), FVector(70.f, 70.f, High), SteelColor);
		}
	}
	AddGlow(FVector(0.f, 0.f, 0.6f), FVector(Long - 700.f, 14.f, 1.2f), Amber * 0.25f);
	// The far wall, where whoever the hero came for is waiting: a red sign over it.
	AddGlow(FVector(Long * 0.5f - Thick * 0.5f - 4.f, 0.f, High - 110.f), FVector(6.f, 900.f, 46.f), Red * 0.6f);
	for (int32 i = 0; i < 3; ++i)
	{
		const float X = (i - 1) * Long / 3.f;
		AddGlow(FVector(X, 0.f, High - 6.f), FVector(520.f, 160.f, 8.f), i == 2 ? Red * 0.8f : White);
		// Stores: crates in stacks of different heights, some against the walls and some out on the floor.
		const float Turn = i == 1 ? -1.f : 1.f;
		AddBlock(FVector(X - 520.f, Turn * 1150.f, 60.f), FVector(150.f, 150.f, 120.f), CrateColor);
		AddBlock(FVector(X - 520.f, Turn * 1150.f, 170.f), FVector(120.f, 120.f, 100.f), CrateColor * 0.8f);
		AddBlock(FVector(X - 360.f, Turn * 1190.f, 45.f), FVector(110.f, 110.f, 90.f), CrateColor * 1.15f);
		AddBlock(FVector(X + 560.f, -Turn * 1100.f, 75.f), FVector(200.f, 320.f, 150.f), SteelColor);
		AddBlock(FVector(X + 560.f, -Turn * 1100.f, 190.f), FVector(160.f, 150.f, 80.f), CrateColor);
		// Something to fight around, and to hide behind.
		AddBlock(FVector(X + 250.f, (i == 1 ? -1.f : 1.f) * 600.f, 60.f), FVector(260.f, 420.f, 120.f), TrimColor);
		AddBlock(FVector(X - 420.f, (i == 1 ? 1.f : -1.f) * 800.f, 110.f), FVector(180.f, 180.f, 220.f), WallColor);
		UPointLightComponent* Lamp = NewObject<UPointLightComponent>(this);
		Lamp->SetMobility(EComponentMobility::Movable);
		Lamp->SetupAttachment(RootComponent);
		Lamp->SetRelativeLocation(FVector(X, 0.f, High - 70.f));
		Lamp->SetIntensityUnits(ELightUnits::Unitless);
		Lamp->SetIntensity(30000.f);
		Lamp->SetAttenuationRadius(2600.f);
		Lamp->SetLightColor(i == 2 ? FLinearColor(1.f, 0.5f, 0.4f) : FLinearColor(1.f, 0.9f, 0.78f));
		Lamp->SetCastShadows(true);
		Lamp->RegisterComponent();
	}
	const FTransform Here = GetActorTransform();
	Bounds = FBox::BuildAABB(Here.TransformPosition(FVector(0.f, 0.f, High * 0.5f)), FVector(Long * 0.5f, Wide * 0.5f, High * 0.5f + Thick));
	Def.Entry = FVector(-Long * 0.5f + 320.f, 0.f, 10.f);
	Def.EntryYaw = 0.f;
	Def.AreaSize = FVector::ZeroVector;
}

float APWInterior::WalkLength(const FVector& From, const FVector& To) const
{
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	const ANavigationData* Data = Nav ? Nav->GetDefaultNavDataInstance() : nullptr;
	if (!Data)
	{
		return -1.f;
	}
	const FPathFindingQuery Query(this, *Data, From, To);
	const FPathFindingResult Result = Nav->FindPathSync(Query);
	return (Result.IsSuccessful() && Result.Path.IsValid() && !Result.Path->IsPartial()) ? Result.Path->GetLength() : -1.f;
}

void APWInterior::FindFloor()
{
	Floor.Reset();
	NumReachable = 0;
	const FTransform Here = GetActorTransform();
	Entry = Bounds.GetCenter();
	EntryRotation = FRotator(0.f, Def.EntryYaw + GetActorRotation().Yaw, 0.f);

	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	const ARecastNavMesh* Recast = Nav ? Cast<ARecastNavMesh>(Nav->GetDefaultNavDataInstance()) : nullptr;
	if (!Recast)
	{
		return;
	}
	FBox Area = Bounds;
	if (!Def.AreaSize.IsNearlyZero())
	{
		Area = FBox::BuildAABB(Here.TransformPosition(Def.AreaCentre), Def.AreaSize);
	}
	TArray<FNavPoly> Polys;
	Recast->GetPolysInBox(Area, Polys);
	// A big open map has thousands of pieces: an even share of them is enough to plan with.
	const int32 Step = FMath::Max(1, Polys.Num() / 700);
	for (int32 i = 0; i < Polys.Num(); i += Step)
	{
		if (Area.IsInside(Polys[i].Center))
		{
			FPWInteriorSpot& Spot = Floor.AddDefaulted_GetRef();
			Spot.Location = Polys[i].Center;
		}
	}
	if (Floor.Num() == 0)
	{
		return;
	}

	auto Measure = [this](const FVector& From)
	{
		int32 Reached = 0;
		for (FPWInteriorSpot& Spot : Floor)
		{
			Spot.Walk = WalkLength(From, Spot.Location);
			Reached += Spot.Walk >= 0.f ? 1 : 0;
		}
		return Reached;
	};

	const bool bGiven = !Def.Entry.IsNearlyZero();
	FVector Start = Floor[0].Location;
	if (bGiven)
	{
		FNavLocation OnNav;
		const FVector Wanted = Here.TransformPosition(Def.Entry);
		Start = Nav->ProjectPointToNavigation(Wanted, OnNav, FVector(300.f, 300.f, 400.f)) ? OnNav.Location : Wanted;
	}
	else
	{
		// No way in was given: take the biggest joined-up part of the floor and come in at one end of it.
		int32 Best = 0;
		for (int32 Try = 0; Try < 6; ++Try)
		{
			const FVector From = Floor[(Try * 37 + Floor.Num() / 2) % Floor.Num()].Location;
			const int32 Reached = Measure(From);
			if (Reached > Best) { Best = Reached; Start = From; }
			if (Reached * 2 > Floor.Num()) { break; }
		}
		Measure(Start);
		float Far = -1.f;
		FVector End = Start;
		for (const FPWInteriorSpot& Spot : Floor)
		{
			if (Spot.Walk > Far) { Far = Spot.Walk; End = Spot.Location; }
		}
		Start = End;
	}
	NumReachable = Measure(Start);
	Entry = Start;
	NumHeroOnly = 0;
	// These maps were not built for wide villains: where their paths stop at a narrow door or a round tunnel, the hero can
	// often simply walk on. Floor like that is used too, so more of the place gets played in.
	if (NumReachable * 2 < Floor.Num())
	{
		WalkAsHero();
	}
	if (!bGiven)
	{
		// Look into the map: towards the middle of the floor that can be reached.
		FVector Sum = FVector::ZeroVector;
		for (const FPWInteriorSpot& Spot : Floor) { if (Spot.Walk >= 0.f) { Sum += Spot.Location; } }
		if (NumReachable > 0) { EntryRotation = FRotator(0.f, (Sum / NumReachable - Entry).Rotation().Yaw, 0.f); }
	}
}

void APWInterior::WalkAsHero()
{
	UWorld* World = GetWorld();
	const float Cell = 60.f;
	const float Layer = 150.f;
	const int32 MaxCells = 70000;
	const FBox Limit = Bounds.ExpandBy(100.f);
	const FCollisionObjectQueryParams Solid(ECC_WorldStatic);
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(PWInteriorWalk), false);
	const FCollisionShape Body = FCollisionShape::MakeCapsule(30.f, 75.f);

	struct FStep { FVector At; float Walked; };
	TMap<FIntVector, FVector2f> Seen;	// height of the floor there, and how far on foot from the way in
	TArray<FStep> Queue;
	auto KeyOf = [&](const FVector& P) { return FIntVector(FMath::RoundToInt32(P.X / Cell), FMath::RoundToInt32(P.Y / Cell), FMath::FloorToInt32(P.Z / Layer)); };

	FHitResult Ground;
	if (!World->LineTraceSingleByObjectType(Ground, Entry + FVector(0.f, 0.f, 80.f), Entry - FVector(0.f, 0.f, 150.f), Solid, Params))
	{
		return;
	}
	Queue.Add({ FVector(FMath::RoundToFloat(Entry.X / Cell) * Cell, FMath::RoundToFloat(Entry.Y / Cell) * Cell, Ground.ImpactPoint.Z), 0.f });
	Seen.Add(KeyOf(Queue[0].At), FVector2f(Queue[0].At.Z, 0.f));
	static const FVector Sides[] = { FVector(1.f, 0.f, 0.f), FVector(-1.f, 0.f, 0.f), FVector(0.f, 1.f, 0.f), FVector(0.f, -1.f, 0.f) };
	for (int32 Head = 0; Head < Queue.Num() && Seen.Num() < MaxCells; ++Head)
	{
		const FStep From = Queue[Head];
		for (const FVector& Side : Sides)
		{
			const FVector Over = From.At + Side * Cell;
			if (!Limit.IsInside(Over))
			{
				continue;
			}
			// A step down, or up as high as a hero hops without thinking (a kerb, a rail, a crate), on to something flat enough to stand on...
			FHitResult Under;
			if (!World->LineTraceSingleByObjectType(Under, Over + FVector(0.f, 0.f, 105.f), Over - FVector(0.f, 0.f, 120.f), Solid, Params) || Under.bStartPenetrating || Under.ImpactNormal.Z < 0.6f)
			{
				continue;
			}
			const FVector To(Over.X, Over.Y, Under.ImpactPoint.Z);
			const FIntVector Key = KeyOf(To);
			if (Seen.Contains(Key))
			{
				continue;
			}
			// ...with room for a body there.
			if (World->OverlapAnyTestByObjectType(To + FVector(0.f, 0.f, 75.f + 22.f), FQuat::Identity, Solid, Body, Params))
			{
				continue;
			}
			Seen.Add(Key, FVector2f(To.Z, From.Walked + Cell));
			Queue.Add({ To, From.Walked + Cell });
		}
	}

	for (FPWInteriorSpot& Spot : Floor)
	{
		if (Spot.Walk >= 0.f)
		{
			continue;
		}
		float Best = -1.f;
		for (int32 dx = -1; dx <= 1; ++dx)
		{
			for (int32 dy = -1; dy <= 1; ++dy)
			{
				for (int32 dz = -1; dz <= 1; ++dz)
				{
					const FIntVector Key = KeyOf(Spot.Location) + FIntVector(dx, dy, dz);
					const FVector2f* Cellar = Seen.Find(Key);
					if (Cellar && FMath::Abs(Cellar->X - Spot.Location.Z) < 70.f && (Best < 0.f || Cellar->Y < Best))
					{
						Best = Cellar->Y;
					}
				}
			}
		}
		if (Best >= 0.f)
		{
			// (A walk along a grid is longer than the real one: about a fifth, on average.)
			Spot.Walk = Best * 0.8f;
			Spot.bHeroOnly = true;
			++NumHeroOnly;
			++NumReachable;
		}
	}
	UE_LOG(LogParagonWorld, Display, TEXT("Interior %s: on foot the hero reaches %d more pieces of floor than villains can path to (%d steps tried)"), *Def.Name, NumHeroOnly, Seen.Num());
}

TArray<FVector> APWInterior::PickSpots(int32 Count, float MinApart, bool bVillainPathOnly) const
{
	const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	// Room to stand a group: floor a stride away on every side.
	TArray<FPWInteriorSpot> Open;
	for (const FPWInteriorSpot& Spot : Floor)
	{
		// (In a big place the first gang stands further in, so the hero has a moment to look round.)
		if (Spot.Walk < (NumReachable > 60 ? FMath::Max(MinApart, 1700.f) : MinApart) || (bVillainPathOnly && Spot.bHeroOnly))
		{
			continue;
		}
		bool bRoom = Nav != nullptr;
		for (int32 Side = 0; Side < 4 && bRoom; ++Side)
		{
			FNavLocation OnNav;
			bRoom = Nav->ProjectPointToNavigation(Spot.Location + FRotator(0.f, Side * 90.f + 45.f, 0.f).Vector() * 170.f, OnNav, FVector(40.f, 40.f, 120.f));
		}
		if (bRoom) { Open.Add(Spot); }
	}
	TArray<FPWInteriorSpot> Chosen;
	// The deepest point first (that is where the boss waits), then whatever is furthest from everything chosen so far.
	while (Chosen.Num() < Count && Open.Num() > 0)
	{
		int32 Best = INDEX_NONE;
		float BestScore = -1.f;
		for (int32 i = 0; i < Open.Num(); ++i)
		{
			float Score = Open[i].Walk;
			if (Chosen.Num() > 0)
			{
				Score = TNumericLimits<float>::Max();
				for (const FPWInteriorSpot& Other : Chosen) { Score = FMath::Min(Score, FVector::Dist(Other.Location, Open[i].Location)); }
			}
			if (Score > BestScore) { BestScore = Score; Best = i; }
		}
		if (Best == INDEX_NONE || (Chosen.Num() > 0 && BestScore < MinApart))
		{
			break;
		}
		Chosen.Add(Open[Best]);
		Open.RemoveAtSwap(Best);
	}
	Chosen.Sort([](const FPWInteriorSpot& A, const FPWInteriorSpot& B) { return A.Walk < B.Walk; });
	TArray<FVector> Result;
	for (const FPWInteriorSpot& Spot : Chosen) { Result.Add(Spot.Location); }
	return Result;
}

void APWInterior::SetHeroInside(bool bInside)
{
	if (bHeroInside == bInside)
	{
		return;
	}
	bHeroInside = bInside;
	UpdateFill();
	UpdateMood();
	SetLightTracing(bInside && IsOpenAir());
	// A place under an open sky, hung above the city, is lit by the city's own sun and sky: one look for the whole game.
	const bool bShowSky = bInside && Def.bOwnSky && !Def.bOpenAir;
	for (USceneComponent* Piece : SkyPieces)
	{
		if (!Piece) { continue; }
		Piece->SetVisibility(bShowSky, false);
		USkyLightComponent* Sky = Cast<USkyLightComponent>(Piece);
		if (Sky && bShowSky && !Sky->bRealTimeCapture) { Sky->RecaptureSky(); }
	}
	for (APostProcessVolume* Grade : SkyGrades)
	{
		if (Grade) { Grade->bEnabled = bShowSky; }
	}
	if (APWCityLook* Look = APWCityLook::Get(this))
	{
		Look->SetIndoors(bInside && !Def.bOpenAir);
		Look->SetKeyLightElsewhere(bInside && !bBare && Def.KeyLight > 0.f);
	}
}
