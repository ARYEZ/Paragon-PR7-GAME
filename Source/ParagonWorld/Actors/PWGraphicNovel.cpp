#include "Actors/PWGraphicNovel.h"
#include "Actors/PWCityLook.h"
#include "Characters/PWCharacterBase.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "InputCoreTypes.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ParagonWorld.h"

namespace PWPanelArt
{
	static TAutoConsoleVariable<float> Texture(TEXT("pw.PanelTexture"), 0.42f, TEXT("Print and hatch density from 0 to 1."));
	static TAutoConsoleVariable<float> Weight(TEXT("pw.PanelWeight"), 1.f, TEXT("Ink weight from 0.4 to 1.6."));

	static UMaterialInstanceDynamic* GetPass(AActor* OuterActor, const TCHAR* Path)
	{
		UMaterialInterface* Source = LoadObject<UMaterialInterface>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		return Source ? UMaterialInstanceDynamic::Create(Source, OuterActor) : nullptr;
	}
}

APWGraphicNovel::APWGraphicNovel()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	SetActorEnableCollision(false);
}

void APWGraphicNovel::BeginPlay()
{
	Super::BeginPlay();
	Paint = PWPanelArt::GetPass(this, TEXT("/Game/PW/GraphicNovel/M_PW_Figure01.M_PW_Figure01"));
	Paper = PWPanelArt::GetPass(this, TEXT("/Game/PW/GraphicNovel/M_PW_Press01.M_PW_Press01"));
	if (Paint && Paper)
	{
		Volume = GetWorld()->SpawnActor<APostProcessVolume>(APostProcessVolume::StaticClass(), FTransform::Identity);
	}
	if (!Volume)
	{
		const TCHAR* Message = TEXT("Graphic novel materials unavailable. Run Tools/build_graphic_novel.py in the Unreal editor.");
		UE_LOG(LogParagonWorld, Warning, TEXT("%s"), Message);
		if (GEngine) { GEngine->AddOnScreenDebugMessage(-1, 12.f, FColor::Orange, Message); }
		SetActorTickEnabled(false);
		return;
	}
	Volume->bUnbound = true;
	Volume->Priority = 150.f;
	Volume->BlendWeight = 1.f;
	Volume->Settings.AddBlendable(Paint, 1.f);
	Volume->Settings.AddBlendable(Paper, 1.f);
	Volume->Settings.bOverride_MotionBlurAmount = true;
	Volume->Settings.MotionBlurAmount = 0.f;
	SetRendering(true);
}

bool APWGraphicNovel::IsRendering() const
{
	return IsValid(Volume.Get()) && Volume->bEnabled;
}

void APWGraphicNovel::SetRendering(bool bOn)
{
	if (!IsValid(Volume.Get())) { return; }
	Volume->bEnabled = bOn;
	if (bOn)
	{
		// Prevent a saved city filter from stacking. Never write the player's preference.
		if (APWCityLook* Look = APWCityLook::Get(this))
		{
			if (Look->IsInkOn()) { Look->SetInk(false, false); }
		}
		ApplyPrint();
		UpdateCast();
	}
	else { ReleaseCast(); }
}

void APWGraphicNovel::ApplyPrint()
{
	const float Grain = FMath::Clamp(PWPanelArt::Texture.GetValueOnGameThread(), 0.f, 1.f);
	const float Stroke = FMath::Clamp(PWPanelArt::Weight.GetValueOnGameThread(), 0.4f, 1.6f);
	if (LastTexture != Grain || LastWeight != Stroke)
	{
		Paper->SetScalarParameterValue(TEXT("PrintAmount"), Grain);
		Paint->SetScalarParameterValue(TEXT("BrushWeight"), Stroke);
		LastTexture = Grain;
		LastWeight = Stroke;
	}
}

void APWGraphicNovel::UpdateCast()
{
	// Only visible fragments matching scene depth receive figure treatment. No through-wall outlines.
	UntilRefresh = 0.35f;
	for (auto It = Tagged.CreateIterator(); It; ++It)
	{
		if (!It->IsValid()) { It.RemoveCurrent(); }
	}
	for (TActorIterator<APWCharacterBase> It(GetWorld()); It; ++It)
	{
		TInlineComponentArray<UPrimitiveComponent*> Parts;
		It->GetComponents(Parts);
		for (UPrimitiveComponent* Part : Parts)
		{
			if (!Part || Part->bRenderCustomDepth || !Part->IsVisible()) { continue; }
			if (!Part->IsA<USkeletalMeshComponent>() && !Part->IsA<UStaticMeshComponent>()) { continue; }
			Part->SetRenderCustomDepth(true);
			Tagged.Add(TWeakObjectPtr<UPrimitiveComponent>(Part));
		}
	}
}

void APWGraphicNovel::ReleaseCast()
{
	for (const TWeakObjectPtr<UPrimitiveComponent>& Part : Tagged)
	{
		if (Part.IsValid()) { Part->SetRenderCustomDepth(false); }
	}
	Tagged.Reset();
}

void APWGraphicNovel::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (PC && PC->WasInputKeyJustPressed(EKeys::Insert))
	{
		SetRendering(!IsRendering());
	}
	if (!IsRendering()) { return; }
	if (APWCityLook* Look = APWCityLook::Get(this))
	{
		if (Look->IsInkOn()) { SetRendering(false); return; }
	}
	ApplyPrint();
	UntilRefresh -= DeltaSeconds;
	if (UntilRefresh <= 0.f) { UpdateCast(); }
}

void APWGraphicNovel::EndPlay(const EEndPlayReason::Type Reason)
{
	ReleaseCast();
	if (IsValid(Volume.Get()) && Reason == EEndPlayReason::Destroyed) { Volume->Destroy(); }
	Super::EndPlay(Reason);
}
