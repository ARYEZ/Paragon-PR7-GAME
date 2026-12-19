#include "Game/PWFractureMode.h"
#include "Core/PWAssetSettings.h"
#include "Game/PWPlayerState.h"
#include "Engine/World.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/PostProcessVolume.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Materials/Material.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "InputCoreTypes.h"
#include "TimerManager.h"

namespace PWOmegaFour
{
	struct FTile { int32 X, Y, Zone; };
	struct FEdge { int32 X, Y, Zone, Face; };
	struct FProp { const TCHAR* Key; double X, Y, Yaw; int32 Zone; };
	struct FMove { double X, Y, Z, EX, EY, EZ, TX, TY, TZ; };
	// Coordinates are modular bays. X follows the entrance, positive Y is right.
	static const FTile Tiles[] = {
		{ -1, 0, 0 },
		{ 0, -1, 0 },
		{ 0, 0, 0 },
		{ 0, 1, 0 },
		{ 1, -1, 0 },
		{ 1, 0, 0 },
		{ 1, 1, 0 },
		{ 3, -1, 1 },
		{ 3, 0, 1 },
		{ 3, 1, 1 },
		{ 4, -1, 1 },
		{ 4, 0, 1 },
		{ 4, 1, 1 },
		{ 5, -1, 1 },
		{ 5, 0, 1 },
		{ 5, 1, 1 },
		{ 3, -5, 2 },
		{ 3, -4, 2 },
		{ 3, -3, 2 },
		{ 4, -5, 2 },
		{ 4, -4, 2 },
		{ 4, -3, 2 },
		{ 5, -5, 2 },
		{ 5, -4, 2 },
		{ 5, -3, 2 },
		{ 7, -5, 3 },
		{ 7, -4, 3 },
		{ 7, -3, 3 },
		{ 8, -5, 3 },
		{ 8, -4, 3 },
		{ 8, -3, 3 },
		{ 9, -5, 3 },
		{ 9, -4, 3 },
		{ 9, -3, 3 },
		{ 11, -5, 4 },
		{ 11, -4, 4 },
		{ 11, -3, 4 },
		{ 12, -5, 4 },
		{ 12, -4, 4 },
		{ 12, -3, 4 },
		{ 13, -5, 4 },
		{ 13, -4, 4 },
		{ 13, -3, 4 },
		{ 11, -1, 5 },
		{ 11, 0, 5 },
		{ 11, 1, 5 },
		{ 12, -1, 5 },
		{ 12, 0, 5 },
		{ 12, 1, 5 },
		{ 13, 0, 5 },
		{ 7, -1, 6 },
		{ 7, 0, 6 },
		{ 7, 1, 6 },
		{ 8, -1, 6 },
		{ 8, 0, 6 },
		{ 8, 1, 6 },
		{ 9, -1, 6 },
		{ 9, 0, 6 },
		{ 9, 1, 6 },
		{ 7, 3, 7 },
		{ 7, 4, 7 },
		{ 7, 5, 7 },
		{ 8, 3, 7 },
		{ 8, 4, 7 },
		{ 8, 5, 7 },
		{ 9, 3, 7 },
		{ 9, 4, 7 },
		{ 9, 5, 7 },
		{ 2, 0, 0 },
		{ 4, -2, 1 },
		{ 6, -4, 2 },
		{ 10, -4, 3 },
		{ 12, -2, 4 },
		{ 10, 0, 5 },
		{ 8, 2, 6 },
		{ 6, 0, 1 },
		{ 8, -2, 3 },
		{ 4, 2, 7 },
		{ 4, 3, 7 },
		{ 4, 4, 7 },
		{ 5, 4, 7 },
		{ 6, 4, 7 },
		{ 11, -6, 4 },
		{ 12, -6, 4 },
		{ 13, -6, 4 },
		{ 9, 6, 7 },
		{ 8, 6, 7 },
		{ 7, 6, 7 },
		{ 3, -6, 2 },
		{ 4, -6, 2 }
	};
	static const FEdge Edges[] = {
		{ -1, 0, 0, 1 },
		{ -1, 0, 0, 2 },
		{ -1, 0, 0, 3 },
		{ 0, -1, 0, 2 },
		{ 0, -1, 0, 3 },
		{ 0, 1, 0, 1 },
		{ 0, 1, 0, 2 },
		{ 1, -1, 0, 0 },
		{ 1, -1, 0, 3 },
		{ 1, 1, 0, 0 },
		{ 1, 1, 0, 1 },
		{ 3, -1, 1, 2 },
		{ 3, -1, 1, 3 },
		{ 3, 1, 1, 1 },
		{ 3, 1, 1, 2 },
		{ 5, -1, 1, 0 },
		{ 5, -1, 1, 3 },
		{ 5, 1, 1, 0 },
		{ 5, 1, 1, 1 },
		{ 3, -5, 2, 2 },
		{ 3, -4, 2, 2 },
		{ 3, -3, 2, 1 },
		{ 3, -3, 2, 2 },
		{ 5, -5, 2, 0 },
		{ 5, -5, 2, 3 },
		{ 5, -3, 2, 0 },
		{ 5, -3, 2, 1 },
		{ 7, -5, 3, 2 },
		{ 7, -5, 3, 3 },
		{ 7, -3, 3, 1 },
		{ 7, -3, 3, 2 },
		{ 8, -5, 3, 3 },
		{ 9, -5, 3, 0 },
		{ 9, -5, 3, 3 },
		{ 9, -3, 3, 0 },
		{ 9, -3, 3, 1 },
		{ 11, -5, 4, 2 },
		{ 11, -3, 4, 1 },
		{ 11, -3, 4, 2 },
		{ 13, -5, 4, 0 },
		{ 13, -4, 4, 0 },
		{ 13, -3, 4, 0 },
		{ 13, -3, 4, 1 },
		{ 11, -1, 5, 2 },
		{ 11, -1, 5, 3 },
		{ 11, 1, 5, 1 },
		{ 11, 1, 5, 2 },
		{ 12, -1, 5, 0 },
		{ 12, 1, 5, 0 },
		{ 12, 1, 5, 1 },
		{ 13, 0, 5, 0 },
		{ 13, 0, 5, 1 },
		{ 13, 0, 5, 3 },
		{ 7, -1, 6, 2 },
		{ 7, -1, 6, 3 },
		{ 7, 1, 6, 1 },
		{ 7, 1, 6, 2 },
		{ 9, -1, 6, 0 },
		{ 9, -1, 6, 3 },
		{ 9, 1, 6, 0 },
		{ 9, 1, 6, 1 },
		{ 7, 3, 7, 2 },
		{ 7, 3, 7, 3 },
		{ 7, 5, 7, 2 },
		{ 9, 3, 7, 0 },
		{ 9, 3, 7, 3 },
		{ 9, 4, 7, 0 },
		{ 9, 5, 7, 0 },
		{ 2, 0, 0, 1 },
		{ 2, 0, 0, 3 },
		{ 4, -2, 1, 0 },
		{ 4, -2, 1, 2 },
		{ 6, -4, 2, 1 },
		{ 6, -4, 2, 3 },
		{ 10, -4, 3, 1 },
		{ 10, -4, 3, 3 },
		{ 12, -2, 4, 0 },
		{ 12, -2, 4, 2 },
		{ 10, 0, 5, 1 },
		{ 10, 0, 5, 3 },
		{ 8, 2, 6, 0 },
		{ 8, 2, 6, 2 },
		{ 6, 0, 1, 1 },
		{ 6, 0, 1, 3 },
		{ 8, -2, 3, 0 },
		{ 8, -2, 3, 2 },
		{ 4, 2, 7, 0 },
		{ 4, 2, 7, 2 },
		{ 4, 3, 7, 0 },
		{ 4, 3, 7, 2 },
		{ 4, 4, 7, 1 },
		{ 4, 4, 7, 2 },
		{ 5, 4, 7, 1 },
		{ 5, 4, 7, 3 },
		{ 6, 4, 7, 1 },
		{ 6, 4, 7, 3 },
		{ 11, -6, 4, 2 },
		{ 11, -6, 4, 3 },
		{ 12, -6, 4, 3 },
		{ 13, -6, 4, 0 },
		{ 13, -6, 4, 3 },
		{ 9, 6, 7, 0 },
		{ 9, 6, 7, 1 },
		{ 8, 6, 7, 1 },
		{ 7, 6, 7, 1 },
		{ 7, 6, 7, 2 },
		{ 3, -6, 2, 2 },
		{ 3, -6, 2, 3 },
		{ 4, -6, 2, 0 },
		{ 4, -6, 2, 3 }
	};
	static const FProp Props[] = {
		{ TEXT("UDesk01"), 0, -0.74, 180, 0 },
		{ TEXT("UChair01"), 0.34, -0.74, 180, 0 },
		{ TEXT("SPillar01"), 0.94, -0.58, 0, 0 },
		{ TEXT("SBed01"), 5.0600000000000005, -0.95, 90, 1 },
		{ TEXT("SShelf01"), 3.05, -1.15, 90, 1 },
		{ TEXT("SChair01"), 4.57, -0.95, 0, 1 },
		{ TEXT("UBunker_Bed_01"), 7.05, -5.0600000000000005, -90, 3 },
		{ TEXT("SFramePillar01"), 7.41, -4.76, 0, 3 },
		{ TEXT("UStorage01"), 11.06, -5.98, 90, 4 },
		{ TEXT("UHoloTube01"), 7.68, -0.6, 0, 6 },
		{ TEXT("UBunker_Bed_01"), 8.0, -5.0600000000000005, -90, 3 },
		{ TEXT("SFramePillar01"), 8.36, -4.76, 0, 3 },
		{ TEXT("UStorage01"), 12.0, -5.98, 90, 4 },
		{ TEXT("SChair01"), 12.35, -1.15, 180, 5 },
		{ TEXT("UHoloTube01"), 8.0, -0.6, 0, 6 },
		{ TEXT("UBunker_Bed_01"), 8.95, -5.0600000000000005, -90, 3 },
		{ TEXT("SFramePillar01"), 9.31, -4.76, 0, 3 },
		{ TEXT("UStorage01"), 12.94, -5.98, 90, 4 },
		{ TEXT("UHoloTube01"), 8.32, -0.6, 0, 6 },
		{ TEXT("STable01"), 3.09, -3.32, 90, 2 },
		{ TEXT("UShelves01"), 10.879999999999999, -4.72, 0, 4 },
		{ TEXT("UDesk01"), 11.48, -0.94, 0, 5 },
		{ TEXT("UGlassTube01"), 7.715, 0, 0, 6 },
		{ TEXT("UGlassTube01"), 3.715, -4.9399999999999995, 0, 2 },
		{ TEXT("UDesk01"), 3.14, -4.97, 90, 2 },
		{ TEXT("UShelves01"), 2.71, -3.74, 90, 2 },
		{ TEXT("UStorage01"), 0.92, -1.29, 0, 0 },
		{ TEXT("UStorage01"), 11.05, -1.23, 0, 5 },
		{ TEXT("UDesk01"), 7.03, -0.53, 90, 6 },
		{ TEXT("UVent01"), 7.23, -0.53, 0, 6 },
		{ TEXT("UShelves01"), 6.77, 5.85, 90, 7 },
		{ TEXT("UStorage01"), 4.39, -1.35, 0, 1 },
		{ TEXT("UVent01"), 11.67, -5.3100000000000005, 0, 4 },
		{ TEXT("SShelf01"), 10.9, -1.36, 0, 5 },
		{ TEXT("UStorage01"), 4.65, -1.35, 0, 1 },
		{ TEXT("SShelf01"), 11.2, -1.36, 0, 5 },
		{ TEXT("UStorage01"), 4.91, -1.35, 0, 1 },
		{ TEXT("UVent01"), 12.33, -5.3100000000000005, 0, 4 },
		{ TEXT("SShelf01"), 11.5, -1.36, 0, 5 },
		{ TEXT("UStorage01"), 6.84, 5.04, 90, 7 },
		{ TEXT("SBed01"), 6.87, 3.17, 90, 7 },
		{ TEXT("SChair01"), 7.32, 3.17, 90, 7 },
		{ TEXT("UDesk01"), 0, 0.74, 180, 0 },
		{ TEXT("UChair01"), 0.34, 0.74, 180, 0 },
		{ TEXT("SPillar01"), 0.94, 0.58, 0, 0 },
		{ TEXT("SBed01"), 5.0600000000000005, 0.95, 90, 1 },
		{ TEXT("SShelf01"), 3.05, 1.15, 90, 1 },
		{ TEXT("SChair01"), 4.57, 0.95, 0, 1 },
		{ TEXT("UBunker_Bed_01"), 7.05, -2.94, 90, 3 },
		{ TEXT("SFramePillar01"), 7.41, -3.24, 0, 3 },
		{ TEXT("UHoloTube01"), 7.68, 0.6, 0, 6 },
		{ TEXT("UBunker_Bed_01"), 8.0, -2.94, 90, 3 },
		{ TEXT("SFramePillar01"), 8.36, -3.24, 0, 3 },
		{ TEXT("SChair01"), 12.35, 1.15, 180, 5 },
		{ TEXT("UHoloTube01"), 8.0, 0.6, 0, 6 },
		{ TEXT("UBunker_Bed_01"), 8.95, -2.94, 90, 3 },
		{ TEXT("SFramePillar01"), 9.31, -3.24, 0, 3 },
		{ TEXT("UHoloTube01"), 8.32, 0.6, 0, 6 },
		{ TEXT("STable01"), 4.91, -3.32, 90, 2 },
		{ TEXT("UShelves01"), 13.120000000000001, -4.72, 180, 4 },
		{ TEXT("UDesk01"), 11.48, 0.94, 0, 5 },
		{ TEXT("UGlassTube01"), 8.285, 0, 180, 6 },
		{ TEXT("UGlassTube01"), 4.285, -4.9399999999999995, 180, 2 },
		{ TEXT("UDesk01"), 4.86, -4.97, 90, 2 },
		{ TEXT("UShelves01"), 5.29, -3.74, 90, 2 },
		{ TEXT("UStorage01"), 0.92, 1.29, 0, 0 },
		{ TEXT("UStorage01"), 11.05, 1.23, 0, 5 },
		{ TEXT("UDesk01"), 8.97, 0.53, 90, 6 },
		{ TEXT("UVent01"), 8.77, 0.53, 0, 6 },
		{ TEXT("UShelves01"), 9.23, 5.85, 90, 7 },
		{ TEXT("UStorage01"), 4.39, 1.35, 0, 1 },
		{ TEXT("UVent01"), 11.67, -2.69, 0, 4 },
		{ TEXT("SShelf01"), 10.9, 1.36, 0, 5 },
		{ TEXT("UStorage01"), 4.65, 1.35, 0, 1 },
		{ TEXT("SShelf01"), 11.2, 1.36, 0, 5 },
		{ TEXT("UStorage01"), 4.91, 1.35, 0, 1 },
		{ TEXT("UVent01"), 12.33, -2.69, 0, 4 },
		{ TEXT("SShelf01"), 11.5, 1.36, 0, 5 },
		{ TEXT("UStorage01"), 9.16, 5.04, 90, 7 },
		{ TEXT("SBed01"), 9.129999999999999, 3.17, 90, 7 },
		{ TEXT("SChair01"), 8.68, 3.17, 90, 7 },
		{ TEXT("SBin01"), 2.77, -3.55, 0, 2 },
		{ TEXT("STable01"), 3.2, -5.93, 0, 2 },
		{ TEXT("UVent01"), 12.42, -4.97, 0, 4 },
		{ TEXT("UHoloCanon"), 13, 0, 180, 5 },
		{ TEXT("UBunkerDoor01"), 8, 6.41, 180, 7 },
		{ TEXT("UShelves01"), 4.08, 3.12, 0, 7 }
	};
	static const FMove Moves[] = {
		{ -1.19, 0, 160, -0.31, 0, 160, 1.5, 0, 202 },
		{ -0.81, -0.17, 160, -0.48, 0.21, 160, 0, 0.74, 122 },
		{ 0.12, 0, 160, 2.35, 0, 160, 4, 0, 160 },
		{ 2.46, 0, 160, 3.59, 0.13, 160, 4.93, 0.89, 125 },
		{ 3.54, 0.3, 160, 4.15, 0.2, 160, 3.1, 1.14, 177 },
		{ 4, 0.42, 160, 4, -1.72, 160, 4, -4, 160 },
		{ 4, -2.05, 160, 4, -3.9, 160, 4, -5, 190 },
		{ 2.84, -4.29, 134, 4.85, -4.29, 184, 4, -5.02, 164 },
		{ 3.76, -4, 160, 6.140000000000001, -4, 160, 8, -4, 160 },
		{ 5.9, -4, 160, 7.48, -4, 160, 8.42, -3.25, 140 },
		{ 7.32, -3.96, 160, 8.78, -3.95, 160, 8, -5, 114 },
		{ 8.55, -4, 160, 10.39, -4, 160, 12, -4, 199 },
		{ 10.370000000000001, -4, 160, 11.87, -4, 160, 13.120000000000001, -3.2, 160 },
		{ 11.34, -4.37, 160, 12.02, -4.98, 160, 11.1, -6, 116 },
		{ 12, -4.52, 160, 12, -2.0300000000000002, 160, 12, 0, 160 },
		{ 12, -2.07, 160, 12, -0.14, 160, 13, 0, 150 },
		{ 12.41, -0.42, 160, 12.32, 0.52, 160, 11.48, 0.94, 120 },
		{ 12.15, 0, 160, 9.72, 0, 160, 8, 0, 215 },
		{ 9.870000000000001, 0, 160, 9.03, 0, 160, 8, 0, 165 },
		{ 9.08, 0.89, 125, 6.98, 0.89, 222, 8, 0, 165 },
		{ 8, 0.87, 160, 8, 2.52, 160, 8, 4, 170 },
		{ 8, 2.31, 160, 8, 4.04, 160, 8, 6.3100000000000005, 204 },
		{ 8.06, 4.08, 160, 6.5600000000000005, 4.08, 160, 4.01, 4, 160 },
		{ 8, 3.96, 131, 8, 5.51, 176, 8, 6.3100000000000005, 183 }
	};
	static const FIntPoint Origins[] = {
		FIntPoint(0,0),
		FIntPoint(4,0),
		FIntPoint(4,-4),
		FIntPoint(8,-4),
		FIntPoint(12,-4),
		FIntPoint(12,0),
		FIntPoint(8,0),
		FIntPoint(8,4)
	};
	static const TCHAR* const Keys[] = {
		TEXT("SBed01"),
		TEXT("SBin01"),
		TEXT("SChair01"),
		TEXT("SFramePillar01"),
		TEXT("SLight02"),
		TEXT("SPanelDecal01"),
		TEXT("SPillar01"),
		TEXT("SShelf01"),
		TEXT("STable01"),
		TEXT("SWall01"),
		TEXT("SWall02"),
		TEXT("SWall03"),
		TEXT("SWall04"),
		TEXT("SWall06"),
		TEXT("UBunkerDoor01"),
		TEXT("UBunker_Bed_01"),
		TEXT("UBunker_Fan"),
		TEXT("UBunker_FanFrame"),
		TEXT("UBunker_Floor01"),
		TEXT("UBunker_Wall_Straight01"),
		TEXT("UChair01"),
		TEXT("UDesk01"),
		TEXT("UGlassTube01"),
		TEXT("UHoloCanon"),
		TEXT("UHoloTube01"),
		TEXT("ULamp01"),
		TEXT("ULamp02"),
		TEXT("UShelves01"),
		TEXT("UStorage01"),
		TEXT("UStorage01_Door"),
		TEXT("UVent01"),
		TEXT("UWires01")
	};
	static const TCHAR* const WallTypes[] = {
		TEXT("SWall01"),
		TEXT("SWall02"),
		TEXT("SWall03"),
		TEXT("SWall04"),
		TEXT("SWall06")
	};
	static const TCHAR* const Titles[] = {
		TEXT("SECURITY CHECKPOINT"),
		TEXT("INTAKE AND PROCESSING"),
		TEXT("RESEARCH WING"),
		TEXT("CONTAINMENT CELLS"),
		TEXT("MAINTENANCE"),
		TEXT("OBSERVATION GALLERY"),
		TEXT("REACTOR CHAMBER"),
		TEXT("EMERGENCY EVACUATION")
	};

