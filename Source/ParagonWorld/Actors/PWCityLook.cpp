#include "Actors/PWCityLook.h"
#include "Actors/PWCityLife.h"
#include "Actors/PWHostage.h"
#include "Game/PWContactNPC.h"
#include "ParagonWorld.h"
#include "Core/PWAssetSettings.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "EngineUtils.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/PointLight.h"
#include "Engine/SpotLight.h"
#include "Engine/RectLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/TextureCube.h"
#include "Engine/Texture.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/LocalLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "GameFramework/WorldSettings.h"
#include "GameFramework/Pawn.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/MeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"

APWCityLook::APWCityLook()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	// The light for people only: it is on a channel of its own that only people are given.
	KeyLamp = CreateDefaultSubobject<UPointLightComponent>(TEXT("KeyLamp"));
	KeyLamp->SetupAttachment(RootComponent);
	KeyLamp->SetMobility(EComponentMobility::Movable);
	KeyLamp->SetCastShadows(false);
	KeyLamp->bUseInverseSquaredFalloff = false;
	KeyLamp->LightFalloffExponent = 1.6f;
	KeyLamp->SetAttenuationRadius(2600.f);
	KeyLamp->SetLightColor(FLinearColor(1.f, 0.95f, 0.88f));
	KeyLamp->SetLightingChannels(false, true, false);
	KeyLamp->SetIntensity(0.f);
	KeyLamp->SetVisibility(false);
}

bool APWCityLook::IsPerson(const AActor* Actor)
{
	return Actor && (Actor->IsA<APawn>() || Actor->IsA<APWContactNPC>() || Actor->IsA<APWHostage>() || Actor->IsA<APWPedestrian>());
}

float APWCityLook::GetKeyLight() const
{
	return KeyLamp && KeyLamp->IsVisible() ? KeyLamp->Intensity : 0.f;
}

void APWCityLook::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Want = (bIndoors || bKeyElsewhere) ? 0.f : GetSettings(Look).KeyLight;
	const APawn* Hero = Want > 0.f ? UGameplayStatics::GetPlayerPawn(this, 0) : nullptr;
	const APlayerCameraManager* Camera = Hero ? UGameplayStatics::GetPlayerCameraManager(this, 0) : nullptr;
	const bool bOn = Hero && Camera;
	if (KeyLamp->IsVisible() != bOn) { KeyLamp->SetVisibility(bOn); KeyTime = 0.f; }
	if (!bOn)
	{
		return;
	}
	KeyLamp->SetIntensity(1.1f * Want);
	// Over the camera's right shoulder: light from the front and a little to one side gives a face its shape.
	const FRotator View(0.f, Camera->GetCameraRotation().Yaw, 0.f);
	KeyLamp->SetWorldLocation(Hero->GetActorLocation() - View.Vector() * 320.f + FRotationMatrix(View).GetUnitAxis(EAxis::Y) * 220.f + FVector(0.f, 0.f, 190.f));
	// Whoever is near is put on that light's channel, now and then.
	KeyTime -= DeltaSeconds;
	if (KeyTime <= 0.f)
	{
		KeyTime = 0.5f;
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			if (!IsPerson(*It) || FVector::DistSquared(It->GetActorLocation(), Hero->GetActorLocation()) > FMath::Square(3200.f)) { continue; }
			TInlineComponentArray<UMeshComponent*> Meshes(*It);
			for (UMeshComponent* Mesh : Meshes)
			{
				if (!Mesh->LightingChannels.bChannel1) { Mesh->SetLightingChannels(Mesh->LightingChannels.bChannel0, true, Mesh->LightingChannels.bChannel2); }
			}
		}
	}
}

APWCityLook* APWCityLook::Get(const UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World) { return nullptr; }
	for (TActorIterator<APWCityLook> It(World); It; ++It) { return *It; }
	return nullptr;
}

