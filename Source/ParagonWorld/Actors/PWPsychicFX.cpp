#include "Actors/PWPsychicFX.h"
#include "Actors/PWPowerVisual.h"
#include "Characters/PWCharacterBase.h"
#include "Characters/PWEnemyCharacter.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/PWSound.h"
#include "Core/PWAssetSettings.h"
#include "Core/PWFeel.h"
#include "Characters/PWPlayerCharacter.h"
#include "Sound/SoundWave.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInterface.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GAS/PWPlayerPowers.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace PWPsiArt
{
	static TAutoConsoleVariable<int32> QualitySetting(TEXT("pw.PsiFX"), 2,
		TEXT("New effects: 0 previous artwork, 1 balanced, 2 cinematic."));
	static TAutoConsoleVariable<int32> BrushEnabled(TEXT("pw.PsiBrush"), 1,
		TEXT("0: original strokes. 1: add animated psychic artwork at full detail."));
	static TAutoConsoleVariable<int32> Detail(TEXT("pw.PsiDetail"), 2,
		TEXT("1: fewer strokes, no lamps or pose copies. 2: full psychic effects."));

	static FVector Radial(float Radians)
	{
		return FVector(FMath::Cos(Radians), FMath::Sin(Radians), 0.);
	}

	static FLinearColor Tint(EPWPsi Style, int32 Level)
	{
		if (Level > 0)
		{
			switch (Style)
			{
			case EPWPsi::Storm: case EPWPsi::Lance: return {0.47f, 0.105f, 1.f};
			case EPWPsi::Nightmare: case EPWPsi::Dread: return {0.21f, 0.012f, 0.48f};
			case EPWPsi::Lift: case EPWPsi::Burst: return {1.f, 0.32f, 0.045f};
			case EPWPsi::Turn: case EPWPsi::Hit: return {1.f, 0.044f, 0.49f};
			case EPWPsi::Drain: case EPWPsi::Mend: return {0.04f, 1.f, 0.49f};
			default: break;
			}
		}
		switch (Style)
		{
		case EPWPsi::Mend: case EPWPsi::Drain: return {0.12f, 1.f, 0.68f};
		case EPWPsi::Barrier: case EPWPsi::Familiar: return {0.15f, 0.74f, 1.f};
		case EPWPsi::Nightmare: case EPWPsi::Dread: return {0.31f, 0.06f, 0.82f};
		case EPWPsi::Aura: case EPWPsi::Flare: case EPWPsi::Scream: return {1.f, 0.06f, 0.55f};
		case EPWPsi::Focus: case EPWPsi::Burst: return {1.f, 0.42f, 0.14f};
		case EPWPsi::Lance: case EPWPsi::Storm: return {0.24f, 0.32f, 1.f};
		case EPWPsi::Dream: case EPWPsi::Hush: return {0.63f, 0.49f, 1.f};
		default: return {0.65f, 0.12f, 1.f};
		}
	}

	// Local transforms, one render update for each of the two colours.
	static void Flush(UInstancedStaticMeshComponent* Batch, const TArray<FTransform>& Lines)
	{
		if (Batch->GetInstanceCount() != Lines.Num())
		{
			Batch->ClearInstances();
			if (!Lines.IsEmpty()) { Batch->AddInstances(Lines, false, false, false); }
		}
		else if (!Lines.IsEmpty())
		{
			Batch->BatchUpdateInstancesTransforms(0, Lines, false, true, true);
		}
	}
}

APWPsychicFX::APWPsychicFX()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Ink = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Ink"));
	Core = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Core"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Stroke(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	for (UInstancedStaticMeshComponent* Batch : { Ink.Get(), Core.Get() })
	{
		Batch->SetupAttachment(RootComponent);
		Batch->SetCanEverAffectNavigation(false);
		Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Batch->SetGenerateOverlapEvents(false);
		Batch->SetCastShadow(false);
		Batch->SetReceivesDecals(false);
		Batch->SetStaticMesh(Stroke.Object);
	}
	SetActorEnableCollision(false);
}