	struct FKit
	{
		AActor* Host;
		TMap<FString, UStaticMesh*> Meshes;
		TMap<FString, int32> Counts;
		double Pitch = 500.;
		double Height = 440.;
		int32 Instances = 0;
		int32 Lamps = 0;
		int32 Omitted = 0;
		explicit FKit(AActor* InHost) : Host(InHost) {}

		template<typename T> T* Node(const FVector& At)
		{
			T* Part = NewObject<T>(Host);
			Part->SetupAttachment(Host->GetRootComponent());
			Part->SetMobility(EComponentMobility::Movable);
			Part->SetRelativeLocation(At);
			return Part;
		}

		TArray<UMaterialInterface*> Finishes;
		UStaticMesh* Pipes = nullptr;
		UStaticMesh* Cabinet = nullptr;
		UStaticMesh* Device = nullptr;
		int32 Gates = 0;
		int32 Vents = 0;
		int32 Effects = 0;
		int32 Panels = 0;

		void Ambient(const TCHAR* Asset, const FVector& At, float Scale)
		{
			if (UParticleSystem* System = LoadObject<UParticleSystem>(nullptr,Asset))
			{
				auto* FX = Node<UParticleSystemComponent>(At);
				FX->SetTemplate(System);
				FX->SetRelativeScale3D(FVector(Scale));
				FX->RegisterComponent();
				++Effects;
			}
		}