void APWCityLook::BeginPlay()
{
	Super::BeginPlay();
	UWorld* World = GetWorld();
	for (const FString& Line : DescribeLevel()) { UE_LOG(LogParagonWorld, Log, TEXT("LIGHT %s"), *Line); }

	// The level's own sun (the one the sky follows), sky light, fog and lamps.
	for (TActorIterator<ADirectionalLight> It(World); It; ++It)
	{
		UDirectionalLightComponent* C = Cast<UDirectionalLightComponent>(It->GetLightComponent());
		if (C && C->Mobility == EComponentMobility::Movable && (!Sun || (C->bAtmosphereSunLight && !Sun->bAtmosphereSunLight))) { Sun = C; }
	}
	for (TActorIterator<ASkyLight> It(World); It; ++It)
	{
		if (It->GetLightComponent() && It->GetLightComponent()->Mobility == EComponentMobility::Movable) { SkyLight = It->GetLightComponent(); break; }
	}
	for (TActorIterator<AExponentialHeightFog> It(World); It; ++It) { Fog = It->GetComponent(); break; }
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		// Street lamps only: not the game's own lights, not headlights and tail lights.
		const FString ClassName = It->GetClass()->GetName();
		if (It->IsA<APawn>() || It->GetClass()->IsNative() || ClassName.Contains(TEXT("Vehicle")) || ClassName.Contains(TEXT("Car"))) { continue; }
		TInlineComponentArray<ULocalLightComponent*> Lights(*It);
		for (ULocalLightComponent* L : Lights)
		{
			if (L->Mobility == EComponentMobility::Movable) { Lamps.Add(L); LampIntensity0.Add(L->Intensity); LampColor0.Add(L->LightColor); }
		}
	}
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		TInlineComponentArray<USceneComponent*> Pieces(*It);
		for (USceneComponent* Piece : Pieces)
		{
			const bool bOpenAir = Piece->IsA<UDirectionalLightComponent>() || Piece->IsA<USkyLightComponent>() || Piece->IsA<UExponentialHeightFogComponent>()
				|| Piece->IsA<USkyAtmosphereComponent>() || Piece->IsA<UVolumetricCloudComponent>();
			if (bOpenAir && Piece->IsVisible()) { Outdoors.Add(Piece); }
		}
	}
	if (Sun) { SunRotation0 = Sun->GetComponentRotation(); SunIntensity0 = Sun->Intensity; SunColor0 = Sun->LightColor; SunContact0 = Sun->ContactShadowLength; }
	if (SkyLight) { SkyIntensity0 = SkyLight->Intensity; SkyColor0 = SkyLight->LightColor; }
	if (Fog) { FogDensity0 = Fog->FogDensity; HazeDensity0 = Fog->SecondFogData.FogDensity; HazeFalloff0 = Fog->SecondFogData.FogHeightFalloff; }
	if (const IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Tonemapper.Sharpen"))) { Sharpen0 = V->GetFloat(); }

	FindWindows();

	// One picture grade for the whole city, on top of whatever the level has.
	Grade = World->SpawnActor<APostProcessVolume>(APostProcessVolume::StaticClass(), FTransform::Identity);
	if (Grade)
	{
		Grade->bUnbound = true;
		Grade->Priority = 100.f;
		Grade->BlendWeight = 1.f;
		Grade->bEnabled = false;
	}

	// The comic-book ink: one more unbound volume that only carries the full-screen outline effect.
	const FPWInkSettings& Ink = GetDefault<UPWAssetSettings>()->Ink;
	if (UMaterialInterface* Base = Cast<UMaterialInterface>(Ink.Material.TryLoad()))
	{
		InkMaterial = UMaterialInstanceDynamic::Create(Base, this);
		const TPair<const TCHAR*, float> Values[] = {
			{ TEXT("LineWidth"), Ink.LineWidth }, { TEXT("NearWeight"), Ink.NearWeight }, { TEXT("FarWeight"), Ink.FarWeight }, { TEXT("WeightDistance"), Ink.WeightDistance },
			{ TEXT("DepthEdge"), Ink.DepthEdge }, { TEXT("NormalEdge"), Ink.NormalEdge }, { TEXT("FadeDistance"), Ink.FadeDistance }, { TEXT("Ink"), Ink.Ink },
			{ TEXT("LeafInk"), Ink.LeafInk }, { TEXT("Bands"), Ink.Bands }, { TEXT("BandStops"), Ink.BandStops }, { TEXT("BandSoft"), Ink.BandSoft },
			{ TEXT("BandOffset"), Ink.BandOffset }, { TEXT("ShadeStops"), Ink.ShadeStops }, { TEXT("Smooth"), Ink.Smooth } };
		for (const TPair<const TCHAR*, float>& V : Values) { InkMaterial->SetScalarParameterValue(V.Key, V.Value); }
		InkVolume = World->SpawnActor<APostProcessVolume>(APostProcessVolume::StaticClass(), FTransform::Identity);
		if (InkVolume)
		{
			InkVolume->bUnbound = true;
			InkVolume->Priority = 110.f;
			InkVolume->BlendWeight = 1.f;
			InkVolume->bEnabled = false;
			InkVolume->Settings.AddBlendable(InkMaterial, 1.f);
		}
	}
	else if (!Ink.Material.IsNull()) { UE_LOG(LogParagonWorld, Warning, TEXT("Comic ink effect not found: %s"), *Ink.Material.ToString()); }

	// Start in the look chosen last time (the self-test always starts in the first one, without ink unless asked).
	int32 Start = 0;
	const bool bTest = FParse::Param(FCommandLine::Get(), TEXT("PWSelfTest"));
	if (!bTest) { GConfig->GetInt(TEXT("ParagonWorld"), TEXT("CityLook"), Start, GGameUserSettingsIni); }
	bool bStartInk = bTest ? FParse::Param(FCommandLine::Get(), TEXT("PWInk")) : Ink.bOnAtStart;
	if (!bTest) { GConfig->GetBool(TEXT("ParagonWorld"), TEXT("CityInk"), bStartInk, GGameUserSettingsIni); }
	bInk = bStartInk && InkVolume;
	if (InkVolume) { InkVolume->bEnabled = bInk; }
	SetLook(FMath::Clamp(Start, 0, FMath::Max(0, GetNumLooks() - 1)));
}

