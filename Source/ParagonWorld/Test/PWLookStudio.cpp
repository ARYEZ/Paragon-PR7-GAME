#include "Test/PWLookStudio.h"
#include "Core/PWLook.h"
#include "Core/PWHeldMesh.h"
#include "ParagonWorld.h"
#include "Animation/AnimSequenceBase.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SkinnedMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/RectLight.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkinnedAsset.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "RHI.h"
#include "RHIStats.h"
#include "RenderTimer.h"
#include "ShaderCompiler.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "UnrealClient.h"

APWLookStudio::APWLookStudio()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = nullptr;
	HUDClass = nullptr;
}

void APWLookStudio::Say(const FString& Line)
{
	UE_LOG(LogParagonWorld, Display, TEXT("STUDIO %s"), *Line);
	Report += Line + LINE_TERMINATOR;
	FFileHelper::SaveStringToFile(Report, *(OutDir / TEXT("studio_report.txt")));
}

void APWLookStudio::StartPlay()
{
	Super::StartPlay();
	OutDir = FPaths::ProjectSavedDir() / TEXT("FirstNation");
	FString File = OutDir / TEXT("shots.txt");
	FParse::Value(FCommandLine::Get(), TEXT("PWShots="), File);
	FString Folder = TEXT("Shots");
	FParse::Value(FCommandLine::Get(), TEXT("PWShotDir="), Folder);
	ShotDir = OutDir / Folder;

	TArray<FString> Lines;
	FFileHelper::LoadFileToStringArray(Lines, *File);
	for (const FString& Line : Lines)
	{
		TArray<FString> Cols;
		Line.ParseIntoArray(Cols, TEXT("\t"), false);
		if (Cols.Num() < 3 || Line.StartsWith(TEXT("#")))
		{
			continue;
		}
		FJob& Job = Jobs.AddDefaulted_GetRef();
		Job.Kind = Cols[0];
		Job.Name = Cols[1];
		if (Job.Kind == TEXT("set"))
		{
			Job.View = Cols[2];
		}
		else if (Job.Kind == TEXT("perf") && Cols.Num() >= 6)
		{
			Job.Count = FCString::Atoi(*Cols[2]);
			Job.Seconds = FCString::Atof(*Cols[3]);
			Job.Anim = Cols[4];
			Job.Visual = Cols[5];
		}
		else if (Job.Kind == TEXT("shot") && Cols.Num() >= 5)
		{
			Job.View = Cols[2];
			Job.Anim = Cols[3];
			Job.Visual = Cols[4];
		}
		else
		{
			Jobs.Pop();
		}
	}
	Say(FString::Printf(TEXT("%d jobs from %s"), Jobs.Num(), *File));

	BuildRoom();
	// Nothing holds the frame rate back while it is being measured.
	if (GEngine)
	{
		GEngine->bSmoothFrameRate = false;
		GEngine->Exec(GetWorld(), TEXT("r.VSync 0"));
		GEngine->Exec(GetWorld(), TEXT("t.MaxFPS 0"));
		GEngine->Exec(GetWorld(), TEXT("r.MotionBlurQuality 0"));
	}
}