APWPsychicFX* APWPsychicFX::Play(AActor* Context, EPWPsi Style, FVector Origin, float Seconds,
	float Size, FVector Destination, AActor* Follow, float HalfAngle, AActor* ImpactSubject)
{
	UWorld* World = Context ? Context->GetWorld() : nullptr;
	if (!World || World->GetNetMode() == NM_DedicatedServer || (Follow && !IsValid(Follow))) { return nullptr; }
	APWPsychicFX* FX = World->SpawnActor<APWPsychicFX>(APWPsychicFX::StaticClass(), Origin, FRotator::ZeroRotator);
	if (!FX) { return nullptr; }
	FX->Kind = Style;
	FX->OriginPoint = FX->Here = Origin;
	FX->EndPoint = Style == EPWPsi::Familiar ? Context->GetActorLocation() : Destination;
	FX->Anchor = Follow;
	FX->bFollowing = Follow != nullptr;
	FX->Life = FMath::Max(Seconds, 0.01f);
	FX->Radius = Size;
	FX->Angle = FMath::DegreesToRadians(HalfAngle);
	FX->bFine = PWPsiArt::Detail.GetValueOnGameThread() >= 2;
	FX->Quality = FX->bFine ? FMath::Clamp(PWPsiArt::QualitySetting.GetValueOnGameThread(), 0, 2) : 0;
	FX->Caster = Cast<APWCharacterBase>(Context);
	FX->Subject = Cast<APWCharacterBase>(ImpactSubject);
	if (FX->Quality && Style == EPWPsi::Bolt) { FX->History.Add(Origin); }
	// The project's energy shader supports instancing. Keep the basic glow for a bare checkout.
	static TWeakObjectPtr<UMaterialInterface> Energy;
	if (!Energy.IsValid())
	{
		Energy = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/PW/Energy/M_PW_Energy.M_PW_Energy"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (Energy.IsValid())
	{
		FX->Wash = FX->Ink->CreateDynamicMaterialInstance(0, Energy.Get());
		FX->Hot = FX->Core->CreateDynamicMaterialInstance(0, Energy.Get());
		FX->bEnergy = FX->Wash && FX->Hot;
	}
	if (FX->bEnergy)
	{
		FX->Wash->SetVectorParameterValue(TEXT("Tint"), PWPsiArt::Tint(Style, FX->Quality));
		FX->Wash->SetScalarParameterValue(TEXT("Hot"), 0.32f);
		FX->Hot->SetVectorParameterValue(TEXT("Tint"), FLinearColor(1.f, 0.72f, 1.f));
		FX->Hot->SetScalarParameterValue(TEXT("Cover"), 0.85f);
	}
	else
	{
		FX->Wash = APWPowerVisual::ApplyGlow(FX->Ink, PWPsiArt::Tint(Style, FX->Quality), 0.65f);
		FX->Hot = APWPowerVisual::ApplyGlow(FX->Core, FLinearColor::White, 0.9f);
	}
	if (APWCharacterBase* Pawn = Cast<APWCharacterBase>(Follow))
	{
		FX->PreviousHealth = Pawn->GetHealth();
	}
	FX->bNewLight = FX->Quality == 2 && (Style == EPWPsi::Bolt || Style == EPWPsi::Scream ||
		Style == EPWPsi::Dread || Style == EPWPsi::Flare || Style == EPWPsi::Familiar ||
		Style == EPWPsi::Drain || (Style == EPWPsi::Hit && Size > 55.f));
	if (FX->bNewLight || (FX->bFine && (Style == EPWPsi::Storm || Style == EPWPsi::Burst || Style == EPWPsi::Lance || Style == EPWPsi::Mend)))
	{
		FX->Light = NewObject<UPointLightComponent>(FX);
		FX->Light->SetupAttachment(FX->GetRootComponent());
		FX->Light->SetCastShadows(false);
		FX->Light->SetIntensityUnits(ELightUnits::Unitless);
		FX->Light->SetAttenuationRadius(550.f);
		FX->Light->SetLightColor(PWPsiArt::Tint(Style, FX->Quality));
		FX->Light->RegisterComponent();
	}
	FX->InitBrush();
	if (FX->Quality)
	{
		FX->InitVolume();
		if (FX->Quality == 2 && FX->Subject.IsValid())
		{
			FX->CapturePose();
			FX->ShowPose(0.9f);
		}
	}
	FX->InitWeight();
	FX->Draw();
	return FX;
}

bool APWPsychicFX::HasStrokes() const
{
	return Ink->GetStaticMesh() && Wash && Hot && (Ink->GetInstanceCount() + Core->GetInstanceCount() > 0);
}

void APWPsychicFX::CapturePose(APWCharacterBase* Model)
{
	APWCharacterBase* Pawn = Model ? Model : Subject.IsValid() ? Subject.Get() : Cast<APWCharacterBase>(Anchor.Get());
	USkeletalMeshComponent* Body = Pawn ? Pawn->GetMesh() : nullptr;
	if (!bFine || !Body || !Body->GetSkeletalMeshAsset()) { return; }
	if (!Ghost)
	{
		Ghost = NewObject<UPoseableMeshComponent>(this);
		Ghost->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Ghost->SetGenerateOverlapEvents(false);
		Ghost->SetCanEverAffectNavigation(false);
		Ghost->SetCastShadow(false);
		Ghost->SetSkinnedAssetAndUpdate(Body->GetSkeletalMeshAsset(), true);
		Ghost->RegisterComponent();
		UMaterialInterface* Glass = LoadObject<UMaterialInterface>(nullptr,
			TEXT("/Engine/EngineDebugMaterials/M_SimpleUnlitTranslucent.M_SimpleUnlitTranslucent"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (Quality == 2)
		{
			if (UMaterialInterface* Film = LoadObject<UMaterialInterface>(nullptr,
				TEXT("/Game/PW/Psychic/M_PW_PsiShell03.M_PW_PsiShell03"), nullptr, LOAD_NoWarn | LOAD_Quiet))
			{
				Glass = Film;
				bShellPose = true;
			}
		}
		if (Glass)
		{
			Silhouette = UMaterialInstanceDynamic::Create(Glass, this);
			for (int32 Slot = 0; Slot < Ghost->GetNumMaterials(); ++Slot) { Ghost->SetMaterial(Slot, Silhouette); }
		}
		Ghost->SetVisibility(false);
	}
	if (!Silhouette || Ghost->GetSkinnedAsset() != Body->GetSkeletalMeshAsset()) { Ghost->SetVisibility(false); return; }
	Ghost->SetWorldTransform(Body->GetComponentTransform());
	Ghost->CopyPoseFromSkeletalComponent(Body);
	LastPose = Here;
	PoseAge = 0.f;
}

void APWPsychicFX::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bTail) { DrawTail(DeltaSeconds); return; }
	Age += DeltaSeconds;
	RippleAge += DeltaSeconds;
	PoseAge += DeltaSeconds;
	AActor* Follow = Anchor.Get();
	APWCharacterBase* Pawn = Cast<APWCharacterBase>(Follow);
	bool bDone = (bFollowing && !Follow) || (Pawn && Pawn->IsDead());
	if (Follow)
	{
		Here = Follow->GetActorLocation();
		// Keep instance coordinates local even when the player crosses the whole city.
		OriginPoint = Here;
		SetActorLocation(Here);
	}
	if (Pawn && !bDone)
	{
		switch (Kind)
		{
		case EPWPsi::Dream: bDone = !Pawn->IsAsleep(); break;
		case EPWPsi::Lock: case EPWPsi::Nightmare: bDone = !Pawn->IsStunned() || Pawn->IsAsleep(); break;
		case EPWPsi::Turn:
		case EPWPsi::Familiar:
		{
			const APWEnemyCharacter* Enemy = Cast<APWEnemyCharacter>(Pawn);
			bDone = !Enemy || !Enemy->IsConfused();
			break;
		}
		case EPWPsi::Barrier:
			bDone = Pawn->GetDamageResistanceRemaining() <= 0.f || Pawn->bResistanceFromInspiration;
			if (Pawn->GetHealth() < PreviousHealth && !bDone)
			{
				RippleAge = 0.f;
				ImpactBeat();
				RippleNormal = (-Pawn->GetLastHitDirection()).GetSafeNormal(UE_SMALL_NUMBER, Pawn->GetActorForwardVector());
				PWSound::Play(this, TEXT("Shield"), Here, 0.38f, 1.32f);
			}
			PreviousHealth = Pawn->GetHealth();
			break;
		case EPWPsi::Focus: bDone = Pawn->GetDamageBoostRemaining() <= 0.f; break;
		case EPWPsi::Veil: bDone = !Pawn->IsVeiled(); break;
		case EPWPsi::Aura: bDone = !Pawn->IsPowerActive(UPWAbility_MindfireAura::StaticClass()); break;
		case EPWPsi::Lift:
			if (Pawn->GetCharacterMovement()->IsFalling()) { bAirborne = true; }
			else if (bAirborne)
			{
				Play(this, EPWPsi::Burst, Here - FVector::UpVector * Pawn->GetSimpleCollisionHalfHeight(), 0.32f, 150.f);
				PWSound::Play(this, TEXT("HitHeavy"), Here, 0.55f, 0.85f);
				bDone = true;
			}
			break;
		default: break;
		}
	}
	if (bDone || (Life <= Age && Kind != EPWPsi::Aura && Kind != EPWPsi::Veil))
	{
		switch (Kind)
		{
		case EPWPsi::Dream: case EPWPsi::Lock: case EPWPsi::Nightmare: case EPWPsi::Turn:
		case EPWPsi::Barrier: case EPWPsi::Echo: case EPWPsi::Familiar: case EPWPsi::Veil:
			Play(this, EPWPsi::Break, Here, 0.35f, Kind == EPWPsi::Veil ? 150.f : 75.f);
			break;
		default: break;
		}
		if (Quality && (Kind == EPWPsi::Bolt || Kind == EPWPsi::Hit || Kind == EPWPsi::Storm ||
			Kind == EPWPsi::Burst || Kind == EPWPsi::Lance || Kind == EPWPsi::Drain ||
			Kind == EPWPsi::Flare || Kind == EPWPsi::Scream || Kind == EPWPsi::Mend))
		{
			bTail = true;
			if (Brush) { Brush->SetVisibility(false); }
			if (Volume) { Volume->SetVisibility(false); }
			if (Ghost) { Ghost->SetVisibility(false); }
			if (Light) { Light->SetVisibility(false); }
			DrawTail(0.f);
			return;
		}
		Destroy();
		return;
	}
	if (Quality && Kind == EPWPsi::Bolt)
	{
		TrailClock += DeltaSeconds;
		if (TrailClock >= 0.016f)
		{
			TrailClock = 0.f;
			if (History.Num() >= 14) { History.RemoveAt(0); }
			History.Add(Here);
		}
	}
	if (Age < Hold) { return; }
	if (Kind == EPWPsi::Hit && Ghost) { ShowPose(FMath::Max(0.f, 0.9f - Age * 5.f)); }
	if (Quality == 2 && Kind == EPWPsi::Echo)
	{
		CapturePose();
		ShowPose(0.72f);
	}
	else if (Kind == EPWPsi::Veil || Kind == EPWPsi::Echo)
	{
		if (PoseAge >= 0.22f && FVector::DistSquared(Here, LastPose) > 900.f) { CapturePose(); }
		if (Ghost && Silhouette)
		{
			if (bShellPose) { ShowPose(FMath::Max(0.f, 0.85f - PoseAge * 4.5f)); }
			else
			{
				Ghost->SetVisibility(PoseAge < 0.19f);
				Silhouette->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.42f, 2.f, FMath::Max(0.f, 0.22f - PoseAge * 1.16f)));
			}
		}
	}
	Draw();
}

namespace PWPsiWeight
{
	static TAutoConsoleVariable<int32> Enabled(TEXT("pw.PsiWeight"), 1, TEXT("0: FX 3. 1: impact pass on new casts."));
	static TAutoConsoleVariable<float> Audio(TEXT("pw.PsiBass"), 1.f, TEXT("Additional psychic attack sound level, 0 to 1."));
	struct FBeat
	{
		int32 Sound;
		float Gain;
		float Pitch;
		float Lens;
		float Twist;
		float Duration;
		float Hold;
	};

	static FBeat Profile(EPWPsi Style)
	{
		// Sound, mix, pitch, lens kick in degrees, roll, recovery, visual hold.
		switch (Style)
		{
		case EPWPsi::Bolt:     return {0,.46f,1.13f,.85f,.13f,.17f,0.f};
		case EPWPsi::Lance:    return {1,.71f,1.f,3.5f,-.47f,.32f,.060f};
		case EPWPsi::Burst:    return {2,.78f,.98f,-2.9f,.55f,.42f,.060f};
		case EPWPsi::Lift:     return {6,.42f,.86f,-1.2f,.19f,.36f,0.f};
		case EPWPsi::Mend:     return {5,.24f,1.1f,-.36f,0.f,.55f,0.f};
		case EPWPsi::Scream:   return {1,.51f,1.31f,2.2f,.32f,.39f,.035f};
		case EPWPsi::Storm:    return {3,.82f,.95f,3.1f,.61f,.92f,.09f};
		case EPWPsi::Barrier:  return {4,.47f,.82f,.83f,-.18f,.23f,0.f};
		case EPWPsi::Lock:     return {4,.42f,1.16f,-.88f,.11f,.17f,0.f};
		case EPWPsi::Drain:    return {6,.51f,1.15f,-1.5f,-.19f,.54f,0.f};
		case EPWPsi::Dread:    return {3,.44f,.79f,-1.87f,-.22f,.58f,.05f};
		case EPWPsi::Focus:    return {5,.24f,.73f,-.54f,0.f,.31f,0.f};
		case EPWPsi::Echo:     return {7,.35f,1.24f,.73f,.23f,.27f,0.f};
		case EPWPsi::Aura:     return {2,.29f,1.28f,.6f,.14f,.24f,0.f};
		case EPWPsi::Turn:     return {7,.5f,.87f,-1.1f,-.36f,.31f,0.f};
		case EPWPsi::Hush:     return {6,.24f,.65f,-.74f,0.f,.63f,0.f};
		case EPWPsi::Familiar: return {7,.65f,.76f,1.87f,.32f,.49f,0.f};
		case EPWPsi::Veil:     return {5,.17f,.61f,-.31f,0.f,.44f,0.f};
		case EPWPsi::Hit:      return {0,.45f,.81f,.53f,-.11f,.16f,.03f};
		case EPWPsi::Flare:    return {0,.18f,.71f,0.f,0.f,.2f,.03f};
		default: return {-1,0.f,1.f,0.f,0.f,.1f,0.f};
		}
	}
}