		void Label(const FVector& At, double Yaw, const TCHAR* Message, float Scale, FColor Color)
		{
			auto* Lettering = Node<UTextRenderComponent>(At);
			Lettering->SetRelativeRotation(FRotator(0,Yaw,0));
			Lettering->SetHorizontalAlignment(EHTA_Center);
			Lettering->SetWorldSize(Scale);
			Lettering->SetTextRenderColor(Color);
			Lettering->SetText(FText::FromString(Message));
			Lettering->RegisterComponent();
		}

		int32 PipeRuns = 0;
		int32 Cabinets = 0;
		int32 Devices = 0;

		bool Hardware(UStaticMesh* Mesh, const FVector& At, double Yaw, double Limit, bool OnFloor)
		{
			if (!Mesh) { ++Omitted; return false; }
			const FBox Box = Mesh->GetBoundingBox();
			if (!Box.IsValid || Box.GetSize().GetMax() > Limit)
			{
				UE_LOG(LogTemp, Warning, TEXT("Omega5 utility too large %s size=%s"), *Mesh->GetName(), *Box.GetSize().ToString());
				++Omitted;
				return false;
			}
			FRotator Orientation(0,Yaw,0);
			if (Mesh == Pipes)
			{
				const FVector Span = Box.GetSize();
				if (Span.Z>FMath::Max(Span.X,Span.Y)) { Orientation.Pitch=90.; }
				else if (Span.Y>Span.X) { Orientation.Yaw+=90.; }
			}
			const FQuat Facing = Orientation.Quaternion();
			auto* Part = Node<UStaticMeshComponent>(At + FVector(0,0,OnFloor ? Box.GetExtent().Z : 0.) - Facing.RotateVector(Box.GetCenter()));
			Part->SetRelativeRotation(Facing);
			Part->SetStaticMesh(Mesh);
			Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Part->SetCanEverAffectNavigation(false);
			Part->RegisterComponent();
			if (!Part->IsRegistered() || Part->GetStaticMesh() != Mesh)
			{
				++Omitted;
				return false;
			}
			UE_LOG(LogTemp, Display, TEXT("Omega5 utility %s"), *Mesh->GetName());
			return true;
		}