int32 APWCityLook::GetNumLooks() const
{
	return FMath::Max(1, GetDefault<UPWAssetSettings>()->CityLooks.Num());
}

const FPWCityLookSettings& APWCityLook::GetSettings(int32 Index) const
{
	static const FPWCityLookSettings Shipped = []() { FPWCityLookSettings S; S.Name = TEXT("As shipped"); S.bAsShipped = true; return S; }();
	const TArray<FPWCityLookSettings>& Looks = GetDefault<UPWAssetSettings>()->CityLooks;
	return Looks.IsValidIndex(Index) ? Looks[Index] : Shipped;
}

FString APWCityLook::GetLookName(int32 Index) const
{
	return GetSettings(Index).Name;
}

float APWCityLook::GetSunHeight() const
{
	return Sun ? -Sun->GetComponentRotation().Pitch : 0.f;
}

float APWCityLook::GetSunBrightness() const
{
	return Sun ? Sun->Intensity : 0.f;
}

float APWCityLook::GetLampBrightness() const
{
	return Lamps.Num() > 0 && Lamps[0] ? Lamps[0]->Intensity : 0.f;
}

bool APWCityLook::IsDark() const
{
	return GetSettings(Look).bDark;
}

float APWCityLook::GetWindowLight() const
{
	return Windows.Num() && WindowLights[0].Num() ? Windows[0]->K2_GetVectorParameterValue(WindowLights[0][0].Parameter).GetLuminance() : 0.f;
}

