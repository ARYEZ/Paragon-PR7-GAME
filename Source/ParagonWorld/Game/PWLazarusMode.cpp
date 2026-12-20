#include "Game/PWLazarusMode.h"
#include "Core/PWAssetSettings.h"
#include "Game/PWPlayerState.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PawnMovementComponent.h"
#include "GameFramework/HUD.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Engine/PostProcessVolume.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryReader.h"
#include "Particles/ParticleSystem.h"
#include "Sound/SoundWave.h"
#include "TimerManager.h"
#include "InputCoreTypes.h"

namespace PWLazarus
{
	const FVector Entrance(-2600., 0., 112.);

	static bool Layer(UWorld* World, FMemoryReader& Reader, UMaterialInterface* Material)
	{
		int32 Count = 0;
		Reader << Count;
		if (!Material || Count < 1 || Count > 90000 || Reader.TotalSize() - Reader.Tell() < 60LL * Count) { return false; }
		FMeshDescription Data;
		FStaticMeshAttributes Attr(Data);
		Attr.Register();
		auto Positions = Attr.GetVertexPositions();
		auto UVs = Attr.GetVertexInstanceUVs();
		UVs.SetNumChannels(1);
		auto Normals = Attr.GetVertexInstanceNormals();
		auto Tangents = Attr.GetVertexInstanceTangents();
		auto Signs = Attr.GetVertexInstanceBinormalSigns();
		const FPolygonGroupID Surface = Data.CreatePolygonGroup();
		Attr.GetPolygonGroupMaterialSlotNames()[Surface] = FName(TEXT("Institute"));
		TArray<FVertexInstanceID> Corners;
		for (int32 Face = 0; Face < Count; ++Face)
		{
			float Raw[3][5];
			Reader.Serialize(Raw, sizeof(Raw));
			FVector3f P[3];
			for (int32 J = 0; J < 3; ++J)
			{
				for (float V : Raw[J]) { if (!FMath::IsFinite(V) || FMath::Abs(V) > 65.f) { return false; } }
				P[J] = FVector3f(Raw[J][0], Raw[J][1], Raw[J][2]) * 100.f;
			}
			const FVector3f N = FVector3f::CrossProduct(P[2] - P[0], P[1] - P[0]).GetSafeNormal();
			if (N.IsNearlyZero()) { continue; }
			const bool bHorizontal = FMath::Abs(N.Z) > .66f;
			const FVector3f U = bHorizontal || FMath::Abs(N.X) > FMath::Abs(N.Y) ? FVector3f(0,1,0) : FVector3f(1,0,0);
			const FVector3f VAxis = bHorizontal ? FVector3f(-1,0,0) : FVector3f(0,0,-1);
			const FVector3f T = (U - N * FVector3f::DotProduct(U,N)).GetSafeNormal();
			Corners.Reset(3);
			for (int32 J = 0; J < 3; ++J)
			{
				const FVertexID V = Data.CreateVertex();
				Positions[V] = P[J];
				const FVertexInstanceID I = Data.CreateVertexInstance(V);
				Normals[I] = N;
				Tangents[I] = T;
				Signs[I] = FVector3f::DotProduct(FVector3f::CrossProduct(N,T), VAxis) < 0.f ? -1.f : 1.f;
				UVs.Set(I, 0, FVector2f(Raw[J][3], Raw[J][4]));
				Corners.Add(I);
			}
			Data.CreateTriangle(Surface, Corners);
		}
		AActor* Host = World->SpawnActor<AActor>();
		if (!Host) { return false; }
		UStaticMesh* Mesh = NewObject<UStaticMesh>(Host, NAME_None, RF_Transient);
		Mesh->GetStaticMaterials().Add(FStaticMaterial(Material, TEXT("Institute"), TEXT("Institute")));
		UStaticMesh::FBuildMeshDescriptionsParams Params;
		Params.bBuildSimpleCollision = false;
		Params.bFastBuild = true;
		Params.bCommitMeshDescription = false;
		TArray<const FMeshDescription*> Parts = { &Data };
		if (!Mesh->BuildFromMeshDescriptions(Parts, Params)) { return false; }
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(Host);
		Host->SetRootComponent(Part);
		Part->SetMobility(EComponentMobility::Movable);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetStaticMesh(Mesh);
		Part->RegisterComponent();
		return Part->IsRegistered();
	}

	template<class T> static T* Piece(UWorld* World, FVector At)
	{
		AActor* Host = World->SpawnActor<AActor>();
		if (!Host) { return nullptr; }
		T* PieceComponent = NewObject<T>(Host);
		Host->SetRootComponent(PieceComponent);
		PieceComponent->SetMobility(EComponentMobility::Movable);
		PieceComponent->SetWorldLocation(At);
		return PieceComponent;
	}