void APWPsychicFX::ImpactBeat()
{
	using namespace PWPsiWeight;
	if (!bWeighted || (Kind == EPWPsi::Hit && Radius < 50.f)) { return; }
	FBeat Beat = Profile(Kind);
	if (Beat.Sound < 0) { return; }
	APWPlayerCharacter* Hero = Cast<APWPlayerCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Hero) { return; }
	const FVector Contact = Here;
	const float Reach = FMath::Clamp(1.f - float(FVector::Dist(Contact, Hero->GetActorLocation())) / 4300.f, 0.f, 1.f);
	if (Reach <= 0.f) { return; }
	// A piercing beam can hit many targets on one frame. Limit each accent independently.
	static TWeakObjectPtr<UWorld> LastWorld;
	static double Next[8] = {};
	if (LastWorld.Get() != GetWorld())
	{
		LastWorld = GetWorld();
		for (double& Time : Next) { Time = 0.; }
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now < Next[Beat.Sound]) { return; }
	Next[Beat.Sound] = Now + (Kind == EPWPsi::Flare ? .32 : .065);
	Hero->PushPsychicBeat(Beat.Lens * Reach, Beat.Twist * Reach, Beat.Duration);
	const FPWSoundSettings& Mix = PWSound::Get();
	const float Gain = Beat.Gain * Reach * FMath::Clamp(Mix.Volume * Mix.Fights, 0.f, 2.f)
		* FMath::Clamp(PWPsiWeight::Audio.GetValueOnGameThread(), 0.f, 1.f);
	if (Gain < 0.001f) { return; }
	const FString Name = FString::Printf(TEXT("S_PW_Weight04_%d"), Beat.Sound);
	if (USoundWave* Sound = LoadObject<USoundWave>(nullptr,
		*FString::Printf(TEXT("/Game/PW/Psychic/%s.%s"), *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, Contact, Gain, Beat.Pitch);
	}
}