void APWLookStudio::BuildRoom()
{
	UWorld* World = GetWorld();
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	// A closed grey room: the light bounces round it, so the shadow side of a face is not black.
	const float Half = 1500.f, Tall = 1400.f;
	const FVector Places[6] = { FVector(0, 0, -50), FVector(0, 0, Tall), FVector(-Half, 0, Tall / 2), FVector(Half, 0, Tall / 2), FVector(0, -Half, Tall / 2), FVector(0, Half, Tall / 2) };
	const FVector Sizes[6] = { FVector(Half / 50, Half / 50, 1), FVector(Half / 50, Half / 50, 1), FVector(1, Half / 50, Tall / 100), FVector(1, Half / 50, Tall / 100), FVector(Half / 50, 1, Tall / 100), FVector(Half / 50, 1, Tall / 100) };
	for (int32 i = 0; i < 6 && Cube; ++i)
	{
		AStaticMeshActor* Wall = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FTransform(Places[i]));
		Wall->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
		Wall->GetStaticMeshComponent()->SetStaticMesh(Cube);
		Wall->SetActorScale3D(Sizes[i]);
		if (UMaterialInstanceDynamic* Grey = Wall->GetStaticMeshComponent()->CreateDynamicMaterialInstance(0))
		{
			const float Shade = i == 0 ? 0.1f : 0.16f;
			Grey->SetVectorParameterValue(TEXT("Color"), FLinearColor(Shade, Shade, Shade));
		}
	}
	// Key from the front left, a weaker fill from the right, a rim from behind and a soft top light.
	struct FLamp { FVector At; float Strength; float Size; };
	const FLamp Lamps[4] = { { FVector(420, -330, 330), 1.f, 260.f }, { FVector(380, 420, 200), 0.3f, 360.f }, { FVector(-420, 260, 360), 0.75f, 200.f }, { FVector(60, 0, 620), 0.25f, 500.f } };
	for (const FLamp& Lamp : Lamps)
	{
		const FVector Aim(0.f, 0.f, 110.f);
		ARectLight* Light = World->SpawnActor<ARectLight>(ARectLight::StaticClass(), FTransform((Aim - Lamp.At).Rotation(), Lamp.At));
		URectLightComponent* Rect = Light ? Cast<URectLightComponent>(Light->GetLightComponent()) : nullptr;
		if (Rect)
		{
			Rect->SetMobility(EComponentMobility::Movable);
			Rect->SetIntensityUnits(ELightUnits::Candelas);
			Rect->SetIntensity(900.f * Lamp.Strength);
			Rect->SetSourceWidth(Lamp.Size);
			Rect->SetSourceHeight(Lamp.Size);
			Rect->SetAttenuationRadius(3000.f);
			Rect->SetLightColor(FLinearColor::White);
		}
	}
	Grade = World->SpawnActor<APostProcessVolume>(APostProcessVolume::StaticClass(), FTransform::Identity);
	if (Grade)
	{
		Grade->bUnbound = true;
		Grade->Priority = 2000.f;
		FPostProcessSettings& S = Grade->Settings;
		S.bOverride_AutoExposureSpeedUp = true; S.AutoExposureSpeedUp = 20.f;
		S.bOverride_AutoExposureSpeedDown = true; S.AutoExposureSpeedDown = 20.f;
		S.bOverride_AutoExposureBias = true; S.AutoExposureBias = -1.1f;
		S.bOverride_BloomIntensity = true; S.BloomIntensity = 0.15f;
		S.bOverride_VignetteIntensity = true; S.VignetteIntensity = 0.f;
		S.bOverride_MotionBlurAmount = true; S.MotionBlurAmount = 0.f;
		S.bOverride_FilmGrainIntensity = true; S.FilmGrainIntensity = 0.f;
		S.bOverride_SceneFringeIntensity = true; S.SceneFringeIntensity = 0.f;
	}
	Camera = World->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform(FRotator(0, 180, 0), FVector(600, 0, 110)));
	if (Camera)
	{
		Camera->GetCameraComponent()->SetFieldOfView(24.f);
		Camera->GetCameraComponent()->SetConstraintAspectRatio(false);
		if (APlayerController* PC = World->GetFirstPlayerController())
		{
			PC->SetViewTarget(Camera);
		}
	}
}

void APWLookStudio::ClearStage()
{
	for (AActor* Actor : Stage)
	{
		if (Actor) { Actor->Destroy(); }
	}
	Stage.Reset();
}

