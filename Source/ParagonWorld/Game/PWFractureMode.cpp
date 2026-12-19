#include "Game/PWFractureMode.h"
#include "Core/PWAssetSettings.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundAttenuation.h"
#include "Game/PWPlayerState.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PawnMovementComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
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
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"
#include "Misc/CoreDelegates.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/HUD.h"
#include "GameFramework/Pawn.h"
#include "HAL/PlatformMisc.h"
#include "Misc/App.h"
#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#endif

namespace PWFracture
{
	const FVector MallEntry(-900., 0., 112.);
	const FVector Landing(-400., 0., 112.);

	// Each corner carries position in metres and linear radiance. UVs retain values above one.
	static UStaticMeshComponent* AddLayer(UWorld* World, FMemoryReader& Input, UMaterialInterface* Surface, int32 Layer, bool bMallSurface)
	{
		int32 Count = 0;
		Input << Count;
		if (Count <= 0 || Count > 150000 || Input.TotalSize() - Input.Tell() < int64(Count) * (bMallSurface ? 156 : 72)) { return nullptr; }
		FMeshDescription Data;
		FStaticMeshAttributes Attr(Data);
		Attr.Register();
		auto Positions = Attr.GetVertexPositions();
		auto UVs = Attr.GetVertexInstanceUVs();
		UVs.SetNumChannels(bMallSurface ? 7 : 2);
		auto Normals = Attr.GetVertexInstanceNormals();
		auto Tangents = Attr.GetVertexInstanceTangents();
		auto Signs = Attr.GetVertexInstanceBinormalSigns();
		const FPolygonGroupID Group = Data.CreatePolygonGroup();
		Attr.GetPolygonGroupMaterialSlotNames()[Group] = FName(TEXT("Fracture"));
		TArray<FVertexInstanceID> Corners;
		for (int32 Face = 0; Face < Count; ++Face)
		{
			float Raw[3][13] = {};
			FVector3f P[3];
			for (int32 J = 0; J < 3; ++J)
			{
				Input.Serialize(Raw[J], (bMallSurface ? 13 : 6) * sizeof(float));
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
				if (bMallSurface)
				{
					// Match the planar axes used by the atlas. Slot 8 keeps the original shader.
					const float FinishId = Raw[J][12];
					if (FinishId < 0.f || FinishId > 8.f || FinishId != Raw[0][12] || FinishId != float(int32(FinishId))) { return nullptr; }
					const bool bDeck = FMath::Abs(N.Z) > .65f;
					const bool bAlongX = bDeck || FMath::Abs(N.X) <= FMath::Abs(N.Y);
					const FVector3f AxisU = bAlongX ? FVector3f(1, 0, 0) : FVector3f(0, 1, 0);
					const FVector3f AxisV = bDeck ? FVector3f(0, 1, 0) : FVector3f(0, 0, 1);
					const FVector3f Along = (AxisU - N * FVector3f::DotProduct(N, AxisU)).GetSafeNormal();
					Tangents[I] = Along;
					Signs[I] = FVector3f::DotProduct(FVector3f::CrossProduct(N, Along), AxisV) < 0.f ? -1.f : 1.f;
					UVs.Set(I, 5, FVector2f(FVector3f::DotProduct(P[J], AxisU), FVector3f::DotProduct(P[J], AxisV)) * .01f);
					UVs.Set(I, 6, FVector2f(FinishId, 0.f));

					// AGL9 reserves negative blue for prints, water and sky. Preserve
					// signed UV values and keep surface properties on separate channels.
					UVs.Set(I, 2, FVector2f(Raw[J][6], Raw[J][7]));
					UVs.Set(I, 3, FVector2f(Raw[J][8], Raw[J][9]));
					UVs.Set(I, 4, FVector2f(Raw[J][10], Raw[J][11]));
				}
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
		Part->SetCastShadow(bMallSurface || Layer == 13 || Layer == 14 || Layer == 15 || Layer == 17);
		Part->SetStaticMesh(Mesh);
		Part->RegisterComponent();
		return Part;
	}

	// ACP9 stores one local mesh and a list of placements for each prop.
	// The coordinate swap matches AddLayer. Rotation around Z reverses on that swap.
	static bool BuildMallProps(UWorld* World, int32 SiteNumber, bool bOmegaPreview)
	{
		TArray<uint8> Bytes;
		if (!FFileHelper::LoadFileToArray(Bytes, *(FPaths::ProjectSavedDir() / (bOmegaPreview ? FString(TEXT("Sites01/Omega.pw9")) : SiteNumber ? FString::Printf(TEXT("Sites01/S%02d.pw9"), SiteNumber) : FString(TEXT("Arcadia09/ArcadiaProps.pw9"))))) || Bytes.Num() < 8) { return false; }
		FMemoryReader Input(Bytes);
		uint32 Magic = 0;
		int32 BatchCount = 0;
		Input << Magic << BatchCount;
		if (Magic != 0x39504341u || BatchCount < 1 || BatchCount > 128) { return false; }
		UMaterialInterface* Finish = LoadObject<UMaterialInterface>(nullptr, SiteNumber ? TEXT("/Game/PW/Sites01/M_Props.M_Props") : TEXT("/Game/PW/Arcadia09/M_Shops.M_Shops"));
		if (!Finish) { return false; }
		for (int32 Batch = 0; Batch < BatchCount; ++Batch)
		{
			if (Input.TotalSize() - Input.Tell() < 4) { return false; }
			int32 Faces = 0;
			Input << Faces;
			if (Faces < 1 || Faces > 50000 || Input.TotalSize() - Input.Tell() < int64(Faces) * 108 + 4) { return false; }
			FMeshDescription Data;
			FStaticMeshAttributes Attr(Data);
			Attr.Register();
			auto Positions = Attr.GetVertexPositions();
			auto UVs = Attr.GetVertexInstanceUVs();
			UVs.SetNumChannels(3);
			auto Normals = Attr.GetVertexInstanceNormals();
			auto Tangents = Attr.GetVertexInstanceTangents();
			auto Signs = Attr.GetVertexInstanceBinormalSigns();
			const FPolygonGroupID Group = Data.CreatePolygonGroup();
			Attr.GetPolygonGroupMaterialSlotNames()[Group] = FName(TEXT("Shop"));
			TArray<FVertexInstanceID> Corners;
			int32 ValidFaces = 0;
			bool bMoves = false;
			for (int32 Face = 0; Face < Faces; ++Face)
			{
				float Raw[3][9];
				Input.Serialize(Raw, sizeof(Raw));
				FVector3f P[3];
				for (int32 J = 0; J < 3; ++J)
				{
					for (float Value : Raw[J])
					{
						if (!FMath::IsFinite(Value) || FMath::Abs(Value) > 50.f) { return false; }
					}
					P[J] = FVector3f(Raw[J][1], Raw[J][0], Raw[J][2]) * 100.f;
				}
				const FVector3f Flat = FVector3f::CrossProduct(P[2] - P[0], P[1] - P[0]).GetSafeNormal();
				if (Flat.IsNearlyZero()) { continue; }
				Corners.Reset(3);
				for (int32 J = 0; J < 3; ++J)
				{
					const FVertexID V = Data.CreateVertex();
					Positions[V] = P[J];
					const FVertexInstanceID I = Data.CreateVertexInstance(V);
					const FVector3f Smooth = FVector3f(Raw[J][4], Raw[J][3], Raw[J][5]).GetSafeNormal();
					const FVector3f N = Smooth.IsNearlyZero() ? Flat : Smooth;
					const FVector3f Reference = FMath::Abs(N.Z) > .9f ? FVector3f(0, 1, 0) : FVector3f(0, 0, 1);
					Normals[I] = N;
					Tangents[I] = FVector3f::CrossProduct(Reference, N).GetSafeNormal();
					Signs[I] = 1.f;
					UVs.Set(I, 0, FVector2f(Raw[J][6], Raw[J][7]));
					UVs.Set(I, 1, FVector2f(Raw[J][8], 0.f));
					// Local XZ keeps CRT ads aligned. Other props need local XY for animation.
					UVs.Set(I, 2, FVector2f(Raw[J][0], Raw[J][8] == 1.f ? Raw[J][2] : Raw[J][1]));
					bMoves = bMoves || Raw[J][8] >= 7.f;
					Corners.Add(I);
				}
				Data.CreateTriangle(Group, Corners);
				++ValidFaces;
			}
			int32 Copies = 0;
			Input << Copies;
			if (!ValidFaces || Copies < 1 || Copies > 2048 || Input.TotalSize() - Input.Tell() < int64(Copies) * 20) { return false; }
			TArray<FTransform> Placements;
			for (int32 Copy = 0; Copy < Copies; ++Copy)
			{
				float Fields[5];
				Input.Serialize(Fields, sizeof(Fields));
				for (float Value : Fields)
				{
					if (!FMath::IsFinite(Value) || FMath::Abs(Value) > 720.f) { return false; }
				}
				if (Fields[3] <= 0.f || Fields[3] > 10.f) { return false; }
				Placements.Emplace(FRotator(0., -Fields[4], 0.), FVector(Fields[1], Fields[0], Fields[2]) * 100., FVector(Fields[3]));
			}
			AActor* Host = World->SpawnActor<AActor>();
			if (!Host) { return false; }
			UStaticMesh* Mesh = NewObject<UStaticMesh>(Host);
			Mesh->GetStaticMaterials().Add(FStaticMaterial(Finish, TEXT("Shop"), TEXT("Shop")));
			UStaticMesh::FBuildMeshDescriptionsParams Params;
			Params.bBuildSimpleCollision = false;
			Params.bFastBuild = true;
			Params.bCommitMeshDescription = false;
			TArray<const FMeshDescription*> Parts = { &Data };
			if (!Mesh->BuildFromMeshDescriptions(Parts, Params)) { return false; }
			UInstancedStaticMeshComponent* Props = NewObject<UInstancedStaticMeshComponent>(Host);
			Host->SetRootComponent(Props);
			Props->SetMobility(EComponentMobility::Movable);
			Props->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Props->SetCanEverAffectNavigation(false);
			Props->SetStaticMesh(Mesh);
			if (bMoves) { Props->SetBoundsScale(1.8f); }
			// Drop small fittings first. Leave silhouettes visible through entrances.
			const double ExtentCm = Mesh->GetBounds().SphereRadius;
			if (ExtentCm < 45.f)
			{
				Props->SetCullDistances(1380, 1790);
				Props->SetCastShadow(false);
			}
			else if (ExtentCm < 115.f)
			{
				Props->SetCullDistances(2420, 2920);
			}
			Props->AddInstances(Placements, false, false, false);
			Props->RegisterComponent();
			if (Props->GetInstanceCount() != Copies) { return false; }
		}
		return Input.Tell() == Input.TotalSize();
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
		if (FParse::Param(FCommandLine::Get(), TEXT("PWBlacksiteV3")) || FParse::Param(FCommandLine::Get(), TEXT("PWBlacksiteV4")))
		{
			// A showcase level can ship without a spawn. Park above the set until the floor scan finishes.
			if (!UGameplayStatics::GetActorOfClass(GetWorld(), APlayerStart::StaticClass()))
			{
				GetWorld()->SpawnActor<APlayerStart>(FVector(0,0,30000), FRotator::ZeroRotator);
			}
			return;
		}
		int32 RequestedSite = 0;
		if (FParse::Value(FCommandLine::Get(), TEXT("PWSite="), RequestedSite) && RequestedSite >= 1 && RequestedSite <= 20)
		{
			SiteNumber = RequestedSite;
		}
		bOmega = SiteNumber == 1 && FParse::Param(FCommandLine::Get(), TEXT("PWOmegaV2"));
		bArcadia = SiteNumber != 0 || FParse::Param(FCommandLine::Get(), TEXT("PWArcadia"));
		GetWorld()->SpawnActor<APlayerStart>(bArcadia ? PWFracture::MallEntry : PWFracture::Landing, FRotator::ZeroRotator);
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
	const FString SceneFile = bOmega ? FString(TEXT("Sites01/Omega.pwf")) : SiteNumber ? FString::Printf(TEXT("Sites01/S%02d.pwf"), SiteNumber) : bArcadia ? TEXT("Arcadia09/Arcadia.pwf") : TEXT("FractureV3/Fracture.pwf");
	if (!FFileHelper::LoadFileToArray(Bytes, *(FPaths::ProjectSavedDir() / SceneFile))) { return false; }
	FMemoryReader Input(Bytes);
	uint32 Magic = 0;
	Input << Magic;
	if (Magic != (bArcadia ? 0x394c4741u : 0x33465750u)) { return false; }
	UMaterialInterface* Surface = LoadObject<UMaterialInterface>(nullptr, SiteNumber ? TEXT("/Game/PW/Sites01/M_Site.M_Site") : bArcadia ? TEXT("/Game/PW/Arcadia09/M_Arcadia.M_Arcadia") : TEXT("/Game/PW/Fracture03/M_Fracture.M_Fracture"));
	if (!Surface) { return false; }
	for (int32 Index = 0; Index < (bOmega ? 8 : SiteNumber ? 1 : bArcadia ? 10 : 20); ++Index)
	{
		UStaticMeshComponent* Part = PWFracture::AddLayer(GetWorld(), Input, Surface, Index, bArcadia);
		if (!Part) { return false; }
		if (bArcadia)
		{
			ArchitecturalLayers.Add(TWeakObjectPtr<UStaticMeshComponent>(Part));
			if (SiteNumber == 11) { Part->SetBoundsScale(1.8f); }
			if (Index == 9) { Part->SetBoundsScale(1.35f); }
			++MallLayerCount;
			continue;
		}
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
	if (Boxes < 15 || Boxes > 4096 || Input.TotalSize() - Input.Tell() != int64(Boxes) * 24 + (bOmega ? 48 * 7 * 4 : SiteNumber ? 6 * 7 * 4 : 0)) { return false; }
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
	if (bArcadia)
	{
		if (!PWFracture::BuildMallProps(GetWorld(), SiteNumber, bOmega)) { return false; }
		if (SiteNumber) { return LoadSiteLighting(Input); }
		LightArcadia();
		return true;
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

// These paths identify locally mounted assets only. No marketplace files ship with the kit.
static bool AttachOmegaKits(UWorld* World, TArray<TWeakObjectPtr<UStaticMeshComponent>>& LoadedParts)
{
	TArray<FString> Rows;
	if (!FFileHelper::LoadFileToStringArray(Rows, *(FPaths::ProjectSavedDir() / TEXT("Sites01/Omega.csv"))) || Rows.Num() > 1024) { return false; }
	TArray<FString> MeshRoots;
	for (const FPWInteriorSettings& Interior : UPWAssetSettings::Get()->Interiors)
	{
		const FString Pack = FPaths::GetPath(FPaths::GetPath(Interior.Map.GetLongPackageName()));
		if (!Pack.IsEmpty()) { MeshRoots.Add(Pack / TEXT("Meshes/SM_")); }
	}
	int32 PlacedCount = 0;
	for (const FString& Record : Rows)
	{
		TArray<FString> Cells;
		if (Record.ParseIntoArray(Cells, TEXT(","), false) != 8) { return false; }
		const FString& Ref = Cells[0];
		if (Ref.Contains(TEXT(".."))) { return false; }
		if (!MeshRoots.ContainsByPredicate([&Ref](const FString& Prefix) { return Ref.StartsWith(Prefix); })) { continue; }
		double Values[7];
		for (int32 K = 0; K < 7; ++K)
		{
			Values[K] = FCString::Atod(*Cells[1+K]);
			if (!FMath::IsFinite(Values[K]) || FMath::Abs(Values[K]) > 220.) { return false; }
		}
		UStaticMesh* Piece = LoadObject<UStaticMesh>(nullptr, *Ref);
		if (!Piece) { UE_LOG(LogTemp, Warning, TEXT("Omega missing mesh %s"), *Ref); continue; }
		const FBox LocalBox = Piece->GetBoundingBox();
		const FVector Dimensions = LocalBox.GetSize();
		const FVector Desired(Values[3]*100., Values[4]*100., Values[5]*100.);
		const bool bSwap = FMath::Abs(Values[6]) == 90.;
		const FVector OrientedSize = bSwap ? FVector(Desired.Y, Desired.X, Desired.Z) : Desired;
		FVector Factors;
		for (int32 Axis = 0; Axis < 3; ++Axis)
		{
			Factors[Axis] = Dimensions[Axis] > .01 ? OrientedSize[Axis] / Dimensions[Axis] : 1.;
		}
		const FRotator PieceRotation(0., Values[6], 0.);
		const FVector Centre(Values[0]*100.,Values[1]*100.,Values[2]*100.);
		auto* Part = PWFracture::Place<UStaticMeshComponent>(World, Centre - PieceRotation.RotateVector(Factors * LocalBox.GetCenter()));
		Part->SetStaticMesh(Piece);
		Part->SetWorldRotation(PieceRotation);
		Part->SetWorldScale3D(Factors);
		Part->SetCanEverAffectNavigation(false);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCullDistance(4300.f);
		Part->RegisterComponent();
		if (Part->IsRegistered() && Part->GetStaticMesh() == Piece)
		{
			LoadedParts.Add(TWeakObjectPtr<UStaticMeshComponent>(Part));
			++PlacedCount;
		}
	}
	UE_LOG(LogTemp, Display, TEXT("Omega V2 mounted %d of %d Fab placements"), PlacedCount, Rows.Num());
	return true;
}

void APWFractureMode::UpdateOmegaSector(int32 SectorIndex)
{
	if (SectorIndex == LastRoom) { return; }
	LastRoom = SectorIndex;
	static const TCHAR* Titles[] = { TEXT("01   SECURITY"), TEXT("02   PROCESSING"), TEXT("03   RESEARCH"), TEXT("04   CONTAINMENT"), TEXT("05   MAINTENANCE"), TEXT("06   OBSERVATION"), TEXT("07   REACTOR"), TEXT("08   EVACUATION") };
	ShowMessage(Titles[SectorIndex], FLinearColor(.42f,.91f,1.f), 2.5f);
	if (MallPA.IsValid()) { MallPA->FadeOut(.85f,0.f); }
	const FString CuePath = FString::Printf(TEXT("/Game/PW/Sites01/S%02d.S%02d"), SectorIndex+1,SectorIndex+1);
	if (USoundWave* Bed = LoadObject<USoundWave>(nullptr, *CuePath))
	{
		MallPA = UGameplayStatics::SpawnSound2D(this, Bed, 1.f);
		if (MallPA.IsValid()) { MallPA->FadeIn(.7f,.65f); }
	}
}

bool APWFractureMode::LoadSiteLighting(FMemoryReader& Input)
{
	const bool bLow = FParse::Param(FCommandLine::Get(), TEXT("PWArcadiaLow"));
	FLinearColor Air = FLinearColor::Black;
	if (bOmega && !AttachOmegaKits(GetWorld(), OmegaParts)) { return false; }
	for (int32 J = 0; J < (bOmega ? 48 : 6); ++J)
	{
		float LampData[7];
		Input.Serialize(LampData, sizeof(LampData));
		if (Input.IsError()) { return false; }
		for (float ComponentValue : LampData)
		{
			if (!FMath::IsFinite(ComponentValue) || FMath::Abs(ComponentValue) > 220.f) { return false; }
		}
		const FVector LocationCm(LampData[1] * 100., LampData[0] * 100., LampData[2] * 100.);
		const FLinearColor LampTint(LampData[3], LampData[4], LampData[5]);
		if (J == 0) { Air = LampTint * .065f; }
		UPointLightComponent* Light = PWFracture::Place<UPointLightComponent>(GetWorld(), LocationCm);
		Light->SetLightColor(LampTint);
		Light->SetSourceRadius(92.f);
		Light->SetAttenuationRadius(bOmega ? 1640.f : 2200.f);
		Light->SetIntensity(7800.f * LampData[6]);
		Light->SetCastShadows((bOmega ? J % 6 == 4 : J >= 4) && !bLow);
		Light->RegisterComponent();
	}
	UExponentialHeightFogComponent* Mist = PWFracture::Place<UExponentialHeightFogComponent>(GetWorld(), FVector::ZeroVector);
	Mist->SetFogDensity(.012f);
	Mist->SetFogInscatteringColor(Air);
	Mist->SetVolumetricFog(!bLow);
	Mist->SetVolumetricFogDistance(5400.f);
	Mist->RegisterComponent();
	if (APostProcessVolume* Look = GetWorld()->SpawnActor<APostProcessVolume>())
	{
		Look->bUnbound = true;
		FPostProcessSettings& Grade = Look->Settings;
		Grade.bOverride_AutoExposureMinBrightness = Grade.bOverride_AutoExposureMaxBrightness = true;
		Grade.AutoExposureMinBrightness = Grade.AutoExposureMaxBrightness = .86f;
		Grade.bOverride_BloomIntensity = true;
		Grade.BloomIntensity = .22f;
	}
	return Input.Tell() == Input.TotalSize();
}

void APWFractureMode::LightArcadia()
{
	// Each bay is 28 metres across. Limit the spill between adjacent rooms.
	const FLinearColor Tubes[] =
	{
		FLinearColor(.825f, .142f, .314f), FLinearColor(.133f, .704f, .825f),
		FLinearColor(.825f, .413f, .20f), FLinearColor(.349f, .149f, .825f)
	};
	const FIntPoint Bays[] =
	{
		{0, 0}, {1, 0}, {0, 1}, {0, -1}, {1, 1}, {1, -1}, {-1, 0}, {-1, 1}, {-1, -1}
	};
	const bool bEconomy = FParse::Param(FCommandLine::Get(), TEXT("PWArcadiaLow"));
	const FLinearColor Lamps[] =
	{
		{.51f,.71f,1.f}, {1.f,.78f,.64f}, {.32f,.17f,.76f},
		{1.f,.72f,.41f}, {1.f,.32f,.14f}, {.63f,.88f,1.f},
		{.54f,.95f,.63f}, {1.f,.66f,.42f}, {.67f,.26f,1.f}
	};
	for (int32 Bay = 0; Bay < int32(UE_ARRAY_COUNT(Bays)); ++Bay)
	{
		const FVector Centre(2800. * Bays[Bay].X, 2800. * Bays[Bay].Y, 0.);
		constexpr float Heights[] = {800.f, 600.f, 450.f, 500.f, 600.f, 460.f, 380.f, 500.f, 800.f};
		constexpr float Powers[] = {3400.f, 2200.f, 680.f, 2100.f, 800.f, 1850.f, 1200.f, 2100.f, 3600.f};
		const FLinearColor TopColour = Lamps[Bay];
		for (int32 Corner = 0; Corner <= 4; ++Corner)
		{
			const bool bOverhead = Corner == 4;
			const FVector Delta = bOverhead ? FVector(0., 0., Heights[Bay]) :
				FVector((Corner & 2) ? 700. : -700., (Corner & 1) ? 700. : -700., FMath::Min(540.f, Heights[Bay] - 50.f));
			UPointLightComponent* Tube = PWFracture::Place<UPointLightComponent>(GetWorld(), Centre + Delta);
			Tube->SetCastShadows(bOverhead && !bEconomy);
			Tube->SetSourceRadius(bOverhead ? 152.f : 88.f);
			Tube->SetAttenuationRadius(bOverhead ? 1850.f : 1220.f);
			Tube->SetLightColor(bOverhead ? TopColour : Tubes[(Bay + Corner) % 4]);
			const float Accent = (Corner == 1 || Corner == 3) ? 3110.f : 2190.f;
			Tube->SetIntensity((Bay == 6 ? .63f : 1.f) * (bOverhead ? Powers[Bay] * 4.1f : Accent));
			Tube->RegisterComponent();
		}
	}
	// Restrict volumetric shafts to the two tall skylights.
	UExponentialHeightFogComponent* Haze = PWFracture::Place<UExponentialHeightFogComponent>(GetWorld(), FVector::ZeroVector);
	Haze->SetFogDensity(.005f);
	Haze->SetFogMaxOpacity(.24f);
	Haze->SetFogInscatteringColor(FLinearColor(.041f, .046f, .083f));
	Haze->SetVolumetricFog(!bEconomy);
	Haze->SetVolumetricFogDistance(4100.f);
	Haze->RegisterComponent();
	for (int32 Court = 0; Court < 2; ++Court)
	{
		const FVector Upper = Court == 0 ? FVector(365., 440., 1480.) : FVector(-2420., -2400., 1270.);
		USpotLightComponent* Shaft = PWFracture::Place<USpotLightComponent>(GetWorld(), Upper);
		Shaft->SetWorldRotation(FRotator(-68., -132., 0.));
		Shaft->SetCastShadows(!bEconomy);
		Shaft->SetInnerConeAngle(11.f);
		Shaft->SetOuterConeAngle(24.f);
		Shaft->SetLightColor(Court == 0 ? FLinearColor(.59f,.79f,1.f) : FLinearColor(1.f,.21f,.55f));
		Shaft->SetVolumetricScatteringIntensity(2.8f);
		Shaft->SetIntensity(29600.f);
		Shaft->SetAttenuationRadius(2320.f);
		Shaft->RegisterComponent();
	}
	for (int32 Side = -1; Side <= 1; Side += 2)
	{
		UPointLightComponent* Spill = PWFracture::Place<UPointLightComponent>(GetWorld(), FVector(-2410., -2800. + Side * 465., 415.));
		Spill->SetLightColor(Side > 0 ? FLinearColor(1.f,.22f,.025f) : FLinearColor(.59f,.049f,1.f));
		Spill->SetIntensity(7100.f);
		Spill->SetSourceRadius(96.f);
		Spill->SetCastShadows(false);
		Spill->SetAttenuationRadius(1020.f);
		Spill->RegisterComponent();
	}
	// Submerged fixtures illuminate the fountain rim.
	for (int32 Jet = 0; Jet < 6; ++Jet)
	{
		const double Angle = Jet * UE_DOUBLE_PI / 3.;
		UPointLightComponent* WaterLamp = PWFracture::Place<UPointLightComponent>(GetWorld(),
			FVector(218. * FMath::Sin(Angle), 218. * FMath::Cos(Angle), 52.));
		WaterLamp->SetLightColor(FLinearColor(.15f,.78f,1.f));
		WaterLamp->SetAttenuationRadius(160.f);
		WaterLamp->SetIntensity(210.f);
		WaterLamp->SetCastShadows(false);
		WaterLamp->RegisterComponent();
	}
	// Local fixtures keep the window displays readable under the balconies.
	for (const FVector& FixtureLocation : {
		FVector(2000., 1040., 268.), FVector(2000., -1040., 268.),
		FVector(3600., 1040., 268.), FVector(3600., -1040., 268.),
		FVector(1900., 2420., 346.), FVector(1900., 3180., 346.) })
	{
		UPointLightComponent* WindowLamp = PWFracture::Place<UPointLightComponent>(GetWorld(), FixtureLocation);
		WindowLamp->SetCastShadows(false);
		WindowLamp->SetSourceRadius(42.f);
		WindowLamp->SetAttenuationRadius(370.f);
		WindowLamp->SetLightColor(FLinearColor(1.f, .71f, .46f));
		WindowLamp->SetIntensity(620.f);
		WindowLamp->RegisterComponent();
	}
	if (APostProcessVolume* MallLook = GetWorld()->SpawnActor<APostProcessVolume>())
	{
		MallLook->bUnbound = true;
		FPostProcessSettings& Grade = MallLook->Settings;
		Grade.bOverride_AutoExposureMinBrightness = Grade.bOverride_AutoExposureMaxBrightness = true;
		Grade.AutoExposureMinBrightness = Grade.AutoExposureMaxBrightness = .86f;
		Grade.bOverride_BloomIntensity = true;
		Grade.BloomIntensity = .18f;
	}
}


// Mono loops use PlayWhenSilent so walking back into range preserves their phase.
void APWFractureMode::StartArcadiaAudio()
{
	struct FMallLoop
	{
		const TCHAR* Clip;
		FVector SourcePoint;
		float Gain;
		float InnerCm;
		float FadeCm;
	};
	const FMallLoop Loops[] = {
		{ TEXT("AfterClosing"), FVector::ZeroVector, .39f, 0.f, 0.f },
		{ TEXT("S_AG_Air"), FVector::ZeroVector, .036f, 0.f, 0.f },
		{ TEXT("S_AG_Water"), FVector(0, 0, 125), .15f, 400.f, 1320.f },
		{ TEXT("S_AG_Chime"), FVector(2800, 0, 350), .075f, 520.f, 1100.f },
		{ TEXT("S_AG_Arcade"), FVector(-670, 3080, 156), .115f, 530.f, 1210.f },
		{ TEXT("S_AG_Carousel"), FVector(-636, -3545, 185), .14f, 500.f, 1250.f },
		{ TEXT("S_AG_Projector"), FVector(2320, 2800, 330), .105f, 560.f, 940.f },
		{ TEXT("S_AG_Shop"), FVector(2880, -2800, 155), .067f, 440.f, 950.f },
		{ TEXT("S_AG_Fan"), FVector(-3300, 280, 225), .103f, 510.f, 1090.f },
		{ TEXT("S_AG_Rift"), FVector(-2300, -2800, 520), .225f, 640.f, 1560.f },
		{ TEXT("S_AG_Drive"), FVector(-350, 578, 113), .092f, 295.f, 910.f },
		{ TEXT("S_AG_Drive"), FVector(2460, 577, 135), .068f, 300.f, 870.f },
		{ TEXT("S_AG_Video"), FVector(1723, -3067, 165), .053f, 210.f, 790.f },
		{ TEXT("S_AG_Transformer"), FVector(-2670, 224, 187), .115f, 210.f, 1130.f },
		{ TEXT("S_AG_Leak"), FVector(-2140, -180, 88), .102f, 330.f, 1160.f },
		{ TEXT("S_AG_Crash"), FVector(-3740, 100, 270), .121f, 286.f, 1490.f },
		{ TEXT("S_AG_Stress"), FVector(-2460, -2800, 734), .19f, 810.f, 1850.f },
		{ TEXT("S_AG_Telephone"), FVector(3825, -511, 130), .13f, 260.f, 880.f },
		{ TEXT("S_AG_Shutter"), FVector(-796, 1088, 190), .12f, 260.f, 1150.f },
		{ TEXT("S_AG_Thunder"), FVector(0, 0, 1250), .17f, 1200.f, 1340.f },
		{ TEXT("S_AG_Arc"), FVector(-2660, 238, 133), .081f, 215.f, 920.f },
		{ TEXT("S_AG_Arc"), FVector(-2680, -3170, 552), .14f, 620.f, 1510.f },
		{ TEXT("S_AG_Glass"), FVector(-3460, -2250, 243), .107f, 440.f, 1490.f }
	};
	const bool bCheckOnly = FParse::Param(FCommandLine::Get(), TEXT("PWSelfTest")) || FParse::Param(FCommandLine::Get(), TEXT("nosound"));
	const bool bMuteTape = FParse::Param(FCommandLine::Get(), TEXT("PWArcadiaNoMusic"));
	bArcadiaSoundReady = true;
	for (const TCHAR* StepKey : { TEXT("Foot_Stone"), TEXT("Foot_Carpet"), TEXT("Foot_Metal") })
	{
		const FString StepPath = FString::Printf(TEXT("/Game/PW/Arcadia09/%s.%s"), StepKey, StepKey);
		USoundWave* StepWave = LoadObject<USoundWave>(nullptr, *StepPath);
		if (!StepWave || StepWave->bLooping) { bArcadiaSoundReady = false; }
		MallSteps.Add(bCheckOnly || !StepWave || StepWave->bLooping ? nullptr : StepWave);
	}
	for (const FMallLoop& Entry : Loops)
	{
		const FString ClipPath = FString::Printf(TEXT("/Game/PW/Arcadia09/%s.%s"), Entry.Clip, Entry.Clip);
		USoundWave* Wave = LoadObject<USoundWave>(nullptr, *ClipPath);
		if (!Wave || !Wave->bLooping)
		{
			bArcadiaSoundReady = false;
			UE_LOG(LogTemp, Warning, TEXT("Missing or non-looping Arcadia sound %s"), *ClipPath);
			continue;
		}
		if (bCheckOnly || (bMuteTape && FCString::Strcmp(Entry.Clip, TEXT("AfterClosing")) == 0)) { continue; }
		if (Entry.FadeCm <= 0.f)
		{
			if (FCString::Strcmp(Entry.Clip, TEXT("AfterClosing")) == 0)
			{
				MallPA = UGameplayStatics::SpawnSound2D(this, Wave, Entry.Gain);
			}
			else
			{
				UGameplayStatics::PlaySound2D(this, Wave, Entry.Gain);
			}
			continue;
		}
		UAudioComponent* Emitter = PWFracture::Place<UAudioComponent>(GetWorld(), Entry.SourcePoint);
		Emitter->SetAutoActivate(false);
		Emitter->SetSound(Wave);
		Emitter->SetVolumeMultiplier(Entry.Gain);
		FSoundAttenuationSettings Spatial;
		Spatial.bAttenuate = true;
		Spatial.bSpatialize = true;
		Spatial.bEnableOcclusion = true;
		Spatial.OcclusionLowPassFilterFrequency = 1150.f;
		Spatial.OcclusionVolumeAttenuation = .42f;
		Spatial.OcclusionInterpolationTime = .28f;
		Spatial.AttenuationShape = EAttenuationShape::Sphere;
		Spatial.AttenuationShapeExtents = FVector(Entry.InnerCm, 0., 0.);
		Spatial.FalloffDistance = Entry.FadeCm;
		Emitter->AdjustAttenuation(Spatial);
		Emitter->RegisterComponent();
		Emitter->Play();
	}
}

void APWFractureMode::UpdateArcadia()
{
	APlayerController* Viewer = GetWorld()->GetFirstPlayerController();
	APawn* Visitor = Viewer ? Viewer->GetPawn() : nullptr;
	if (!Visitor) { return; }
	const FVector Here = Visitor->GetActorLocation();
	if (Here.Z < -360. || Here.Z > (SiteNumber ? 4200. : 2450.) || (bOmega ? (Here.X < -1270. || Here.X > 18080.) : FMath::Abs(Here.X) > 4380.) || FMath::Abs(Here.Y) > 4380.)
	{
		if (UPawnMovementComponent* Motion = Visitor->GetMovementComponent()) { Motion->StopMovementImmediately(); }
		Visitor->SetActorLocation(PWFracture::MallEntry, false, nullptr, ETeleportType::TeleportPhysics);
		Viewer->SetControlRotation(FRotator::ZeroRotator);
		LastRoom = INDEX_NONE;
		return;
	}
	if (bOmega) { UpdateOmegaSector(FMath::Clamp(FMath::FloorToInt((Here.X+1200.) / 2400.),0,7)); return; }
	if (SiteNumber) { return; }
	const int32 Row = FMath::Clamp(FMath::RoundToInt(Here.X / 2800.), -1, 1);
	const int32 Column = FMath::Clamp(FMath::RoundToInt(Here.Y / 2800.), -1, 1);
	const int32 Room = (Row + 1) * 3 + Column + 1;
	// Keep the current building and adjoining rooms. Skip distant wings during play.
	// Postcards move a separate camera and need the whole set.
	if (!PostcardCamera.IsValid() && !FParse::Param(FCommandLine::Get(), TEXT("PWFracturePostcards")))
	{
		for (const TWeakObjectPtr<UStaticMeshComponent>& WeakLayer : ArchitecturalLayers)
		{
			if (UStaticMeshComponent* LayerMesh = WeakLayer.Get())
			{
				const FVector Offset = Here - LayerMesh->GetStaticMesh()->GetBounds().Origin;
				const bool bNearby = FMath::Max(FMath::Abs(Offset.X), FMath::Abs(Offset.Y)) < 4470.;
				if (LayerMesh->IsVisible() != bNearby) { LayerMesh->SetVisibility(bNearby); }
			}
		}
	}
	UPawnMovementComponent* Walking = Visitor->GetMovementComponent();
	if (!Walking || !Walking->IsMovingOnGround() || Visitor->GetVelocity().SizeSquared2D() < 900.)
	{
		bHaveStepAnchor = false;
	}
	else if (!bHaveStepAnchor)
	{
		StepAnchor = Here;
		bHaveStepAnchor = true;
	}
	else if (FVector::DistSquared2D(StepAnchor, Here) >= 12100.)
	{
		const bool bTread = (Room == 4 || Room == 7) && FMath::Abs(FMath::Abs(Here.Y) - 685.) < 101.
			&& FMath::Abs(Here.X - Row * 2800. - (Here.Y > 0. ? 200. : -200.)) < 620.;
		const int32 SurfaceIndex = (bTread || Room == 1) ? 2 : ((Room == 5 || Room == 8) ? 1 : 0);
		if (MallSteps.IsValidIndex(SurfaceIndex) && MallSteps[SurfaceIndex] && FVector::DistSquared2D(StepAnchor, Here) < 122500.)
		{
			UGameplayStatics::PlaySound2D(this, MallSteps[SurfaceIndex].Get(), .15f, 1.f + .031f * FMath::Sin(float(GetWorld()->GetTimeSeconds()) * 7.f));
		}
		StepAnchor = Here;
	}
	if (bProfileMall && GetWorld()->GetTimeSeconds() >= NextMallReport)
	{
		NextMallReport = GetWorld()->GetTimeSeconds() + 2.;
		int32 Shown = 0;
		for (const TWeakObjectPtr<UStaticMeshComponent>& WeakLayer : ArchitecturalLayers)
		{
			if (WeakLayer.IsValid() && WeakLayer->IsVisible()) { ++Shown; }
		}
		UE_LOG(LogTemp, Display, TEXT("Arcadia09 room %d | visible layers %d | frame delta %.2f ms"), Room, Shown, 1000. * GetWorld()->GetDeltaSeconds());
	}
	if (LastRoom != Room && FMath::Abs(Here.X - 2800. * Row) < 1320. && FMath::Abs(Here.Y - 2800. * Column) < 1320.)
	{
		static const TCHAR* RoomNames[] =
		{
			TEXT("THE SKYLIGHT"), TEXT("SERVICE  /  SECURITY"), TEXT("MODE 87"),
			TEXT("FOOD COURT"), TEXT("ARCADIA GALLERIA  /  11:47 PM"), TEXT("GALAXY ARCADE"),
			TEXT("FUTURE WORLD"), TEXT("NEON PROMENADE"), TEXT("MIDNIGHT CINEMA")
		};
		if (UAudioComponent* Speaker = MallPA.Get())
		{
			const bool bRemote = Room == 1 || Room == 8 || Room == 0;
			Speaker->SetLowPassFilterEnabled(bRemote);
			Speaker->SetLowPassFilterFrequency(Room == 8 ? 740.f : 1380.f);
			Speaker->SetVolumeMultiplier(Room == 0 ? .065f : (bRemote ? .17f : .39f));
		}
		LastRoom = Room;
		ShowMessage(RoomNames[Room], FLinearColor(.1f, .95f, 1.f), 2.4f);
	}
}

void APWFractureMode::BeginPlay()
{
	if (!APWPlayerState::IsPsychicPreview()) { Super::BeginPlay(); return; }
	// Keep the hero and HUD. The city population and mission timers belong to the city.
	AGameModeBase::BeginPlay();
	if (FParse::Param(FCommandLine::Get(), TEXT("PWBlacksiteV4")))
	{
		StartModularOmega();
		return;
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("PWBlacksiteV3")))
	{
		StartBlacksite();
		return;
	}
	bZoneReady = BuildZone();
	if (FParse::Param(FCommandLine::Get(), TEXT("PWRecordOmega")))
	{
		StartOmegaTour();
		return;
	}
	if (!bZoneReady)
	{
		UE_LOG(LogTemp, Error, TEXT("Preview scene or material missing. Run the matching launcher again."));
		ShowMessage(TEXT("Preview failed to load. Exit with Alt+F4 and check the log."), FLinearColor::Red, 60.f);
		return;
	}
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		if (APawn* HeroPawn = PC->GetPawn()) { HeroPawn->SetActorLocation(bArcadia ? PWFracture::MallEntry : PWFracture::Landing, false, nullptr, ETeleportType::TeleportPhysics); }
		PC->SetControlRotation(FRotator::ZeroRotator);
	}
	if (bArcadia)
	{
		GetWorldTimerManager().SetTimer(FractureTimer, this, &APWFractureMode::UpdateArcadia, .15f, true);
		bProfileMall = FParse::Param(FCommandLine::Get(), TEXT("PWArcadiaProfile"));
		if (bOmega) { UpdateOmegaSector(0); }
		else if (SiteNumber)
		{
			static const TCHAR* SiteTitles[] = {
				TEXT("Blacksite Omega"),
				TEXT("The Lazarus Institute"),
				TEXT("Neon Cathedral"),
				TEXT("Helios Tower"),
				TEXT("Platform Zero"),
				TEXT("The Deep"),
				TEXT("Saint Mercy General"),
				TEXT("Ironworks District"),
				TEXT("The Grand Dominion"),
				TEXT("Starfall Observatory"),
				TEXT("Happyland"),
				TEXT("Project Eden"),
				TEXT("The Ninth Precinct"),
				TEXT("The Empyrean"),
				TEXT("Dead Air"),
				TEXT("The Ashen Basilica"),
				TEXT("Port Meridian"),
				TEXT("Vault 13"),
				TEXT("The Hollow City"),
				TEXT("Yesterday's Tomorrow")
			};
			ShowMessage(SiteTitles[SiteNumber - 1], FLinearColor(.3f,.94f,1.f), 3.f);
			const FString AudioPath = FString::Printf(TEXT("/Game/PW/Sites01/S%02d.S%02d"), SiteNumber, SiteNumber);
			if (USoundWave* Ambience = LoadObject<USoundWave>(nullptr, *AudioPath))
			{
				UGameplayStatics::PlaySound2D(this, Ambience, .52f);
			}
			return;
		}
		if (!bOmega) { StartArcadiaAudio(); }
	}
	else
	{
		ShowMessage(TEXT("THE FRACTURE    |    F to fly    |    Enter a ring to cross the void"), FLinearColor(1.f,.44f,.78f), 8.f);
		GetWorldTimerManager().SetTimer(FractureTimer, this, &APWFractureMode::UpdateFracture, .033f, true);
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("PWFracturePostcards")))
	{
		PostcardFolder = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / (bOmega ? TEXT("Screenshots/OmegaV2") : bArcadia ? TEXT("Screenshots/Arcadia09") : TEXT("Screenshots/FractureV3")) / FGuid::NewGuid().ToString());
		if (IFileManager::Get().MakeDirectory(*PostcardFolder, true))
		{
			if (bOmega)
			{
				if (APlayerController* CapturePC = GetWorld()->GetFirstPlayerController())
				{
					if (APawn* SubjectPawn = CapturePC->GetPawn()) { SubjectPawn->SetActorHiddenInGame(true); }
				}
			}
			PostcardCamera = GetWorld()->SpawnActor<ACameraActor>();
			GetWorldTimerManager().SetTimer(PostcardTimer, this, &APWFractureMode::UpdatePostcards, 2.5f, true, bOmega ? 16.f : 8.f);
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
	static const FFractureShot OmegaShots[] =
	{
		{ TEXT("Omega-01-1"), FVector(-857,-23,180), FVector(100,0,310), 20.160f },
		{ TEXT("Omega-01-2"), FVector(-369,70,200), FVector(-9,411,197), 22.320f },
		{ TEXT("Omega-01-3"), FVector(165,-13,165), FVector(1200,0,305), 19.440f },
		{ TEXT("Omega-02-1"), FVector(1599,2,167), FVector(3100,0,250), 18.720f },
		{ TEXT("Omega-02-2"), FVector(2116,10,160), FVector(2400,-383,171), 25.020f },
		{ TEXT("Omega-02-3"), FVector(2834,-9,210), FVector(3600,0,305), 18.720f },
		{ TEXT("Omega-03-1"), FVector(4060,-17,195), FVector(5300,0,305), 18.720f },
		{ TEXT("Omega-03-2"), FVector(4567,65,169), FVector(4800,398,198), 24.660f },
		{ TEXT("Omega-03-3"), FVector(5171,-26,174), FVector(6000,0,312), 18.540f },
		{ TEXT("Omega-04-1"), FVector(6385,-14,189), FVector(7800,0,370), 18.000f },
		{ TEXT("Omega-04-2"), FVector(7134,-21,230), FVector(7200,-546,355), 15.840f },
		{ TEXT("Omega-04-3"), FVector(7703,-14,172), FVector(8400,0,324), 19.080f },
		{ TEXT("Omega-05-1"), FVector(8771,-23,171), FVector(10500,0,345), 18.360f },
		{ TEXT("Omega-05-2"), FVector(9242,17,171), FVector(9457,349,227), 18.900f },
		{ TEXT("Omega-05-3"), FVector(10119,-18,296), FVector(11000,0,583), 18.000f },
		{ TEXT("Omega-06-1"), FVector(11186,-9,481), FVector(12500,0,604), 17.280f },
		{ TEXT("Omega-06-2"), FVector(11735,-37,473), FVector(12020,-430,453), 22.320f },
		{ TEXT("Omega-06-3"), FVector(12436,-3,467), FVector(13700,0,594), 18.000f },
		{ TEXT("Omega-07-1"), FVector(13471,9,345), FVector(14519,0,691), 13.320f },
		{ TEXT("Omega-07-2"), FVector(14304,-526,220), FVector(14519,0,417), 16.020f },
		{ TEXT("Omega-07-3"), FVector(14972,-409,194), FVector(14541,-10,551), 17.640f },
		{ TEXT("Omega-08-1"), FVector(15933,-12,165), FVector(17200,0,248), 19.440f },
		{ TEXT("Omega-08-2"), FVector(16592,-1,162), FVector(17171,-369,204), 18.360f },
		{ TEXT("Omega-08-3"), FVector(17320,-8,164), FVector(18000,0,259), 19.800f },
	};
	static const FFractureShot MallShots[] =
	{
		{ TEXT("Atrium"), FVector(-909, 218, 293), FVector(460, 0, 443), 16.f },
		{ TEXT("Promenade"), FVector(1640, -29, 214), FVector(3200, 0, 438), 18.f },
		{ TEXT("Arcade"), FVector(-1192, 2876, 178), FVector(640, 2800, 292), 21.f },
		{ TEXT("Food-Court"), FVector(-1235, -3088, 196), FVector(854, -2836, 324), 18.f },
		{ TEXT("Cinema"), FVector(1460, 2724, 157), FVector(2400, 2800, 348), 15.f },
		{ TEXT("Electronics"), FVector(1790, -2800, 163), FVector(3500, -2800, 249), 20.f },
		{ TEXT("Service"), FVector(-1662, 78, 171), FVector(-3600, 0, 187), 22.f },
		{ TEXT("Department"), FVector(-3800, 2833, 155), FVector(-2000, 2800, 282), 20.f },
		{ TEXT("Skylight"), FVector(-3900, -2900, 151), FVector(-2300, -2800, 670), 18.f }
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
	const int32 TotalShots = bOmega ? int32(UE_ARRAY_COUNT(OmegaShots)) : bArcadia ? int32(UE_ARRAY_COUNT(MallShots)) : int32(UE_ARRAY_COUNT(Shots));
	if (PostcardStep >= 2 * TotalShots)
	{
		GetWorldTimerManager().ClearTimer(PostcardTimer);
		Viewer->ConsoleCommand(TEXT("quit"));
		return;
	}
	const FFractureShot& Shot = bOmega ? OmegaShots[PostcardStep / 2] : bArcadia ? MallShots[PostcardStep / 2] : Shots[PostcardStep / 2];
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

// A game-only viewport readback. No desktop, microphone or audio-device capture.
namespace PWOmegaWalk
{
	struct FShot
	{
		FVector From;
		FVector To;
		FVector Aim;
		float Lens;
	};

	static const FShot Shots[] =
	{
		{ FVector(-1135.00000, -90.00000, 166.00000), FVector(-557.00000, 48.00000, 193.00000), FVector(100.00000, 0.00000, 310.00000), 1.12000f },
		{ FVector(-484.00000, 119.00000, 179.00000), FVector(-245.00000, 17.00000, 221.00000), FVector(-9.00000, 411.00000, 197.00000), 1.24000f },
		{ FVector(-300.00000, 0.00000, 168.00000), FVector(670.00000, -28.00000, 160.00000), FVector(1200.00000, 0.00000, 305.00000), 1.08000f },
		{ FVector(1230.00000, 63.00000, 163.00000), FVector(2000.00000, -64.00000, 169.00000), FVector(3100.00000, 0.00000, 250.00000), 1.04000f },
		{ FVector(2000.00000, -17.00000, 148.00000), FVector(2243.00000, 40.00000, 171.00000), FVector(2400.00000, -383.00000, 171.00000), 1.39000f },
		{ FVector(2421.00000, -45.00000, 249.00000), FVector(3282.00000, 28.00000, 166.00000), FVector(3600.00000, 0.00000, 305.00000), 1.04000f },
		{ FVector(3700.00000, -65.00000, 165.00000), FVector(4452.00000, 33.00000, 225.00000), FVector(5300.00000, 0.00000, 305.00000), 1.04000f },
		{ FVector(4500.00000, -6.00000, 152.00000), FVector(4641.00000, 142.00000, 186.00000), FVector(4800.00000, 398.00000, 198.00000), 1.37000f },
		{ FVector(4730.00000, -40.00000, 183.00000), FVector(5650.00000, -11.00000, 162.00000), FVector(6000.00000, 0.00000, 312.00000), 1.03000f },
		{ FVector(6020.00000, 24.00000, 159.00000), FVector(6782.00000, -56.00000, 219.00000), FVector(7800.00000, 0.00000, 370.00000), 1.00000f },
		{ FVector(6925.00000, 20.00000, 246.00000), FVector(7362.00000, -67.00000, 210.00000), FVector(7200.00000, -546.00000, 355.00000), 0.88000f },
		{ FVector(7390.00000, -44.00000, 160.00000), FVector(8044.00000, 17.00000, 182.00000), FVector(8400.00000, 0.00000, 324.00000), 1.06000f },
		{ FVector(8456.00000, -65.00000, 177.00000), FVector(9114.00000, 21.00000, 162.00000), FVector(10500.00000, 0.00000, 345.00000), 1.02000f },
		{ FVector(9149.00000, -14.00000, 150.00000), FVector(9343.00000, 51.00000, 192.00000), FVector(9457.00000, 349.00000, 228.00000), 1.05000f },
		{ FVector(9619.00000, -46.00000, 172.00000), FVector(10662.00000, 11.00000, 482.00000), FVector(11000.00000, 0.00000, 583.00000), 1.00000f },
		{ FVector(10862.00000, 39.00000, 470.00000), FVector(11539.00000, -61.00000, 490.00000), FVector(12500.00000, 0.00000, 604.00000), 0.96000f },
		{ FVector(11679.00000, 46.00000, 454.00000), FVector(11797.00000, -129.00000, 491.00000), FVector(12020.00000, -431.00000, 453.00000), 1.24000f },
		{ FVector(11933.00000, -28.00000, 470.00000), FVector(12982.00000, 23.00000, 462.00000), FVector(13700.00000, 0.00000, 594.00000), 1.00000f },
		{ FVector(13204.00000, 41.00000, 466.00000), FVector(13761.00000, -24.00000, 211.00000), FVector(14520.00000, 0.00000, 691.00000), 0.74000f },
		{ FVector(13954.00000, -426.00000, 190.00000), FVector(14685.00000, -636.00000, 251.00000), FVector(14519.00000, 0.00000, 417.00000), 0.89000f },
		{ FVector(14696.00000, -649.00000, 182.00000), FVector(15271.00000, -151.00000, 205.00000), FVector(14541.00000, -10.00000, 551.00000), 0.98000f },
		{ FVector(15614.00000, -45.00000, 166.00000), FVector(16279.00000, 22.00000, 161.00000), FVector(17200.00000, 0.00000, 248.00000), 1.08000f },
		{ FVector(16293.00000, 26.00000, 162.00000), FVector(16916.00000, -32.00000, 159.00000), FVector(17171.00000, -369.00000, 204.00000), 1.02000f },
		{ FVector(16938.00000, -32.00000, 172.00000), FVector(17734.00000, 18.00000, 153.00000), FVector(18000.00000, 0.00000, 259.00000), 1.10000f },
	};

	constexpr int32 FramesPerShot = 150;
	constexpr int32 Total = 24 * FramesPerShot;
	static_assert(UE_ARRAY_COUNT(Shots) * FramesPerShot == Total);
}

bool APWFractureMode::HasOmegaTour() const
{
	return bOmega && bZoneReady && MallLayerCount == 8 && OmegaParts.Num() == 270;
}

void APWFractureMode::StartOmegaTour()
{
#if PLATFORM_WINDOWS
	FString SessionId;
	FGuid ParsedId;
	if ((!HasOmegaTour() && !HasNativeBlacksite() && !HasModularOmega()) || !FParse::Value(FCommandLine::Get(), TEXT("PWTourPipe="), SessionId)
		|| !FGuid::ParseExact(SessionId, EGuidFormats::Digits, ParsedId))
	{
		UE_LOG(LogTemp, Error, TEXT("Omega capture requires a validated level and a recorder session."));
		FinishOmegaTour();
		return;
	}
	APlayerController* TourPC = GetWorld()->GetFirstPlayerController();
	if (!TourPC || !TourPC->GetWorld()->GetGameViewport())
	{
		FinishOmegaTour();
		return;
	}
	PostcardCamera = GetWorld()->SpawnActor<ACameraActor>();
	if (!PostcardCamera.IsValid()) { FinishOmegaTour(); return; }
	const FString PipePath = TEXT("\\\\.\\pipe\\PWBlacksite-") + ParsedId.ToString(EGuidFormats::Digits).ToLower();
	OmegaPipe = ::CreateFileW(*PipePath, GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
	if (OmegaPipe == INVALID_HANDLE_VALUE)
	{
		OmegaPipe = nullptr;
		UE_LOG(LogTemp, Error, TEXT("Could not connect to the Omega video encoder."));
		FinishOmegaTour();
		return;
	}
	if (APawn* TourPawn = TourPC->GetPawn()) { TourPawn->SetActorHiddenInGame(true); }
	if (AHUD* TourHud = TourPC->GetHUD()) { TourHud->bShowHUD = false; }
	TourPC->SetIgnoreMoveInput(true);
	TourPC->SetIgnoreLookInput(true);
	bOmegaUHD = HasModularOmega() && FParse::Param(FCommandLine::Get(), TEXT("PWUHD"));
	FApp::SetFixedDeltaTime(bOmegaUHD ? 1.0 / 30.0 : 0.05);
	FApp::SetUseFixedTimeStep(true);
	OmegaProofDir = FPaths::ProjectSavedDir() / TEXT("OmegaProof") / SessionId;
	if (!HasNativeBlacksite() && !HasModularOmega() && !IFileManager::Get().MakeDirectory(*OmegaProofDir, true)) { FinishOmegaTour(); return; }
	TourPC->SetViewTarget(PostcardCamera.Get());
	TourPC->GetWorld()->GetGameViewport()->OnScreenshotCaptured().AddUObject(this, &APWFractureMode::WriteOmegaFrame);
	FCoreDelegates::OnBeginFrame.AddUObject(this, &APWFractureMode::StepOmegaTour);
	UE_LOG(LogTemp, Display, TEXT("Omega camera connected, warming up."));
#else
	FinishOmegaTour();
#endif
}

void APWFractureMode::StepOmegaTour()
{
	if (!OmegaPipe) { return; }
	const int32 CaptureLimit = HasNativeBlacksite() ? 1800 : (bOmegaUHD ? 5400 : PWOmegaWalk::Total);
	if (OmegaFrameIndex >= CaptureLimit || !PostcardCamera.IsValid())
	{
		FinishOmegaTour();
		return;
	}
	if (OmegaWaiting)
	{
		if (++OmegaWaitTicks > 120) { UE_LOG(LogTemp, Error, TEXT("Omega frame readback timed out.")); FinishOmegaTour(); }
		return;
	}
	if (HasNativeBlacksite() || HasModularOmega())
	{
		MoveBlacksiteCamera();
	}
	else
	{
		const int32 ShotNumber = OmegaFrameIndex / PWOmegaWalk::FramesPerShot;
		const int32 OffsetInShot = OmegaFrameIndex % PWOmegaWalk::FramesPerShot;
		const PWOmegaWalk::FShot& PathShot = PWOmegaWalk::Shots[ShotNumber];
		const double U = double(OffsetInShot) / double(PWOmegaWalk::FramesPerShot);
		FVector EyePosition = FMath::Lerp(PathShot.From, PathShot.To, U);
		if (ShotNumber == 14) { EyePosition.Z = 172. + FMath::Clamp((EyePosition.X - 9800.) * 300. / 780., 0., 300.); }
		EyePosition.Z += 1.6 * FMath::Sin(U * 56.);
		PostcardCamera->SetActorLocationAndRotation(EyePosition, (PathShot.Aim - EyePosition).Rotation());
		PostcardCamera->GetCameraComponent()->SetFieldOfView(2.f * FMath::RadiansToDegrees(FMath::Atan(1.f / PathShot.Lens)));
		if (OmegaFrameIndex % 450 == 225 && OmegaProof == 0)
		{
			for (auto& PieceRef : OmegaParts)
			{
				if (!PieceRef.IsValid()) { FinishOmegaTour(); return; }
				PieceRef->SetVisibility(false);
			}
			OmegaProof = 1;
			OmegaSettle = 20;
		}
	}
	if (OmegaSettle > 0) { --OmegaSettle; return; }
	if (FScreenshotRequest::IsScreenshotRequested()) { return; }
	OmegaWaitTicks = 0;
	OmegaWaiting = true;
	FScreenshotRequest::RequestScreenshot(TEXT("PWFrame"), false, false, false);
}

void APWFractureMode::WriteOmegaFrame(int32 PixelWidth, int32 PixelHeight, const TArray<FColor>& Pixels)
{
#if PLATFORM_WINDOWS
	if (!OmegaWaiting || !OmegaPipe) { return; }
	OmegaWaiting = false;
	const int32 ExpectedX = bOmegaUHD ? 3840 : 1280;
	const int32 ExpectedY = bOmegaUHD ? 2160 : 720;
	if (PixelWidth != ExpectedX || PixelHeight != ExpectedY || Pixels.Num() != ExpectedX * ExpectedY)
	{
		UE_LOG(LogTemp, Error, TEXT("Expected %dx%d SDR, received %dx%d"), ExpectedX, ExpectedY, PixelWidth, PixelHeight);
		FinishOmegaTour();
		return;
	}
	const uint8* Cursor = reinterpret_cast<const uint8*>(Pixels.GetData());
	if (OmegaProof != 0)
	{
		const FString ProofPath = OmegaProofDir / FString::Printf(TEXT("%02d-%s.bgra"), 1 + OmegaFrameIndex / 450, OmegaProof == 1 ? TEXT("A-hidden") : TEXT("B-visible"));
		TArray<uint8> Raw;
		Raw.Append(Cursor, Pixels.Num() * 4);
		if (!FFileHelper::SaveArrayToFile(Raw, *ProofPath)) { FinishOmegaTour(); return; }
		if (OmegaProof == 1)
		{
			for (auto& PieceRef : OmegaParts) { if (PieceRef.IsValid()) { PieceRef->SetVisibility(true); } }
			OmegaProof = 2;
			OmegaSettle = 30;
			return;
		}
		OmegaProof = 0;
	}
	uint32 RemainingBytes = uint32(Pixels.Num()) * 4u;
	while (RemainingBytes > 0)
	{
		unsigned long ByteCount = 0;
		if (!::WriteFile(OmegaPipe, Cursor, RemainingBytes, &ByteCount, nullptr) || ByteCount == 0)
		{
			UE_LOG(LogTemp, Error, TEXT("Omega encoder stopped during frame %d"), OmegaFrameIndex);
			FinishOmegaTour();
			return;
		}
		RemainingBytes -= ByteCount;
		Cursor += ByteCount;
	}
	++OmegaFrameIndex;
	if (OmegaFrameIndex % (bOmegaUHD ? 225 : PWOmegaWalk::FramesPerShot) == 0)
	{
		OmegaSettle = 10;
		UE_LOG(LogTemp, Display, TEXT("Omega tour %d / %d"), OmegaFrameIndex, HasNativeBlacksite() ? 1800 : (bOmegaUHD ? 5400 : PWOmegaWalk::Total));
	}
#endif
}

void APWFractureMode::CloseOmegaStream()
{
	FCoreDelegates::OnBeginFrame.RemoveAll(this);
	if (GetWorld() && GetWorld()->GetGameViewport())
	{
		GetWorld()->GetGameViewport()->OnScreenshotCaptured().RemoveAll(this);
	}
#if PLATFORM_WINDOWS
	if (OmegaPipe) { ::CloseHandle(OmegaPipe); OmegaPipe = nullptr; }
#endif
}

void APWFractureMode::FinishOmegaTour()
{
	CloseOmegaStream();
	FPlatformMisc::RequestExit(false);
}

void APWFractureMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (OmegaPipe) { CloseOmegaStream(); }
	Super::EndPlay(EndPlayReason);
}