void APWPsychicFX::InitWeight()
{
	bWeighted = Quality > 0 && PWPsiWeight::Enabled.GetValueOnGameThread() != 0;
	if (!bWeighted) { return; }
	Hold = PWPsiWeight::Profile(Kind).Hold;
	if (Kind == EPWPsi::Hit && Radius < 50.f) { Hold = 0.f; }
	ImpactBeat();
	if (Kind != EPWPsi::Storm && !(Kind == EPWPsi::Burst && Angle <= 0.f)) { return; }
	if (!PWFeel::FindGround(this, Here, Ground, GroundUp, 215.f)) { return; }
	if (GroundUp.Z < 0.61) { return; }
	GroundUp.FindBestAxisVectors(GroundA, GroundB);
	if (UStaticMesh* Rock = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")))
	{
		Chips = NewObject<UInstancedStaticMeshComponent>(this);
		Chips->SetupAttachment(GetRootComponent());
		Chips->SetCanEverAffectNavigation(false);
		Chips->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Chips->SetGenerateOverlapEvents(false);
		Chips->SetCastShadow(false);
		Chips->SetStaticMesh(Rock);
		Chips->RegisterComponent();
		if (UMaterialInterface* Stone = LoadObject<UMaterialInterface>(nullptr,
			TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"), nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			if (UMaterialInstanceDynamic* Dark = Chips->CreateDynamicMaterialInstance(0, Stone))
			{
				Dark->SetVectorParameterValue(TEXT("Color"), FLinearColor(.075f,.063f,.085f));
			}
		}
	}
	UMaterialInterface* Mark = LoadObject<UMaterialInterface>(nullptr,
		TEXT("/Game/PW/Psychic/M_PW_Scar04.M_PW_Scar04"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	if (!Mark || !Plane) { return; }
	Scar = NewObject<UStaticMeshComponent>(this);
	Scar->SetupAttachment(GetRootComponent());
	Scar->SetCanEverAffectNavigation(false);
	Scar->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Scar->SetGenerateOverlapEvents(false);
	Scar->SetCastShadow(false);
	Scar->SetReceivesDecals(false);
	Scar->SetStaticMesh(Plane);
	Scar->SetVisibility(false);
	Scar->RegisterComponent();
	Scorch = Scar->CreateDynamicMaterialInstance(0, Mark);
	if (Scorch) { Scorch->SetVectorParameterValue(TEXT("Tint"), PWPsiArt::Tint(Kind, Quality)); }
}

void APWPsychicFX::DrawGround(float Seconds)
{
	if (!Chips && !Scorch) { return; }
	const float T = FMath::Max(0.f, Seconds - Hold);
	const float Span = FMath::Clamp(Radius * 0.64f, 90.f, 340.f);
	if (Scorch)
	{
		const float Scale = Span * .02f * FMath::Min(1.f, T * 9.f);
		Scar->SetVisibility(Scale > .01f);
		Scar->SetWorldTransform(FTransform(FRotationMatrix::MakeFromZ(GroundUp).ToQuat(),
			Ground + GroundUp * 1.8, FVector(Scale, Scale, 1.f)));
		Scorch->SetScalarParameterValue(TEXT("Seconds"), T);
		Scorch->SetScalarParameterValue(TEXT("Opacity"), FMath::Clamp((1.65f - T) * 1.8f, 0.f, 1.f));
	}
	if (!Chips) { return; }
	if (T >= 1.17f) { Chips->SetVisibility(false); return; }
	TArray<FTransform> Pieces;
	const int32 Count = Quality == 2 ? 23 : 10;
	Pieces.Reserve(Count);
	for (int32 i = 0; i < Count; ++i)
	{
		const float Phi = i * 2.39996f;
		const float Duration = .37f + .31f * FMath::Frac(i * .618f);
		const float V = T / Duration;
		const float Size = (3.4f + 7.1f * FMath::Frac(i * .381f)) * FMath::Clamp((1.17f - T) * 4.f, 0.f, 1.f);
		if (Size <= .01f) { continue; }
		const float Hop = V < 1.f ? V : V < 1.36f ? V - 1.f : FMath::Min(.13f, V - 1.36f);
		const float End = V < 1.f ? 1.f : V < 1.36f ? .36f : .13f;
		const float Height = 660.f * Duration * Duration * Hop * (End - Hop);
		const FVector Dir = GroundA * FMath::Cos(Phi) + GroundB * FMath::Sin(Phi);
		const FVector P = Ground + Dir * Span * (.14f + .89f * (1.f - FMath::Square(1.f - FMath::Min(1.f,V*.65f))))
			+ GroundUp * (Size * .42f + Height);
		const float Spin = FMath::Min(V, 1.49f) * (255.f + i * 13.f);
		Pieces.Emplace(FRotator(Spin, Phi * 57.f, Spin * .61f).Quaternion(), P - OriginPoint, FVector(.014f,.009f,.006f) * Size);
	}
	PWPsiArt::Flush(Chips, Pieces);
}

void APWPsychicFX::CastRecoil()
{
	if (Quality != 2 || (Kind != EPWPsi::Lance && Kind != EPWPsi::Burst &&
		Kind != EPWPsi::Scream && Kind != EPWPsi::Storm)) { return; }
	APWCharacterBase* Hero = Caster.Get();
	if (!Hero || !Hero->IsPlayerHero() || Age >= .24f)
	{
		if (bCastPose && Ghost) { Ghost->SetVisibility(false); }
		return;
	}
	if (!bCastPose && Age >= Hold)
	{
		CapturePose(Hero);
		if (Ghost) { LastPose = Ghost->GetComponentLocation(); }
		bCastPose = true;
	}
	if (!bCastPose || !Ghost || !Silhouette) { return; }
	const float V = FMath::Clamp((Age - Hold) / (.24f - Hold), 0.f, 1.f);
	const float Kick = FMath::Sin(PI * V);
	// Offset only the spectral double. The live skeleton and its sockets remain unchanged.
	const FVector Back = Hero->GetActorForwardVector() * (-14.f * Kick);
	Ghost->SetWorldLocation(LastPose + Back + FVector::UpVector * (Kind == EPWPsi::Burst ? -8.f : 4.f) * Kick);
	ShowPose(.49f * (1.f - V));
}


void APWPsychicFX::InitBrush()
{
	if (!bFine) { return; }
	static TWeakObjectPtr<UMaterialInterface> Material;
	static bool bMissing = false;
	if (bMissing) { return; }
	if (!Material.IsValid())
	{
		Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/PW/Psychic/M_PW_Brush01.M_PW_Brush01"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		bMissing = !Material.IsValid();
		if (bMissing) { return; }
	}
	UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	if (!Plane) { return; }
	Brush = NewObject<UStaticMeshComponent>(this);
	Brush->SetupAttachment(GetRootComponent());
	Brush->SetCanEverAffectNavigation(false);
	Brush->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Brush->SetGenerateOverlapEvents(false);
	Brush->SetCastShadow(false);
	Brush->SetReceivesDecals(false);
	Brush->SetVisibility(false);
	Brush->SetStaticMesh(Plane);
	Brush->RegisterComponent();
	Paint = Brush->CreateDynamicMaterialInstance(0, Material.Get());
	if (Paint) { Paint->SetVectorParameterValue(TEXT("Tint"), PWPsiArt::Tint(Kind, Quality)); }
}

bool APWPsychicFX::HasBrush() const
{
	return Paint && Brush && Brush->IsRegistered() && Brush->IsVisible() && !Brush->IsCollisionEnabled();
}

void APWPsychicFX::DrawBrush(float Fade, float U, float Fast, float H)
{
	if (!Paint) { return; }
	const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (!Camera || !PWPsiArt::BrushEnabled.GetValueOnGameThread())
	{
		Brush->SetVisibility(false);
		return;
	}
	// Indices correspond to the distance fields in build_psychic_brush.py.
	enum EMark { Flash, Beam, Wave, Orbit, Iris, Spiral, Fire, Siphon, Diamond };
	EMark Mark = Flash;
	const FVector Eye = Camera->GetCameraLocation();
	const FVector Z = FVector::UpVector;
	const FVector Path = EndPoint - Here;
	const float Pulse = FMath::Sin(4.f * Age);
	FVector Place = Here;
	FVector Normal = FVector::ZeroVector;
	float Width = 100.f, Height = 0.f, Alpha = Fade;
	switch (Kind)
	{
	case EPWPsi::Bolt:
		Width = Radius * (84.f + 8.f * Pulse);
		break;
	case EPWPsi::Hit:
	case EPWPsi::Break:
	case EPWPsi::Glance:
		Width = Radius * (0.72f + 1.8f * Fast);
		if (Kind == EPWPsi::Glance) { Alpha *= 0.43f; }
		if (Kind == EPWPsi::Break) { Mark = Wave; }
		Place += (Eye - Here).GetSafeNormal() * 14.f;
		break;
	case EPWPsi::Lance:
	case EPWPsi::Drain:
		Mark = Kind == EPWPsi::Lance ? Beam : Siphon;
		Place += Path * 0.5;
		Width = Path.Size();
		Height = Mark == Beam ? 128.f - 52.f * Fast : 84.f;
		break;
	case EPWPsi::Burst:
	case EPWPsi::Hush:
	case EPWPsi::Dread:
	case EPWPsi::Flare:
		Mark = Kind == EPWPsi::Hush ? Orbit : Kind == EPWPsi::Dread ? Spiral : Wave;
		Normal = Z;
		Place += Z * 5.f;
		Width = 2.5f * Radius * (0.06f + 0.94f * (Kind == EPWPsi::Hush ? U : Fast));
		Alpha *= Mark == Spiral ? 0.58f : 0.85f;
		break;
	case EPWPsi::Storm:
		Place += Z * 465.f;
		Normal = Z + (Eye - Place).GetSafeNormal2D() * 0.46;
		Mark = Spiral;
		Width = Radius * 1.6f * FMath::Min(1.f, 0.25f + 4.f * U);
		break;
	case EPWPsi::Scream:
		Mark = Wave;
		Normal = Path.GetSafeNormal2D();
		Place += Z * 45.f + Normal * (Radius * U * 0.62f);
		Width = 80.f + Radius * U * 0.54f;
		Height = Width * 0.75f;
		break;
	case EPWPsi::Barrier:
		if (RippleAge < 0.38f)
		{
			Normal = RippleNormal;
			Place += Normal * (H + 16.f);
			Mark = Wave;
			Width = 42.f + 310.f * RippleAge;
			Alpha *= 1.f - RippleAge / 0.38f;
		}
		else
		{
			Normal = Z;
			Place -= Z * (H - 12.f);
			Mark = Orbit;
			Width = 232.f;
			Alpha *= 0.43f;
		}
		break;
	case EPWPsi::Lift:
	case EPWPsi::Mend:
		Mark = Orbit;
		Place += Z * (Kind == EPWPsi::Lift ? 24.f * Pulse : H * (2.f * Fast - 0.85f));
		Normal = Z + (Eye - Place).GetSafeNormal2D() * 0.36;
		Width = 193.f + 19.f * Pulse;
		break;
	case EPWPsi::Aura:
	case EPWPsi::Veil:
		Mark = Kind == EPWPsi::Aura ? Fire : Orbit;
		Width = 168.f + 9.f * Pulse;
		Height = H * 2.48f;
		Alpha *= Mark == Fire ? 0.68f : 0.24f;
		break;
	case EPWPsi::Lock:
	case EPWPsi::Nightmare:
	case EPWPsi::Focus:
	case EPWPsi::Echo:
	case EPWPsi::Turn:
	case EPWPsi::Dream:
	case EPWPsi::Familiar:
		Mark = Iris;
		if (Kind == EPWPsi::Nightmare) { Mark = Spiral; }
		if (Kind == EPWPsi::Dream || Kind == EPWPsi::Echo) { Mark = Orbit; }
		if (Kind == EPWPsi::Focus || Kind == EPWPsi::Familiar) { Mark = Diamond; }
		Place += Z * (H + 39.f + Pulse * 4.f);
		Width = 72.f + 24.f * FMath::Max(0.f, 1.f - Age * 4.f);
		Height = Kind == EPWPsi::Dream ? 34.f : Width;
		Alpha *= 0.8f;
		break;
	}

	const FVector View = (Eye - Place).GetSafeNormal(UE_SMALL_NUMBER, Z);
	if (Normal.IsNearlyZero()) { Normal = View; }
	const FVector Across = FVector::CrossProduct(Z, Normal).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
	const bool bRibbon = Mark == Beam || Mark == Siphon;
	if (!bRibbon) { Alpha *= FMath::Clamp((float(FVector::Dist(Eye, Place)) - 35.f) / 85.f, 0.f, 1.f); }
	Brush->SetVisibility(Width > 0.1f && Alpha > 0.005f);
	if (!Brush->IsVisible()) { return; }
	const FQuat Orientation = bRibbon ? FRotationMatrix::MakeFromXZ(Path, View).ToQuat()
		: FRotationMatrix::MakeFromZX(Normal, Across).ToQuat();
	Brush->SetWorldTransform(FTransform(Orientation, Place, FVector(Width * 0.01f, (Height > 0.f ? Height : Width) * 0.01f, 1.f)));
	Paint->SetScalarParameterValue(TEXT("Motif"), float(Mark));
	Paint->SetScalarParameterValue(TEXT("Seconds"), Age);
	Paint->SetScalarParameterValue(TEXT("Opacity"), Alpha);
}


void APWPsychicFX::Line(FVector A, FVector B, float Width, bool bCore)
{
	const FVector D = B - A;
	const double Length = D.Size();
	if (Length < 0.05 || Width <= 0.f) { return; }
	(bCore ? InnerLines : OuterLines).Emplace(FRotationMatrix::MakeFromZ(D).ToQuat(),
		(A + B) * 0.5 - OriginPoint, FVector(Width, Width, Length + Width * 0.22) * 0.01);
}

void APWPsychicFX::Arc(FVector Center, FVector X, FVector Y, float Size, float Width, bool bCore, float Start, float Sweep)
{
	const float Density = Size > 350.f ? 7.f : 3.8f;
	const int32 Count = FMath::Max(4, FMath::CeilToInt(FMath::Abs(Sweep) * Density * (bFine ? 1.f : 0.55f)));
	FVector Previous = Center + Size * (X * FMath::Cos(Start) + Y * FMath::Sin(Start));
	for (int32 i = 1; i <= Count; ++i)
	{
		const float T = Start + Sweep * i / Count;
		const FVector Next = Center + Size * (X * FMath::Cos(T) + Y * FMath::Sin(T));
		Line(Previous, Next, Width, bCore);
		Previous = Next;
	}
}

void APWPsychicFX::Spray(FVector Center, float Distance, float Phase, int32 Count, float Rise)
{
	for (int32 i = 0; i < Count; i += bFine ? 1 : 2)
	{
		const FVector D = PWPsiArt::Radial(i * 2.39996f) * Distance * (0.6f + 0.4f * FMath::Sin(5.f * i))
			+ FVector::UpVector * Rise * FMath::Cos(11.f * i);
		Line(Center + D * Phase, Center + D * (Phase + 0.13f), 1.5f + i % 3, (i % 3) == 0);
	}
}

void APWPsychicFX::Draw()
{
	using PWPsiArt::Radial;
	OuterLines.Reset();
	InnerLines.Reset();
	const FVector X = FVector::ForwardVector, Y = FVector::RightVector, Z = FVector::UpVector;
	// Hold the illustrated impact only. Age, actor movement and combat run normally.
	const float T = Hold > 0.f ? Life * FMath::Max(0.f, Age - Hold) / FMath::Max(.001f, Life - Hold) : Age;
	const bool bToggle = Kind == EPWPsi::Aura || Kind == EPWPsi::Veil;
	const float U = bToggle ? 0.f : FMath::Clamp(T / Life, 0.f, 1.f);
	const float Fast = Hold > 0.f ? 1.f - FMath::Square(FMath::Square(1.f - U)) : 1.f - FMath::Square(1.f - U);
	const float Fade = bToggle ? 1.f : FMath::Min(1.f, (Life - T) / FMath::Min(0.5f, Life * 0.64f));
	const float Strength = ((Life > 2.f || bToggle) && Kind != EPWPsi::Bolt) ? 0.55f + 0.1f * FMath::Cos(4.f * T) : 1.f;
	const APWCharacterBase* Pawn = Cast<APWCharacterBase>(Anchor.Get());
	const float H = Pawn ? Pawn->GetSimpleCollisionHalfHeight() : 90.f;
	const FVector Head = Here + Z * (0.86f * H);
	const FVector Foot = Here - Z * (H - 6.f);
	switch (Kind)
	{
	case EPWPsi::Bolt:
	{
		const FVector Axis = Anchor.IsValid() ? Anchor->GetVelocity().GetSafeNormal(UE_SMALL_NUMBER, X) : X;
		FVector A, B;
		Axis.FindBestAxisVectors(A, B);
		Line(Here + Axis * 12.f, Here - Axis * 32.f, 8.f * Radius, true);
		for (int32 Side : {-1, 1})
		{
			FVector Prev = Here;
			for (int32 i = 1; i <= 12; ++i)
			{
				const float Phi = T * 27.f - i * 0.61f;
				const FVector P = Here - Axis * (i * 9.f) + (A * FMath::Cos(Phi) + B * FMath::Sin(Phi)) * (Side * 11.f * Radius);
				Line(Prev, P, (4.6f - 0.32f * i) * Radius);
				Prev = P;
			}
		}
		break;
	}
	case EPWPsi::Glance:
		Spray(Here, Radius, U, 5, 20.f);
		break;
	case EPWPsi::Hit:
	case EPWPsi::Break:
		Spray(Here, Radius, Fast, 19, Radius);
		if (Kind == EPWPsi::Hit)
		{
			Arc(Here, Radial(0.7f), Z, Radius * Fast, 3.f, true, T * 7.f, 4.6f);
			Arc(Here, X, Y, Radius * (0.1f + Fast), 3.f);
		}
		break;
	case EPWPsi::Drain:
	case EPWPsi::Lance:
	{
		const bool bDrain = Kind == EPWPsi::Drain;
		const FVector Path = EndPoint - Here;
		const FVector Axis = Path.GetSafeNormal(UE_SMALL_NUMBER, X);
		FVector A, B;
		Axis.FindBestAxisVectors(A, B);
		if (!bDrain)
		{
			Line(Here, EndPoint, 12.f * Fade, true);
			Line(Here, EndPoint, 27.f * Fade);
			for (int32 i = 0; i < 4; ++i)
			{
				Arc(Here + Path * ((i + Fast) / 5.f), A, B, 27.f + 40.f * U, 3.f, false, i + T * 9.f, 4.8f);
			}
		}
		for (int32 j = 0; j < (bFine ? 3 : 2); ++j)
		{
			FVector Prev = Here;
			const int32 Steps = bFine ? 32 : 18;
			for (int32 i = 1; i <= Steps; ++i)
			{
				const float V = float(i) / Steps;
				const float Phi = j * 2.094f + V * (bDrain ? 11.f : 25.f) - T * 17.f;
				const FVector P = Here + Path * V + (A * FMath::Cos(Phi) + B * FMath::Sin(Phi)) *
					(FMath::Sin(PI * V) * (bDrain ? 52.f : 24.f));
				const bool bPacket = bDrain && FMath::Abs(V - FMath::Frac(2.f * U + j / 3.f)) < 0.06f;
				Line(Prev, P, bPacket ? 9.f : 3.5f, bPacket);
				Prev = P;
			}
		}
		break;
	}
	case EPWPsi::Burst:
	case EPWPsi::Dread:
	case EPWPsi::Flare:
	case EPWPsi::Hush:
	{
		const bool bSoft = Kind == EPWPsi::Hush;
		const float Wave = Radius * (0.06f + 0.94f * (bSoft ? U : Fast));
		Arc(Here, X, Y, Wave, bSoft ? 3.f : 8.f);
		Arc(Here + Z * 6.f, X, Y, Wave * 0.88f, 2.f, true, T, 4.9f);
		if (Kind == EPWPsi::Burst)
		{
			Spray(Here + Z * (FMath::Sin(PI * U) * 45.f), Radius, Fast * 0.86f, 26, 20.f);
			if (Angle > 0.f) { Arc(Here, X, Z, Wave, 4.f); Arc(Here, Y, Z, Wave, 4.f); }
		}
		else
		{
			for (int32 i = 0; i < 16; ++i)
			{
				const FVector Base = Here + Radial(i * 2.4f) * Wave;
				const float Height = (Kind == EPWPsi::Dread ? 100.f : 40.f) * (1.f + FMath::Sin(i * 4.f + T * 6.f));
				Line(Base, Base + Z * (bSoft ? -Height : Height) + Radial(i) * 10.f, bSoft ? 2.f : 4.f);
			}
		}
		break;
	}
	case EPWPsi::Lift:
		for (int32 i = 0; i < 3; ++i)
		{
			Arc(Here + Z * ((i - 1) * 30.f), Radial(T * 5.f + i), Radial(T * 5.f + i + PI / 2.f) + Z * 0.28, 54.f, 4.f, i == 1, T, 5.1f);
		}
		for (int32 i = 0; i < 8; ++i)
		{
			const FVector P = Foot + Radial(0.7854f * i) * 39.f;
			Line(P, P - Z * (40.f + 100.f * FMath::Frac(T * 3.f + i * 0.37f)), 2.f);
		}
		break;
	case EPWPsi::Mend:
		for (int32 j = 0; j < 3; ++j)
		{
			const float V = FMath::Frac(U + j / 3.f);
			Arc(Foot + Z * (2.f * H * V), X, Y, 64.f - V * 38.f, 3.f, false, j * 2.f + T * 6.f, 4.1f);
		}
		Spray(Here, 115.f, 1.f - Fast, 22, H);
		break;
	case EPWPsi::Scream:
	{
		const FVector F = (EndPoint - Here).GetSafeNormal2D();
		const FVector R = FVector::CrossProduct(Z, F);
		for (int32 i = 0; i < 3; ++i)
		{
			const float V = FMath::Clamp((U - 0.12f * i) / 0.74f, 0.f, 1.f);
			if (V <= 0.f) { continue; }
			const FVector C = Here + Z * (45.f * (1.f - V));
			Arc(C, F, R, Radius * V, 10.f - 2.f * i, i == 1, -Angle, 2.f * Angle);
			for (int32 Side : {-1, 1})
			{
				const FVector Edge = F * FMath::Cos(Angle) + R * (Side * FMath::Sin(Angle));
				Line(C + Edge * (Radius * V * 0.68f), C + Edge * (Radius * V), 3.f, true);
			}
		}
		Arc(Here + Z * 55.f, R, Z, 20.f + 48.f * U, 3.f);
		break;
	}
	case EPWPsi::Storm:
	{
		const FVector Sky = Here + Z * 490.f;
		for (int32 j = 0; j < 4; ++j)
		{
			const float Phi = j * PI * 0.5f + T * 5.f;
			Arc(Sky - Z * (32.f * j), X, Y, Radius * (0.62f - j * 0.1f), 8.f, j == 2, Phi, 4.3f);
			FVector Prev = Here;
			for (int32 i = 1; i <= 10; ++i)
			{
				const FVector P = Here + Z * (49.f * i) + Radial(Phi + 0.5f * i) * (i * 21.f)
					+ Radial(17.f * i + j + FMath::FloorToInt(T * 14.f)) * 43.f;
				Line(Prev, P, 5.f + j, j == 0);
				Prev = P;
			}
		}
		Arc(Here, X, Y, Radius * FMath::Min(1.f, Fast * 2.f), 9.f);
		Spray(Here, Radius, Fast, 24, 130.f);
		break;
	}
	case EPWPsi::Barrier:
		for (int32 i = 0; i < 3; ++i)
		{
			Arc(Here, Radial(i * PI / 3.f + T * 0.52f), Z, H + 16.f, 2.f, false, i + T, 4.65f);
		}
		if (RippleAge < 0.38f)
		{
			const float V = RippleAge / 0.38f;
			FVector A, B;
			RippleNormal.FindBestAxisVectors(A, B);
			const FVector Contact = Here + RippleNormal * (H + 16.f);
			Arc(Contact, A, B, 6.f + 48.f * V, 5.f * (1.f - V), true);
			Arc(Contact, A, B, 4.f + 32.f * V, 3.f * (1.f - V));
		}
		break;
	case EPWPsi::Lock:
		for (int32 i = 0; i < 3; ++i)
		{
			Arc(Head, Radial(T + i * PI / 3.f), Z, 27.f, 2.f, i == 0, i, 6.2f - U * U * 2.f);
		}
		Arc(Here, X, Y, 41.f, 3.f);
		break;
	case EPWPsi::Nightmare:
		for (int32 i = 0; i < 6; ++i)
		{
			const FVector D = Radial(T + i * PI / 3.f);
			const FVector Hook = Here + D * (50.f + 8.f * FMath::Sin(7.f * T + i));
			Line(Foot + D * 28.f, Hook, 5.f);
			Line(Hook, Head + D * 14.f, 2.f);
		}
		break;
	case EPWPsi::Focus:
	case EPWPsi::Turn:
	{
		const bool bTurn = Kind == EPWPsi::Turn;
		const FVector Crown = Head + Z * (bTurn ? 54.f : 23.f);
		Arc(Crown, X, Y, 27.f, 2.f);
		for (int32 i = 0; i < 5; ++i)
		{
			const float Phi = i * 2.f * PI / 5.f + T;
			const FVector Tip = Crown + Radial(Phi) * (bTurn ? 5.f : 34.f) + Z * (bTurn ? -31.f : 16.f);
			Line(Crown + Radial(Phi - 0.5f) * 27.f, Tip, 2.f, true);
			Line(Crown + Radial(Phi + 0.5f) * 27.f, Tip, 2.f);
		}
		if (!bTurn && Pawn) { Arc(Pawn->GetMuzzleLocation(), X, Z, 14.f, 2.f, true, T * 6.f, 4.f); }
		break;
	}
	case EPWPsi::Echo:
	case EPWPsi::Veil:
	{
		const bool bEcho = Kind == EPWPsi::Echo;
		for (int32 i = 0; i < 5; ++i)
		{
			const float V = FMath::Frac(T * 0.65f + i * 0.2f);
			const FVector C = Foot + Z * (H * 2.f * (bEcho ? V : 1.f - V));
			Arc(C, X, Y, 37.f + 9.f * FMath::Sin(PI * V), 1.8f, bEcho && i == 2, i * 2.4f + T * 3.f, bEcho ? 3.4f : 1.5f);
		}
		if (bEcho && T < 0.4f) { Line(EndPoint + (Here - EndPoint) * (T / 0.4f), Here, 5.f, true); }
		break;
	}
	case EPWPsi::Aura:
		for (int32 i = 0; i < 12; ++i)
		{
			const float V = FMath::Frac(T * 1.5f + i * 0.38f);
			const FVector P = Here + Radial(T + i * 2.4f) * 45.f + Z * ((V - 0.4f) * H);
			const FVector Bend = P + Z * 18.f + Radial(T * 8.f + i) * 9.f;
			Line(P, Bend, 5.f * (1.f - V));
			Line(Bend, P + Z * 36.f, 2.f * (1.f - V), true);
		}
		Arc(Foot, X, Y, Radius, 1.5f, false, T, 4.4f);
		break;
	case EPWPsi::Dream:
		for (int32 j = 0; j < 2; ++j)
		{
			Arc(Head + Z * (32.f + 9.f * FMath::Sin(T * 2.f + j)), Radial(j * PI / 2.f + T * 0.3f), Z,
				16.f, 2.f, j == 0, 0.85f, 4.3f);
		}
		break;
	case EPWPsi::Familiar:
		for (int32 i = 0; i < 4; ++i)
		{
			const FVector P = Here + Radial(T * 2.f + i * PI / 2.f) * (49.f + 120.f * FMath::Max(0.f, 1.f - T * 2.f))
				+ Z * (28.f * FMath::Sin(T * 4.f + i));
			const FVector Side = Radial(T + i) * 9.f;
			for (int32 Sign : {-1, 1})
			{
				Line(P + Z * 18.f, P + Side * Sign, 3.f);
				Line(P - Z * 18.f, P + Side * Sign, 2.f, true);
			}
		}
		if (T < 0.75f) { Arc(Here, Y, Z, 115.f * (1.f - T / 0.75f), 6.f, false, T * 8.f, 5.4f); }
		break;
	}
	FLinearColor Color = PWPsiArt::Tint(Kind, Quality) * (Strength * 3.f);
	if (bWeighted)
	{
		DrawGround(Age);
		CastRecoil();
	}
	DrawBrush(Fade, U, Fast, H);
	if (Quality)
	{
		DrawCast();
		DrawDetail(U, Fast, H);
		DrawVolume(Fade, U, Fast, H);
	}
	Color.A = Fade * Strength * 0.68f;
	if (bEnergy)
	{
		Wash->SetScalarParameterValue(TEXT("Fade"), Fade * Strength);
		Hot->SetScalarParameterValue(TEXT("Fade"), Fade);
	}
	else
	{
		if (Wash) { Wash->SetVectorParameterValue(TEXT("Color"), Color); }
		if (Hot) { Hot->SetVectorParameterValue(TEXT("Color"), FLinearColor(3.f, 2.4f, 3.f, Fade * 0.84f)); }
	}
	if (Light)
	{
		const float Pulse = Kind == EPWPsi::Bolt ? 0.48f : FMath::Square(1.f - Fast);
		const float Bright = bNewLight ? (Kind == EPWPsi::Familiar ? FMath::Max(0.f, 1.f - T * 1.6f) : Pulse) : Pulse;
		if (Quality)
		{
			FVector Lamp = Here;
			if (Kind == EPWPsi::Storm || Kind == EPWPsi::Burst) { Lamp += Z * 95.f; }
			if (Kind == EPWPsi::Drain) { Lamp += (EndPoint - Here) * U; }
			if (Kind == EPWPsi::Scream) { Lamp += (EndPoint - Here).GetSafeNormal2D() * Radius * U * 0.55f; }
			Light->SetWorldLocation(Lamp);
			Light->SetVisibility(Bright > 0.01f);
		}
		Light->SetIntensity((bNewLight ? 2100.f : 4200.f) * Bright);
	}
	PWPsiArt::Flush(Ink, OuterLines);
	PWPsiArt::Flush(Core, InnerLines);
}

void APWPsychicFX::ShowPose(float Opacity)
{
	if (!Ghost || !Silhouette) { return; }
	Ghost->SetVisibility(Opacity > 0.f);
	if (bShellPose)
	{
		Silhouette->SetVectorParameterValue(TEXT("Tint"), PWPsiArt::Tint(Kind, Quality));
		Silhouette->SetScalarParameterValue(TEXT("Seconds"), Age);
		Silhouette->SetScalarParameterValue(TEXT("Opacity"), Opacity);
		Silhouette->SetScalarParameterValue(TEXT("Motif"), 4.f);
	}
	else { Silhouette->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.3f, 2.f, Opacity * 0.3f)); }
}

void APWPsychicFX::InitVolume()
{
	const bool bLens = Kind == EPWPsi::Lift || Kind == EPWPsi::Veil;
	if (!bLens && Kind != EPWPsi::Barrier && Kind != EPWPsi::Burst && Kind != EPWPsi::Familiar &&
		Kind != EPWPsi::Hush && Kind != EPWPsi::Storm && Kind != EPWPsi::Scream &&
		Kind != EPWPsi::Dread && Kind != EPWPsi::Bolt && Kind != EPWPsi::Aura) { return; }
	if (Quality == 1 && Kind != EPWPsi::Barrier && Kind != EPWPsi::Familiar && Kind != EPWPsi::Burst) { return; }
	UMaterialInterface* Film = LoadObject<UMaterialInterface>(nullptr, bLens ?
		TEXT("/Game/PW/Psychic/M_PW_PsiLens03.M_PW_PsiLens03") :
		TEXT("/Game/PW/Psychic/M_PW_PsiShell03.M_PW_PsiShell03"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (!Film || !Sphere) { return; }
	Volume = NewObject<UStaticMeshComponent>(this);
	Volume->SetupAttachment(GetRootComponent());
	Volume->SetCanEverAffectNavigation(false);
	Volume->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Volume->SetGenerateOverlapEvents(false);
	Volume->SetCastShadow(false);
	Volume->SetReceivesDecals(false);
	Volume->SetVisibility(false);
	Volume->SetStaticMesh(Sphere);
	Volume->RegisterComponent();
	Surface = Volume->CreateDynamicMaterialInstance(0, Film);
	if (Surface) { Surface->SetVectorParameterValue(TEXT("Tint"), PWPsiArt::Tint(Kind, Quality)); }
}

bool APWPsychicFX::HasVolume() const
{
	return Surface && Volume && Volume->IsRegistered() && Volume->IsVisible() && !Volume->IsCollisionEnabled();
}

void APWPsychicFX::DrawVolume(float Fade, float U, float Fast, float H)
{
	if (!Surface) { return; }
	const FVector Z = FVector::UpVector;
	FVector Center = Here;
	FVector Extent(1.f);
	FQuat Rotation = FQuat::Identity;
	float Pattern = 0.f, Opacity = Fade, Pulse = 0.f;
	switch (Kind)
	{
	case EPWPsi::Bolt:
		Extent = FVector(23.f * Radius);
		Pulse = 0.52f;
		break;
	case EPWPsi::Barrier:
		Extent = FVector(H + 14.f);
		Pulse = FMath::Max(0.f, 1.f - RippleAge / 0.38f);
		Opacity *= 0.52f + 0.46f * Pulse;
		break;
	case EPWPsi::Lift:
	case EPWPsi::Veil:
		Pattern = 1.f;
		Extent = FVector(60.f, 58.f, H + 8.f);
		Surface->SetScalarParameterValue(TEXT("Bend"), 1.f + Fade * (0.021f + 0.007f * FMath::Sin(Age * 7.f)));
		break;
	case EPWPsi::Burst:
		Extent = FVector(Radius * (0.06f + 0.94f * Fast));
		if (Angle <= 0.f) { Extent.Z *= 0.49; Pattern = 5.f; }
		Opacity *= 0.48f;
		break;
	case EPWPsi::Hush:
	case EPWPsi::Dread:
		Pattern = 2.f;
		Center += Z * 18.f;
		Extent = FVector(Radius * (0.06f + 0.94f * (Kind == EPWPsi::Hush ? U : Fast)));
		Extent.Z = 86.f;
		break;
	case EPWPsi::Scream:
	{
		const FVector Axis = (EndPoint - Here).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
		Center += Axis * Radius * U * 0.62f + Z * 45.f;
		float R = 32.f + Radius * U * 0.22f;
		Extent = FVector(R, R * 0.75f, 19.f);
		Rotation = FRotationMatrix::MakeFromZ(Axis).ToQuat();
		Opacity *= 0.55f;
		break;
	}
	case EPWPsi::Storm:
		Pattern = 3.f;
		Center += Z * 472.f;
		Extent = FVector(Radius * 0.54f * FMath::Min(1.f, 0.25f + 4.f * U));
		Extent.Z = 48.f;
		break;
	case EPWPsi::Familiar:
	{
		if (Age >= 0.86f) { Volume->SetVisibility(false); return; }
		Pattern = 3.f;
		const FVector Face = (EndPoint - Here).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
		Center -= Face * 57.f;
		Rotation = FRotationMatrix::MakeFromZX(Face, FVector::CrossProduct(Z, Face)).ToQuat();
		const float Open = FMath::Min(1.f, FMath::Min(Age * 7.f, (0.86f - Age) * 3.4f));
		Extent = FVector(85.f * Open + 1.f, H + 34.f, 12.f);
		Opacity *= Open;
		break;
	}
	case EPWPsi::Aura:
		Pattern = 2.f;
		Center -= Z * H * 0.56f;
		Extent = FVector(77.f, 77.f, 64.f);
		break;
	default: return;
	}
	Volume->SetVisibility(Opacity > 0.01f);
	Volume->SetWorldTransform(FTransform(Rotation, Center, Extent * 0.02));
	Surface->SetScalarParameterValue(TEXT("Motif"), Pattern);
	Surface->SetScalarParameterValue(TEXT("Seconds"), Age);
	Surface->SetScalarParameterValue(TEXT("Opacity"), Opacity);
	Surface->SetScalarParameterValue(TEXT("Surge"), Pulse);
}

void APWPsychicFX::DrawTail(float DeltaSeconds)
{
	TailAge += DeltaSeconds;
	const float V = TailAge / (Kind == EPWPsi::Bolt ? 0.17f : 0.32f);
	if (Chips || Scorch)
	{
		DrawGround(Age + TailAge);
		if (V >= 1.f && Age + TailAge < 1.78f)
		{
			Ink->SetVisibility(false);
			Core->SetVisibility(false);
			return;
		}
	}
	if (V >= 1.f) { Destroy(); return; }
	OuterLines.Reset();
	InnerLines.Reset();
	const float Left = 1.f - V;
	const FVector Z = FVector::UpVector;
	if (Kind == EPWPsi::Bolt)
	{
		for (int32 i = 1; i < History.Num(); ++i)
		{
			Line(History[i-1], History[i], 5.f * FMath::Max(0.f, float(i) / History.Num() - V));
		}
	}
	else
	{
		for (int32 i = 0; i < 16; ++i)
		{
			const FVector Dir = PWPsiArt::Radial(2.4f * i);
			FVector Point = Here + Dir * (Radius * (0.62f + 0.31f * FMath::Sin(i * 8.f)));
			if (Kind == EPWPsi::Lance || Kind == EPWPsi::Drain) { Point = Here + (EndPoint - Here) * ((i + V) / 16.f); }
			if (Kind == EPWPsi::Scream) { Point = Here + (EndPoint - Here).GetSafeNormal2D() * Radius * 0.62f + Dir * 83.f; }
			if (Kind == EPWPsi::Mend) { Point = Here + Dir * 48.f; }
			Point += Z * (V * (29.f + 7.f * i)) + Dir * (V * 25.f);
			Line(Point, Point + Z * (Left * 13.f), Left * 2.7f, i % 3 == 0);
		}
	}
	if (bEnergy)
	{
		Wash->SetScalarParameterValue(TEXT("Fade"), 0.49f * Left);
		Hot->SetScalarParameterValue(TEXT("Fade"), 0.42f * Left);
	}
	PWPsiArt::Flush(Ink, OuterLines);
	PWPsiArt::Flush(Core, InnerLines);
}

// Subdivide the stroke in a local basis. The pattern changes in discrete frames,
// independently of frame rate and the gameplay random stream.
void APWPsychicFX::Fork(FVector Start, FVector End, float Spread, float Width, int32 Seed)
{
	const FVector Path = End - Start;
	if (Path.Size() < 2.) { return; }
	FVector A, B;
	Path.GetSafeNormal().FindBestAxisVectors(A, B);
	const float Frame = FMath::FloorToInt(Age * 17.f) + Seed * 27.f;
	const int32 N = Quality == 2 ? 9 : 5;
	FVector Last = Start;
	for (int32 i = 1; i <= N; ++i)
	{
		const float V = float(i) / N;
		const float K = Frame * 5.3f + i * 17.63f;
		const FVector Offset = A * FMath::Sin(K) + B * FMath::Cos(K * 1.73f);
		const FVector P = Start + Path * V + Offset * (Spread * FMath::Sin(PI * V));
		const float W = Width * (1.f - 0.74f * V);
		Line(Last, P, W);
		if (Quality == 2)
		{
			Line(Last, P, W * 0.4f, true);
			if (i == 3 || i == 6)
			{
				const FVector Joint = P + Offset * Spread * 1.75f + Path * 0.064f;
				Line(P, Joint, W * 0.57f);
				Line(Joint, Joint + Path * 0.072f + A * Spread * FMath::Cos(K), W * 0.25f, true);
			}
		}
		Last = P;
	}
}

void APWPsychicFX::DrawCast()
{
	const bool bFocus = Kind == EPWPsi::Focus;
	if ((!bFocus && Age >= 0.23f) || Kind == EPWPsi::Hit || Kind == EPWPsi::Glance ||
		Kind == EPWPsi::Break || Kind == EPWPsi::Nightmare || Kind == EPWPsi::Dream ||
		Kind == EPWPsi::Flare) { return; }
	const APWCharacterBase* Hero = Caster.Get();
	if (!Hero || !Hero->IsPlayerHero()) { return; }
	const USkeletalMeshComponent* Body = Hero->GetMesh();
	const FVector Z = FVector::UpVector;
	const FVector Front = Hero->GetActorForwardVector();
	const FVector Side = Hero->GetActorRightVector();
	const FVector Chest = Hero->GetActorLocation() + Z * (Hero->GetSimpleCollisionHalfHeight() * 0.48f);
	const float V = FMath::Min(1.f, Age / 0.135f);
	const float Glow = FMath::Max(bFocus ? 0.64f : 0.f, 1.f - FMath::Abs(Age - 0.135f) / 0.095f);
	for (int32 Sign : {-1, 1})
	{
		const FName HandName = Sign < 0 ? TEXT("hand_l") : TEXT("hand_r");
		const FName ArmName = Sign < 0 ? TEXT("lowerarm_l") : TEXT("lowerarm_r");
		const FName EyeName = Sign < 0 ? TEXT("eye_l") : TEXT("eye_r");
		const FVector Hand = Body && Body->DoesSocketExist(HandName) ? Body->GetSocketLocation(HandName) :
			Chest + Front * 44.f + Side * (Sign * 29.f);
		const FVector Arm = Body && Body->DoesSocketExist(ArmName) ? Body->GetSocketLocation(ArmName) :
			Hand - Front * 28.f;
		const FVector Eye = Body && Body->DoesSocketExist(EyeName) ? Body->GetSocketLocation(EyeName) :
			Chest + Z * (Hero->GetSimpleCollisionHalfHeight() * 0.37f) + Front * 12.f + Side * (Sign * 3.7f);
		Line(Eye, Eye + Front * 3.f + Side * (Sign * Glow * 8.f), 1.55f * Glow, true);
		if (Glow > 0.12f) { Fork(Arm, Hand, 3.6f, 2.6f * Glow, Sign); }
		for (int32 j = 0; j < 6; ++j)
		{
			const float AngleRad = j * 2.4f + Age * 12.f;
			const FVector D = PWPsiArt::Radial(AngleRad) + Z * FMath::Sin(j * 3.8f);
			const float R = 4.f + 43.f * (1.f - V * V);
			Line(Hand + D * R, Hand + D * (R + 7.f), 1.9f * (1.f - V));
		}
		Line(Hand - Z * 9.f, Hand + Z * 9.f, 6.f * Glow, true);
	}
}

void APWPsychicFX::DrawDetail(float U, float Fast, float H)
{
	using PWPsiArt::Radial;
	const FVector X = FVector::ForwardVector, Y = FVector::RightVector, Z = FVector::UpVector;
	const FVector Head = Here + Z * (0.86f * H);
	const FVector Foot = Here - Z * (H - 6.f);
	const float T = Age;
	const int32 Count = Quality == 2 ? 16 : 8;
	switch (Kind)
	{
	case EPWPsi::Bolt:
		for (int32 i = 1; i < History.Num(); ++i)
		{
			Line(History[i-1], History[i], 5.f * i / History.Num());
		}
		if (History.Num() > 2) { Fork(Here, History[0], 16.f, 3.f, 7); }
		break;
	case EPWPsi::Lance:
	case EPWPsi::Drain:
	{
		const FVector Path = EndPoint - Here;
		if (Path.Size() < 1.) { break; }
		FVector A, B;
		Path.GetSafeNormal().FindBestAxisVectors(A, B);
		if (Kind == EPWPsi::Lance)
		{
			Fork(Here, EndPoint, 53.f, 7.f, 1);
			Fork(EndPoint, Here, 37.f, 5.f, 5);
			for (int32 i = 0; i < 3; ++i)
			{
				const FVector P = Here + Path * (0.018f + U * 0.12f + i * 0.018f);
				Arc(P, A, B, 22.f + i * 14.f, 5.f * (1.f - U), true, i * 2.f - T * 11.f, 3.9f);
			}
		}
		else
		{
			for (int32 i = 0; i < 3; ++i)
			{
				const float V = FMath::Frac(U * 2.f + i / 3.f);
				const float Phi = i * 2.094f + V * 11.f - T * 17.f;
				const FVector Center = Here + Path * V + (A * FMath::Cos(Phi) + B * FMath::Sin(Phi)) * (52.f * FMath::Sin(PI * V));
				Line(Center, Center - Path.GetSafeNormal() * 21.f, 12.f, true);
				Arc(Center, A, B, 14.f, 2.7f, false, Phi, 4.7f);
			}
		}
		break;
	}
	case EPWPsi::Hit:
	case EPWPsi::Glance:
	case EPWPsi::Break:
	{
		const FVector Axis = EndPoint.GetSafeNormal(UE_SMALL_NUMBER, Z);
		FVector A, B;
		Axis.FindBestAxisVectors(A, B);
		const float Scale = Kind == EPWPsi::Glance ? 0.4f : 1.f;
		for (int32 i = 0; i < Count; ++i)
		{
			const FVector Dir = A * FMath::Cos(i * 2.4f) + B * FMath::Sin(i * 2.4f) - Axis * (0.5f + 0.42f * FMath::Sin(float(i)));
			const FVector P = Here + Dir * Radius * (0.24f + Fast * (1.f + 0.32f * FMath::Sin(6.9f * i)));
			Line(P, P - Dir * Radius * 0.27f, Scale * 4.f * (1.f - U), i % 2 == 0);
			if (i < 3) { Fork(Here, P, Radius * 0.12f, Scale * 3.6f, i); }
		}
		break;
	}
	case EPWPsi::Burst:
	case EPWPsi::Flare:
	case EPWPsi::Lift:
	{
		const bool Lifted = Kind == EPWPsi::Lift;
		for (int32 i = 0; i < Count; ++i)
		{
			const float Phase = 2.4f * i;
			const FVector D = Radial(Phase + (Lifted ? T * 2.4f : 0.f));
			const float V = Lifted ? FMath::Frac(T * 0.73f + i * 0.38f) : U;
			const float R = Lifted ? 69.f + 18.f * FMath::Sin(T + i) : Radius * Fast * (0.77f + 0.19f * FMath::Sin(float(i)));
			const float Rise = Lifted ? 183.f * V : FMath::Sin(PI * V) * (77.f + 53.f * FMath::Cos(float(i)));
			const FVector P = (Lifted ? Foot : Here) + D * R + Z * Rise;
			const FVector Edge = Radial(Phase + T * 12.f) * (6.f + 4.f * FMath::Cos(float(i)));
			Line(P - Edge, P + Edge, 4.f, i % 4 == 0);
			Line(P + Edge, P + Z * 8.f, 2.1f);
			if (i % 4 == 0) { Fork(P, P - D * 39.f - Z * 25.f, 7.f, 2.4f, i); }
		}
		if (Kind == EPWPsi::Burst)
		{
			for (int32 i = 0; i < 4; ++i)
			{
				Arc(Here, Radial(i * PI * 0.25f), Z * (Angle > 0.f ? 1.f : 0.49f), Radius * (0.06f + 0.94f * Fast), 3.4f, i == 1, 0.f, PI);
			}
		}
		break;
	}
	case EPWPsi::Mend:
	case EPWPsi::Aura:
	case EPWPsi::Dream:
	case EPWPsi::Hush:
	{
		const bool Fire = Kind == EPWPsi::Aura;
		const bool Mist = Kind == EPWPsi::Hush;
		for (int32 i = 0; i < Count; ++i)
		{
			const float V = FMath::Frac(T * (Fire ? 1.1f : 0.61f) + i * 0.382f);
			const float Phi = i * 2.4f + V * (Fire ? 1.3f : 5.f);
			const float R = Mist ? Radius * U * (0.61f + 0.32f * FMath::Sin(float(i))) : 47.f + 12.f * FMath::Sin(Phi);
			const FVector P = (Mist ? Here : Foot) + Radial(Phi) * R + Z * (V * (Mist ? 95.f : H * 2.4f));
			const float W = FMath::Sin(PI * V);
			Line(P, P + Z * (Fire ? 17.f : 9.f), W * 3.f, i % 3 == 0);
			if (Kind == EPWPsi::Mend) { Line(P - X * 5.f + Z * 4.f, P + X * 5.f + Z * 4.f, W * 2.6f, true); }
			if (Fire && i % 4 == 0) { Fork(P, P + Z * 42.f + Radial(T + i) * 13.f, 6.f, W * 4.f, i); }
		}
		if (Kind == EPWPsi::Mend)
		{
			for (int32 j = 0; j < 2; ++j)
			{
				FVector Prev = Foot;
				for (int32 i = 1; i <= 22; ++i)
				{
					const float V = i / 22.f;
					const FVector P = Foot + Z * H * 2.25f * V * Fast + Radial(V * 8.f + T * 7.f + j * PI) * FMath::Sin(V * PI) * 62.f;
					Line(Prev, P, 5.5f * (1.f - V), j == 1);
					Prev = P;
				}
			}
		}
		break;
	}
	case EPWPsi::Scream:
	{
		const FVector Axis = (EndPoint - Here).GetSafeNormal2D();
		const FVector Across = FVector::CrossProduct(Z, Axis);
		for (int32 i = 0; i < 4; ++i)
		{
			const float V = FMath::Clamp((U - i * 0.1f) / 0.84f, 0.f, 1.f);
			if (V <= 0.f || V >= 1.f) { continue; }
			const FVector P = Here + Axis * V * Radius * 0.77f + Z * 47.f;
			Arc(P, Across, Z * 0.52f, V * Radius * FMath::Sin(Angle), 6.f * (1.f - V), i == 1, T * 9.f + i, 5.6f);
		}
		break;
	}
	case EPWPsi::Storm:
		for (int32 j = 0; j < (Quality == 2 ? 5 : 3); ++j)
		{
			const FVector Top = Here + Z * 472.f + Radial(j * 2.4f + T * 5.f) * Radius * 0.52f;
			const FVector StrikePoint = Here + Radial(j * 2.4f + T * 2.f) * Radius * (0.6f + 0.23f * FMath::Cos(float(j)));
			Fork(Top, StrikePoint, 42.f, 9.f, j);
			Fork(Top, Top + Radial(j * 2.4f + T * 5.f) * Radius * 0.43f, 23.f, 5.f, j + 5);
			Line(StrikePoint, StrikePoint + Z * 39.f, 8.f, true);
		}
		break;
	case EPWPsi::Barrier:
		if (RippleAge < 0.38f)
		{
			FVector A, B;
			RippleNormal.FindBestAxisVectors(A, B);
			const FVector Contact = Here + RippleNormal * (H + 15.f);
			for (int32 i = 0; i < 5; ++i)
			{
				const FVector D = A * FMath::Cos(i * 1.257f) + B * FMath::Sin(i * 1.257f);
				Fork(Contact, Here + (RippleNormal + D * (0.27f + 2.f * RippleAge)).GetSafeNormal() * (H + 15.f),
					8.f, 4.f * (1.f - RippleAge / 0.38f), i);
			}
		}
		break;
	case EPWPsi::Lock:
		for (int32 i = 0; i < 12; ++i)
		{
			const float Phi = T * 0.7f + PI * i / 6.f;
			const FVector D = Radial(Phi);
			const FVector P = Head + D * (30.f + 46.f * FMath::Max(0.f, 1.f - T * 4.f)) + Z * FMath::Sin(Phi) * 8.f;
			Arc(P, Radial(Phi + PI * 0.5f), (i % 2 ? D : Z) * 0.51f, 10.f, 2.f, i % 2 == 0);
		}
		break;
	case EPWPsi::Dread:
	case EPWPsi::Nightmare:
	{
		// Slanted eyes and an open jaw on each rising wraith.
		const bool Wave = Kind == EPWPsi::Dread;
		const APlayerCameraManager* Viewer = UGameplayStatics::GetPlayerCameraManager(this, 0);
		const FVector Right = Viewer ? Viewer->GetActorRightVector() : Y;
		for (int32 i = 0; i < (Wave ? 5 : 1); ++i)
		{
			const FVector P = Wave ? Here + Radial(i * 1.257f) * Radius * Fast * 0.82f + Z * (63.f + U * 108.f) : Head + Z * 61.f;
			for (int32 Sign : {-1, 1})
			{
				Line(P + Right * (Sign * 5.f), P + Right * (Sign * 17.f) + Z * 7.f, 4.f, true);
				Line(P + Right * (Sign * 19.f), P + Right * (Sign * 8.f) - Z * 37.f, 3.f);
			}
			Arc(P - Z * 17.f, Right * 0.51f, Z, 11.f + 2.f * FMath::Sin(10.f * T), 2.5f);
		}
		break;
	}
	case EPWPsi::Turn:
	case EPWPsi::Focus:
		for (int32 i = 0; i < 4; ++i)
		{
			const FVector D = Radial(i * 1.57f + T * 2.f);
			if (Kind == EPWPsi::Turn) { Fork(Head + D * 34.f + Z * 51.f, Here + D * 21.f, 12.f, 2.6f, i); }
			else { Line(Head + D * 20.f, Head + D * 25.f + Z * (9.f + 5.f * FMath::Sin(T * 7.f)), 2.f, true); }
		}
		break;
	case EPWPsi::Echo:
	case EPWPsi::Veil:
		for (int32 i = 0; i < Count; ++i)
		{
			const float V = FMath::Frac(T * 0.84f + i * 0.618f);
			const FVector D = Radial(2.4f * i + 0.84f * T);
			const FVector P = Foot + Z * (V * H * 2.2f) + D * (37.f + 14.f * V);
			Line(P, P + D * 6.f + Z * 12.f, 1.83f * FMath::Sin(V * PI), Kind == EPWPsi::Echo && i % 4 == 0);
		}
		break;
	case EPWPsi::Familiar:
		if (T < 0.86f)
		{
			const FVector Face = (EndPoint - Here).GetSafeNormal2D(UE_SMALL_NUMBER, X);
			const FVector Across = FVector::CrossProduct(Z, Face);
			const float Open = FMath::Min(1.f, FMath::Min(T * 7.f, (0.86f - T) * 3.4f));
			const FVector Gate = Here - Face * 57.f;
			for (int32 i = 0; i < 10; ++i)
			{
				const float Phi = 0.62832f * i + T;
				const FVector D = Across * (Open * 86.f * FMath::Cos(Phi)) + Z * ((H + 34.f) * FMath::Sin(Phi));
				Fork(Gate + D, Gate + D * 1.41f + Face * 19.f, 9.f, Open * 4.f, i);
			}
		}
		break;
	}
}