		void Services()
		{
			const FColor Amber(255,166,70);
			const FColor Ice(132,226,255);
			const TCHAR* Steam = TEXT("/Game/InfinityBladeEffects/Effects/FX_Ambient/Steam/P_VentSteam.P_VentSteam");
			const TCHAR* Dust = TEXT("/Game/InfinityBladeEffects/Effects/FX_Ambient/Fog/P_Dust_light.P_Dust_light");
			// Each entry is a six metre link with two recessed ribs and a clear central lane.
			const FVector Links[] = { {2,0,0},{4,-2,90},{6,-4,0},{10,-4,0},{12,-2,90},{10,0,0},{8,2,90},{6,0,0},{8,-2,90},{4,2,90},{6,4,0} };
			for (const FVector& Link : Links)
			{
				const FVector Base(Link.X*Pitch,Link.Y*Pitch,0);
				const FVector Forward = FRotator(0,Link.Z,0).Vector();
				const FVector Right(-Forward.Y,Forward.X,0);
				for (int32 Side : {-1,1})
				{
					const FVector End = Base + Forward*(Side*205.);
					for (int32 Hand : {-1,1})
					{
						const FVector Post = End + Right*(Hand*245.);
						Put(TEXT("SFramePillar01"),Post+FVector(0,0,150),Link.Z);
						Solid(Post+FVector(0,0,150),Link.Z==0 ? FVector(54,99,300) : FVector(99,54,300));
						Put(TEXT("SFramePillar01"),End+Right*(Hand*150.)+FVector(0,0,328),Link.Z+90.,90.);
						Put(TEXT("ULamp02"),Post-Right*(Hand*69.)+FVector(0,0,270),Link.Z);
					}
					Label(End+Forward*(Side*51.)+FVector(0,0,318),Link.Z+(Side<0 ? 180. : 0.),TEXT("CAUTION     //     PRESSURE SEAL"),14.f,Amber);
					Solid(End+FVector(0,0,328),Link.Z==0 ? FVector(99,600,54) : FVector(600,99,54));
				}
				++Gates;
				Glow(Base+FVector(0,0,260),FLinearColor(1.f,.105f,.022f),1850.f,390.f,false,true);
				for (int32 Side : {-1,1})
				{
					const FVector Rail = Base+Right*(Side*174.)+FVector(0,0,460);
					if (Hardware(Pipes,Rail,Link.Z,410.,false)) { ++PipeRuns; }
					const FVector Wire = Size(TEXT("UWires01"));
					if (Wire.Z<170. && FMath::Min(Wire.X,Wire.Y)<200. && Wire.GetMax()<600.)
					{
						Put(TEXT("UWires01"),Rail+FVector(0,0,92.-Wire.Z*.5),Link.Z+(Wire.Y>Wire.X ? 90. : 0.));
					}
				}
				// The 196 cm cabinet has an integral duct reaching 334 cm.
				if (Hardware(Cabinet,Base+Right*268.,Link.Z-90.,350.,true)) { ++Cabinets; }
				Put(TEXT("UStorage01"),Base-Right*247.+FVector(0,0,105),Link.Z+90.);
				Solid(Base-Right*247.+FVector(0,0,105),FVector(68,68,210));
				Put(TEXT("UVent01"),Base+FVector(0,0,Height-38.),Link.Z);
			}
			for (int32 K=0; K<8; ++K)
			{
				const FVector Hub(Origins[K].X*Pitch,Origins[K].Y*Pitch,0);
				const double Sign = K%2 ? -1. : 1.;
				const FVector Duct = Hub+FVector(408.,Sign*395.,Height-16.);
				Put(TEXT("UBunker_Fan"),Duct,0,0,90.);
				const FVector Rim = Size(TEXT("UBunker_FanFrame"));
				if (Rim.GetMax()<390. && Rim.Y<110.) { Put(TEXT("UBunker_FanFrame"),Duct+FVector(0,0,8.-Rim.Y*.5),0,0,90.); }
				++Vents;
				// A second grille on the machinery wall anchors the maintenance camera.
				if (K==4)
				{
					const FVector Intake = Hub+FVector(838.,480.,196.);
					Put(TEXT("UBunker_Fan"),Intake,90.);
					if (Rim.GetMax()<390. && Rim.Y<110.) { Put(TEXT("UBunker_FanFrame"),Intake,90.); }
					Label(Intake+FVector(-63.,0,145.),180.,TEXT("EXHAUST    /    05"),22.f,Amber);
				}
				if (K==4 || K==6 || K==7) { Ambient(Steam,Duct-FVector(0,0,105),.48f); }
				if (K!=2) { Ambient(Dust,Hub+FVector(-190,170,125),.38f); }
			}
			// Paired curved housings enclose the lab specimens and reactor.
			for (int32 K : {2,6})
			{
				const FVector Hub(Origins[K].X*Pitch,(Origins[K].Y-(K==2 ? .94 : 0.))*Pitch,0);
				for (int32 J=-1; J<=1; ++J)
				{
					const FVector Core = Hub+FVector(168.*J,0,0);
					Put(TEXT("UHoloTube01"),Core+FVector(0,0,75),0);
					Put(TEXT("UHoloCanon"),Core+FVector(0,0,162),90.);
					if (K==6) { Put(TEXT("UHoloTube01"),Core+FVector(0,0,249),180.,180.); }
				}
				const FVector Front = Hub+FVector(0,307,0);
				Label(Front+FVector(0,0,272),90.,K==2 ? TEXT("R-03    /    QUARANTINE") : TEXT("CORE 07    /    OVERLOAD"),19.f,K==2 ? Ice : Amber);
				Glow(Hub+FVector(0,0,195),K==2 ? FLinearColor(.05f,.88f,1.f) : FLinearColor(1.f,.14f,.025f),3100.f,510.f,true);
				if (K==6)
				{
					for (int32 Side : {-1,1})
					{
						Ambient(Steam,Hub+FVector(Side*460.,Side*318.,80.),.42f);
						Put(TEXT("UBunker_Fan"),Hub+FVector(0,Side*302.,112),Side>0 ? 0. : 180.);
					}
				}
			}
			Label(FVector(8*Pitch,6.41*Pitch-34.,400),-90.,TEXT("EVAC 08    /    SEAL LOCKED"),25.f,Amber);
		}

