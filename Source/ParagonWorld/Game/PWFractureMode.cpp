#include "Game/PWFractureMode.h"
#include "Game/PWPlayerState.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PawnMovementComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Engine/PostProcessVolume.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryReader.h"
#include "TimerManager.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "HAL/FileManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Guid.h"
#include "Misc/Parse.h"
#include "UnrealClient.h"

namespace PWFracture
{
	const FVector Landing(-400., 0., 112.);

	// Each corner carries position in metres and linear radiance. UVs retain values above one.
	static UStaticMeshComponent* AddLayer(UWorld* World, FMemoryReader& Input, UMaterialInterface* Surface, int32 Layer)
	{
		int32 Count = 0;
		Input << Count;
		if (Count <= 0 || Count > 150000 || Input.TotalSize() - Input.Tell() < int64(Count) * 72) { return nullptr; }
		FMeshDescription Data;
		FStaticMeshAttributes Attr(Data);
		Attr.Register();
		auto Positions = Attr.GetVertexPositions();
		auto UVs = Attr.GetVertexInstanceUVs();
		UVs.SetNumChannels(2);
		auto Normals = Attr.GetVertexInstanceNormals();
		auto Tangents = Attr.GetVertexInstanceTangents();
		auto Signs = Attr.GetVertexInstanceBinormalSigns();
		const FPolygonGroupID Group = Data.CreatePolygonGroup();
		Attr.GetPolygonGroupMaterialSlotNames()[Group] = FName(TEXT("Fracture"));
		TArray<FVertexInstanceID> Corners;
		for (int32 Face = 0; Face < Count; ++Face)
		{
			float Raw[3][6];
			Input.Serialize(Raw, sizeof(Raw));
			FVector3f P[3];
			for (int32 J = 0; J < 3; ++J)
			{
				for (float Value : Raw[J])
				{
					if (!FMath::IsFinite(Value) || FMath::Abs(Value) > 1500.f) { return nullptr; }
				}
				P[J] = FVector3f(Raw[J][1], Raw[J][0], Raw[J][2]) * 100.f;
			}
			const FVector3f T = (P[1] - P[0]).GetSafeNormal();
			const FVector3f N = FVector3f::CrossProduct(P[2] - P[0], T).GetSafeNormal();
			if (N.IsNearlyZero()) { continue; }
			Corners.Reset(3);
			for (int32 J = 0; J < 3; ++J)
			{
				const FVertexID V = Data.CreateVertex();
				Positions[V] = P[J];
				const FVertexInstanceID I = Data.CreateVertexInstance(V);
				Normals[I] = N;
				Tangents[I] = T;
				Signs[I] = 1.f;
				UVs.Set(I, 0, FVector2f(Raw[J][3], Raw[J][4]));
				UVs.Set(I, 1, FVector2f(Raw[J][5], float(Layer)));
				Corners.Add(I);
			}
			Data.CreateTriangle(Group, Corners);
		}
		AActor* Host = World->SpawnActor<AActor>();
		if (!Host) { return nullptr; }
		UStaticMesh* Mesh = NewObject<UStaticMesh>(Host, NAME_None, RF_Transient);
		Mesh->GetStaticMaterials().Add(FStaticMaterial(Surface, TEXT("Fracture"), TEXT("Fracture")));
		UStaticMesh::FBuildMeshDescriptionsParams Params;
		Params.bBuildSimpleCollision = false;
		Params.bFastBuild = true;
		Params.bCommitMeshDescription = false;
		TArray<const FMeshDescription*> Parts = { &Data };
		if (!Mesh->BuildFromMeshDescriptions(Parts, Params)) { return nullptr; }
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(Host);
		Host->SetRootComponent(Part);
		Part->SetMobility(EComponentMobility::Movable);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCastShadow(Layer == 13 || Layer == 14 || Layer == 15 || Layer == 17);
		Part->SetStaticMesh(Mesh);
		Part->RegisterComponent();
		return Part;
	}

	template<class T>
	static T* Place(UWorld* World, const FVector& At)
	{
		AActor* Host = World->SpawnActor<AActor>();
		T* Component = NewObject<T>(Host);
		Host->SetRootComponent(Component);
		Component->SetMobility(EComponentMobility::Movable);
		Component->SetWorldLocation(At);
		return Component;
	}
}

void APWFractureMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	if (APWPlayerState::IsPsychicPreview())
	{
		GetWorld()->SpawnActor<APlayerStart>(PWFracture::Landing, FRotator::ZeroRotator);
	}
}

bool APWFractureMode::HasV3Layers() const
{
	if (ArchitecturalLayers.Num() != 7) { return false; }
	for (const TWeakObjectPtr<UStaticMeshComponent>& Element : ArchitecturalLayers)
	{
		if (!Element.IsValid() || !Element->IsRegistered() || !Element->GetStaticMesh()) { return false; }
	}
	return Debris.IsValid() && StormBolts.IsValid() && GhostTowers.IsValid() && DriftSlabs.IsValid();
}

bool APWFractureMode::BuildZone()
{
	TArray<uint8> Bytes;
	if (!FFileHelper::LoadFileToArray(Bytes, *(FPaths::ProjectSavedDir() / TEXT("FractureV3/Fracture.pwf")))) { return false; }
	FMemoryReader Input(Bytes);
	uint32 Magic = 0;
	Input << Magic;
	if (Magic != 0x33465750u) { return false; }
	UMaterialInterface* Surface = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/PW/Fracture03/M_Fracture.M_Fracture"));
	if (!Surface) { return false; }
	for (int32 Index = 0; Index < 20; ++Index)
	{
		UStaticMeshComponent* Part = PWFracture::AddLayer(GetWorld(), Input, Surface, Index);
		if (!Part) { return false; }
		// Arcade, setbacks, cathedral, street, truss, anomaly and clock meshes.
		if (Index >= 13) { ArchitecturalLayers.Add(TWeakObjectPtr<UStaticMeshComponent>(Part)); }
		if (Index == 2) { Debris = Part; }
		if (Index == 9) { StormBolts = Part; }
		if (Index == 11) { GhostTowers = Part; }
		if (Index == 12)
		{
			DriftSlabs = Part;
			Part->SetBoundsScale(1.4f);
		}
	}
	int32 Boxes = 0;
	Input << Boxes;
	if (Boxes < 15 || Boxes > 4096 || Input.TotalSize() - Input.Tell() != int64(Boxes) * 24) { return false; }
	for (int32 I = 0; I < Boxes; ++I)
	{
		float B[6];
		Input.Serialize(B, sizeof(B));
		for (float Value : B)
		{
			if (!FMath::IsFinite(Value) || FMath::Abs(Value) > 1500.f) { return false; }
		}
		if (FMath::Min3(B[3], B[4], B[5]) <= 0.f) { return false; }
		UBoxComponent* FloorBox = PWFracture::Place<UBoxComponent>(GetWorld(), FVector(B[1], B[0], B[2]) * 100.);
		FloorBox->InitBoxExtent(FVector(B[4], B[3], B[5]) * 50.);
		FloorBox->SetCollisionProfileName(TEXT("BlockAll"));
		FloorBox->SetGenerateOverlapEvents(false);
		FloorBox->RegisterComponent();
	}
	UDirectionalLightComponent* Key = PWFracture::Place<UDirectionalLightComponent>(GetWorld(), FVector(0., 0., 3000.));
	Key->SetWorldRotation(FRotator(-48., 38., 0.));
	Key->SetLightColor(FLinearColor(.65f, .57f, 1.f));
	Key->SetIntensity(2.4f);
	Key->RegisterComponent();
	const FVector AccentPositions[] =
	{
		FVector(1900., 300., 2100.), FVector(1400., -400., 2200.), FVector(5000., 4900., 800.),
		FVector(100., -1300., 4800.), FVector(6800., 1400., 6200.), FVector(-600., -100., 400.)
	};
	for (int32 Lamp = 0; Lamp < int32(UE_ARRAY_COUNT(AccentPositions)); ++Lamp)
	{
		UPointLightComponent* FillLight = PWFracture::Place<UPointLightComponent>(GetWorld(), AccentPositions[Lamp]);
		FillLight->SetCastShadows(false);
		FillLight->SetAttenuationRadius(Lamp == 5 ? 900.f : 2400.f);
		FillLight->SetLightColor((Lamp == 1 || Lamp == 4) ? FLinearColor(1.f, .35f, .14f) : FLinearColor(.58f, .66f, 1.f));
		FillLight->SetIntensity(Lamp == 5 ? 1750.f : 12500.f);
		FillLight->RegisterComponent();
	}
	for (int32 Side : {-1, 1})
	{
		for (int32 Row : {-3, 4, 16, 29, 45, 70, 87, 111})
		{
			UPointLightComponent* Glow = PWFracture::Place<UPointLightComponent>(GetWorld(), FVector(Row * 100., Side * 400., 365.));
			Glow->SetCastShadows(false);
			Glow->SetAttenuationRadius(1260.f);
			Glow->SetLightColor(Side < 0 ? FLinearColor(1.f, .015f, .31f) : FLinearColor(1.f, .22f, .03f));
			Glow->SetIntensity(2450.f);
			Glow->RegisterComponent();
		}
	}
	// Keep distant silhouettes violet and the traversal lane clear.
	UExponentialHeightFogComponent* ZoneMist = PWFracture::Place<UExponentialHeightFogComponent>(GetWorld(), FVector(0., 0., 150.));
	ZoneMist->SetFogDensity(.016f);
	ZoneMist->SetFogHeightFalloff(.16f);
	ZoneMist->SetFogInscatteringColor(FLinearColor(.102f, .034f, .19f));
	ZoneMist->SetStartDistance(550.f);
	ZoneMist->SetFogMaxOpacity(.45f);
	ZoneMist->RegisterComponent();
	for (int32 Side : {-1, 1})
	{
		for (int32 Row : {0, 12, 40, 54, 92, 105})
		{
			UPointLightComponent* Marquee = PWFracture::Place<UPointLightComponent>(GetWorld(), FVector(Row * 100., Side * 608., 238.));
			Marquee->SetCastShadows(false);
			Marquee->SetAttenuationRadius(585.f);
			Marquee->SetLightColor(Side < 0 ? FLinearColor(.15f, .55f, 1.f) : FLinearColor(1.f, .27f, .045f));
			Marquee->SetIntensity(2100.f);
			Marquee->RegisterComponent();
		}
	}
	APostProcessVolume* LookVolume = GetWorld()->SpawnActor<APostProcessVolume>();
	LookVolume->bUnbound = true;
	FPostProcessSettings& Post = LookVolume->Settings;
	Post.bOverride_AutoExposureMinBrightness = true;
	Post.bOverride_AutoExposureMaxBrightness = true;
	Post.AutoExposureMinBrightness = Post.AutoExposureMaxBrightness = 0.8f;
	Post.bOverride_BloomIntensity = true;
	Post.BloomIntensity = .44f;
	return true;
}