AActor* APWLookStudio::Stand(const FPWCharacterVisual& Visual, const FVector& At, const FString& AnimSpec, bool bMoving, FString& OutNote)
{
	AActor* Actor = GetWorld()->SpawnActor<AActor>(AActor::StaticClass(), FTransform(At));
	USkeletalMeshComponent* Mesh = NewObject<USkeletalMeshComponent>(Actor);
	Actor->SetRootComponent(Mesh);
	Mesh->RegisterComponent();
	Actor->SetActorLocationAndRotation(At, FRotator(0.f, Visual.YawOffset, 0.f));
	USkeletalMesh* Model = Visual.Mesh.LoadSynchronous();
	if (!Model)
	{
		OutNote = TEXT("NO MAIN MODEL");
		return Actor;
	}
	Mesh->SetSkeletalMeshAsset(Model);
	Mesh->SetRelativeScale3D(FVector(Visual.Scale));
	Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	const int32 Pieces = PWLook::Assemble(Mesh, Visual);

	// The animation: a path, or one of the look's own by its job, optionally "@seconds".
	FString Which = AnimSpec, At2;
	float Time = 0.f;
	if (AnimSpec.Split(TEXT("@"), &Which, &At2)) { Time = FCString::Atof(*At2); }
	UAnimSequenceBase* Anim = nullptr;
	if (Which == TEXT("move")) { Anim = Visual.MoveAnim.LoadSynchronous(); }
	else if (Which == TEXT("attack")) { Anim = Visual.AttackAnim.LoadSynchronous(); }
	else if (Which == TEXT("death")) { Anim = Visual.DeathAnim.LoadSynchronous(); }
	else if (Which == TEXT("hit")) { Anim = Visual.HitAnims.Num() > 0 ? Visual.HitAnims[0].LoadSynchronous() : nullptr; }
	else if (Which.StartsWith(TEXT("/"))) { Anim = LoadObject<UAnimSequenceBase>(nullptr, *Which); }
	else if (Which != TEXT("none")) { Anim = Visual.IdleAnim.LoadSynchronous(); }
	if (Anim)
	{
		Mesh->PlayAnimation(Anim, true);
		if (bMoving)
		{
			Mesh->SetPosition(FMath::FRand() * Anim->GetPlayLength(), false);
		}
		else
		{
			Mesh->SetPosition(FMath::Clamp(Time, 0.f, Anim->GetPlayLength()), false);
			Mesh->SetPlayRate(0.f);
			// (An attack is photographed with what is held at the same moment of its own part in it.)
			for (USceneComponent* Child : Mesh->GetAttachChildren())
			{
				UPWHeldMesh* Held = Cast<UPWHeldMesh>(Child);
				if (Held && Anim == Visual.AttackAnim.Get())
				{
					Held->ShowActionAt(Time);
				}
			}
		}
	}

	// What it is made of, counted.
	int32 Parts = 0, Sections = 0, Verts = 0, Tris = 0, Soft = 0, Materials = 0;
	TArray<USkinnedMeshComponent*> Skinned;
	Actor->GetComponents(Skinned);
	for (USkinnedMeshComponent* Piece : Skinned)
	{
		Piece->bForceMipStreaming = true;
		const USkinnedAsset* Asset = Piece->GetSkinnedAsset();
		const FSkeletalMeshRenderData* Render = Asset ? Asset->GetResourceForRendering() : nullptr;
		if (!Render || Render->LODRenderData.Num() == 0) { continue; }
		++Parts;
		Soft += Piece->IsA<USkeletalMeshComponent>() ? 0 : 1;
		Sections += Render->LODRenderData[0].RenderSections.Num();
		Verts += Render->LODRenderData[0].GetNumVertices();
		Tris += Render->LODRenderData[0].GetTotalFaces();
		Materials += Piece->GetNumMaterials();
	}
	OutNote = FString::Printf(TEXT("%d of %d extra pieces, %d parts (%d cloth), %d sections, %d verts, %d tris, %d material slots, LODs %d%s"),
		Pieces, Visual.Parts.Num() + Visual.Attachments.Num(), Parts, Soft, Sections, Verts, Tris, Materials, Model->GetLODNum(), Anim ? TEXT("") : TEXT(", no animation"));
	return Actor;
}