	static void Solid(UWorld* World, FVector Centre, FVector Size)
	{
		if (UBoxComponent* Shape = Piece<UBoxComponent>(World, Centre))
		{
			Shape->SetBoxExtent(Size * .5);
			Shape->SetCollisionProfileName(TEXT("BlockAll"));
			Shape->SetCanEverAffectNavigation(false);
			Shape->RegisterComponent();
		}
	}
}

void APWLazarusMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	if (!FParse::Param(FCommandLine::Get(), TEXT("PWLazarus"))) { return; }
	GetWorld()->SpawnActor<APlayerStart>(PWLazarus::Entrance, FRotator::ZeroRotator);
	PWLazarus::Solid(GetWorld(), FVector(-2600,0,-25), FVector(350,320,48));
}

bool APWLazarusMode::BuildInstitute()
{
	const FString& RootDir = UPWAssetSettings::Get()->LazarusRoot;
	TArray<uint8> Bytes;
	const FString Geometry = FPaths::ProjectSavedDir() / TEXT("Lazarus01/Institute.bin");
	if (!FFileHelper::LoadFileToArray(Bytes, *Geometry) || Bytes.Num() < 8 || Bytes.Num() > 32000000 ||
		FMemory::Memcmp(Bytes.GetData(), "LAZ1", 4)) { return false; }
	FMemoryReader Reader(Bytes);
	Reader.Seek(4);
	int32 LayerCount = 0;
	Reader << LayerCount;
	if (LayerCount != 24) { return false; }
	for (int32 I = 0; I < LayerCount; ++I)
	{
		const FString Path = RootDir / FString::Printf(TEXT("M_LAZ_%02d.M_LAZ_%02d"), I, I);
		if (!PWLazarus::Layer(GetWorld(), Reader, LoadObject<UMaterialInterface>(nullptr, *Path)))
		{
			UE_LOG(LogTemp, Error, TEXT("Lazarus failed surface %d"), I);
			return false;
		}
	}
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		int32 Count = 0;
		Reader << Count;
		if (Count != (Pass ? 67 : 132) || Reader.TotalSize() - Reader.Tell() < 24LL * Count) { return false; }
		for (int32 I = 0; I < Count; ++I)
		{
			float D[6];
			Reader.Serialize(D, sizeof(D));
			for (float V : D) { if (!FMath::IsFinite(V) || FMath::Abs(V) > 6000.f) { return false; } }
			const FVector At = FVector(D[0],D[1],D[2])*100.;
			if (!Pass)
			{
				if (D[3] <= 0 || D[4] <= 0 || D[5] <= 0) { return false; }
				PWLazarus::Solid(GetWorld(), At, FVector(D[3],D[4],D[5])*100.);
			}
			else if (UPointLightComponent* Light = PWLazarus::Piece<UPointLightComponent>(GetWorld(), At))
			{
				const FLinearColor Hue = D[4] == 0 ? FLinearColor(1,.52f,.24f) :
					(D[4] == 1 ? FLinearColor(.39f,.74f,1) : FLinearColor(1,.035f,.28f));
				// Overlap the eight-metre ceiling grid without increasing exposure on emissive fittings.
				// Reserve shadow maps for the coloured accents instead of the broad overhead fills.
				const bool bPinkAccent = D[4] == 2.f;
				const bool bOverhead = !bPinkAccent && D[3] >= 400.f;
				const float OutputCd = D[3] * (bOverhead ? .16f : (bPinkAccent ? .022f : .054f));
				const float Reach = FMath::Clamp(FMath::Sqrt(D[3]) * 35.f, bOverhead ? 1150.f : 560.f, 1650.f);
				Light->bUseInverseSquaredFalloff = true;
				Light->SetIntensityUnits(ELightUnits::Candelas);
				Light->SetCastShadows(bPinkAccent);
				Light->SetLightColor(bOverhead ? FMath::Lerp(Hue, FLinearColor::White, .45f) : Hue);
				Light->SetIntensity(OutputCd);
				Light->SetSourceRadius(D[5] * 30.f);
				Light->SetAttenuationRadius(Reach);
				Light->RegisterComponent();
			}
		}
	}
	return !Reader.IsError() && Reader.Tell() == Reader.TotalSize();
}