void APWFractureMode::BeginPlay()
{
	if (!APWPlayerState::IsPsychicPreview()) { Super::BeginPlay(); return; }
	// Keep the hero and HUD. The city population and mission timers belong to the city.
	AGameModeBase::BeginPlay();
	bZoneReady = BuildZone();
	if (!bZoneReady)
	{
		UE_LOG(LogTemp, Error, TEXT("Fracture scene or material missing. Run the Fracture launcher again."));
		ShowMessage(TEXT("Fracture failed to load. Exit with Alt+F4 and check the log."), FLinearColor::Red, 60.f);
		return;
	}
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		if (APawn* HeroPawn = PC->GetPawn()) { HeroPawn->SetActorLocation(PWFracture::Landing, false, nullptr, ETeleportType::TeleportPhysics); }
		PC->SetControlRotation(FRotator::ZeroRotator);
	}
	ShowMessage(TEXT("THE FRACTURE    |    F to fly    |    Enter a ring to cross the void"), FLinearColor(1.f,.44f,.78f), 8.f);
	GetWorldTimerManager().SetTimer(FractureTimer, this, &APWFractureMode::UpdateFracture, .033f, true);
	if (FParse::Param(FCommandLine::Get(), TEXT("PWFracturePostcards")))
	{
		PostcardFolder = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Screenshots/FractureV3") / FGuid::NewGuid().ToString());
		if (IFileManager::Get().MakeDirectory(*PostcardFolder, true))
		{
			PostcardCamera = GetWorld()->SpawnActor<ACameraActor>();
			GetWorldTimerManager().SetTimer(PostcardTimer, this, &APWFractureMode::UpdatePostcards, 2.5f, true, 8.f);
		}
	}
}