		bool Load()
		{
			const auto& Packs = UPWAssetSettings::Get()->Interiors;
			if (Packs.Num() < 2) { return false; }
			const FString Underground = FPaths::GetPath(FPaths::GetPath(Packs[1].Map.GetLongPackageName()));
			for (const TCHAR* Suffix : {TEXT("B"),TEXT("C"),TEXT("D"),TEXT("E")})
			{
				const FString Name = FString(TEXT("MI_BunkerFloor01"))+Suffix;
				const FString Asset = Underground / TEXT("Materials/Tileable") / (Name+TEXT(".")+Name);
				if (auto* Surface = LoadObject<UMaterialInterface>(nullptr,*Asset)) { Finishes.Add(Surface); }
			}
			if (Finishes.Num()!=4) { UE_LOG(LogTemp, Error, TEXT("Omega5 requires all four bunker finishes")); return false; }
			Pipes = LoadObject<UStaticMesh>(nullptr,TEXT("/Game/PW/Props/SM_PropPipes.SM_PropPipes"));
			Cabinet = LoadObject<UStaticMesh>(nullptr,TEXT("/Game/PW/Props/SM_PropCabinet.SM_PropCabinet"));
			Device = LoadObject<UStaticMesh>(nullptr,TEXT("/Game/PW/Props/SM_PropDevice.SM_PropDevice"));
			for (const TCHAR* Key : Keys)
			{
				const FString Folder = FPaths::GetPath(FPaths::GetPath(Packs[Key[0] == 'S' ? 0 : 1].Map.GetLongPackageName()));
				const FString Base = FString(TEXT("SM_")) + (Key + 1);
				const FString Ref = Folder / TEXT("Meshes") / (Base + TEXT(".") + Base);
				UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Ref);
				if (!Mesh || Mesh->GetStaticMaterials().Num() == 0 || !Mesh->GetBoundingBox().IsValid)
				{
					UE_LOG(LogTemp, Error, TEXT("V5 missing mesh or material slots: %s"), *Ref);
					return false;
				}
				Meshes.Add(FString(Key), Mesh);
				Counts.Add(FString(Key), 0);
				for (int32 Slot = 0; Slot < Mesh->GetStaticMaterials().Num(); ++Slot)
				{
					UMaterialInterface* Mat = Mesh->GetMaterial(Slot);
					if (!Mat || Mat == UMaterial::GetDefaultMaterial(MD_Surface))
					{
						UE_LOG(LogTemp, Warning, TEXT("Omega5 missing/default material %s slot=%d"), *Ref, Slot);
					}
					else
					{
						UE_LOG(LogTemp, Display, TEXT("Omega5 material %s slot=%d %s"), Key, Slot, *Mat->GetPathName());
					}
				}
			}
			return true;
		}