void APWLazarusMode::Dress()
{
	const UPWAssetSettings* Assets = UPWAssetSettings::Get();
	TArray<FString> Local;
	FFileHelper::LoadFileToStringArray(Local, *(FPaths::ProjectSavedDir() / TEXT("Lazarus01/LocalCandidates.txt")));
	// Coordinates follow the plan in metres east and south. Place by bounds, never stretch a prop.
	auto Fit = [this](UStaticMesh* Mesh, double East, double South, double Angle, double Span, double Tall)
	{
		if (!Mesh || !Mesh->GetStaticMaterials().Num()) { return false; }
		for (const FStaticMaterial& Slot : Mesh->GetStaticMaterials())
		{
			if (!Slot.MaterialInterface) { return false; }
		}
		const FRotator Rotation(0.,Angle,0.);
		const FBox Bounds = Mesh->GetBoundingBox().TransformBy(FTransform(Rotation));
		const FVector D = Bounds.GetSize();
		if (D.GetMax() < 28. || D.Z > Tall || D.X > Span || D.Y > Span || D.GetMin() < 1.) { return false; }
		const FVector Anchor(-South*100., East*100., 1.);
		const FVector Bottom(Bounds.GetCenter().X, Bounds.GetCenter().Y, Bounds.Min.Z);
		UStaticMeshComponent* Part = PWLazarus::Piece<UStaticMeshComponent>(GetWorld(), Anchor-Bottom);
		if (!Part) { return false; }
		Part->SetStaticMesh(Mesh);
		Part->SetWorldRotation(Rotation);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->RegisterComponent();
		if (!Part->IsRegistered()) { return false; }
		PWLazarus::Solid(GetWorld(), Anchor + FVector(0,0,D.Z*.5), D);
		return true;
	};
	auto Set = [&](const TCHAR* Key, double East, double South, double Angle, double Span, double Tall)
	{
		const auto* Entry = Assets->LazarusProps.Find(FName(Key));
		if (Entry && Fit(Entry->LoadSynchronous(), East, South, Angle, Span, Tall)) { ++Placed; }
		else { UE_LOG(LogTemp, Warning, TEXT("Lazarus omitted %s at %.1f %.1f"), Key, East, South); }
	};
	for (double East : { 17.6, 28. })
	{
		Set(TEXT("Desk"), East, -13.85, 0., 270., 175.);
		Set(TEXT("Chair"), East, -16., 180., 130., 180.);
		Set(TEXT("Shelf"), East, -10.55, 180., 210., 360.);
	}
	for (double South : { 14., 22. })
	{
		Set(TEXT("Storage"), 24.3, South, -90., 245., 410.);
		Set(TEXT("Chair"), -9.9, South, 90., 130., 200.);
	}
	for (double East : { -28., -16. })
	{
		Set(TEXT("Chair"), East, -1.95, 180., 145., 200.);
		Set(TEXT("Chair"), East, 1.95, 0., 145., 200.);
	}
	Set(TEXT("Storage"), 14.1, 14.1, 180., 270., 380.);
	Set(TEXT("Shelf"), 18.1, 14.1, 180., 245., 330.);
	Set(TEXT("Bench"), -9.7, -29.2, 90., 300., 200.);
	Set(TEXT("Bench"), 9.7, -29.2, -90., 300., 200.);

	auto Accent = [&](const FString& Kind, double East, double South, double Angle, double Span, double Tall)
	{
		for (const FString& Row : Local)
		{
			FString Type, Path;
			if (!Row.Split(TEXT(" "), &Type, &Path) || Type != Kind ||
				!Path.StartsWith(Assets->LazarusKit + TEXT("/")) || Path.Contains(TEXT(".."))) { continue; }
			if (Fit(LoadObject<UStaticMesh>(nullptr, *Path), East, South, Angle, Span, Tall))
			{
				++SickaPlaced;
				UE_LOG(LogTemp, Display, TEXT("Lazarus installed %s at %.1f %.1f"), *Kind, East, South);
				return;
			}
		}
		UE_LOG(LogTemp, Warning, TEXT("Lazarus no compatible local %s"), *Kind);
	};
	Accent(TEXT("rack"), 30., -18.32, -90., 225., 440.);
	Accent(TEXT("terminal"), 24.3, 18., -90., 180., 290.);
	Accent(TEXT("crate"), 24.3, -3.1, 0., 146., 190.);
	Accent(TEXT("tank"), 20.65, 22.35, 0., 138., 335.);
	for (double East : { -9., 9. }) { Accent(TEXT("column"), East, -6., 0., 148., 735.); }

	for (const FVector& At : { FVector(-1900,0,265), FVector(500,-2080,240), FVector(400,480,375),
		FVector(2120,-880,170), FVector(-2110,1650,424), FVector(770,3070,112) })
	{
		auto* FX = At.Y > 1500. ? Assets->LazarusSteam.LoadSynchronous() : Assets->LazarusDust.LoadSynchronous();
		if (FX && UGameplayStatics::SpawnEmitterAtLocation(GetWorld(), FX, At)) { ++Effects; }
	}
	auto Sign = [this](double East, double South, double Height, const TCHAR* Caption, float Size)
	{
		auto* Letters = PWLazarus::Piece<UTextRenderComponent>(GetWorld(), FVector(-South*100.,East*100.,Height*100.));
		if (!Letters) { return; }
		Letters->SetWorldRotation(FRotator(0,180,0));
		Letters->SetHorizontalAlignment(EHTA_Center);
		Letters->SetWorldSize(Size);
		Letters->SetTextRenderColor(FColor(239,212,155));
		Letters->SetText(FText::FromString(Caption));
		Letters->RegisterComponent();
	};
	Sign(0,12.38,5.05,TEXT("L A Z A R U S    /    1926"),42);
	Sign(-22,-11.6,4.28,TEXT("WARD   B"),38);
	for (int32 I = 0; I < 5; ++I) { Sign(-30+I*4, -19.47, 1.48, TEXT("17"), 28); }
	Sign(0,-11.51,2.7,TEXT("SILENCE   PLEASE"),34);

	for (int32 Id : { 2,3,5,8 })
	{
		const FString Path = Assets->LazarusRoot / FString::Printf(TEXT("Room%d.Room%d"), Id, Id);
		if (USoundWave* Bed = LoadObject<USoundWave>(nullptr, *Path))
		{
			if (UAudioComponent* Audio = UGameplayStatics::SpawnSound2D(this, Bed, .01f))
			{
				Loops.Add(Audio);
			}
		}
	}
}