void APWFractureMode::UpdateFracture()
{
	const double Now = GetWorld()->GetTimeSeconds();
	// These layers are visual only. Collision and gate timing remain stationary.
	if (StormBolts.IsValid())
	{
		const double PhaseTime = FMath::Fmod(Now, 11.7);
		StormBolts->SetVisibility(PhaseTime < .32 || (PhaseTime > 6.4 && PhaseTime < 6.9));
	}
	if (GhostTowers.IsValid())
	{
		GhostTowers->SetWorldLocation(FVector(32. * FMath::Sin(Now * .84), 0., 55. * FMath::Sin(Now * .55)));
	}
	if (Debris.IsValid()) { Debris->SetWorldLocation(FVector(0., 0., 78. * FMath::Sin(Now * .62))); }
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	APawn* Traveller = PC ? PC->GetPawn() : nullptr;
	if (!Traveller) { return; }
	const FVector P = Traveller->GetActorLocation();
	FVector Destination = PWFracture::Landing;
	double Facing = 0.;
	const TCHAR* Label = TEXT("Meridian causeway");
	if (P.Z >= -1700. && P.Z < 14500. && FVector::Dist2D(P, FVector(5100., 0., 0.)) < 14500.)
	{
		if (Now < NextGateTime) { return; }
		if (FVector::Dist2D(P, FVector(12200., 0., 0.)) < 340. && P.Z < 4700.)
		{
			Destination = FVector(4900., -5250., 120.);
			Facing = 90.;
			Label = TEXT("West relay");
		}
		else if (FVector::Dist2D(P, FVector(5100., -6100., 0.)) < 285. && P.Z < 1400.)
		{
			Destination = FVector(4900., 5250., 120.);
			Facing = -90.;
			Label = TEXT("East relay");
		}
		else if (FVector::Dist2D(P, FVector(5100., 6100., 0.)) >= 285. || P.Z >= 1400.) { return; }
	}
	if (UPawnMovementComponent* Movement = Traveller->GetMovementComponent()) { Movement->StopMovementImmediately(); }
	Traveller->SetActorLocation(Destination, false, nullptr, ETeleportType::TeleportPhysics);
	PC->SetControlRotation(FRotator(0., Facing, 0.));
	NextGateTime = Now + 1.25;
	ShowMessage(Label, FLinearColor(.88f, .62f, 1.f), 3.f);
}

// Opt-in only. Alternate settling and capture steps to allow temporal effects to converge.
void APWFractureMode::UpdatePostcards()
{
	struct FFractureShot
	{
		const TCHAR* Title;
		FVector Eye;
		FVector Aim;
		float Lens;
	};
	static const FFractureShot Shots[] =
	{
		{ TEXT("Ground-Zero"), FVector(-876, 148, 142), FVector(7000, 0, 1600), 26.f },
		{ TEXT("Hollow"), FVector(-590, 410, 142), FVector(250, -680, 360), 22.f },
		{ TEXT("Spires"), FVector(1700, 0, 2600), FVector(3200, 1100, 3100), 19.f },
		{ TEXT("Inversion"), FVector(1900, 400, 4300), FVector(7200, -3000, 7900), 17.f },
		{ TEXT("Dead-Transit"), FVector(4600, 4300, 155), FVector(6200, 5400, 530), 22.f },
		{ TEXT("Crossing"), FVector(1900, 5900, 1700), FVector(2700, 5600, 1100), 21.f }
	};
	APlayerController* Viewer = GetWorld()->GetFirstPlayerController();
	if (!Viewer || !PostcardCamera.IsValid() || FScreenshotRequest::IsScreenshotRequested()) { return; }
	if (PostcardStep >= 2 * int32(UE_ARRAY_COUNT(Shots)))
	{
		GetWorldTimerManager().ClearTimer(PostcardTimer);
		Viewer->ConsoleCommand(TEXT("quit"));
		return;
	}
	const FFractureShot& Shot = Shots[PostcardStep / 2];
	if (PostcardStep % 2 == 0)
	{
		PostcardCamera->SetActorLocationAndRotation(Shot.Eye, (Shot.Aim - Shot.Eye).Rotation());
		PostcardCamera->GetCameraComponent()->SetFieldOfView(2.f * FMath::RadiansToDegrees(FMath::Atan(18.f / Shot.Lens)));
		Viewer->SetViewTarget(PostcardCamera.Get());
	}
	else
	{
		const FString OutputPath = PostcardFolder / (FString(Shot.Title) + TEXT(".png"));
		FScreenshotRequest::RequestScreenshot(OutputPath, false, false, false);
	}
	++PostcardStep;
}