		FBox Bounds(const TCHAR* Key) const { return Meshes.FindChecked(FString(Key))->GetBoundingBox(); }
		FVector Size(const TCHAR* Key) const { return Bounds(Key).GetSize(); }
		void Put(const TCHAR* Key, const FVector& At, double Yaw, double Tilt = 0., double Bank = 0., UMaterialInterface* Finish = nullptr)
		{
			// Keep the native material path even for packs without instanced shader permutations.
			const FQuat Turn = FRotator(Tilt,Yaw,Bank).Quaternion();
			auto* Part = Node<UStaticMeshComponent>(At - Turn.RotateVector(Bounds(Key).GetCenter()));
			Part->SetRelativeRotation(Turn);
			Part->SetStaticMesh(Meshes.FindChecked(FString(Key)));
			if (Finish) { Part->SetMaterial(0,Finish); }
			Part->SetCanEverAffectNavigation(false);
			Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Part->RegisterComponent();
			if (!Part->IsRegistered())
			{
				UE_LOG(LogTemp, Error, TEXT("Omega5 component registration failed %s"), Key);
				return;
			}
			++Counts.FindChecked(FString(Key));
			++Instances;
		}

		void Solid(const FVector& Where, const FVector& Span)
		{
			auto* Box = Node<UBoxComponent>(Where);
			Box->InitBoxExtent(Span * .5);
			Box->SetCollisionProfileName(TEXT("BlockAll"));
			Box->SetGenerateOverlapEvents(false);
			Box->RegisterComponent();
		}

		void Glow(const FVector& Where, const FLinearColor& Tint, float Power, float Range, bool Shadow, bool Alarm = false)
		{
			auto* Light = Node<UPointLightComponent>(Where);
			Light->SetLightColor(Tint);
			Light->SetSourceRadius(32.f);
			Light->SetIntensity(Power);
			if (Alarm)
			{
				FTimerHandle Pulse;
				Host->GetWorldTimerManager().SetTimer(Pulse, FTimerDelegate::CreateWeakLambda(Light,[Light,Power]()
				{
					const float Phase = Light->GetWorld()->GetTimeSeconds()*2.7f;
					Light->SetIntensity(Power*(.7f+.3f*FMath::Sin(Phase)));
				}),.08f,true);
			}
			Light->SetAttenuationRadius(Range);
			Light->SetCastShadows(Shadow);
			Light->RegisterComponent();
			++Lamps;
		}

		// Lay four native panels per occupied bay. Skip unused space outside the walls.
		bool Deck(bool Top)
		{
			const TCHAR* Key = TEXT("UBunker_Floor01");
			const FVector D = Size(Key);
			if (D.X < 75. || D.Y < 75. || D.Z > FMath::Max(D.X,D.Y)) { return false; }
			const double Z = Top ? Height + D.Z*.5 : -D.Z*.5;
			if (FMath::Abs(2.*D.X-Pitch)>.1 || FMath::Abs(2.*D.Y-Pitch)>.1) { return false; }
			for (const FTile& Tile : Tiles)
			{
				for (int32 Corner = 0; Corner < 4; ++Corner)
				{
					const int32 I = 2*Tile.X + (Corner%2);
					const int32 J = 2*Tile.Y + (Corner/2);
					const FVector At((I-.5)*D.X,(J-.5)*D.Y,Z);
					const bool Service = Tile.Zone==4 || Tile.Zone==6;
					const int32 Index = Top ? 2 : (Service ? 1 : 0);
					Put(Key,At,Top ? 90. : 0.,0.,Top ? 180. : 0.,Finishes[Index]);
					++Panels;
				}
			}
			Solid(FVector(6.*Pitch,0,Top ? Height+15. : -15.), FVector(15.*Pitch,13.*Pitch,30.));
			return true;
		}
		bool Shell()
		{
			const TCHAR* Basic = TEXT("SWall01");
			const FVector D = Size(Basic);
			const double Width = FMath::Max(D.X,D.Y);
			if (Width < 70. || Width > 1100. || D.Z < 120. || D.Z > 1500.) { return false; }
			const int32 Columns = FMath::Max(1,FMath::RoundToInt(520./Width));
			Pitch = Columns * Width;
			const int32 Rows = FMath::Max(1,FMath::CeilToInt(350./D.Z));
			Height = Rows*D.Z;
			if (!Deck(false) || !Deck(true)) { return false; }
			int32 Serial = 0;
			for (const FEdge& E : Edges)
			{
				const FVector Out = FRotator(0,90.*E.Face,0).Vector();
				const FVector Along(-Out.Y,Out.X,0.);
				const FVector Mid = FVector(E.X*Pitch,E.Y*Pitch,0) + Out * (.5*Pitch);
				const TCHAR* Choice = WallTypes[(E.Zone*3+Serial++) % UE_ARRAY_COUNT(WallTypes)];
				if ((E.Zone == 4 || E.Zone == 6) && Serial%3==0) { Choice = TEXT("UBunker_Wall_Straight01"); }
				const FVector Alt = Size(Choice);
				if (FMath::Abs(FMath::Max(Alt.X,Alt.Y)-Width) > 1. || FMath::Abs(Alt.Z-D.Z) > 1.) { Choice = Basic; }
				const FVector A = Size(Choice);
				const double Yaw = E.Face*90. + (A.Y >= A.X ? 180. : 90.);
				const double Depth = FMath::Min(A.X,A.Y);
				for (int32 I = 0; I < Columns; ++I)
				{
					for (int32 J = 0; J < Rows; ++J)
					{
						const FVector Where = Mid + Along*((I+.5)*Width-Pitch*.5) + FVector(0,0,(J+.5)*D.Z);
						if (J > 0)
						{
							Put(Basic, Where + Out * (.5*FMath::Min(D.X,D.Y)), E.Face*90.+90.);
							continue;
						}
						Put(Choice, Where + Out * (.5*Depth), Yaw);
						if (Depth < 2.) { Put(Choice, Where + Out * (Depth+1.), Yaw+180.); }
					}
				}
				Solid(Mid+Out*5.+FVector(0,0,Height*.5), E.Face%2 ? FVector(Pitch,10,Height) : FVector(10,Pitch,Height));
				if (Serial % 3 != 0)
				{
					const TCHAR* Plate = TEXT("SPanelDecal01");
					const FVector PlateSize = Size(Plate);
					if (PlateSize.Z < 1. && PlateSize.GetMax() < Pitch*.84)
					{
						Put(Plate,Mid+FVector(0,0,155.)-Out*1.5,E.Face*90.,90.);
					}
				}
			}
			// The service ribs and equipment are fitted once all casework is in place.
			return true;
		}

