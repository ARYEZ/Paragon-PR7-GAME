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
	static TAutoConsoleVariable<int32> BrushEnabled(TEXT("pw.PsiBrush"), 1,
		TEXT("0: original strokes. 1: add animated psychic artwork at full detail."));
	static TAutoConsoleVariable<int32> Detail(TEXT("pw.PsiDetail"), 2,
		TEXT("1: fewer strokes, no lamps or pose copies. 2: full psychic effects."));

	static FVector Radial(float Radians)
	{
		return FVector(FMath::Cos(Radians), FMath::Sin(Radians), 0.);
	}

	static FLinearColor Tint(EPWPsi Style)
	{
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
	float Size, FVector Destination, AActor* Follow, float HalfAngle)
{
	UWorld* World = Context ? Context->GetWorld() : nullptr;
	if (!World || World->GetNetMode() == NM_DedicatedServer || (Follow && !IsValid(Follow))) { return nullptr; }
	APWPsychicFX* FX = World->SpawnActor<APWPsychicFX>(APWPsychicFX::StaticClass(), Origin, FRotator::ZeroRotator);
	if (!FX) { return nullptr; }
	FX->Kind = Style;
	FX->OriginPoint = FX->Here = Origin;
	FX->EndPoint = Destination;
	FX->Anchor = Follow;
	FX->bFollowing = Follow != nullptr;
	FX->Life = FMath::Max(Seconds, 0.01f);
	FX->Radius = Size;
	FX->Angle = FMath::DegreesToRadians(HalfAngle);
	FX->bFine = PWPsiArt::Detail.GetValueOnGameThread() >= 2;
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
		FX->Wash->SetVectorParameterValue(TEXT("Tint"), PWPsiArt::Tint(Style));
		FX->Wash->SetScalarParameterValue(TEXT("Hot"), 0.32f);
		FX->Hot->SetVectorParameterValue(TEXT("Tint"), FLinearColor(1.f, 0.72f, 1.f));
		FX->Hot->SetScalarParameterValue(TEXT("Cover"), 0.85f);
	}
	else
	{
		FX->Wash = APWPowerVisual::ApplyGlow(FX->Ink, PWPsiArt::Tint(Style), 0.65f);
		FX->Hot = APWPowerVisual::ApplyGlow(FX->Core, FLinearColor::White, 0.9f);
	}
	if (APWCharacterBase* Pawn = Cast<APWCharacterBase>(Follow))
	{
		FX->PreviousHealth = Pawn->GetHealth();
	}
	if (FX->bFine && (Style == EPWPsi::Storm || Style == EPWPsi::Burst || Style == EPWPsi::Lance || Style == EPWPsi::Mend))
	{
		FX->Light = NewObject<UPointLightComponent>(FX);
		FX->Light->SetupAttachment(FX->GetRootComponent());
		FX->Light->SetCastShadows(false);
		FX->Light->SetIntensityUnits(ELightUnits::Unitless);
		FX->Light->SetAttenuationRadius(550.f);
		FX->Light->SetLightColor(PWPsiArt::Tint(Style));
		FX->Light->RegisterComponent();
	}
	FX->InitBrush();
	FX->Draw();
	return FX;
}

bool APWPsychicFX::HasStrokes() const
{
	return Ink->GetStaticMesh() && Wash && Hot && (Ink->GetInstanceCount() + Core->GetInstanceCount() > 0);
}

void APWPsychicFX::CapturePose()
{
	APWCharacterBase* Pawn = Cast<APWCharacterBase>(Anchor.Get());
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
		Destroy();
		return;
	}
	if (Kind == EPWPsi::Veil || Kind == EPWPsi::Echo)
	{
		if (PoseAge >= 0.22f && FVector::DistSquared(Here, LastPose) > 900.f) { CapturePose(); }
		if (Ghost && Silhouette)
		{
			Ghost->SetVisibility(PoseAge < 0.19f);
			Silhouette->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.42f, 2.f, FMath::Max(0.f, 0.22f - PoseAge * 1.16f)));
		}
	}
	Draw();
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
	if (Paint) { Paint->SetVectorParameterValue(TEXT("Tint"), PWPsiArt::Tint(Kind)); }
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
	const float T = Age;
	const bool bToggle = Kind == EPWPsi::Aura || Kind == EPWPsi::Veil;
	const float U = bToggle ? 0.f : FMath::Clamp(T / Life, 0.f, 1.f);
	const float Fast = 1.f - FMath::Square(1.f - U);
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
	FLinearColor Color = PWPsiArt::Tint(Kind) * (Strength * 3.f);
	DrawBrush(Fade, U, Fast, H);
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
	if (Light) { Light->SetIntensity(4200.f * FMath::Square(1.f - Fast)); }
	PWPsiArt::Flush(Ink, OuterLines);
	PWPsiArt::Flush(Core, InnerLines);
}