void APWLookStudio::Begin(const FJob& Job)
{
	ClearStage();
	FPWCharacterVisual Visual;
	FPWCharacterVisual::StaticStruct()->ImportText(*Job.Visual, &Visual, nullptr, PPF_None, GLog, TEXT("FPWCharacterVisual"));
	FString Note;
	if (Job.Kind == TEXT("perf"))
	{
		const int32 PerRow = 6;
		for (int32 i = 0; i < Job.Count; ++i)
		{
			const FVector At((i / PerRow) * -170.f, ((i % PerRow) - (FMath::Min(Job.Count, PerRow) - 1) * 0.5f) * 150.f, 0.f);
			Stage.Add(Stand(Visual, At, Job.Anim.IsEmpty() ? TEXT("move") : Job.Anim, true, Note));
		}
		Frames = 0;
		SumFrame = SumGame = SumRender = SumGPU = SumDraws = SumPrims = 0.0;
		WorstFrame = 0.f;
		Say(FString::Printf(TEXT("PERF %s: %d standing, cloth %s; each: %s"), *Job.Name, Job.Count, PWLook::IsClothOn() ? TEXT("on") : TEXT("off"), *Note));
	}
	else if (Job.Visual.StartsWith(TEXT("/")))
	{
		// A pack's own blueprint, stood up exactly as its maker set it: nothing of ours is applied.
		UClass* Class = LoadObject<UClass>(nullptr, *Job.Visual);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AActor* Actor = Class ? GetWorld()->SpawnActor<AActor>(Class, FTransform(FRotator(0.f, 180.f, 0.f), FVector(0.f, 0.f, 90.f)), Params) : nullptr;
		if (Actor)
		{
			Stage.Add(Actor);
			TArray<USkinnedMeshComponent*> Skinned;
			Actor->GetComponents(Skinned);
			for (USkinnedMeshComponent* Piece : Skinned) { Piece->bForceMipStreaming = true; }
			USkeletalMeshComponent* Main = Actor->FindComponentByClass<USkeletalMeshComponent>();
			FString Which = Job.Anim, At2;
			float Time = 0.f;
			if (Job.Anim.Split(TEXT("@"), &Which, &At2)) { Time = FCString::Atof(*At2); }
			UAnimSequenceBase* Anim = Which.StartsWith(TEXT("/")) ? LoadObject<UAnimSequenceBase>(nullptr, *Which) : nullptr;
			if (Main && Anim)
			{
				Main->PlayAnimation(Anim, true);
				Main->SetPosition(FMath::Clamp(Time, 0.f, Anim->GetPlayLength()), false);
				Main->SetPlayRate(0.f);
			}
			Note = FString::Printf(TEXT("the pack's own %s, %d skinned pieces, main mesh %s, %s"), *Class->GetName(), Skinned.Num(),
				Main ? *GetNameSafe(Main->GetSkeletalMeshAsset()) : TEXT("none"), Anim ? *Anim->GetName() : TEXT("its own animation blueprint"));
			// Where its maker hung each piece: this is what our own bodies copy.
			for (const USkinnedMeshComponent* Piece : Skinned)
			{
				Note += FString::Printf(TEXT(" | %s=%s on %s@%s at %s turn %s%s"), *Piece->GetName(), *GetNameSafe(Piece->GetSkinnedAsset()),
					*GetNameSafe(Piece->GetAttachParent()), *Piece->GetAttachSocketName().ToString(), *Piece->GetRelativeLocation().ToCompactString(),
					*Piece->GetRelativeRotation().ToCompactString(), Piece->LeaderPoseComponent.IsValid() ? TEXT(" follows the body's pose") : TEXT(""));
			}
		}
		else
		{
			Note = TEXT("NO SUCH BLUEPRINT");
		}
		Say(FString::Printf(TEXT("SHOT %s: %s"), *Job.Name, *Note));
	}
	else
	{
		Stage.Add(Stand(Visual, FVector::ZeroVector, Job.Anim, false, Note));
		Say(FString::Printf(TEXT("SHOT %s: %s"), *Job.Name, *Note));
	}
}