		void Dress()
		{
			TArray<FBox> Occupied;
			for (const FProp& P : Props)
			{
				const FVector Raw = Size(P.Key);
				const FVector D = FMath::Abs(P.Yaw)==90. ? FVector(Raw.Y,Raw.X,Raw.Z) : Raw;
				const FVector At(P.X*Pitch,P.Y*Pitch,D.Z*.5);
				bool Fits = D.Z < Height && D.GetMax() < 1.65*Pitch;
				const FBox Footprint = FBox::BuildAABB(At,D*.5 + FVector(2.));
				for (const FBox& Taken : Occupied)
				{
					if (Footprint.Intersect(Taken)) { Fits = false; break; }
				}
				for (const FEdge& Edge : Edges)
				{
					const FVector Out = FRotator(0,90.*Edge.Face,0).Vector();
					const FVector Centre = FVector(Edge.X*Pitch,Edge.Y*Pitch,Height*.5) + Out*(Pitch*.5);
					const FVector Extent = Edge.Face%2 ? FVector(Pitch*.5,2.,Height*.5) : FVector(2.,Pitch*.5,Height*.5);
					if (Footprint.Intersect(FBox::BuildAABB(Centre,Extent))) { Fits = false; break; }
				}
				for (const FMove& M : Moves)
				{
					FBox Path(ForceInit);
					Path += FVector(M.X*Pitch,M.Y*Pitch,M.Z);
					Path += FVector(M.EX*Pitch,M.EY*Pitch,M.EZ);
					if (Footprint.Intersect(Path.ExpandBy(25.))) { Fits = false; break; }
				}
				if (!Fits)
				{
					UE_LOG(LogTemp, Display, TEXT("V5 clearance omitted %s in %d"), P.Key, P.Zone+1);
					++Omitted;
					continue;
				}
				Occupied.Add(Footprint);
				Put(P.Key,At,P.Yaw);
				if (FCString::Strcmp(P.Key,TEXT("UDesk01"))==0 || FCString::Strcmp(P.Key,TEXT("STable01"))==0)
				{
					const FVector Bench(At.X,At.Y,D.Z);
					const FVector Across = FRotator(0,P.Yaw,0).Vector();
					Put(TEXT("UHoloCanon"),Bench+Across*42.+FVector(0,0,12),P.Yaw);
					if (Hardware(Device,Bench-Across*36.,P.Yaw,100.,true)) { ++Devices; }
				}
				if (FCString::Strcmp(P.Key,TEXT("UStorage01"))==0)
				{
					const FVector Door = Size(TEXT("UStorage01_Door"));
					if (Door.Z<=211. && Door.X<80. && Door.Y<80.)
					{
						const FVector Facing = FRotator(0,P.Yaw,0).Vector();
						Put(TEXT("UStorage01_Door"),At+Facing*(35.+Door.X*.5),P.Yaw);
					}
				}
				if (D.GetMin()>5.) { Solid(At,D*.93); }
			}
		}

		void Illuminate()
		{
			const FLinearColor Hue[] = {
				{1.f,.48f,.17f},{.26f,.68f,1.f},{.11f,1.f,.82f},{.78f,.15f,1.f},
				{1.f,.31f,.08f},{.2f,.51f,1.f},{1.f,.17f,.028f},{1.f,.05f,.03f}
			};
			for (const FTile& T : Tiles)
			{
				const FVector Ceiling(T.X*Pitch,T.Y*Pitch,Height);
				const bool Focus = T.X==Origins[T.Zone].X && T.Y==Origins[T.Zone].Y;
				const bool Cool = (T.X+T.Y)%2 == 0;
				const TCHAR* Fixture = T.Zone>=4 ? (Cool ? TEXT("ULamp01") : TEXT("ULamp02")) : TEXT("SLight02");
				const FVector D = Size(Fixture);
				if (D.Z < Height*.31 && D.GetMax() < Pitch) { Put(Fixture,Ceiling-FVector(0,0,D.Z*.5),T.Zone%2*90.); }
				const FLinearColor Tint = Cool ? FLinearColor(.75f,.87f,1.f) : FLinearColor::LerpUsingHSV(Hue[T.Zone],FLinearColor::White,.70f);
				Glow(Ceiling-FVector(0,0,Height*.48), Tint, Focus ? 5900.f : (Cool ? 4100.f : 3400.f), float(Pitch*1.45), Focus);
				if (Focus)
				{
					const FVector Accent(T.X*Pitch,T.Y*Pitch,85.);
					Glow(Accent + FVector(0,.44*Pitch,0),Hue[T.Zone],1250.f,float(Pitch*.87),false);
					Glow(Accent - FVector(0,.44*Pitch,0),Hue[T.Zone],1250.f,float(Pitch*.87),false);
				}
			}
			for (int32 K=0; K<8; ++K)
			{
				const FEdge* Nearest = nullptr;
				double Best = 1.e12;
				for (const FEdge& E : Edges)
				{
					if (E.Zone != K) { continue; }
					const double Score = FMath::Square(double(E.X-Origins[K].X))+FMath::Square(double(E.Y-Origins[K].Y))+(E.Face==0 ? 0. : .3);
					if (Score < Best) { Nearest=&E; Best=Score; }
				}
				if (!Nearest) { continue; }
				const FVector Normal = FRotator(0,90.*Nearest->Face,0).Vector();
				const FVector At = FVector(Nearest->X*Pitch,Nearest->Y*Pitch,Height*.71)+Normal*(Pitch*.5-6.);
				auto* Sign = Node<UTextRenderComponent>(At);
				Sign->SetRelativeRotation((-Normal).Rotation());
				Sign->SetHorizontalAlignment(EHTA_Center);
				Sign->SetWorldSize(float(FMath::Min(Pitch/17.,32.)));
				Sign->SetTextRenderColor(FColor(255,205,142));
				Sign->SetText(FText::FromString(FString::Printf(TEXT("%02d   /   %s"),K+1,Titles[K])));
				Sign->RegisterComponent();
			}
		}
	};
}


