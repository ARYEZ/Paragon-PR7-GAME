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
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Engine/LevelStreamingDynamic.h"
#include "Engine/Level.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "UObject/UObjectIterator.h"
#include "AI/PWEnemySpawnGroup.h"
#include "Characters/PWEnemyCharacter.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "Components/BrushComponent.h"
#include "PhysicsEngine/BodySetup.h"
#include "Animation/SkeletalMeshActor.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimSequence.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "TimerManager.h"
#include "GameFramework/PlayerStart.h"
#include "Camera/CameraActor.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/LightComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/PointLight.h"
#include "Engine/StaticMeshActor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/PackageName.h"
#include "Engine/Texture.h"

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
	// Each entry is a six metre link: bay X, bay Y and heading.
	static const FVector Links[] = { {2,0,0},{4,-2,90},{6,-4,0},{10,-4,0},{12,-2,90},{10,0,0},{8,2,90},{6,0,0},{8,-2,90},{4,2,90},{6,4,0} };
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
		// The reactor pack makes the reactor a two-storey chamber: a walkway ring at door level round a pit one storey down.
		bool bDeep = false;
		// The reactor is on its own level below; sector 07 up here is a relay room and the sealed door is a lift.
		bool bLift = false;
		int32 DeepParts = 0;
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

		bool Hardware(UStaticMesh* Mesh, const FVector& At, double Yaw, double Limit, bool OnFloor, double Scale = 1.)
		{
			if (!Mesh) { ++Omitted; return false; }
			const FBox Native = Mesh->GetBoundingBox();
			const FBox Box(Native.Min*Scale,Native.Max*Scale);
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
			Part->SetRelativeScale3D(FVector(Scale));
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
				if (!bBare)
				{
					if (Hardware(Cabinet,Base+Right*268.,Link.Z-90.,350.,true)) { ++Cabinets; }
					Put(TEXT("UStorage01"),Base-Right*247.+FVector(0,0,105),Link.Z+90.);
					Solid(Base-Right*247.+FVector(0,0,105),FVector(68,68,210));
				}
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
				for (int32 J=-1; J<=1 && !bBare; ++J)
				{
					const FVector Core = Hub+FVector(168.*J,0,0);
					Put(TEXT("UHoloTube01"),Core+FVector(0,0,75),0);
					Put(TEXT("UHoloCanon"),Core+FVector(0,0,162),90.);
					if (K==6) { Put(TEXT("UHoloTube01"),Core+FVector(0,0,249),180.,180.); }
				}
				const FVector Front = Hub+FVector(0,307,0);
				const TCHAR* Notice = K==2 ? TEXT("R-03    /    QUARANTINE") : TEXT("CORE 07    /    OVERLOAD");
				// Free-standing lettering reads mirrored from the far side. With the V6 layer it hangs on a wall bay instead.
				if (bSix) { Label(K==2 ? WallAt(5,-3,1,0,330)-FVector(0,6,0) : WallAt(7,1,1,0,330)-FVector(0,6,0),-90.,Notice,19.f,K==2 ? Ice : Amber); }
				else { Label(Front+FVector(0,0,272),90.,Notice,19.f,K==2 ? Ice : Amber); }
				Glow(Hub+FVector(0,0,195),bSix ? FLinearColor(1.f,.31f,.08f) : (K==2 ? FLinearColor(.05f,.88f,1.f) : FLinearColor(1.f,.14f,.025f)),3100.f,510.f,true);
				if (K==6 && !bBare)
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
			// Owner review of V6: the rooms were too bright. Halved at the first review, then a further quarter off at the second.
			if (bSix) { Power *= .375f; }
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
					const double DX = At.X-8.*Pitch, DY = At.Y;
					if (bDeep && !Top && FMath::Abs(DX) < 1.5*Pitch && FMath::Abs(DY) < 1.5*Pitch)
					{
						// The pit floor lies under the whole room. At door level only the ring stays, less the bays the stairs come down through.
						Put(Key,At-FVector(0,0,Height),0.,0.,0.,Finishes[1]);
						const bool Hole = FMath::Abs(DX) < Pitch && FMath::Abs(DY) < Pitch;
						const bool Stair = (DY < -Pitch && DX > .5*Pitch) || (DX > Pitch && DY < -.5*Pitch);
						if (Hole || Stair) { continue; }
						Put(Key,FVector(At.X,At.Y,-1.5*D.Z),90.,0.,180.,Finishes[2]);
						Solid(FVector(At.X,At.Y,-15.),FVector(D.X,D.Y,30.));
					}
					Put(Key,At,Top ? 90. : 0.,0.,Top ? 180. : 0.,Finishes[Index]);
					++Panels;
				}
			}
			if (bDeep && !Top)
			{
				// The one floor slab is cut round the reactor room; the ring has its own boxes and the pit its own floor.
				Solid(FVector(2.5*Pitch,0,-15.), FVector(8.*Pitch,13.*Pitch,30.));
				Solid(FVector(11.5*Pitch,0,-15.), FVector(4.*Pitch,13.*Pitch,30.));
				Solid(FVector(8.*Pitch,-4.*Pitch,-15.), FVector(3.*Pitch,5.*Pitch,30.));
				Solid(FVector(8.*Pitch,4.*Pitch,-15.), FVector(3.*Pitch,5.*Pitch,30.));
				Solid(FVector(8.*Pitch,0,-Height-15.), FVector(3.*Pitch,3.*Pitch,30.));
				return true;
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
				if ((E.Zone == 4 || (E.Zone == 6 && !bSix)) && Serial%3==0) { Choice = TEXT("UBunker_Wall_Straight01"); }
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
			if (bDeep)
			{
				// The pit's own storey of wall, all the way round, doors or not.
				for (int32 Face = 0; Face < 4; ++Face)
				{
					const FVector Out = FRotator(0,90.*Face,0).Vector();
					const FVector Along(-Out.Y,Out.X,0.);
					for (int32 Bay = -1; Bay <= 1; ++Bay)
					{
						const FVector Mid = FVector(8.*Pitch,0,-Height) + Out*(1.5*Pitch) + Along*(Bay*Pitch);
						for (int32 I = 0; I < Columns; ++I)
						{
							for (int32 J = 0; J < Rows; ++J)
							{
								Put(Basic, Mid + Along*((I+.5)*Width-Pitch*.5) + FVector(0,0,(J+.5)*D.Z) + Out*(.5*FMath::Min(D.X,D.Y)), Face*90.+90.);
							}
						}
						Solid(Mid+Out*5.+FVector(0,0,Height*.5), Face%2 ? FVector(Pitch,10,Height) : FVector(10,Pitch,Height));
					}
				}
			}
			// The service ribs and equipment are fitted once all casework is in place.
			return true;
		}

		void Dress()
		{
			// A desk top is 80 cm deep. The bench device keeps to about half of it with the V6 layer.
			const double Bench = (bSix && Device) ? FMath::Min(1.,42./FMath::Max(1.,FMath::Max(Device->GetBoundingBox().GetSize().X,Device->GetBoundingBox().GetSize().Y))) : 1.;
			for (const FProp& P : Props)
			{
				// Owner review of V6: nothing stands on the floors. The posts and the sealed door are part of the building and stay.
				if (bBare && FCString::Strcmp(P.Key,TEXT("SFramePillar01")) && FCString::Strcmp(P.Key,TEXT("SPillar01")) && FCString::Strcmp(P.Key,TEXT("UBunkerDoor01"))) { ++SixBare; continue; }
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
				// A bunk stood in the containment door to the reactor and a shelf in the evacuation corridor. The V6 layer keeps both ways open.
				if (bSix && Fits)
				{
					bool Blocks = false;
					for (const FVector& Link : Links)
					{
						const FVector Base(Link.X*Pitch,Link.Y*Pitch,0);
						const FVector F = FRotator(0,Link.Z,0).Vector();
						FBox Way(ForceInit);
						Way += Base-F*(1.2*Pitch);
						Way += Base+F*(1.2*Pitch)+FVector(0,0,Height);
						if (Footprint.Intersect(Way.ExpandBy(FVector(60,60,0)))) { Blocks = true; break; }
					}
					if (Blocks) { UE_LOG(LogTemp, Display, TEXT("Omega6 passage kept open: %s not placed at %.0f %.0f"), P.Key, At.X, At.Y); ++SixCleared; continue; }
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
					const FVector Top(At.X,At.Y,D.Z);
					const FVector Across = FRotator(0,P.Yaw,0).Vector();
					Put(TEXT("UHoloCanon"),Top+Across*42.+FVector(0,0,12),P.Yaw);
					if (Hardware(Device,Top-Across*36.,P.Yaw,100.,true,Bench)) { ++Devices; }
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
				// Owner review of V6: the whole site is lit the way Maintenance is, in its warm yellow. Fixtures still follow the sector.
				const int32 Mood = bSix ? 4 : T.Zone;
				const FVector Ceiling(T.X*Pitch,T.Y*Pitch,Height);
				const bool Focus = T.X==Origins[T.Zone].X && T.Y==Origins[T.Zone].Y;
				const bool Cool = (T.X+T.Y)%2 == 0;
				const TCHAR* Fixture = Mood>=4 ? (Cool ? TEXT("ULamp01") : TEXT("ULamp02")) : TEXT("SLight02");
				const FVector D = Size(Fixture);
				if (D.Z < Height*.31 && D.GetMax() < Pitch) { Put(Fixture,Ceiling-FVector(0,0,D.Z*.5),T.Zone%2*90.); }
				const FLinearColor Tint = Cool ? FLinearColor(.75f,.87f,1.f) : FLinearColor::LerpUsingHSV(Hue[Mood],FLinearColor::White,.70f);
				Glow(Ceiling-FVector(0,0,Height*.48), Tint, Focus ? 5900.f : (Cool ? 4100.f : 3400.f), float(Pitch*1.45), Focus);
				if (Focus)
				{
					const FVector Accent(T.X*Pitch,T.Y*Pitch,85.);
					Glow(Accent + FVector(0,.44*Pitch,0),Hue[Mood],1250.f,float(Pitch*.87),false);
					Glow(Accent - FVector(0,.44*Pitch,0),Hue[Mood],1250.f,float(Pitch*.87),false);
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
				Sign->SetText(FText::FromString(FString::Printf(TEXT("%02d   /   %s"),K+1,(K==6 && bLift) ? TEXT("POWER RELAY") : Titles[K])));
				Sign->RegisterComponent();
			}
		}

		// ---- V6: the full-detail interior layer over the same eight sectors. All of it is optional: without the pack the V5.1 site is built as before.
		bool bSix = false;
		bool bBare = false;
		int32 SixBare = 0;
		int32 SixCore = 0;
		bool bMech = false;
		// One mood: projections glow in the site's warm yellow unless a block asks to keep its own colour (the cells, the grid rods).
		bool bOwnTint = false;
		UStaticMesh* RodMesh = nullptr;
		UMaterialInterface* RodBase = nullptr;
		UTexture* RodMask = nullptr;
		TArray<FBox> Occupied;
		TArray<FBox> Lanes;
		TMap<FString, UStaticMesh*> SixMeshes;
		UStaticMesh* HoloShapes[4] = { nullptr, nullptr, nullptr, nullptr };
		UNiagaraSystem* GridLaser = nullptr;
		UNiagaraSystem* ArcLaser = nullptr;
		int32 SixParts = 0;
		int32 SixHolograms = 0;
		int32 SixLasers = 0;
		int32 SixSkipped = 0;
		int32 SixPlain = 0;
		int32 SixEffects = 0;
		int32 SixCleared = 0;

		FVector Hub(int32 K) const { return FVector(Origins[K].X*Pitch,Origins[K].Y*Pitch,0); }
		static FVector Out(int32 Face) { return FRotator(0,90.*Face,0).Vector(); }
		static FVector In(int32 Face) { return -Out(Face); }
		// A point on the room side of a wall bay. Along runs to the right of someone facing the wall.
		FVector WallAt(int32 X, int32 Y, int32 Face, double Along, double Z) const
		{
			const FVector O = Out(Face);
			return FVector(X*Pitch,Y*Pitch,Z) + O*(Pitch*.5-2.) + FVector(-O.Y,O.X,0)*Along;
		}

		UStaticMesh* Part6(const TCHAR* Name)
		{
			if (UStaticMesh** Known = SixMeshes.Find(Name)) { return *Known; }
			UStaticMesh* Mesh = nullptr;
			const FString Base = FString(TEXT("SM_"))+Name;
			for (const TCHAR* Kit : {TEXT("Sicka_Scifi_Interior2"),TEXT("Sicka_Scifi_Interior")})
			{
				const FString Package = FString(TEXT("/Game/Sicka_EnvPack2"))/Kit/TEXT("Mesh")/Base;
				if (!FPackageName::DoesPackageExist(Package)) { continue; }
				Mesh = LoadObject<UStaticMesh>(nullptr,*(Package+TEXT(".")+Base));
				if (Mesh) { break; }
			}
			if (Mesh)
			{
				// The pieces keep the materials they ship with. A slot that fell back to the engine default is counted.
				for (int32 Slot = 0; Slot < Mesh->GetStaticMaterials().Num(); ++Slot)
				{
					UMaterialInterface* Mat = Mesh->GetMaterial(Slot);
					if (!Mat || Mat == UMaterial::GetDefaultMaterial(MD_Surface)) { ++SixPlain; UE_LOG(LogTemp, Warning, TEXT("Omega6 plain material %s slot=%d"), Name, Slot); }
				}
				const FBox Box = Mesh->GetBoundingBox();
				UE_LOG(LogTemp, Display, TEXT("Omega6 piece %s size=%s low=%s"), Name, *Box.GetSize().ToString(), *Box.Min.ToString());
			}
			SixMeshes.Add(Name,Mesh);
			return Mesh;
		}

		// Decided before the shell is built, because three V5.1 corrections depend on it.
		void Probe6()
		{
			if (FParse::Param(FCommandLine::Get(), TEXT("PWOmegaV51"))) { return; }
			if (!Part6(TEXT("Props3_Monitor2")) || !Part6(TEXT("Props7_ScifiBox1")))
			{
				UE_LOG(LogTemp, Display, TEXT("Omega6 layer left out: the interior kit is not installed"));
				return;
			}
			const TCHAR* Shapes[] = { TEXT("SM_CircleMesh"), TEXT("SM_FillBarMesh"), TEXT("SM_RectangleMesh"), TEXT("SM_SquareMesh") };
			for (int32 I = 0; I < 4; ++I)
			{
				const FString Package = FString(TEXT("/Game/Sicka_EnvPack2/Sicka_Scifi_Interior2/Hologram/Mesh"))/Shapes[I];
				if (FPackageName::DoesPackageExist(Package)) { HoloShapes[I] = LoadObject<UStaticMesh>(nullptr,*(Package+TEXT(".")+Shapes[I])); }
			}
			const TCHAR* Beam = TEXT("/Game/FreeStylizedLaserBeamVFX/VFX/NS_Laser_01");
			const TCHAR* Arc = TEXT("/Game/FreeStylizedLaserBeamVFX/VFX/NS_Laser_02");
			if (FPackageName::DoesPackageExist(Beam)) { GridLaser = LoadObject<UNiagaraSystem>(nullptr,TEXT("/Game/FreeStylizedLaserBeamVFX/VFX/NS_Laser_01.NS_Laser_01")); }
			if (FPackageName::DoesPackageExist(Arc)) { ArcLaser = LoadObject<UNiagaraSystem>(nullptr,TEXT("/Game/FreeStylizedLaserBeamVFX/VFX/NS_Laser_02.NS_Laser_02")); }
			bSix = true;
			bBare = !FParse::Param(FCommandLine::Get(), TEXT("PWOmegaFloorProps"));
			bDeep = bBare && FParse::Param(FCommandLine::Get(), TEXT("PWOmegaPitReactor")) && FPackageName::DoesPackageExist(TEXT("/Game/TheReactor/Meshes/StaticMesh/SM_Reactor_sphere"));
			bLift = !bDeep && !FParse::Param(FCommandLine::Get(), TEXT("PWOmegaNoReactorLevel")) && FPackageName::DoesPackageExist(TEXT("/Game/TheReactor/Maps/TheReactor"));
			RodMesh = LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
			RodMask = LoadObject<UTexture>(nullptr,TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture"));
			bOwnTint = true;
			RodBase = Skin(3,TEXT("MI_Square1"),nullptr);
			bOwnTint = false;
		}

		bool Clear(const FBox& Box) const
		{
			for (const FBox& Taken : Occupied) { if (Box.Intersect(Taken)) { return false; } }
			for (const FBox& Lane : Lanes) { if (Box.Intersect(Lane)) { return false; } }
			return true;
		}

		UStaticMeshComponent* Fit(UStaticMesh* Mesh, const FVector& At, const FQuat& Turn, double Scale)
		{
			auto* Part = Node<UStaticMeshComponent>(At);
			Part->SetRelativeRotation(Turn);
			Part->SetRelativeScale3D(FVector(Scale));
			Part->SetStaticMesh(Mesh);
			for (int32 Slot = 1; Slot < Mesh->GetStaticMaterials().Num(); ++Slot)
			{
				UMaterialInterface* Mat = Mesh->GetMaterial(Slot);
				if (!Mat || Mat == UMaterial::GetDefaultMaterial(MD_Surface)) { Part->SetMaterial(Slot,Mesh->GetMaterial(0)); }
			}
			Part->SetCanEverAffectNavigation(false);
			Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Part->RegisterComponent();
			return Part;
		}

		// Stands a piece on the floor (or on Lift) by its real bounds, wherever its pivot is. A piece that would stand in a lane or in another prop is left out and counted.
		bool Floor(const TCHAR* Name, double X, double Y, double Yaw, double Scale = 1., double Lift = 0., double Tilt = 0.)
		{
			if (bBare) { ++SixBare; return false; }
			UStaticMesh* Mesh = Part6(Name);
			if (!Mesh) { ++SixSkipped; return false; }
			const FQuat Turn = FRotator(Tilt,Yaw,0).Quaternion();
			const FBox Turned = Mesh->GetBoundingBox().TransformBy(FTransform(Turn,FVector::ZeroVector,FVector(Scale)));
			const FVector Centre(X,Y,Lift+Turned.GetExtent().Z);
			const FBox Foot = FBox::BuildAABB(Centre,Turned.GetExtent());
			if (Lift < 1. && !Clear(Foot.ExpandBy(2.)))
			{
				UE_LOG(LogTemp, Warning, TEXT("Omega6 clearance left out %s at %.0f %.0f"), Name, X, Y);
				++SixSkipped;
				return false;
			}
			Fit(Mesh,Centre-Turned.GetCenter(),Turn,Scale);
			if (Lift < 1.) { Occupied.Add(Foot); }
			Solid(Centre,Turned.GetSize()*.94);
			++SixParts;
			return true;
		}

		// Hangs a flat piece on a wall: its top face looks into the room along N.
		bool Mount(const TCHAR* Name, const FVector& Point, const FVector& N, double Scale = 1., double Spin = 0.)
		{
			UStaticMesh* Mesh = Part6(Name);
			if (!Mesh) { ++SixSkipped; return false; }
			FQuat Turn = FRotationMatrix::MakeFromZX(N,FVector::CrossProduct(FVector::UpVector,N)).ToQuat();
			if (Spin != 0.) { Turn = FQuat(N,FMath::DegreesToRadians(Spin))*Turn; }
			const FBox Box = Mesh->GetBoundingBox();
			Fit(Mesh,Point+N*(Box.GetExtent().Z*Scale+1.)-Turn.RotateVector(Box.GetCenter()*Scale),Turn,Scale);
			++SixParts;
			return true;
		}

		// Puts the middle of a piece at a point with any rotation. For runs overhead and pieces fixed to other pieces.
		bool Hang(const TCHAR* Name, const FVector& Centre, const FRotator& Rot, double Scale = 1.)
		{
			UStaticMesh* Mesh = Part6(Name);
			if (!Mesh) { ++SixSkipped; return false; }
			const FQuat Turn = Rot.Quaternion();
			Fit(Mesh,Centre-Turn.RotateVector(Mesh->GetBoundingBox().GetCenter()*Scale),Turn,Scale);
			++SixParts;
			return true;
		}

		UMaterialInterface* Skin(int32 Shape, const TCHAR* Name, const FLinearColor* Tint)
		{
			const TCHAR* Folders[] = { TEXT("Circle"), TEXT("FillBars"), TEXT("Rectangle"), TEXT("Square") };
			const FString Package = FString(TEXT("/Game/Sicka_EnvPack2/Sicka_Scifi_Interior2/Hologram/Materials"))/Folders[Shape]/Name;
			UMaterialInterface* Base = FPackageName::DoesPackageExist(Package) ? LoadObject<UMaterialInterface>(nullptr,*(Package+TEXT(".")+Name)) : nullptr;
			if (!Base || bOwnTint) 
			{
				if (!Base || !Tint) { return Base; }
				UMaterialInstanceDynamic* Own = UMaterialInstanceDynamic::Create(Base,Host);
				Own->SetVectorParameterValue(TEXT("Color"),*Tint);
				return Own;
			}
			// The projections light the rooms as much as the lamps do, so they take the one mood and glow less.
			UMaterialInstanceDynamic* Dyed = UMaterialInstanceDynamic::Create(Base,Host);
			Dyed->SetVectorParameterValue(TEXT("Color"),FLinearColor(1.f,.42f,.1f));
			Dyed->SetScalarParameterValue(TEXT("Emissive Mult"),8.f);
			return Dyed;
		}

		void Projection(int32 Shape, const TCHAR* Name, const FVector& Centre, const FQuat& Turn, double Scale, const FLinearColor* Tint)
		{
			UMaterialInterface* Look = HoloShapes[Shape] ? Skin(Shape,Name,Tint) : nullptr;
			if (!Look) { ++SixSkipped; return; }
			UStaticMeshComponent* Part = Fit(HoloShapes[Shape],Centre,Turn,Scale);
			Part->SetMaterial(0,Look);
			Part->SetCastShadow(false);
			++SixHolograms;
		}

		// A projection that stands in the air and reads the right way round from the side N points to.
		void Holo(int32 Shape, const TCHAR* Name, const FVector& Centre, const FVector& N, double Scale, const FLinearColor* Tint = nullptr)
		{
			Projection(Shape,Name,Centre,FRotationMatrix::MakeFromZX(-N,FVector::CrossProduct(N,FVector::UpVector)).ToQuat(),Scale,Tint);
		}

		// A projection lying flat: on the floor, or overhead.
		void Pad(int32 Shape, const TCHAR* Name, const FVector& Centre, double Scale, const FLinearColor* Tint = nullptr, double Yaw = 0.)
		{
			Projection(Shape,Name,Centre,FRotator(0,Yaw,0).Quaternion(),Scale,Tint);
		}

		// One beam of the laser pack between two points. Light only: nothing to walk into.
		void Beam(UNiagaraSystem* System, const FVector& From, const FVector& To, const FLinearColor& Tint)
		{
			if (!System) { return; }
			auto* FX = Node<UNiagaraComponent>(From);
			FX->SetRelativeRotation((To-From).Rotation());
			FX->SetAsset(System);
			FX->SetAutoActivate(true);
			// The host actor stands at the world origin, so these points are world positions, which is what the pack reads.
			FX->SetVariableVec3(TEXT("User.LaserEnd"),To);
			FX->SetVariableLinearColor(TEXT("User.Color"),Tint);
			FX->SetVariableLinearColor(TEXT("User.Color_01"),Tint);
			FX->SetVariableLinearColor(TEXT("User.Color_02"),Tint);
			FX->RegisterComponent();
			FX->Activate(true);
			if (FX->IsRegistered() && FX->GetAsset() == System) { ++SixLasers; }
		}

		// A steady, solid line of light between two points: a thin rod in the kit's projection material with a plain mask. Light only, nothing to walk into.
		void Rod(const FVector& From, const FVector& To, const FLinearColor& Tint, double Radius, bool bGrid = true)
		{
			if (!RodMesh || !RodBase) { return; }
			UMaterialInstanceDynamic* Look = UMaterialInstanceDynamic::Create(RodBase,Host);
			Look->SetVectorParameterValue(TEXT("Color"),Tint);
			if (RodMask) { Look->SetTextureParameterValue(TEXT("Mask"),RodMask); }
			Look->SetScalarParameterValue(TEXT("Fade Tile"),0.f);
			const FVector Along = To-From;
			auto* Part = Node<UStaticMeshComponent>((From+To)*.5);
			Part->SetRelativeRotation(FRotationMatrix::MakeFromZ(Along).ToQuat());
			Part->SetRelativeScale3D(FVector(Radius/50.,Radius/50.,Along.Size()/100.));
			Part->SetStaticMesh(RodMesh);
			Part->SetMaterial(0,Look);
			Part->SetCastShadow(false);
			Part->SetCanEverAffectNavigation(false);
			Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Part->RegisterComponent();
			if (Part->IsRegistered() && bGrid) { ++SixLasers; }
		}

		// A piece of the mechanic base pack, by its folder under the pack's mesh root. Null when the pack is not installed.
		UStaticMesh* Mech(const TCHAR* Folder, const TCHAR* Name)
		{
			const FString Package = FString(TEXT("/Game/Modular_Scifi_Mechanic_Base/Mesh/SM"))/Folder/Name;
			UStaticMesh* Mesh = FPackageName::DoesPackageExist(Package) ? LoadObject<UStaticMesh>(nullptr,*(Package+TEXT(".")+Name)) : nullptr;
			if (!Mesh) { return nullptr; }
			// One arm of the pack ships with an unassigned slot; Fit() gives such a slot the piece's own first metal. Only a piece with no material at all counts as plain.
			UMaterialInterface* First = Mesh->GetMaterial(0);
			if (!First || First == UMaterial::GetDefaultMaterial(MD_Surface)) { ++SixPlain; UE_LOG(LogTemp, Warning, TEXT("Omega6 plain material %s"), Name); }
			UE_LOG(LogTemp, Display, TEXT("Omega6 core piece %s size=%s"), Name, *Mesh->GetBoundingBox().GetSize().ToString());
			return Mesh;
		}

		// Stands a core piece on a point by its real bounds and gives it a blocking box.
		void Stand(UStaticMesh* Mesh, const FVector& At, double Yaw, double Scale)
		{
			if (!Mesh) { return; }
			const FQuat Turn = FRotator(0,Yaw,0).Quaternion();
			const FBox Turned = Mesh->GetBoundingBox().TransformBy(FTransform(Turn,FVector::ZeroVector,FVector(Scale)));
			const FVector Centre = At+FVector(0,0,Turned.GetExtent().Z);
			Fit(Mesh,Centre-Turned.GetCenter(),Turn,Scale);
			Solid(Centre,Turned.GetSize()*.94);
			++SixCore;
		}

		// The reactor: a ring on the floor, a ring under the ceiling with three arms reaching in, a steady column of light between them, and two generators against the walls.
		void Core()
		{
			UStaticMesh* Low = Mech(TEXT("PROP/PLATFORM"),TEXT("SM_RING_PLATFORM_01"));
			UStaticMesh* High = Mech(TEXT("PROP/PLATFORM"),TEXT("SM_RING_PLATFORM_02"));
			UStaticMesh* Generator = Mech(TEXT("PROP/MACHINE"),TEXT("SM_POWER_GENERATOR_01"));
			if (!Low || !High || !Generator)
			{
				UE_LOG(LogTemp, Display, TEXT("Omega6 reactor core left out: the mechanic base pack is not installed"));
				return;
			}
			bMech = true;
			const FVector C = Hub(6);
			const double S = 1.4;
			const FLinearColor Heat(1.f,.42f,.1f);
			Stand(Low,C,90.,S);
			const double Under = Height-108.;
			{
				const FQuat Turn = FRotator(0,90,0).Quaternion();
				const FBox Box = High->GetBoundingBox();
				Fit(High,C+FVector(0,0,Under+Box.GetExtent().Z*S)-Turn.RotateVector(Box.GetCenter()*S),Turn,S);
				++SixCore;
			}
			// The arms hang from the upper ring as they do in the pack's own platform.
			const TCHAR* Arms[] = { TEXT("SM_MECHA_ARM_01"), TEXT("SM_MECHA_ARM_02"), TEXT("SM_MECHA_ARM_03") };
			const FVector Reach[] = { FVector(97,-139,0), FVector(-39,167,0), FVector(-111,-130,0) };
			const double Turned[] = { 35., -175., -45. };
			for (int32 I = 0; I < 3; ++I)
			{
				if (UStaticMesh* Arm = Mech(TEXT("PROP/MACHINE"),Arms[I]))
				{
					Fit(Arm,C+Reach[I]*S+FVector(0,0,Under-4.),FRotator(0,Turned[I],0).Quaternion(),S);
					++SixCore;
				}
			}
			Rod(C+FVector(0,0,44),C+FVector(0,0,Under+10.),Heat,20.,false);
			Solid(C+FVector(0,0,Height*.5),FVector(70,70,Height));
			for (int32 I = 0; I < 3; ++I) { Pad(0,I==1 ? TEXT("MI_Circle1") : TEXT("MI_Circle4"),C+FVector(0,0,130.+I*125.),I==1 ? 1.7 : 1.25,&Heat); }
			Lamp(C+FVector(150,150,260),Heat,5200.f,950.f);
			Lamp(C+FVector(-150,-150,260),Heat,5200.f,950.f);
			for (int32 Side : {-1,1})
			{
				Stand(Generator,C+FVector(Side*560.,Side*758.,0),Side>0 ? 180. : 0.,1.);
				if (UStaticMesh* Pipe = Mech(TEXT("CABLE_PIPE"),TEXT("SM_PIPE_03")))
				{
					const FQuat Turn = FRotator(0,Side>0 ? 0. : 180.,0).Quaternion();
					Fit(Pipe,FVector(C.X+Side*560.,C.Y+Side*862.,330)-Turn.RotateVector(Pipe->GetBoundingBox().GetCenter()),Turn,1.);
					++SixCore;
				}
			}
			UE_LOG(LogTemp, Display, TEXT("Omega6 reactor core pieces=%d"), SixCore);
		}

		UStaticMesh* Reactor(const TCHAR* Name)
		{
			const FString Package = FString(TEXT("/Game/TheReactor/Meshes/StaticMesh"))/Name;
			UStaticMesh* Mesh = FPackageName::DoesPackageExist(Package) ? LoadObject<UStaticMesh>(nullptr,*(Package+TEXT(".")+Name)) : nullptr;
			if (!Mesh) { ++SixSkipped; UE_LOG(LogTemp, Warning, TEXT("Omega6 reactor piece missing %s"), Name); return nullptr; }
			UMaterialInterface* First = Mesh->GetMaterial(0);
			if (!First || First == UMaterial::GetDefaultMaterial(MD_Surface)) { ++SixPlain; UE_LOG(LogTemp, Warning, TEXT("Omega6 plain material %s"), Name); }
			return Mesh;
		}

		// A reactor-pack piece by its own pivot, the way the pack's scene places them.
		UStaticMeshComponent* Set(const TCHAR* Name, const FVector& At, const FRotator& Rot, const FVector& Scale)
		{
			UStaticMesh* Mesh = Reactor(Name);
			if (!Mesh) { return nullptr; }
			UStaticMeshComponent* Part = Fit(Mesh,At,Rot.Quaternion(),1.);
			Part->SetRelativeScale3D(Scale);
			++DeepParts;
			return Part;
		}

		// A sloping blocking box under a flight of stairs, from the top edge to the bottom edge.
		void Ramp(const FVector& Top, const FVector& Bottom, double Wide)
		{
			const FVector Run = Bottom-Top;
			auto* Box = Node<UBoxComponent>((Top+Bottom)*.5-FVector(0,0,12.));
			Box->SetRelativeRotation(FRotationMatrix::MakeFromXZ(Run,FVector::UpVector).ToQuat());
			Box->InitBoxExtent(FVector(Run.Size()*.5,Wide*.5,12.));
			Box->SetCollisionProfileName(TEXT("BlockAll"));
			Box->SetGenerateOverlapEvents(false);
			Box->RegisterComponent();
		}

		// The two-storey reactor chamber: the core stands in the pit and rises through the ring; two flights come down the north-east corner.
		void Deep()
		{
			const FVector C = Hub(6);
			const double P = Pitch;
			const FVector F = C-FVector(0,0,Height);
			const FLinearColor Heat(1.f,.42f,.1f);
			const FVector One(1.);
			// Core, bottom to top.
			Set(TEXT("SM_Base_Cylinder"),F,FRotator::ZeroRotator,FVector(.65));
			Set(TEXT("SM_Reactor_base"),F+FVector(0,0,130),FRotator::ZeroRotator,One);
			Set(TEXT("SM_Reactor_base_circle_large"),F+FVector(0,0,330),FRotator::ZeroRotator,FVector(.95));
			Set(TEXT("SM_Reactor_up_part"),F+FVector(0,0,330),FRotator::ZeroRotator,FVector(.8));
			Solid(F+FVector(0,0,165),FVector(760,760,330));
			for (int32 I = 0; I < 6; ++I)
			{
				const double A = 30.+60.*I;
				Set(TEXT("SM_Reactor_column"),F+FRotator(0,A,0).Vector()*455.+FVector(0,0,130),FRotator(0,A+90.,0),FVector(.8));
				Solid(F+FRotator(0,A,0).Vector()*500.+FVector(0,0,450),FVector(120,120,640));
			}
			const FVector Heart = C+FVector(0,0,60);
			// The pack's core glows red-white and floods the room; ours burns in the site's warm yellow, gently. Its lettered band is left out.
			if (UStaticMeshComponent* Sphere = Set(TEXT("SM_Reactor_sphere"),Heart,FRotator(0,-70,0),FVector(.27)))
			{
				if (RodBase && Sphere->GetNumMaterials() > 1)
				{
					UMaterialInstanceDynamic* Burn = UMaterialInstanceDynamic::Create(RodBase,Host);
					Burn->SetVectorParameterValue(TEXT("Color"),Heat);
					if (RodMask) { Burn->SetTextureParameterValue(TEXT("Mask"),RodMask); }
					Burn->SetScalarParameterValue(TEXT("Fade Tile"),0.f);
					Burn->SetScalarParameterValue(TEXT("Emissive Mult"),3.f);
					Sphere->SetMaterial(1,Burn);
				}
			}
			Set(TEXT("SM_Reactor_top"),C+FVector(0,0,Height),FRotator::ZeroRotator,FVector(.5));
			Set(TEXT("SM_Reactor_up_part"),C+FVector(0,0,Height-330.),FRotator(0,0,180),FVector(.7));
			Solid(Heart,FVector(380,380,480));
			Rod(F+FVector(0,0,500),C+FVector(0,0,Height-470.),Heat,11.,false);
			Lamp(Heart+FVector(330,330,40),Heat,4200.f,1100.f);
			Lamp(Heart+FVector(-330,-330,40),Heat,4200.f,1100.f);
			for (int32 SX : {-1,1}) { for (int32 SY : {-1,1}) { Lamp(F+FVector(SX*640.,SY*640.,300),Heat,3600.f,900.f); } }
			// Rails along the inner edge of the ring, four bays a side.
			for (int32 Face = 0; Face < 4; ++Face)
			{
				const FVector Out = FRotator(0,90.*Face,0).Vector();
				const FVector Along(-Out.Y,Out.X,0.);
				for (int32 Bay = 0; Bay < 4; ++Bay)
				{
					const FVector At = C+Out*(P-4.)+Along*((Bay-1.5)*.5*P);
					Set(TEXT("SM_BalconySmall"),At,FRotator(0,90.*Face,0),One);
					Solid(At+FVector(0,0,52),Face%2 ? FVector(.5*P,8,104) : FVector(8,.5*P,104));
				}
			}
			// Stairs: east along the north wall down to a corner landing, then south along the east wall to the pit floor.
			const double Rise = .5*Height;
			const double Lift = Rise/250.;
			Set(TEXT("SM_Stair_long"),C+FVector(.5*P,-1.5*P+6.,0),FRotator(0,-90,0),FVector(1,1,Lift));
			Ramp(C+FVector(.5*P,-1.25*P,0),C+FVector(.5*P+355.,-1.25*P,-Rise),.5*P);
			Set(TEXT("SM_Balcony_ground_square"),C+FVector(P,-P,-Rise),FRotator::ZeroRotator,One);
			Solid(C+FVector(1.5*P-(1.5*P-(.5*P+355.))*.5,-1.25*P,-Rise-15.),FVector(1.5*P-(.5*P+355.),.5*P,30.));
			Solid(C+FVector(1.25*P,-1.25*P,-Rise-15.),FVector(.5*P,.5*P,30.));
			Set(TEXT("SM_Stair_long"),C+FVector(1.5*P-6.,-P,-Rise),FRotator::ZeroRotator,FVector(1,1,Lift));
			Ramp(C+FVector(1.25*P,-P,-Rise),C+FVector(1.25*P,-P+355.,-Height),.5*P);
			// Rails where the ring is cut for the stairs.
			Set(TEXT("SM_BalconySmall"),C+FVector(1.25*P,-.5*P+4.,0),FRotator(0,90,0),One);
			Solid(C+FVector(1.25*P,-.5*P+4.,52),FVector(.5*P,8,104));
			// Steam at the foot of the core, from the pack.
			Ambient(TEXT("/Game/TheReactor/Particles/P_Steam_Lit.P_Steam_Lit"),F+FVector(420,-420,20),1.f);
			Ambient(TEXT("/Game/TheReactor/Particles/P_Steam_Lit.P_Steam_Lit"),F+FVector(-420,420,20),1.f);
			UE_LOG(LogTemp, Display, TEXT("Omega6 deep reactor pieces=%d"), DeepParts);
		}

		void Mist(const FVector& At, float Scale)
		{
			const int32 Before = Effects;
			Ambient(TEXT("/Game/InfinityBladeEffects/Effects/FX_Ambient/Steam/P_VentSteam.P_VentSteam"),At,Scale);
			SixEffects += Effects-Before;
			Effects = Before;
		}

		void Lamp(const FVector& Where, const FLinearColor& Tint, float Power, float Range, bool Alarm = false)
		{
			const int32 Before = Lamps;
			// The sector colours of the first pass are gone with the one-mood lighting; only a pulsing alarm keeps its own colour.
			Glow(Where,Alarm ? Tint : FLinearColor(1.f,.31f,.08f),Power,Range,false,Alarm);
			Lamps = Before;
		}

		// A wall workstation: screens, a readout above them and a console in front.
		void Station(int32 X, int32 Y, int32 Face, double Along, const FLinearColor* Tint = nullptr, int32 Style = 0)
		{
			const FVector N = In(Face);
			Mount(Style ? TEXT("Props3_Monitor3") : TEXT("Props3_Monitor5"),WallAt(X,Y,Face,Along,248),N,.8);
			Mount(TEXT("Props3_Monitor4"),WallAt(X,Y,Face,Along-152,248),N,.6);
			Mount(Style ? TEXT("Props3_Monitor6") : TEXT("Props3_Monitor4"),WallAt(X,Y,Face,Along+152,248),N,.6);
			Holo(2,Style ? TEXT("MI_Rectangle3") : TEXT("MI_Rectangle1"),WallAt(X,Y,Face,Along,372)+N*14.,N,1.7,Tint);
			Holo(1,TEXT("MI_FillBars2"),WallAt(X,Y,Face,Along-150,372)+N*14.,N,.9,Tint);
			Holo(1,TEXT("MI_FillBars5"),WallAt(X,Y,Face,Along+150,372)+N*14.,N,.9,Tint);
			const FVector Desk = WallAt(X,Y,Face,Along,0)+N*82.;
			Floor(TEXT("Props5_PlatformStandard"),Desk.X,Desk.Y,Face*90.,1.2);
		}

		// V7 uses the rear wall of each cell and unused wall bays. Leave the floor, doors and lift alone.
		bool Seven(int32& Placed)
		{
			struct FMount
			{
				const TCHAR* Key;
				int32 X, Y, Face;
				double Along, Z, Span, Depth;
				const TCHAR* Caption;
			};
			static const FMount Sites[] = {
				{ TEXT("Clearance"), 0,-1,3,0,166,100,48,TEXT("01   /   IDENTIFY") },
				{ TEXT("Interlock"), 0,1,1,0,166,100,48,TEXT("01   /   INTERLOCK") },
				{ TEXT("Roster"), 3,1,1,0,168,142,18,TEXT("SHIFT 03   /   INTAKE") },
				{ TEXT("Clock"), 3,1,1,135,205,44,14,nullptr },
				{ TEXT("Fingerprint"), 3,-5,2,0,147,62,30,TEXT("BIO ACCESS") },
				{ TEXT("Diagnostic"), 5,-5,0,0,155,118,58,TEXT("TISSUE SCAN") },
				{ TEXT("Spore"), 7,-5,3,0,177,188,156,nullptr },
				{ TEXT("Host"), 8,-5,3,-60,177,222,185,nullptr },
				{ TEXT("Colony"), 9,-5,3,-100,177,264,202,nullptr },
				{ TEXT("ClosedBox"), 13,-4,0,-94,162,116,52,TEXT("A   /   LIVE") },
				{ TEXT("OpenBox"), 13,-4,0,94,162,116,64,TEXT("B   /   ISOLATED") },
				{ TEXT("Vent"), 11,-1,3,0,218,175,35,nullptr },
				{ TEXT("Panel"), 11,1,1,0,162,118,44,TEXT("06   /   DATA LINK") },
				{ TEXT("FirstAid"), 9,4,0,0,155,78,35,TEXT("TRAUMA KIT") },
				{ TEXT("Speaker"), 9,4,0,0,294,61,43,nullptr }
			};

			const auto& Assets = UPWAssetSettings::Get()->OmegaV7Meshes;
			int32 Missing = 0;
			for (const FMount& Site : Sites)
			{
				const auto* Ref = Assets.Find(FName(Site.Key));
				if (!Ref || Ref->IsNull() || !FPackageName::DoesPackageExist(Ref->ToSoftObjectPath().GetLongPackageName()))
				{
					++Missing;
					UE_LOG(LogTemp, Display, TEXT("Omega7 optional mount unavailable: %s"), Site.Key);
					continue;
				}
				UStaticMesh* Mesh = Ref->LoadSynchronous();
				if (!Mesh || !Mesh->GetBoundingBox().IsValid || !Mesh->GetMaterial(0))
				{
					UE_LOG(LogTemp, Warning, TEXT("Omega7 invalid mesh or material: %s"), Site.Key);
					continue;
				}

				// Keep Z upright. Put the thinner horizontal dimension against the wall and
				// fit uniformly in a bounded envelope, accounting for off-centre pivots.
				const FBox Native = Mesh->GetBoundingBox();
				const FVector Size3D = Native.GetSize();
				const double Thin = FMath::Min(Size3D.X,Size3D.Y);
				if (Size3D.ContainsNaN() || Thin < 0.01 || Size3D.Z < 0.01) { continue; }
				const double Scale = FMath::Min(Site.Span/Size3D.GetMax(),Site.Depth/Thin);
				const FVector Normal = In(Site.Face);
				const double Yaw = Normal.Rotation().Yaw;
				const FQuat Turn = FRotator(0,Yaw-(Size3D.Y < Size3D.X ? 90. : 0.),0).Quaternion();
				const FBox Bounds = Native.TransformBy(FTransform(Turn,FVector::ZeroVector,FVector(Scale)));
				const FVector Wall = WallAt(Site.X,Site.Y,Site.Face,Site.Along,Site.Z);
				const FVector Centre = Wall + Normal*(Thin*Scale*.5 + 1.);
				const FBox Foot = FBox::BuildAABB(Centre,Bounds.GetExtent());
				if (Foot.Min.Z < 40. || Foot.Max.Z > Height-5. || !Clear(Foot.ExpandBy(1.)))
				{
					UE_LOG(LogTemp, Warning, TEXT("Omega7 rejected mount %s at %s"), Site.Key,*Centre.ToString());
					continue;
				}
				UStaticMeshComponent* Part = Fit(Mesh,Centre-Bounds.GetCenter(),Turn,Scale);
				if (!Part->IsRegistered() || Part->GetStaticMesh()!=Mesh || Part->GetCollisionEnabled()!=ECollisionEnabled::NoCollision)
				{
					Part->DestroyComponent();
					continue;
				}
				Occupied.Add(Foot);
				++Placed;
				if (Site.Caption)
				{
					Label(Wall+Normal*5.+FVector(0,0,Site.Span*.5+18.),Yaw,Site.Caption,13.f,FColor(255,205,142));
				}
			}
			const int32 Total = UE_ARRAY_COUNT(Sites);
			UE_LOG(LogTemp, Display, TEXT("Omega7 wall mounts placed=%d/%d missing=%d rejected=%d"), Placed,Total,Missing,Total-Placed-Missing);
			return Placed+Missing==Total;
		}

		void Six()
		{
			if (!bSix) { return; }
			const FLinearColor Green(.03f,.85f,.22f);
			const FLinearColor Red(.9f,.03f,.02f);
			const FLinearColor Amber(.66f,.14f,0.f);
			const FLinearColor Cyan(0.f,.72f,1.f);
			const FLinearColor White(.55f,.8f,1.f);
			const double P = Pitch;
			// Keep the middle of every passage, and the way from it to the middle of both rooms, free of new props.
			for (const FVector& Link : Links)
			{
				const FVector Base(Link.X*P,Link.Y*P,0);
				const FVector F = FRotator(0,Link.Z,0).Vector();
				FBox Lane(ForceInit);
				Lane += Base-F*(2.*P);
				Lane += Base+F*(2.*P)+FVector(0,0,Height);
				Lanes.Add(Lane.ExpandBy(FVector(115,115,0)));
			}

			// 01 Security: a projected clearance gate before the inner door, and a duty station either side of it.
			{
				const FVector C = Hub(0);
				for (int32 Side : {-1,1})
				{
					if (Floor(TEXT("Props4_BoxColumn"),C.X+640,C.Y+Side*238,0,1.2)) { Lamp(C+FVector(640,Side*238,150),Cyan,420.f,260.f); }
				}
				Holo(0,TEXT("MI_Circle5"),C+FVector(640,0,318),FVector(-1,0,0),2.3);
				Pad(3,TEXT("MI_Square4"),C+FVector(640,0,3),1.7,&Green);
				Pad(3,TEXT("MI_Square4"),C+FVector(330,0,3),1.2,&Green);
				Station(1,1,0,0);
				Station(1,-1,0,0,nullptr,1);
				Holo(3,TEXT("MI_Square11"),WallAt(0,1,1,0,300)+In(1)*14.,In(1),1.9);
			}
			// 02 Intake: cargo set down in the corners, processing stations on the side walls, a scan ring over the crossing.
			{
				const FVector C = Hub(1);
				if (Floor(TEXT("Props7_ScifiBox1"),C.X-320,C.Y+400,90)) { Floor(TEXT("Props7_ScifiBox2"),C.X-320,C.Y+400,84,.8,101); }
				Floor(TEXT("Props7_ScifiBox4"),C.X-710,C.Y+330,0);
				Floor(TEXT("Props7_ScifiBox3"),C.X-310,C.Y-400,90);
				Floor(TEXT("Props7_ScifiBox2"),C.X+360,C.Y-330,0);
				Floor(TEXT("Props4_CylinderColumn"),C.X-800,C.Y+560,0,1.2);
				Floor(TEXT("Props4_CylinderColumn"),C.X-715,C.Y+650,40,1.2);
				Station(3,-1,2,0,&Amber);
				Station(5,-1,0,0,&Amber,1);
				Pad(0,TEXT("MI_Circle7"),C+FVector(0,0,452),3.2);
				Pad(0,TEXT("MI_Circle2"),C+FVector(0,0,4),2.4);
				Lamp(C+FVector(0,0,400),Cyan,900.f,520.f);
				Holo(3,TEXT("MI_Square14"),WallAt(3,1,1,0,300)+In(1)*14.,In(1),1.9,&Amber);
				Mount(TEXT("Props1_VentDoorLong"),WallAt(5,1,1,0,470),In(1),1.3);
			}
			// 03 Research: instruments in the free corners, specimen readouts in front of the housing, quarantine warnings in the alcove.
			{
				const FVector C = Hub(2);
				Floor(TEXT("ConnectorDevice"),C.X-770,C.Y+846,180);
				Floor(TEXT("ConnectorDevice"),C.X+770,C.Y+846,180);
				const FVector Glass(C.X,C.Y-.94*P+332.,0);
				for (int32 I = 0; I < 3 && !bBare; ++I)
				{
					const TCHAR* Bars[] = { TEXT("MI_FillBars1"), TEXT("MI_FillBars3"), TEXT("MI_FillBars6") };
					Holo(1,Bars[I],Glass+FVector(-262+I*36,0,205),FVector(0,1,0),1.2);
				}
				if (!bBare)
				{
					Holo(2,TEXT("MI_Rectangle2"),Glass+FVector(232,0,212),FVector(0,1,0),1.5);
					Holo(0,TEXT("MI_Circle4"),Glass+FVector(0,0,405),FVector(0,1,0),1.3);
					Pad(0,TEXT("MI_Circle2"),Glass+FVector(0,110,3),2.6,&Red);
				}
				Holo(3,TEXT("MI_Square10"),WallAt(3,-6,2,0,300)+In(2)*14.,In(2),2.,&Red);
				Holo(3,TEXT("MI_Square10"),WallAt(4,-6,0,0,300)+In(0)*14.,In(0),2.,&Red);
				Mount(TEXT("Props3_Monitor1"),WallAt(3,-6,3,0,265),In(3),.8);
				Mount(TEXT("Props3_Monitor2"),WallAt(4,-6,3,0,265),In(3),.8);
				Station(3,-4,2,60);
				Lamp(Glass+FVector(0,120,60),Red,520.f,420.f);
			}
			// 04 Containment: three cells behind light grids, each with a header panel, a warning on the floor and steam that catches the beams.
			{
				bOwnTint = true;
				const FVector C = Hub(3);
				const double Front = C.Y-456.;
				const double Edge[4] = { C.X-890., C.X-354., C.X+216., C.X+786. };
				for (int32 Cell = 0; Cell < 3; ++Cell)
				{
					const double A = Edge[Cell]+(Cell ? 30. : 0.);
					const double B = Edge[Cell+1]-30.;
					const double Mid = (A+B)*.5;
					// Owner review of V6: the pack's beams flicker and streak. The grid is steady solid lines instead, five across and two upright.
					for (int32 Row = 0; Row < 5; ++Row) { Rod(FVector(A,Front,46.+Row*56.),FVector(B,Front,46.+Row*56.),Red,1.5); }
					for (int32 Post = 1; Post <= 2; ++Post) { Rod(FVector(A+(B-A)*Post/3.,Front,2),FVector(A+(B-A)*Post/3.,Front,298),Red,1.5); }
					Hang(TEXT("Props3_Rims"),FVector(Mid,Front,426),FRotator::ZeroRotator,2.);
					Label(FVector(Mid,Front+9.,426),90.,*FString::Printf(TEXT("CELL 0%d    /    SEALED"),Cell+1),17.f,FColor(255,70,48));
					Pad(0,TEXT("MI_Circle8"),FVector(Mid,Front+190.,3),1.7,&Red);
					Lamp(FVector(Mid,Front-230.,215),Red,760.f,380.f);
					Mist(FVector(Mid-120.+Cell*90.,Front+34.,12),.3f);
				}
				Station(7,-3,2,0,&Red);
				Station(9,-3,0,0,&Red,1);
				Holo(3,TEXT("MI_Square10"),WallAt(7,-3,1,0,310)+In(1)*14.,In(1),2.,&Red);
				Holo(3,TEXT("MI_Square10"),WallAt(9,-3,1,0,310)+In(1)*14.,In(1),2.,&Red);
			}
			bOwnTint = false;
			// 05 Maintenance: service runs along the walls and overhead, machinery against the walls, a work light.
			{
				const FVector C = Hub(4);
				Hang(TEXT("Cables_Packed"),FVector(C.X-430,C.Y-1500+44,505),FRotator(0,90,0));
				Hang(TEXT("Cables_Packed"),FVector(C.X+430,C.Y-1500+44,505),FRotator(0,90,0));
				Hang(TEXT("Cables_Three"),FVector(C.X,C.Y-1500+30,430),FRotator(0,90,0),1.2);
				Hang(TEXT("Cables_Packed2"),FVector(C.X+900-52,C.Y-900,515),FRotator::ZeroRotator);
				Hang(TEXT("Cables_Packed2"),FVector(C.X+900-52,C.Y-250,515),FRotator::ZeroRotator);
				Hang(TEXT("CableChaos"),FVector(C.X-300,C.Y,548),FRotator::ZeroRotator);
				Hang(TEXT("CableChaos"),FVector(C.X+120,C.Y+310,548),FRotator(0,90,0));
				Floor(TEXT("ConnectorDevice"),C.X-600,C.Y+850,180);
				Floor(TEXT("ConnectorDevice"),C.X+600,C.Y+850,180);
				Mount(TEXT("Props1_FuseBox"),WallAt(11,-3,2,-110,172),In(2));
				Mount(TEXT("Props1_Keybox"),WallAt(11,-3,2,40,172),In(2));
				Mount(TEXT("Props1_VentMed"),WallAt(11,-3,2,0,345),In(2));
				Mount(TEXT("Props1_FuseBox"),WallAt(11,-5,2,60,172),In(2));
				Mount(TEXT("Props1_VentDoorLong"),WallAt(11,-5,2,0,345),In(2));
				Mount(TEXT("Props1_LightBox"),WallAt(13,-5,0,0,300),In(0));
				if (Floor(TEXT("Props2_LightStand"),C.X+450,C.Y-450,135)) { Lamp(C+FVector(380,-380,170),FLinearColor(1.f,.62f,.3f),2300.f,620.f); }
				for (int32 Stack = 0; Stack < 2; ++Stack)
				{
					for (int32 Step = 0; Step < 4; ++Step) { Floor(TEXT("Props5_CanisterPipeStraight"),C.X+850,C.Y+840-Stack*52,0,2.,Step*100.); }
				}
				Station(12,-6,3,0,&Amber);
			}
			// 06 Observation: a clean surveillance station at the far end, with the containment feed projected over the emitter.
			{
				const FVector C = Hub(5);
				Mount(TEXT("Props3_Monitor2"),WallAt(13,0,0,0,335),In(0),1.5);
				for (int32 I = -1; I <= 1; ++I) { Mount(TEXT("Props3_Monitor4"),WallAt(13,0,0,I*128.,170),In(0),.8); }
				Mount(TEXT("Props3_Monitor7"),WallAt(13,0,1,0,265),In(1),.8);
				Mount(TEXT("Props3_Monitor7"),WallAt(13,0,3,0,265),In(3),.8);
				Holo(1,TEXT("MI_FillBars4"),WallAt(13,0,1,-120,265)+In(1)*14.,In(1),1.2);
				Holo(1,TEXT("MI_FillBars8"),WallAt(13,0,3,120,265)+In(3)*14.,In(3),1.2);
				Floor(TEXT("Props5_PlatformStandard"),C.X+760,C.Y-150,0,1.2);
				Floor(TEXT("Props5_PlatformStandard"),C.X+760,C.Y+150,0,1.2);
				if (!bBare)
				{
					Holo(0,TEXT("MI_Circle6"),C+FVector(600,0,262),FVector(-1,0,0),2.5);
					Pad(0,TEXT("MI_Circle9"),C+FVector(600,0,40),1.5);
				}
				Lamp(C+FVector(600,0,500),White,2400.f,560.f);
				Station(11,-1,2,0);
				Station(11,1,2,0,nullptr,1);
			}
			// 07 Reactor: owner review of V6 found the first version overdone and not like a reactor. Conduits overhead, three wall projections, and the core.
			{
				const FVector C = Hub(6);
				for (int32 SX : {-1,1})
				{
					for (int32 SY : {-1,1})
					{
						const double Yaw = FMath::RadiansToDegrees(FMath::Atan2(SY*530.,SX*600.))-90.;
						Hang(TEXT("Cables_Packed"),C+FVector(SX*550.,SY*585.,562),FRotator(0,Yaw,0));
					}
				}
				Holo(2,TEXT("MI_Rectangle5"),WallAt(7,-1,3,0,305)+In(3)*14.,In(3),2.2);
				Holo(2,TEXT("MI_Rectangle5"),WallAt(9,1,1,0,305)+In(1)*14.,In(1),2.2);
				Holo(3,TEXT("MI_Square2"),WallAt(7,-1,2,0,305)+In(2)*14.,In(2),1.9);
				if (bDeep) { Deep(); } else { Core(); }
			}
			// 08 Evacuation: lit markings on the floor from the intake corridor to the sealed door, exit lights overhead.
			{
				const FVector C = Hub(7);
				const FVector Corridor(4*P,2*P,0);
				for (int32 I = 0; I < 5; ++I) { Pad(3,TEXT("MI_Square4"),Corridor+FVector(0,-300.+I*300.,3),1.15,&Green,90.); }
				for (int32 I = 1; I < 5; ++I) { Pad(3,TEXT("MI_Square4"),Corridor+FVector(I*300.,1200,3),1.15,&Green); }
				for (int32 I = 0; I < 4; ++I) { Pad(3,TEXT("MI_Square4"),C+FVector(0,300.+I*300.,3),1.15,&Green,90.); }
				for (int32 I = 0; I < 3; ++I) { Lamp(Corridor+FVector(0,I*600.,34),Green,420.f,300.f); }
				Lamp(Corridor+FVector(900,1200,34),Green,420.f,300.f);
				for (int32 Side : {-1,1})
				{
					Holo(1,TEXT("MI_FillBars3"),FVector(C.X+Side*262.,6.41*P-44.,250),FVector(0,-1,0),2.,&Green);
					Holo(1,TEXT("MI_FillBars7"),FVector(C.X+Side*300.,6.41*P-44.,250),FVector(0,-1,0),2.,&Green);
				}
				Holo(2,TEXT("MI_Rectangle4"),FVector(C.X,6.41*P-44.,512),FVector(0,-1,0),2.4,&Green);
				Hang(TEXT("Props1_CanisterLight"),C+FVector(0,450,600-20),FRotator(0,0,180));
				Hang(TEXT("Props1_CanisterLight"),C+FVector(0,1050,600-20),FRotator(0,0,180));
				Lamp(C+FVector(0,450,520),Green,1100.f,520.f);
				Lamp(C+FVector(0,1050,520),Green,1100.f,520.f);
				Lamp(FVector(C.X,6.41*P-120.,60),Red,700.f,420.f,true);
				if (bLift)
				{
					Label(FVector(C.X,6.41*P-52.,402),-90.,TEXT("LIFT    /    REACTOR LEVEL"),24.f,FColor(255,166,70));
					Pad(0,TEXT("MI_Circle2"),FVector(C.X,6.41*P-230.,3),2.3);
				}
				Floor(TEXT("Props7_ScifiBox3"),C.X-650,C.Y+300,95);
				Station(7,3,2,0,&Green);
			}
			UE_LOG(LogTemp, Display, TEXT("Omega6 layer pieces=%d holograms=%d lasers=%d mist=%d left_out=%d passages_cleared=%d floor_props_withheld=%d plain_materials=%d grid_laser=%d arc_laser=%d"),
				SixParts, SixHolograms, SixLasers, SixEffects, SixSkipped, SixCleared, SixBare, SixPlain, GridLaser ? 1 : 0, ArcLaser ? 1 : 0);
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
	const bool bLoaded = Kit.Load();
	if (bLoaded) { Kit.Probe6(); }
	if (!bLoaded || !Kit.Shell())
	{
		UE_LOG(LogTemp, Error, TEXT("V5 cannot assemble native modules. Check the mesh pack and dimensions."));
		FinishOmegaTour();
		return;
	}
	Kit.Dress();
	Kit.Services();
	Kit.Illuminate();
	Kit.Six();
	if (Kit.bSix && Kit.bBare && FParse::Param(FCommandLine::Get(), TEXT("PWOmegaV7")))
	{
		bOmegaSeven = Kit.Seven(OmegaSevenParts);
	}
	bOmegaDeep = Kit.bDeep;
	LiftTop = FVector(8.*Kit.Pitch,6.41*Kit.Pitch-230.,100.);
	if (Kit.bLift) { StartReactorLevel(); }
	// The counts are pinned for the default, bare-floor layer. With -PWOmegaFloorProps the floor pieces come back and only the basics are required.
	bOmegaSix = Kit.bSix && Kit.SixSkipped==0 && Kit.SixPlain==0 && (Kit.bBare ? (Kit.SixParts==64 && Kit.SixHolograms==((Kit.bMech && !Kit.bDeep) ? 73 : 70)+(Kit.bLift ? 1 : 0) && Kit.SixLasers==21 && Kit.SixCore==((Kit.bMech && !Kit.bDeep) ? 9 : 0) && (!Kit.bDeep || Kit.DeepParts==33)) : (Kit.SixParts>64 && Kit.SixHolograms>70 && Kit.SixLasers==21));
	// With bare floors there are no cabinets, no bench devices and no housing steam.
	const bool bUtilitiesReady = Kit.PipeRuns==22 && Kit.Cabinets==(Kit.bBare ? 0 : 11) && Kit.Devices==(Kit.bBare ? 0 : 11);
	UE_LOG(LogTemp, Display, TEXT("Omega5 V5.1 utilities pipes=%d/22 cabinets=%d/11 devices=%d/11"), Kit.PipeRuns, Kit.Cabinets, Kit.Devices);
	bOmegaFitout = bUtilitiesReady && Kit.Gates==11 && Kit.Panels==(Kit.bDeep ? 701 : 720) && Kit.Vents==8 && Kit.Omitted==0 && Kit.Effects==(Kit.bBare ? 10 : 12)+(Kit.bDeep ? 2 : 0);
	UE_LOG(LogTemp, Display, TEXT("Omega5 fitout gates=%d panels=%d fans=%d effects=%d finishes=%d"),Kit.Gates,Kit.Panels,Kit.Vents,Kit.Effects,Kit.Finishes.Num());
	if (APostProcessVolume* Look = GetWorld()->SpawnActor<APostProcessVolume>())
	{
		Look->bUnbound = true;
		FPostProcessSettings& Grade = Look->Settings;
		Grade.bOverride_AutoExposureMinBrightness = Grade.bOverride_AutoExposureMaxBrightness = true;
		Grade.AutoExposureMinBrightness = Grade.AutoExposureMaxBrightness = .44f;
		// One more step down for the whole site: -PWOmegaDim=0 gives the earlier brightness back.
		float SiteDim = .45f;
		FParse::Value(FCommandLine::Get(), TEXT("PWOmegaDim="), SiteDim);
		Grade.bOverride_AutoExposureBias = true;
		Grade.AutoExposureBias = -SiteDim;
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
	if (!FParse::Param(FCommandLine::Get(), TEXT("PWOmegaNoVillains"))) { StartOmegaVillains(); }
	GetWorldTimerManager().SetTimer(FractureTimer,this,&APWFractureMode::TrackModularOmega,.08f,true);
}

void APWFractureMode::TrackModularOmega()
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !PC->GetPawn()) { return; }
	const FVector Here = PC->GetPawn()->GetActorLocation();
	const bool bOverPit = bOmegaDeep && FMath::Abs(Here.X-8.*ModularPitch) < 1.5*ModularPitch && FMath::Abs(Here.Y) < 1.5*ModularPitch;
	if (bReactorLevel)
	{
		const FVector Spot = bBelow ? LiftBottom : LiftTop;
		const bool bAtLift = FVector::Dist2D(Here,Spot) < 270. && FMath::Abs(Here.Z-Spot.Z) < 320.;
		const bool bKey = PC->IsInputKeyDown(EKeys::E);
		if (bAtLift)
		{
			const float Now = GetWorld()->GetTimeSeconds();
			if (Now-LiftHintAt > 2.4f)
			{
				LiftHintAt = Now;
				ShowMessage(bBelow ? TEXT("E    /    LIFT UP TO BLACKSITE OMEGA") : TEXT("E    /    LIFT DOWN TO THE REACTOR LEVEL"),FLinearColor(1.f,.58f,.21f),2.6f);
			}
			if (bKey && !bLiftHeld) { bLiftHeld = true; RideLift(!bBelow); return; }
		}
		bLiftHeld = bKey;
	}
	if (bBelow)
	{
		// Down here Home still goes to the entrance; a fall out of the hall goes back to the lift.
		if (PC->IsInputKeyDown(EKeys::Home)) { bBelow = false; LastRoom = 0; SetReactorAir(false); RecallBlacksite(); return; }
		if (Here.Z < ReactorOrigin.Z-1500.) { RideLift(true); }
		if (!bReactorDoorOpen && ReactorDoor.IsValid() && FVector::Dist2D(Here,ReactorDoorAt) < 520. && FMath::Abs(Here.Z-ReactorDoorAt.Z) < 400.)
		{
			const float Now = GetWorld()->GetTimeSeconds();
			if (Now-LiftHintAt > 2.4f) { LiftHintAt = Now; ShowMessage(TEXT("E    /    OPEN THE BLAST DOOR"),FLinearColor(1.f,.58f,.21f),2.6f); }
			if (PC->IsInputKeyDown(EKeys::E)) { OpenReactorDoor(); }
		}
		return;
	}
	if (PC->IsInputKeyDown(EKeys::Home) || Here.Z < (bOverPit ? -900. : -200.)) { RecallBlacksite(); return; }
	for (const auto& T : PWOmegaFour::Tiles)
	{
		if (T.X==FMath::RoundToInt(Here.X/ModularPitch) && T.Y==FMath::RoundToInt(Here.Y/ModularPitch))
		{
			if (T.Zone!=LastRoom)
			{
				LastRoom=T.Zone;
				ShowMessage(FString::Printf(TEXT("%02d    /    %s"), T.Zone+1, (T.Zone==6 && bReactorLevel) ? TEXT("POWER RELAY") : PWOmegaFour::Titles[T.Zone]), FLinearColor(.47f,.85f,1.f), 2.2f);
			}
			break;
		}
	}
}

// The reactor pack ships its hall as a finished map. It is loaded whole, far under the site, and only what would leak into Blacksite is taken out of it.
// Where a piece of a map that is loaded but not running stands: its own offset carried up through whatever it hangs from.
static FTransform PWOmegaPlaced(const USceneComponent* Part)
{
	FTransform At = FTransform::Identity;
	for (int32 Guard = 0; Part && Guard < 16; ++Guard, Part = Part->GetAttachParent()) { At = At*Part->GetRelativeTransform(); }
	return At;
}

void APWFractureMode::StartReactorLevel()
{
	// Far above, not below: the world's height fog thickens downwards. The ride is a fade either way.
	ReactorOrigin = FVector(8.*ModularPitch,0.,30000.);
	// The pack's finished hall is read as a plan and rebuilt from our own actors. Streaming it in as a level drew its pieces and lamps in the wrong place.
	UWorld* Plan = LoadObject<UWorld>(nullptr,TEXT("/Game/TheReactor/Maps/TheReactor.TheReactor"));
	if (!Plan || !Plan->PersistentLevel) { UE_LOG(LogTemp, Warning, TEXT("Omega6 reactor level did not load")); return; }
	FVector Arrival = ReactorOrigin+FVector(-169.,-6121.,122.);
	int32 Skipped = 0, Hidden = 0, Pieces = 0, Lit = 0;
	float Gain = 1.f;
	FParse::Value(FCommandLine::Get(), TEXT("PWReactorLight="), Gain);
	TArray<FVector4> Lamps;
	TArray<FLinearColor> Tints;
	const FTransform Shift(ReactorOrigin);
	// The pack's own corridor is only four sections long. The entrance building is pushed out and the gap filled with more of the same sections.
	const int32 Sections = 10;
	const double Push = Sections*300.;
	const double Cut = -3890.;
	for (AActor* Actor : Plan->PersistentLevel->Actors)
	{
		if (!Actor) { continue; }
		const FString Kind = Actor->GetClass()->GetName();
		if (Actor->IsA<APlayerStart>() && Actor->GetRootComponent()) { Arrival = (PWOmegaPlaced(Actor->GetRootComponent())*Shift).GetLocation(); }
		// Sky, sun, fog, cameras and the pack's film are left behind, and so are its doors, which answer only to its own demo character.
		if (Actor->IsA<ADirectionalLight>() || Actor->IsA<ASkyLight>() || Actor->IsA<AExponentialHeightFog>() || Actor->IsA<ACameraActor>()
			|| Kind.StartsWith(TEXT("BP_Sky_Sphere")) || Kind.StartsWith(TEXT("LevelSequenceActor")) || Kind.StartsWith(TEXT("BP_Door")))
		{
			++Skipped;
			continue;
		}
		TInlineComponentArray<ULightComponent*> Lights(Actor);
		// The pack's lamps are set for its own camera, so each becomes one of ours at the same spot and colour.
		for (ULightComponent* Light : Lights)
		{
			FVector Bulb = PWOmegaPlaced(Light).GetLocation();
			// A lamp inside the white corridor is kept low: its panels throw everything back.
			const bool bPassage = Bulb.Y < -2900.;
			if (Bulb.Y < Cut) { Bulb.Y -= Push; }
			Lamps.Add(FVector4(ReactorOrigin+Bulb,bPassage ? 3. : 0.)); Tints.Add(Light->GetLightColor()); ++Lit;
		}
		TInlineComponentArray<UStaticMeshComponent*> Parts(Actor);
		for (UStaticMeshComponent* Part : Parts)
		{
			UStaticMesh* Shape = Part->GetStaticMesh();
			if (!Shape || !Part->GetVisibleFlag()) { continue; }
			// The band round the core carries the pack's own made-up company name.
			if (Shape->GetName() == TEXT("SM_hologram_Band")) { ++Hidden; continue; }
			// The plain frame at the hall end of the corridor makes way for the blast door, which brings its own.
			if (Shape->GetName() == TEXT("SM_Sidepanel_square") && PWOmegaPlaced(Part).GetLocation().Equals(FVector(0.,-2900.,0.),8.)) { continue; }
			AStaticMeshActor* Copy = GetWorld()->SpawnActor<AStaticMeshActor>(FVector::ZeroVector,FRotator::ZeroRotator);
			if (!Copy) { continue; }
			UStaticMeshComponent* Body = Copy->GetStaticMeshComponent();
			Body->SetMobility(EComponentMobility::Movable);
			Body->SetStaticMesh(Shape);
			for (int32 Slot = 0; Slot < Part->GetNumMaterials(); ++Slot) { if (UMaterialInterface* Skin = Part->GetMaterial(Slot)) { Body->SetMaterial(Slot,Skin); } }
			const FTransform Placed = PWOmegaPlaced(Part);
			const FBox Reach = Shape->GetBoundingBox().TransformBy(Placed);
			const bool bPushed = Reach.GetCenter().Y < Cut && Reach.GetSize().GetMax() < 3000.;
			Copy->SetActorTransform(Placed*FTransform(FVector(0.,bPushed ? -Push : 0.,0.))*Shift);
			Body->SetCollisionEnabled(Part->GetCollisionEnabled());
			Body->SetCastShadow(false);
			++Pieces;
		}
	}
	// The pack starts its visitor on the open apron outside. The lift lets out in the entry corridor instead; the apron behind it stays open to walk out onto.
	Arrival = ReactorOrigin+FVector(0.,-4150.-Push,100.);
	LiftBottom = Arrival;
	{
		auto Piece = [this](const TCHAR* Name, const FVector& At, double Yaw, double Size = 1.)
		{
			UStaticMesh* Shape = LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/TheReactor/Meshes/StaticMesh/%s.%s"),Name,Name));
			AStaticMeshActor* Made = Shape ? GetWorld()->SpawnActor<AStaticMeshActor>(ReactorOrigin+At,FRotator(0.,Yaw,0.)) : nullptr;
			if (!Made) { return false; }
			Made->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
			Made->GetStaticMeshComponent()->SetStaticMesh(Shape);
			Made->GetStaticMeshComponent()->SetCastShadow(false);
			Made->SetActorScale3D(FVector(Size));
			return true;
		};
		for (int32 k = 0; k < Sections; ++k)
		{
			// Each section: an arched panel either side, its outer skin, and the floor between.
			const double North = -3900.-300.*k;
			bool bWhole = Piece(TEXT("SM_SidePanel_large"),FVector(350.,North-300.,0.),0.);
			bWhole &= Piece(TEXT("SM_SidePanel_large"),FVector(-350.,North,0.),180.);
			bWhole &= Piece(TEXT("SM_GroundPanel_straight_"),FVector(-350.,North,0.),180.);
			Piece(TEXT("SM_SidePanel_large_shell"),FVector(-450.,North-300.,0.),180.);
			Piece(TEXT("SM_SidePanel_large_shell"),FVector(450.,North,0.),0.);
			if (k%2 == 0) { for (double X : { 250., -10., -270. }) { Piece(TEXT("SM_Props_lamp_single"),FVector(X,North-150.,430.),0.,.5); } }
			if (k%4 == 2) { Piece(TEXT("SM_Side_column_2"),FVector(300.,North-50.,0.),0.); Piece(TEXT("SM_Side_column_2"),FVector(-300.,North+50.,0.),180.); }
			if (k%3 == 1) { Lamps.Add(FVector4(ReactorOrigin+FVector(0.,North-150.,330.),3.)); Tints.Add(FLinearColor(.75f,.9f,1.f)); }
			CorridorSections += bWhole ? 1 : 0;
		}
		// The sections are trusted for their looks only: an unseen floor and two walls make sure nobody leaves the corridor through them.
		if (UStaticMesh* Block = LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")))
		{
			auto Solid = [this,Block](const FVector& At, const FVector& Size, bool bNav)
			{
				AStaticMeshActor* Made = GetWorld()->SpawnActor<AStaticMeshActor>(ReactorOrigin+At,FRotator::ZeroRotator);
				if (!Made) { return Made; }
				Made->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
				Made->GetStaticMeshComponent()->SetStaticMesh(Block);
				Made->SetActorScale3D(Size/100.);
				Made->SetActorHiddenInGame(true);
				Made->GetStaticMeshComponent()->SetCanEverAffectNavigation(bNav);
				return Made;
			};
			Solid(FVector(0.,-3900.-Push/2.,-11.),FVector(760.,Push,20.),true);
			Solid(FVector(-400.,-3900.-Push/2.,230.),FVector(40.,Push,460.),true);
			Solid(FVector(400.,-3900.-Push/2.,230.),FVector(40.,Push,460.),true);
			// Inside the door the pack's floor stopped short of the hall's: one more panel closes the gap, with something solid under it.
			Piece(TEXT("SM_GroundPanel_straight_"),FVector(-350.,-2620.,-1.5),180.);
			Solid(FVector(0.,-2770.,-12.),FVector(760.,320.,20.),true);
			// The blast door stands shut where the corridor meets the hall.
			double DoorY = -2950.;
			FParse::Value(FCommandLine::Get(), TEXT("PWDoorY="), DoorY);
			ReactorDoorAt = ReactorOrigin+FVector(0.,DoorY,0.);
			// The heavy two-leaf door of the pack, not its lighter sliding one.
			const bool bLight = FParse::Param(FCommandLine::Get(), TEXT("PWDoorLight"));
			USkeletalMesh* Leaves = LoadObject<USkeletalMesh>(nullptr,bLight ? TEXT("/Game/TheReactor/Meshes/SkeletalMesh/DoorV1_Animated.DoorV1_Animated") : TEXT("/Game/TheReactor/Meshes/SkeletalMesh/Doorv2_animated_.Doorv2_animated_"));
			UAnimSequence* Swing = LoadObject<UAnimSequence>(nullptr,bLight ? TEXT("/Game/TheReactor/Meshes/SkeletalMesh/DoorV1_Open_Anim.DoorV1_Open_Anim") : TEXT("/Game/TheReactor/Meshes/SkeletalMesh/Doorv2_animated_Open.Doorv2_animated_Open"));
			// The door's own middle is not where the pack put its handle, so it is centred by its measured size.
			const FVector Middle = Leaves ? Leaves->GetBounds().Origin : FVector::ZeroVector;
			ASkeletalMeshActor* Door = Leaves && Swing ? GetWorld()->SpawnActor<ASkeletalMeshActor>(ReactorDoorAt-FVector(Middle.X,Middle.Y,0.),FRotator::ZeroRotator) : nullptr;
			if (Door)
			{
				USkeletalMeshComponent* Body = Door->GetSkeletalMeshComponent();
				Body->SetSkeletalMesh(Leaves);
				Body->SetAnimationMode(EAnimationMode::AnimationSingleNode);
				// Shut is the last frame of the pack's closing move, held still.
				Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
				if (UAnimSequence* Shut = LoadObject<UAnimSequence>(nullptr,bLight ? TEXT("/Game/TheReactor/Meshes/SkeletalMesh/DoorV1_Close_Anim.DoorV1_Close_Anim") : TEXT("/Game/TheReactor/Meshes/SkeletalMesh/Doorv2_animated_close.Doorv2_animated_close")))
				{
					Body->SetAnimation(Shut);
					Body->SetPosition(FMath::Max(0.f,Shut->GetPlayLength()-.02f));
					Body->Stop();
					Body->RefreshBoneTransforms();
					UE_LOG(LogTemp, Display, TEXT("Omega6 blast door close_len=%.2f open_len=%.2f"), Shut->GetPlayLength(), Swing->GetPlayLength());
				}
				Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Body->SetCastShadow(false);
				ReactorDoor = Door;
				ReactorDoorBlock = Solid(FVector(0.,DoorY,235.),FVector(820.,70.,470.),true);
				UE_LOG(LogTemp, Display, TEXT("Omega6 blast door size=%s"), *Leaves->GetBounds().GetBox().ToString());
			}
		}
	}
	// The sky was left behind, so outside was a black void. A thick red-brown haze closes it in, and red and amber lamps pick out the apron and the hall's outer wall.
	float Haze = .02f, Dim = 1.3f, Wash = 4.f;
	FParse::Value(FCommandLine::Get(), TEXT("PWCavernLight="), Wash);
	FParse::Value(FCommandLine::Get(), TEXT("PWReactorFog="), Haze);
	FParse::Value(FCommandLine::Get(), TEXT("PWReactorDim="), Dim);
	if (AExponentialHeightFog* Air = GetWorld()->SpawnActor<AExponentialHeightFog>(ReactorOrigin,FRotator::ZeroRotator))
	{
		UExponentialHeightFogComponent* Mist = Air->GetComponent();
		Mist->SetFogDensity(Haze);
		Mist->SetFogHeightFalloff(.05f);
		Mist->SetFogInscatteringColor(FLinearColor(.2f,.055f,.045f));
		Mist->SetStartDistance(500.f);
		Mist->SetFogMaxOpacity(1.f);
		Mist->SetVisibility(false);
		ReactorMist = Mist;
	}
	// The pack's white panels and light strips glow by themselves, so lamps alone cannot dim the level: the whole picture is taken down instead.
	if (APostProcessVolume* Dark = GetWorld()->SpawnActor<APostProcessVolume>())
	{
		Dark->bUnbound = true;
		Dark->Priority = 2.f;
		Dark->bEnabled = false;
		Dark->Settings.bOverride_AutoExposureBias = true;
		Dark->Settings.AutoExposureBias = -Dim;
		Dark->Settings.bOverride_BloomIntensity = true;
		Dark->Settings.BloomIntensity = .12f;
		ReactorGrade = Dark;
	}
	// The hall and its entrance building stood in an endless haze. They now stand in a great room: walls of the pack's own patterned panels, and amber lamps washing the walls.
	{
		const double West = -5500., East = 5500., South = -13500., North = 5500., Tall = 9.;
		UStaticMesh* Panel = LoadObject<UStaticMesh>(nullptr,TEXT("/Game/TheReactor/Meshes/StaticMesh/SM_TheWall.SM_TheWall"));
		AActor* Holder = Panel ? GetWorld()->SpawnActor<AActor>(ReactorOrigin,FRotator::ZeroRotator) : nullptr;
		if (Holder)
		{
			auto Field = [Holder,this](UStaticMesh* Shape)
			{
				UInstancedStaticMeshComponent* Many = NewObject<UInstancedStaticMeshComponent>(Holder);
				Many->SetStaticMesh(Shape);
				Many->SetMobility(EComponentMobility::Movable);
				Many->SetCastShadow(false);
				Many->SetCanEverAffectNavigation(false);
				if (!Holder->GetRootComponent()) { Holder->SetRootComponent(Many); } else { Many->SetupAttachment(Holder->GetRootComponent()); }
				Many->RegisterComponent();
				Many->SetWorldLocation(ReactorOrigin);
				return Many;
			};
			UInstancedStaticMeshComponent* Ring = Field(Panel);
			// A panel is five metres long and a little over six tall, and is set by its middle.
			const FBox Size = Panel->GetBoundingBox();
			const FVector Mid = Size.GetCenter();
			for (int32 Row = 0; Row < Tall; ++Row)
			{
				const double Z = Row*Size.GetSize().Z-Size.Min.Z-160.;
				for (double X = West+250.; X < East; X += 500.)
				{
					Ring->AddInstance(FTransform(FRotator::ZeroRotator,FVector(X-Mid.X,South-Mid.Y,Z)));
					Ring->AddInstance(FTransform(FRotator::ZeroRotator,FVector(X-Mid.X,North-Mid.Y,Z)));
				}
				for (double Y = South+250.; Y < North; Y += 500.)
				{
					// Turned a quarter, a panel's middle swings round with it.
					Ring->AddInstance(FTransform(FRotator(0.,90.,0.),FVector(West+Mid.Y,Y-Mid.X,Z)));
					Ring->AddInstance(FTransform(FRotator(0.,90.,0.),FVector(East+Mid.Y,Y-Mid.X,Z)));
				}
			}
			CavernPanels = Ring->GetInstanceCount();
			// The panels are dark metal: they show only what is thrown at them, so the wash is strong, close-set and at two heights.
			for (double Z : { 700., 2900. })
			{
				for (double Y = South+900.; Y < North; Y += 1800.) { for (double X : { West+1100., East-1100. }) { Lamps.Add(FVector4(ReactorOrigin+FVector(X,Y,Z),4.)); Tints.Add(FLinearColor(1.f,.42f,.14f)); } }
				for (double X = West+900.; X < East; X += 1800.) { for (double Y : { South+1100., North-1100. }) { Lamps.Add(FVector4(ReactorOrigin+FVector(X,Y,Z),4.)); Tints.Add(FLinearColor(1.f,.42f,.14f)); } }
			}
			UE_LOG(LogTemp, Display, TEXT("Omega6 great room panels=%d"), CavernPanels);
		}
	}
	// All of them stand clear of the entrance building: none has a shadow, so one beside a wall lights the room behind it.
	for (double X : { -2600., 2600. })
	{
		Lamps.Add(FVector4(ReactorOrigin+FVector(X,(FMath::Abs(X) > 2000. ? -5300. : -4550.)-Push,FMath::Abs(X) > 2000. ? 800. : 380.),2.)); Tints.Add(FLinearColor(1.f,.07f,.04f));
	}
	for (double X : { -900., -169., 900. }) { Lamps.Add(FVector4(ReactorOrigin+FVector(X,(X==-169. ? -7700. : -8000.)-Push,300.),2.)); Tints.Add(FLinearColor(1.f,.4f,.14f)); }
	// The hall was lit mostly by the sun and sky left behind, so a grid of soft fills stands in for them.
	for (double X = -2200.; X <= 2200.; X += 2200.)
	{
		for (double Y = -8800.; Y <= 2200.; Y += 2200.)
		{
			// None over the corridor and the entrance rooms: those are meant to stay low.
			for (double Z = 600.; Z <= 2600.; Z += 2000.) { if (X == 0. && Y < -2900.) { continue; } Lamps.Add(FVector4(ReactorOrigin+FVector(X,Y,Z),1.)); Tints.Add(FLinearColor(.82f,.9f,1.f)); }
		}
	}
	for (int32 i = 0; i < Lamps.Num(); ++i)
	{
		const bool bFill = Lamps[i].W > .5 && Lamps[i].W < 1.5;
		const bool bOutside = Lamps[i].W > 1.5 && Lamps[i].W < 2.5;
		const bool bPassage = Lamps[i].W > 2.5 && Lamps[i].W < 3.5;
		const bool bWash = Lamps[i].W > 3.5;
		if (APointLight* Lamp = GetWorld()->SpawnActor<APointLight>(FVector(Lamps[i]),FRotator::ZeroRotator))
		{
			UPointLightComponent* Bulb = Cast<UPointLightComponent>(Lamp->GetLightComponent());
			Bulb->SetMobility(EComponentMobility::Movable);
			// Not the true falloff: that burns the nearest wall white and leaves the far one black in a hall this size.
			Bulb->bUseInverseSquaredFalloff = false;
			Bulb->SetLightFalloffExponent(2.f);
			Bulb->SetIntensity((bWash ? Wash : bPassage ? .07f : bOutside ? .9f : bFill ? .03f : .3f)*Gain);
			Bulb->SetAttenuationRadius(bWash ? 3200.f : bPassage ? 900.f : bOutside ? 2800.f : bFill ? 4500.f : 1500.f);
			Bulb->SetLightColor(Tints[i]);
			Bulb->SetCastShadows(false);
		}
	}
	bReactorLevel = Pieces > 500;
	UE_LOG(LogTemp, Display, TEXT("Omega6 reactor level pieces=%d left_behind=%d bands_hidden=%d lights=%d gain=%.1f arrival=%s ready=%d"), Pieces, Skipped, Hidden, Lit, Gain, *(Arrival-ReactorOrigin).ToCompactString(), bReactorLevel ? 1 : 0);
}

// A navigation area made while the game runs: the preview's map is empty, so there is none to stretch.
static void PWOmegaWalkable(UWorld* World, const FVector& Centre, const FVector& HalfSize)
{
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	ANavMeshBoundsVolume* Area = Nav ? World->SpawnActor<ANavMeshBoundsVolume>(Centre,FRotator::ZeroRotator) : nullptr;
	UBrushComponent* Shape = Area ? Area->GetBrushComponent() : nullptr;
	if (!Shape) { return; }
	Shape->SetMobility(EComponentMobility::Movable);
	Shape->BrushBodySetup = NewObject<UBodySetup>(Shape);
	Shape->BrushBodySetup->AggGeom.BoxElems.Add(FKBoxElem(HalfSize.X*2.,HalfSize.Y*2.,HalfSize.Z*2.));
	Shape->UpdateBounds();
	Nav->OnNavigationBoundsUpdated(Area);
}

void APWFractureMode::StartOmegaVillains()
{
	if (UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld())) { Nav->GetDefaultNavDataInstance(FNavigationSystem::Create); }
	PWOmegaWalkable(GetWorld(),FVector(6.*ModularPitch,0.,160.),FVector(8.5*ModularPitch,8.5*ModularPitch,420.));
	if (bReactorLevel) { PWOmegaWalkable(GetWorld(),ReactorOrigin+FVector(0.,-2700.,200.),FVector(3000.,5100.,900.)); }
	// One gang to a room, as behind a mission door, with the entrance left clear to arrive in. The larger rooms hold two.
	TArray<FVector> Spots;
	for (int32 K = 1; K < UE_ARRAY_COUNT(PWOmegaFour::Origins); ++K)
	{
		const FVector Hub(PWOmegaFour::Origins[K].X*ModularPitch,PWOmegaFour::Origins[K].Y*ModularPitch,0.);
		int32 Bays = 0;
		for (const auto& T : PWOmegaFour::Tiles) { Bays += T.Zone==K ? 1 : 0; }
		if (Bays >= 9) { Spots.Add(Hub+FVector(-.55*ModularPitch,-.5*ModularPitch,0.)); Spots.Add(Hub+FVector(.55*ModularPitch,.5*ModularPitch,0.)); }
		else { Spots.Add(Hub); }
	}
	const int32 Upstairs = Spots.Num();
	if (bReactorLevel) { Spots.Add(ReactorOrigin+FVector(0.,-1900.,40.)); Spots.Add(ReactorOrigin+FVector(-1500.,-1500.,40.)); Spots.Add(ReactorOrigin+FVector(1800.,0.,40.)); }
	for (int32 i = 0; i < Spots.Num(); ++i)
	{
		const FTransform At(FRotator::ZeroRotator,Spots[i]+FVector(0.,0.,20.));
		if (APWEnemySpawnGroup* Gang = GetWorld()->SpawnActorDeferred<APWEnemySpawnGroup>(APWEnemySpawnGroup::StaticClass(),At,this,nullptr,ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
		{
			Gang->SetupIndoor(nullptr,FText::FromString(i < Upstairs ? TEXT("Blacksite Omega") : TEXT("the reactor level")),i < Upstairs ? EPWFaction::Gilt : EPWFaction::Hollow,i < Upstairs ? 190.f : 260.f);
			Gang->FinishSpawning(At);
			OmegaGroups.Add(Gang);
		}
	}
	// They step out once the floor has been worked out for walking.
	GetWorldTimerManager().SetTimer(OmegaGangTimer,FTimerDelegate::CreateWeakLambda(this,[this]()
	{
		for (const TWeakObjectPtr<APWEnemySpawnGroup>& Gang : OmegaGroups) { if (Gang.IsValid()) { Gang->SpawnGroup(); } }
		UE_LOG(LogTemp, Display, TEXT("Omega6 villains gangs=%d villains=%d path=%d"), OmegaGroups.Num(), CountOmegaVillains(), OmegaPathReady() ? 1 : 0);
	}),5.f,false);
}

int32 APWFractureMode::CountOmegaVillains() const
{
	int32 Sum = 0;
	for (const TWeakObjectPtr<APWEnemySpawnGroup>& Gang : OmegaGroups) { Sum += Gang.IsValid() ? Gang->GetMembers().Num() : 0; }
	return Sum;
}

bool APWFractureMode::OmegaPathReady() const
{
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	FNavLocation From, To;
	const int32 Last = UE_ARRAY_COUNT(PWOmegaFour::Origins)-1;
	if (!Nav || !Nav->ProjectPointToNavigation(FVector(0.,0.,60.),From,FVector(250.,250.,300.))
		|| !Nav->ProjectPointToNavigation(FVector(PWOmegaFour::Origins[Last].X*ModularPitch,PWOmegaFour::Origins[Last].Y*ModularPitch,60.),To,FVector(250.,250.,300.))) { return false; }
	const UNavigationPath* Route = UNavigationSystemV1::FindPathToLocationSynchronously(GetWorld(),From.Location,To.Location);
	return Route && Route->IsValid() && !Route->IsPartial();
}

void APWFractureMode::OpenReactorDoor()
{
	if (bReactorDoorOpen || !ReactorDoor.IsValid()) { return; }
	bReactorDoorOpen = true;
	if (UAnimSequence* Swing = LoadObject<UAnimSequence>(nullptr,FParse::Param(FCommandLine::Get(), TEXT("PWDoorLight")) ? TEXT("/Game/TheReactor/Meshes/SkeletalMesh/DoorV1_Open_Anim.DoorV1_Open_Anim") : TEXT("/Game/TheReactor/Meshes/SkeletalMesh/Doorv2_animated_Open.Doorv2_animated_Open")))
	{
		ReactorDoor->GetSkeletalMeshComponent()->PlayAnimation(Swing,false);
	}
	ShowMessage(TEXT("BLAST DOOR OPENING    /    REACTOR HALL"),FLinearColor(1.f,.58f,.21f),3.f);
	// The way is clear once the leaves have drawn back.
	FTimerHandle Clear;
	GetWorldTimerManager().SetTimer(Clear,FTimerDelegate::CreateWeakLambda(this,[this]()
	{
		if (AStaticMeshActor* Block = Cast<AStaticMeshActor>(ReactorDoorBlock.Get()))
		{
			Block->GetStaticMeshComponent()->SetCanEverAffectNavigation(false);
			Block->SetActorEnableCollision(false);
		}
	}),1.1f,false);
}

bool APWFractureMode::SelfTestBlastDoor()
{
	if (!ReactorDoor.IsValid() || !ReactorDoorBlock.IsValid() || bReactorDoorOpen) { return false; }
	FHitResult Hit;
	const FVector From = ReactorDoorAt+FVector(0.,-120.,150.), To = ReactorDoorAt+FVector(0.,120.,150.);
	const bool bShut = GetWorld()->LineTraceSingleByChannel(Hit,From,To,ECC_Pawn) && Hit.GetActor() == ReactorDoorBlock.Get();
	OpenReactorDoor();
	if (AActor* Block = ReactorDoorBlock.Get()) { Block->SetActorEnableCollision(false); }
	const bool bClear = !GetWorld()->LineTraceSingleByChannel(Hit,From,To,ECC_Pawn);
	UE_LOG(LogTemp, Display, TEXT("Omega6 blast door shut=%d clear_after=%d sections=%d"), bShut ? 1 : 0, bClear ? 1 : 0, CorridorSections);
	return bShut && bClear;
}

void APWFractureMode::SetReactorAir(bool bDown)
{
	// One height fog is drawn at a time, so the site's own is put away while the reactor level's is out.
	for (TObjectIterator<UExponentialHeightFogComponent> It; It; ++It)
	{
		if (It->GetWorld() != GetWorld()) { continue; }
		if (*It == ReactorMist.Get()) { It->SetVisibility(bDown); }
		else if (bDown && It->IsVisible()) { It->SetVisibility(false); It->ComponentTags.AddUnique(TEXT("PWPutAway")); }
		else if (!bDown && It->ComponentTags.Remove(TEXT("PWPutAway")) > 0) { It->SetVisibility(true); }
	}
	if (ReactorGrade.IsValid()) { ReactorGrade->bEnabled = bDown; }
}

void APWFractureMode::RideLift(bool bDown)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	ACharacter* Hero = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
	if (!Hero || !bReactorLevel) { return; }
	if (PC->PlayerCameraManager) { PC->PlayerCameraManager->StartCameraFade(1.f,0.f,1.3f,FLinearColor::Black,false,false); }
	Hero->GetCharacterMovement()->StopMovementImmediately();
	Hero->SetActorLocation(bDown ? LiftBottom : LiftTop-FVector(0,70,0), false, nullptr, ETeleportType::TeleportPhysics);
	Hero->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	PC->SetControlRotation(FRotator(0.,bDown ? 90. : -90.,0.));
	bBelow = bDown;
	SetReactorAir(bDown);
	LastRoom = bDown ? INDEX_NONE : 7;
	ShowMessage(bDown ? TEXT("SUBLEVEL    /    REACTOR HALL     |     E at the lift: back up") : TEXT("08    /    EMERGENCY EVACUATION"),FLinearColor(1.f,.58f,.21f),4.f);
}

bool APWFractureMode::SelfTestLift()
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	ACharacter* Hero = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
	if (!Hero || !bReactorLevel) { return false; }
	const FVector Before = Hero->GetActorLocation();
	RideLift(true);
	FHitResult Under;
	const FVector Feet = Hero->GetActorLocation();
	const bool bFloor = GetWorld()->LineTraceSingleByChannel(Under,Feet,Feet-FVector(0,0,400),ECC_Visibility) && FVector::Dist2D(Feet,LiftBottom) < 50.;
	RideLift(false);
	const bool bBack = FVector::Dist(Hero->GetActorLocation(),LiftTop-FVector(0,70,0)) < 60. && !bBelow;
	Hero->SetActorLocation(Before, false, nullptr, ETeleportType::TeleportPhysics);
	UE_LOG(LogTemp, Display, TEXT("Omega6 lift test floor_below=%d back_up=%d"), bFloor ? 1 : 0, bBack ? 1 : 0);
	return bFloor && bBack;
}