void APWLazarusMode::BeginPlay()
{
	if (!FParse::Param(FCommandLine::Get(), TEXT("PWLazarus"))) { Super::BeginPlay(); return; }
	AGameModeBase::BeginPlay();
	bReady = BuildInstitute();
	if (bReady)
	{
		Dress();
		if (APostProcessVolume* Volume = GetWorld()->SpawnActor<APostProcessVolume>())
		{
			Volume->bUnbound = true;
			Volume->Settings.bOverride_AutoExposureBias = true;
			Volume->Settings.AutoExposureBias = -.45f;
			Volume->Settings.bOverride_BloomIntensity = true;
			Volume->Settings.BloomIntensity = .35f;
		}
	}
	UE_LOG(LogTemp, Display, TEXT("Lazarus 01 ready=%d props=%d/18 Sicka=%d effects=%d/6 loops=%d/4"), int32(bReady), Placed, SickaPlaced, Effects, Loops.Num());
	if (GetWorld()->WorldType == EWorldType::Game && FParse::Param(FCommandLine::Get(), TEXT("PWRecordLazarus"))) { StartTour(); return; }
	if (!bReady)
	{
		UE_LOG(LogTemp, Error, TEXT("Lazarus missing kit or unprepared surfaces. See the preview guide."));
		return;
	}
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		if (APawn* Pawn = PC->GetPawn()) { Pawn->SetActorLocation(PWLazarus::Entrance); }
		PC->SetControlRotation(FRotator::ZeroRotator);
		if (AHUD* Overlay = PC->GetHUD()) { Overlay->bShowHUD = false; }
	}
	GetWorldTimerManager().SetTimer(TrackHandle, this, &APWLazarusMode::Track, .04f, true);
}

void APWLazarusMode::Track()
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	APawn* Hero = PC ? PC->GetPawn() : nullptr;
	if (!Hero) { return; }
	const FVector At = Hero->GetActorLocation();
	if (At.Z < -160 || At.Z > 1550 || PC->IsInputKeyDown(EKeys::Home))
	{
		if (auto* Move = Hero->GetMovementComponent()) { Move->StopMovementImmediately(); }
		Hero->SetActorLocation(PWLazarus::Entrance,false,nullptr,ETeleportType::TeleportPhysics);
		PC->SetControlRotation(FRotator::ZeroRotator);
	}
	if (HasAmbience())
	{
		const FVector Sources[] = { FVector(0,0,100), FVector(300,-2300,100), FVector(2200,0,100), FVector(-1250,2100,100) };
		for (int32 I=0; I<4; ++I)
		{
			if (Loops[I].IsValid())
			{
				const double Alpha = FMath::Clamp(1.-FVector::Dist2D(At,Sources[I])/2900.,0.,1.);
				Loops[I]->SetVolumeMultiplier(float(.035+.8*Alpha*Alpha));
			}
		}
	}
}