void APWCityLook::FindWindows()
{
	TMap<UMaterialInterface*, int32> Known; // INDEX_NONE = no rooms in this one
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		TInlineComponentArray<UStaticMeshComponent*> Meshes(*It);
		for (UStaticMeshComponent* Mesh : Meshes)
		{
			if (!Mesh->GetStaticMesh() || !Mesh->GetStaticMesh()->GetName().Contains(TEXT("Building"))) { continue; }
			for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
			{
				UMaterialInterface* Material = Mesh->GetMaterial(Slot);
				if (!Material || Material->IsA<UMaterialInstanceDynamic>()) { continue; }
				const int32* Found = Known.Find(Material);
				int32 Index = Found ? *Found : INDEX_NONE;
				if (!Found)
				{
					TArray<FWindowLight> Rooms;
					for (const TCHAR* Name : { TEXT("Interior Emissive Warm"), TEXT("Interior Emissive Cool"), TEXT("Interior Emissive Tint") })
					{
						FLinearColor Value;
						if (Material->GetVectorParameterValue(FMaterialParameterInfo(Name), Value)) { Rooms.Add({ Name, Value }); }
					}
					if (Rooms.Num())
					{
						Index = Windows.Add(UMaterialInstanceDynamic::Create(Material, this));
						WindowLights.Add(Rooms);
					}
					Known.Add(Material, Index);
				}
				if (Index != INDEX_NONE)
				{
					Mesh->SetMaterial(Slot, Windows[Index]);
					++NumWindows;
				}
			}
		}
	}
}

bool APWCityLook::IsGradeOn() const
{
	return Grade && Grade->bEnabled;
}

int32 APWCityLook::TuneInk(const FString& Tweaks)
{
	TArray<FString> Pairs;
	Tweaks.ParseIntoArray(Pairs, TEXT(","));
	int32 Taken = 0;
	for (const FString& Pair : Pairs)
	{
		FString Name, Value;
		if (!InkMaterial || !Pair.Split(TEXT("="), &Name, &Value)) { continue; }
		Name.TrimStartAndEndInline();
		if (Name == TEXT("Light")) { InkLightScale = FMath::Max(0.01f, FCString::Atof(*Value)); }
		else { InkMaterial->SetScalarParameterValue(FName(*Name), FCString::Atof(*Value)); }
		++Taken;
	}
	if (Taken > 0)
	{
		SetLook(Look, false);
		UE_LOG(LogParagonWorld, Display, TEXT("Comic ink tuned for this place: %s"), *Tweaks);
	}
	return Taken;
}