void APWLookStudio::Frame(const FJob& Job)
{
	if (!Camera || Stage.Num() == 0 || !Stage[0]) { return; }
	FBox Box(ForceInit);
	for (AActor* Actor : Stage)
	{
		if (!Actor) { continue; }
		// Only what is drawn of the figure counts: a blueprint's own camera on its arm must not push the picture away.
		TArray<USkinnedMeshComponent*> Drawn;
		Actor->GetComponents(Drawn);
		for (const USkinnedMeshComponent* Piece : Drawn) { if (Piece->GetSkinnedAsset() && Piece->IsVisible()) { Box += Piece->Bounds.GetBox(); } }
	}
	if (!Box.IsValid) { Box = FBox(FVector(-50, -50, 0), FVector(50, 50, 180)); }
	TArray<FString> Bits;
	Job.View.ParseIntoArray(Bits, TEXT(":"), false);
	const FString Kind = Bits.Num() > 0 ? Bits[0] : TEXT("body");
	const float Yaw = Bits.Num() > 1 ? FCString::Atof(*Bits[1]) : 0.f;
	const float Pitch = Bits.Num() > 2 ? FCString::Atof(*Bits[2]) : 4.f;
	const USkeletalMeshComponent* Mesh = Cast<USkeletalMeshComponent>(Stage[0]->GetRootComponent());
	if (!Mesh) { Mesh = Stage[0]->FindComponentByClass<USkeletalMeshComponent>(); }
	const FVector Head = Mesh && Mesh->GetBoneIndex(TEXT("head")) != INDEX_NONE ? Mesh->GetBoneLocation(TEXT("head")) : FVector(0, 0, Box.Max.Z - 12.f);

	FVector Centre = Box.GetCenter();
	float HalfTall = Box.GetExtent().Z * 1.12f;
	float HalfWide = FMath::Max(Box.GetExtent().X, Box.GetExtent().Y) * 1.1f;
	if (Job.Kind == TEXT("perf"))
	{
		HalfTall = FMath::Max(HalfTall, HalfWide * 0.62f);
	}
	else if (Kind == TEXT("face")) { Centre = Head + FVector(0, 0, 7.f); HalfTall = 21.f; HalfWide = 0.f; }
	else if (Kind == TEXT("upper")) { Centre = Head - FVector(0, 0, 30.f); HalfTall = 52.f; HalfWide = 0.f; }
	else if (Kind.StartsWith(TEXT("at-")) && Mesh && Mesh->GetBoneIndex(FName(*Kind.Mid(3))) != INDEX_NONE)
	{
		// Close on one bone ("at-hand_l"): how a hand holds what is in it.
		Centre = Mesh->GetBoneLocation(FName(*Kind.Mid(3))); HalfTall = 26.f; HalfWide = 0.f;
	}
	else if (Kind == TEXT("legs")) { Centre = FVector(Head.X, Head.Y, Head.Z * 0.33f); HalfTall = Head.Z * 0.4f; HalfWide = 0.f; }
	else if (Kind == TEXT("held"))
	{
		// Whatever is fixed to a bone rather than following the pose: the weapons.
		FBox Held(ForceInit);
		TArray<USkeletalMeshComponent*> Pieces;
		Stage[0]->GetComponents(Pieces);
		for (USkeletalMeshComponent* Piece : Pieces)
		{
			if (Piece != Mesh && !Piece->LeaderPoseComponent.IsValid()) { Held += Piece->Bounds.GetBox(); }
		}
		if (Held.IsValid) { Centre = Held.GetCenter(); HalfTall = FMath::Max3(Held.GetExtent().X, Held.GetExtent().Y, Held.GetExtent().Z) * 1.15f; HalfWide = 0.f; }
	}
	else { HalfWide = 0.f; }

	// A crowd is seen through a wider lens, as in play, so the camera stays inside the room; one figure through a long one.
	Camera->GetCameraComponent()->SetFieldOfView(Job.Kind == TEXT("perf") ? 70.f : 24.f);
	// The picture is wider than tall: fit the height (and for a crowd, the width too).
	const float HalfFovWide = FMath::DegreesToRadians(Camera->GetCameraComponent()->FieldOfView * 0.5f);
	const float HalfFovTall = FMath::Atan(FMath::Tan(HalfFovWide) * 9.f / 16.f);
	const float Far = FMath::Max(HalfTall / FMath::Tan(HalfFovTall), HalfWide / FMath::Tan(HalfFovWide));
	const FRotator Round(Job.Kind == TEXT("perf") ? 18.f : Pitch, Job.Kind == TEXT("perf") ? 25.f : Yaw, 0.f);
	// (Never through a wall: a crowd photographed from outside the room is a black picture and a flattering number.)
	FVector Eye = Centre + Round.Vector() * Far;
	Eye.X = FMath::Clamp(Eye.X, -1380.f, 1380.f); Eye.Y = FMath::Clamp(Eye.Y, -1380.f, 1380.f); Eye.Z = FMath::Clamp(Eye.Z, 20.f, 1300.f);
	Camera->SetActorLocationAndRotation(Eye, (Centre - Eye).Rotation());
}