void APWFractureMode::StartModularOmega()
{
	using namespace PWOmegaFour;
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	ACharacter* Hero = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
	AActor* Host = GetWorld()->SpawnActor<AActor>();
	if (!Host || !Hero || !APWPlayerState::IsAjaxPreview() || !Hero->GetMesh() || !Hero->GetMesh()->GetSkeletalMeshAsset()
		|| Hero->GetMesh()->GetSkeletalMeshAsset() != UPWAssetSettings::Get()->PreviewHero.LoadSynchronous())
	{
		UE_LOG(LogTemp, Error, TEXT("V5 Ajax preview failed to initialize"));
		FinishOmegaTour();
		return;
	}
	auto* SceneRoot = NewObject<USceneComponent>(Host);
	Host->SetRootComponent(SceneRoot);
	SceneRoot->SetMobility(EComponentMobility::Movable);
	SceneRoot->RegisterComponent();
	FKit Kit(Host);
	if (!Kit.Load() || !Kit.Shell())
	{
		UE_LOG(LogTemp, Error, TEXT("V5 cannot assemble native modules. Check the mesh pack and dimensions."));
		FinishOmegaTour();
		return;
	}
	Kit.Dress();
	Kit.Services();
	Kit.Illuminate();
	const bool bUtilitiesReady = Kit.PipeRuns==22 && Kit.Cabinets==11 && Kit.Devices==11;
	UE_LOG(LogTemp, Display, TEXT("Omega5 V5.1 utilities pipes=%d/22 cabinets=%d/11 devices=%d/11"), Kit.PipeRuns, Kit.Cabinets, Kit.Devices);
	bOmegaFitout = bUtilitiesReady && Kit.Gates==11 && Kit.Panels==720 && Kit.Vents==8 && Kit.Omitted==0 && Kit.Effects==12;
	UE_LOG(LogTemp, Display, TEXT("Omega5 fitout gates=%d panels=%d fans=%d effects=%d finishes=%d"),Kit.Gates,Kit.Panels,Kit.Vents,Kit.Effects,Kit.Finishes.Num());
	if (APostProcessVolume* Look = GetWorld()->SpawnActor<APostProcessVolume>())
	{
		Look->bUnbound = true;
		FPostProcessSettings& Grade = Look->Settings;
		Grade.bOverride_AutoExposureMinBrightness = Grade.bOverride_AutoExposureMaxBrightness = true;
		Grade.AutoExposureMinBrightness = Grade.AutoExposureMaxBrightness = .44f;
		Grade.bOverride_BloomIntensity = true;
		Grade.BloomIntensity = .24f;
	}
	int32 FirstKit = 0;
	int32 SecondKit = 0;
	for (const auto& Pair : Kit.Counts)
	{
		const int32 Count = Pair.Value;
		if (Pair.Key.StartsWith(TEXT("S"))) { FirstKit += Count; } else { SecondKit += Count; }
		UE_LOG(LogTemp, Display, TEXT("V5 module %s count=%d size=%s"), *Pair.Key, Count, *Kit.Size(*Pair.Key).ToString());
	}
	if (!FirstKit || !SecondKit) { FinishOmegaTour(); return; }
	for (const FMove& M : Moves)
	{
		BlacksiteFrom.Add(FVector(M.X*Kit.Pitch,M.Y*Kit.Pitch,M.Z));
		BlacksiteTo.Add(FVector(M.EX*Kit.Pitch,M.EY*Kit.Pitch,M.EZ));
		BlacksiteAim.Add(FVector(M.TX*Kit.Pitch,M.TY*Kit.Pitch,M.TZ));
	}
	ModularPitch = Kit.Pitch;
	BlacksiteEntry = FVector(-Kit.Pitch,0,115);
	RecallBlacksite();
	bZoneReady = true;
	UE_LOG(LogTemp, Display, TEXT("Blacksite V5 assembled pitch=%.1f height=%.1f SciFi=%d Underground=%d lamps=%d omitted=%d shots=%d"), Kit.Pitch, Kit.Height, FirstKit, SecondKit, Kit.Lamps, Kit.Omitted, BlacksiteFrom.Num());
	if (FParse::Param(FCommandLine::Get(), TEXT("PWRecordOmega"))) { StartOmegaTour(); return; }
	ShowMessage(TEXT("BLACKSITE OMEGA    /    01   SECURITY     |     Home: entrance"),FLinearColor(1.f,.58f,.21f),6.f);
	LastRoom = 0;
	GetWorldTimerManager().SetTimer(FractureTimer,this,&APWFractureMode::TrackModularOmega,.08f,true);
}

void APWFractureMode::TrackModularOmega()
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !PC->GetPawn()) { return; }
	const FVector Here = PC->GetPawn()->GetActorLocation();
	if (PC->IsInputKeyDown(EKeys::Home) || Here.Z < -200.) { RecallBlacksite(); return; }
	for (const auto& T : PWOmegaFour::Tiles)
	{
		if (T.X==FMath::RoundToInt(Here.X/ModularPitch) && T.Y==FMath::RoundToInt(Here.Y/ModularPitch))
		{
			if (T.Zone!=LastRoom)
			{
				LastRoom=T.Zone;
				ShowMessage(FString::Printf(TEXT("%02d    /    %s"), T.Zone+1, PWOmegaFour::Titles[T.Zone]), FLinearColor(.47f,.85f,1.f), 2.2f);
			}
			break;
		}
	}
}