void APWCityLook::SetInk(bool bOn, bool bRemember)
{
	bInk = bOn && InkVolume;
	if (InkVolume) { InkVolume->bEnabled = bInk; }
	SetLook(Look);
	if (bRemember && !FParse::Param(FCommandLine::Get(), TEXT("PWSelfTest")))
	{
		GConfig->SetBool(TEXT("ParagonWorld"), TEXT("CityInk"), bInk, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
	UE_LOG(LogParagonWorld, Log, TEXT("Comic ink %s"), bInk ? TEXT("on") : TEXT("off"));
}

void APWCityLook::SetLook(int32 Index, bool bRemember)
{
	Look = FMath::Clamp(Index, 0, GetNumLooks() - 1);
	const FPWCityLookSettings& L = GetSettings(Look);
	const bool bOn = !L.bAsShipped;

	if (Sun)
	{
		Sun->SetWorldRotation(bOn ? FRotator(-FMath::Clamp(L.SunHeight, 1.f, 90.f), L.SunYaw, 0.f) : SunRotation0);
		Sun->SetIntensity(bOn ? SunIntensity0 * L.SunScale : SunIntensity0);
		Sun->SetLightColor(bOn ? (FLinearColor(SunColor0) * L.SunColor).ToFColor(true) : SunColor0);
		// Short screen-space shadows where feet and wheels touch the ground: the far-reaching sun shadows are too soft for that.
		Sun->ContactShadowLength = bOn ? FMath::Max(SunContact0, 0.06f) : SunContact0;
		Sun->MarkRenderStateDirty();
		// The ink counts its tones from open ground in this sun, so they sit in the same place in every look.
		if (InkMaterial)
		{
			const float Height = FMath::Sin(FMath::DegreesToRadians(FMath::Clamp(GetSunHeight(), 5.f, 90.f)));
			InkMaterial->SetScalarParameterValue(TEXT("LightLevel"), FMath::Max(0.001f, InkLightScale * Sun->Intensity * FLinearColor(Sun->LightColor).GetLuminance() * Height / PI));
		}
	}
	if (SkyLight)
	{
		SkyLight->SetIntensity(bOn ? SkyIntensity0 * L.SkyLightScale : SkyIntensity0);
		SkyLight->SetLightColor(bOn ? (FLinearColor(SkyColor0) * L.SkyLightColor) : FLinearColor(SkyColor0));
		if (!SkyLight->bRealTimeCapture) { SkyLight->RecaptureSky(); }
	}
	if (Fog)
	{
		// The level's own fog lies on the ground; the second layer is the haze, which reaches above the roofs.
		Fog->SecondFogData.FogDensity = bOn ? FMath::Max(0.f, L.Haze) : HazeDensity0;
		Fog->SecondFogData.FogHeightFalloff = bOn ? 0.03f : HazeFalloff0;
		Fog->SetFogDensity(bOn ? FogDensity0 * L.FogScale : FogDensity0);
		Fog->MarkRenderStateDirty();
	}
	for (int32 i = 0; i < Windows.Num(); ++i)
	{
		for (const FWindowLight& Room : WindowLights[i]) { Windows[i]->SetVectorParameterValue(Room.Parameter, Room.Shipped * (bOn ? FMath::Max(0.f, L.WindowLight) : 1.f)); }
	}
	for (int32 i = 0; i < Lamps.Num(); ++i)
	{
		if (!Lamps[i]) { continue; }
		Lamps[i]->SetIntensity(LampIntensity0[i] * (bOn ? L.LampScale : 1.f));
		Lamps[i]->SetLightColor(bOn ? (FLinearColor(LampColor0[i]) * L.LampColor).ToFColor(true) : LampColor0[i]);
	}
	if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Tonemapper.Sharpen"))) { V->Set(bOn ? L.Sharpen : Sharpen0, ECVF_SetByGameSetting); }

	if (Grade)
	{
		Grade->bEnabled = bOn;
		FPostProcessSettings& S = Grade->Settings;
		S = FPostProcessSettings();
		if (bOn)
		{
			S.bOverride_AutoExposureBias = true;
			S.AutoExposureBias = L.Exposure;
			S.bOverride_ColorSaturation = true;
			// Inked pictures want flatter, stronger colour.
			const FPWInkSettings& Ink = GetDefault<UPWAssetSettings>()->Ink;
			S.ColorSaturation = FVector4(1.f, 1.f, 1.f, L.Saturation * (bInk ? Ink.Saturation : 1.f));
			S.bOverride_ColorContrast = true;
			S.ColorContrast = FVector4(1.f, 1.f, 1.f, L.Contrast * (bInk ? Ink.Contrast : 1.f));
			S.bOverride_ColorGain = true;
			S.ColorGain = FVector4(L.Tint.R, L.Tint.G, L.Tint.B, 1.f);
			S.bOverride_ColorGainShadows = true;
			const FLinearColor Shadows = L.ShadowTint * (bInk ? L.InkShadowTint : FLinearColor::White);
			S.ColorGainShadows = FVector4(Shadows.R, Shadows.G, Shadows.B, 1.f);
			S.bOverride_ColorGainHighlights = true;
			S.ColorGainHighlights = bInk ? FVector4(L.InkHighlightTint.R, L.InkHighlightTint.G, L.InkHighlightTint.B, 1.f) : FVector4(1.f, 1.f, 1.f, 1.f);
			S.bOverride_BloomIntensity = true;
			S.BloomIntensity = L.Bloom;
			S.bOverride_VignetteIntensity = true;
			S.VignetteIntensity = L.Vignette;
			S.bOverride_AmbientOcclusionIntensity = true;
			S.AmbientOcclusionIntensity = L.AmbientOcclusion;
			S.bOverride_AmbientOcclusionRadius = true;
			S.AmbientOcclusionRadius = 120.f;
			S.bOverride_LocalExposureShadowContrastScale = true;
			S.LocalExposureShadowContrastScale = 1.f - FMath::Clamp(L.ShadowLift, 0.f, 1.f);
			S.bOverride_IndirectLightingIntensity = true;
			S.IndirectLightingIntensity = FMath::Max(0.f, L.BounceScale);
			// The hero is always in the middle of the picture: no lens tricks that smear or speckle her.
			S.bOverride_SceneFringeIntensity = true;
			S.SceneFringeIntensity = 0.f;
			S.bOverride_FilmGrainIntensity = true;
			S.FilmGrainIntensity = 0.f;
		}
	}

	if (bRemember && !FParse::Param(FCommandLine::Get(), TEXT("PWSelfTest")))
	{
		GConfig->SetInt(TEXT("ParagonWorld"), TEXT("CityLook"), Look, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
	UE_LOG(LogParagonWorld, Log, TEXT("City look %d of %d: %s"), Look + 1, GetNumLooks(), *L.Name);
}

void APWCityLook::SetIndoors(bool bIn)
{
	if (bIndoors == bIn) { return; }
	bIndoors = bIn;
	for (USceneComponent* Piece : Outdoors)
	{
		if (Piece) { Piece->SetVisibility(!bIn, false); }
	}
	UE_LOG(LogParagonWorld, Log, TEXT("City look: %s (%d open-air pieces)"), bIn ? TEXT("indoors") : TEXT("outdoors"), Outdoors.Num());
}

static const TCHAR* MobilityName(EComponentMobility::Type M)
{
	return M == EComponentMobility::Static ? TEXT("static") : M == EComponentMobility::Stationary ? TEXT("stationary") : TEXT("movable");
}

TArray<FString> APWCityLook::DescribeLevel() const
{
	TArray<FString> Out;
	UWorld* World = GetWorld();
	if (!World) { return Out; }

	for (TActorIterator<ADirectionalLight> It(World); It; ++It)
	{
		const UDirectionalLightComponent* C = Cast<UDirectionalLightComponent>(It->GetLightComponent());
		if (!C) { continue; }
		Out.Add(FString::Printf(TEXT("sun %s: %s, visible=%d, intensity=%.2f, colour=%s, temperature=%s%.0f, rotation=%s, atmosphere=%d index=%d, shadows=%d, dynamic shadow distance=%.0f, cascades=%d, indirect=%.2f, volumetric=%.2f"),
			*It->GetName(), MobilityName(C->Mobility), C->IsVisible(), C->Intensity, *C->LightColor.ToString(), C->bUseTemperature ? TEXT("") : TEXT("(off) "), C->Temperature,
			*It->GetActorRotation().ToCompactString(), C->bAtmosphereSunLight, C->AtmosphereSunLightIndex, C->CastShadows, C->DynamicShadowDistanceMovableLight, C->DynamicShadowCascades,
			C->IndirectLightingIntensity, C->VolumetricScatteringIntensity));
	}
	for (TActorIterator<ASkyLight> It(World); It; ++It)
	{
		const USkyLightComponent* C = It->GetLightComponent();
		if (!C) { continue; }
		Out.Add(FString::Printf(TEXT("sky light %s: %s, visible=%d, intensity=%.2f, colour=%s, realtime=%d, source=%d, cubemap=%s, lower hemisphere black=%d"),
			*It->GetName(), MobilityName(C->Mobility), C->IsVisible(), C->Intensity, *C->LightColor.ToString(), C->bRealTimeCapture, (int32)C->SourceType.GetValue(),
			C->Cubemap ? *C->Cubemap->GetName() : TEXT("none"), C->bLowerHemisphereIsBlack));
	}
	for (TActorIterator<AExponentialHeightFog> It(World); It; ++It)
	{
		const UExponentialHeightFogComponent* C = It->GetComponent();
		if (!C) { continue; }
		Out.Add(FString::Printf(TEXT("fog %s: visible=%d, density=%.4f, falloff=%.3f, height=%.0f, inscattering=%s, directional=%s exp=%.1f, start=%.0f, max opacity=%.2f, volumetric=%d"),
			*It->GetName(), C->IsVisible(), C->FogDensity, C->FogHeightFalloff, It->GetActorLocation().Z, *C->FogInscatteringLuminance.ToString(), *C->DirectionalInscatteringLuminance.ToString(),
			C->DirectionalInscatteringExponent, C->StartDistance, C->FogMaxOpacity, C->bEnableVolumetricFog));
	}
	int32 Local[3] = { 0, 0, 0 };
	int32 LocalTotal = 0;
	TMap<FString, int32> LampKinds;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		TInlineComponentArray<ULocalLightComponent*> Lights(*It);
		for (const ULocalLightComponent* L : Lights)
		{
			++LocalTotal;
			++Local[FMath::Clamp((int32)L->Mobility.GetValue(), 0, 2)];
			++LampKinds.FindOrAdd(FString::Printf(TEXT("%s on %s, %s, visible=%d, intensity=%.1f units=%d, radius=%.0f, colour=%s, shadows=%d"), *L->GetClass()->GetName(), *It->GetClass()->GetName(),
				MobilityName(L->Mobility), L->IsVisible(), L->Intensity, (int32)L->IntensityUnits, L->AttenuationRadius, *L->LightColor.ToString(), L->CastShadows));
		}
		if (It->FindComponentByClass<USkyAtmosphereComponent>()) { Out.Add(FString::Printf(TEXT("sky atmosphere on %s (%s)"), *It->GetName(), *It->GetClass()->GetName())); }
		if (It->FindComponentByClass<UVolumetricCloudComponent>()) { Out.Add(FString::Printf(TEXT("volumetric clouds on %s (%s)"), *It->GetName(), *It->GetClass()->GetName())); }
		const FString ClassName = It->GetClass()->GetName();
		if (ClassName.Contains(TEXT("Sky")) && !It->IsA<ASkyLight>()) { Out.Add(FString::Printf(TEXT("sky actor %s (%s)"), *It->GetName(), *ClassName)); }
	}
	Out.Add(FString::Printf(TEXT("local lights: %d (static %d, stationary %d, movable %d)"), LocalTotal, Local[0], Local[1], Local[2]));
	for (const TPair<FString, int32>& Kind : LampKinds) { Out.Add(FString::Printf(TEXT("  %d x %s"), Kind.Value, *Kind.Key)); }

	for (TActorIterator<APostProcessVolume> It(World); It; ++It)
	{
		const FPostProcessSettings& S = It->Settings;
		FString O;
		auto Add = [&O](bool bOn, const FString& Text) { if (bOn) { O += Text + TEXT("; "); } };
		Add(S.bOverride_AutoExposureMethod, FString::Printf(TEXT("exposure method %d"), (int32)S.AutoExposureMethod.GetValue()));
		Add(S.bOverride_AutoExposureBias, FString::Printf(TEXT("exposure bias %.2f"), S.AutoExposureBias));
		Add(S.bOverride_AutoExposureMinBrightness || S.bOverride_AutoExposureMaxBrightness, FString::Printf(TEXT("exposure min %.2f max %.2f"), S.AutoExposureMinBrightness, S.AutoExposureMaxBrightness));
		Add(S.bOverride_BloomIntensity, FString::Printf(TEXT("bloom %.2f"), S.BloomIntensity));
		Add(S.bOverride_BloomThreshold, FString::Printf(TEXT("bloom threshold %.2f"), S.BloomThreshold));
		Add(S.bOverride_BloomMethod, FString::Printf(TEXT("bloom method %d"), (int32)S.BloomMethod.GetValue()));
		Add(S.bOverride_VignetteIntensity, FString::Printf(TEXT("vignette %.2f"), S.VignetteIntensity));
		Add(S.bOverride_ColorSaturation, FString::Printf(TEXT("saturation %s"), *S.ColorSaturation.ToString()));
		Add(S.bOverride_ColorContrast, FString::Printf(TEXT("contrast %s"), *S.ColorContrast.ToString()));
		Add(S.bOverride_ColorGamma, FString::Printf(TEXT("gamma %s"), *S.ColorGamma.ToString()));
		Add(S.bOverride_ColorGain, FString::Printf(TEXT("gain %s"), *S.ColorGain.ToString()));
		Add(S.bOverride_ColorOffset, FString::Printf(TEXT("offset %s"), *S.ColorOffset.ToString()));
		Add(S.bOverride_WhiteTemp, FString::Printf(TEXT("white temp %.0f"), S.WhiteTemp));
		Add(S.bOverride_WhiteTint, FString::Printf(TEXT("white tint %.2f"), S.WhiteTint));
		Add(S.bOverride_FilmSlope, FString::Printf(TEXT("film slope %.2f"), S.FilmSlope));
		Add(S.bOverride_FilmToe, FString::Printf(TEXT("film toe %.2f"), S.FilmToe));
		Add(S.bOverride_FilmShoulder, FString::Printf(TEXT("film shoulder %.2f"), S.FilmShoulder));
		Add(S.bOverride_ColorGradingLUT, FString::Printf(TEXT("LUT %s at %.2f"), S.ColorGradingLUT ? *S.ColorGradingLUT->GetName() : TEXT("none"), S.ColorGradingIntensity));
		Add(S.bOverride_AmbientOcclusionIntensity, FString::Printf(TEXT("AO %.2f radius %.0f"), S.AmbientOcclusionIntensity, S.AmbientOcclusionRadius));
		Add(S.bOverride_DynamicGlobalIlluminationMethod, FString::Printf(TEXT("GI method %d"), (int32)S.DynamicGlobalIlluminationMethod.GetValue()));
		Add(S.bOverride_ReflectionMethod, FString::Printf(TEXT("reflection method %d"), (int32)S.ReflectionMethod.GetValue()));
		Add(S.bOverride_MotionBlurAmount, FString::Printf(TEXT("motion blur %.2f"), S.MotionBlurAmount));
		Add(S.bOverride_SceneFringeIntensity, FString::Printf(TEXT("fringe %.2f"), S.SceneFringeIntensity));
		Add(S.bOverride_FilmGrainIntensity, FString::Printf(TEXT("grain %.2f"), S.FilmGrainIntensity));
		Add(S.bOverride_LensFlareIntensity, FString::Printf(TEXT("lens flare %.2f"), S.LensFlareIntensity));
		Add(S.bOverride_DepthOfFieldFocalDistance, FString::Printf(TEXT("depth of field focal %.0f"), S.DepthOfFieldFocalDistance));
		Add(S.bOverride_IndirectLightingIntensity, FString::Printf(TEXT("indirect %.2f"), S.IndirectLightingIntensity));
		Add(S.WeightedBlendables.Array.Num() > 0, FString::Printf(TEXT("%d blendables"), S.WeightedBlendables.Array.Num()));
		Out.Add(FString::Printf(TEXT("post-process %s: enabled=%d, unbound=%d, priority=%.0f, weight=%.2f: %s"), *It->GetName(), It->bEnabled, It->bUnbound, It->Priority, It->BlendWeight, *O));
	}

	FString Vars;
	for (const TCHAR* Name : { TEXT("r.DynamicGlobalIlluminationMethod"), TEXT("r.ReflectionMethod"), TEXT("r.Shadow.Virtual.Enable"), TEXT("r.AntiAliasingMethod"), TEXT("r.RayTracing"),
		TEXT("r.DefaultFeature.AutoExposure"), TEXT("r.DefaultFeature.Bloom"), TEXT("r.DefaultFeature.AmbientOcclusion"), TEXT("r.Tonemapper.Sharpen"), TEXT("r.ScreenPercentage"),
		TEXT("sg.ShadowQuality"), TEXT("sg.GlobalIlluminationQuality"), TEXT("sg.PostProcessQuality"), TEXT("sg.EffectsQuality"), TEXT("sg.ReflectionQuality"), TEXT("r.AllowStaticLighting") })
	{
		if (const IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(Name)) { Vars += FString::Printf(TEXT("%s=%s "), Name, *V->GetString()); }
	}
	Out.Add(TEXT("settings: ") + Vars);
	if (const AWorldSettings* WS = World->GetWorldSettings()) { Out.Add(FString::Printf(TEXT("world: no precomputed lighting=%d"), WS->bForceNoPrecomputedLighting)); }
	return Out;
}