void APWLookStudio::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Clock += DeltaSeconds;
	if (JobIndex >= Jobs.Num())
	{
		return;
	}
	if (JobIndex < 0)
	{
		// The room's light settles before the first picture.
		if (Clock < 3.f) { return; }
		JobIndex = 0; Step = 0; Clock = 0.f;
	}
	if (JobIndex >= Jobs.Num())
	{
		Say(TEXT("done"));
		FPlatformMisc::RequestExit(false);
		return;
	}
	const FJob& Job = Jobs[JobIndex];
	auto Next = [this]() { ++JobIndex; Step = 0; Clock = 0.f; if (JobIndex >= Jobs.Num()) { ClearStage(); Say(TEXT("done")); FPlatformMisc::RequestExit(false); } };

	if (Job.Kind == TEXT("set"))
	{
		if (Job.Name == TEXT("cloth")) { PWLook::SetClothOn(FCString::Atoi(*Job.View) != 0); }
		if (Job.Name == TEXT("wait")) { Wait = FCString::Atof(*Job.View); }
		if (Job.Name == TEXT("ev") && Grade) { Grade->Settings.AutoExposureBias = FCString::Atof(*Job.View); }
		Next();
		return;
	}
	if (Step == 0)
	{
		Begin(Job);
		Step = 1; Clock = 0.f;
	}
	else if (Step == 1 && Clock >= 0.35f)
	{
		Frame(Job);
		Step = 2;
	}
	else if (Step == 2 && GShaderCompilingManager && GShaderCompilingManager->IsCompiling())
	{
		// A material seen for the first time is still being built: a picture now would show it blank.
		Clock = FMath::Min(Clock, 0.4f);
	}
	else if (Step == 2 && Job.Kind == TEXT("shot") && Clock >= Wait)
	{
		Frame(Job); // (cloth has settled and the pose is in: frame it once more)
		FScreenshotRequest::RequestScreenshot(ShotDir / (Job.Name + TEXT(".png")), false, false);
		Step = 3; Clock = 0.f;
	}
	else if (Step == 3 && Clock >= 0.3f)
	{
		Next();
	}
	else if (Step == 2 && Job.Kind == TEXT("perf"))
	{
		// Four seconds to load and settle, then the measuring.
		if (Clock >= 4.f)
		{
			++Frames;
			SumFrame += DeltaSeconds * 1000.0;
			WorstFrame = FMath::Max(WorstFrame, DeltaSeconds * 1000.f);
			SumGame += FPlatformTime::ToMilliseconds(GGameThreadTime);
			SumRender += FPlatformTime::ToMilliseconds(GRenderThreadTime);
			SumGPU += FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());
			SumDraws += GNumDrawCallsRHI[0];
			SumPrims += GNumPrimitivesDrawnRHI[0];
		}
		if (Clock >= 4.f + Job.Seconds && Frames > 0)
		{
			FTextureMemoryStats Memory;
			RHIGetTextureMemoryStats(Memory);
			const double N = Frames;
			Say(FString::Printf(TEXT("PERF %s RESULT: %.1f fps (frame %.2f ms, worst %.1f), game %.2f ms, render %.2f ms, GPU %.2f ms, %.0f draw calls, %.0f triangles drawn, textures %.0f MB of %.0f MB video memory, %d frames"),
				*Job.Name, 1000.0 / (SumFrame / N), SumFrame / N, WorstFrame, SumGame / N, SumRender / N, SumGPU / N, SumDraws / N, SumPrims / N,
				Memory.StreamingMemorySize / 1048576.0, Memory.DedicatedVideoMemory / 1048576.0, Frames));
			FScreenshotRequest::RequestScreenshot(ShotDir / (Job.Name + TEXT(".png")), false, false);
			Step = 3; Clock = 0.f;
		}
	}
}
