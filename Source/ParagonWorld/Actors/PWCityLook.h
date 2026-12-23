#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PWCityLook.generated.h"

class APostProcessVolume;
class UMaterialInstanceDynamic;
class UDirectionalLightComponent;
class USkyLightComponent;
class UExponentialHeightFogComponent;
class ULocalLightComponent;
struct FPWCityLookSettings;

/**
 * The city's lighting and picture grade. The level itself (a purchased asset) is never changed on disk:
 * this actor is spawned by the game mode, re-aims and re-colours the level's own sun, sky light and fog,
 * and adds one unbound post-process volume on top. The looks come from the asset settings (CityLooks).
 */
UCLASS()
class PARAGONWORLD_API APWCityLook : public AActor
{
	GENERATED_BODY()

public:
	APWCityLook();

	static APWCityLook* Get(const UObject* WorldContext);

	/** What the level has to light it: one line per light, fog, sky and post-process volume. */
	TArray<FString> DescribeLevel() const;

	int32 GetNumLooks() const;
	int32 GetLook() const { return Look; }
	int32 GetNumLamps() const { return Lamps.Num(); }
	float GetLampBrightness() const;
	FString GetLookName(int32 Index) const;
	/** Switch look. bRemember keeps the choice for the next time the game starts. */
	void SetLook(int32 Index, bool bRemember = false);
	void NextLook() { SetLook((Look + 1) % FMath::Max(1, GetNumLooks()), true); }

	/** For the self-test: where the sun is now, how bright, and whether the picture grade is on. */
	float GetSunHeight() const;
	float GetSunBrightness() const;
	bool IsGradeOn() const;
	/** Cars should have their lights on. */
	bool IsDark() const;

	virtual void Tick(float DeltaSeconds) override;
	/** Someone the light for people falls on: heroes and villains, and also contacts, hostages and passers-by. */
	static bool IsPerson(const AActor* Actor);
	/** How strong the light for people only is right now (0: off). */
	float GetKeyLight() const;
	/** A mission's inside has such a light of its own: the city's stands down meanwhile. */
	void SetKeyLightElsewhere(bool bElsewhere) { bKeyElsewhere = bElsewhere; }
	/** Pieces of building with rooms behind their windows, and how bright those rooms are now. */
	int32 GetNumWindows() const { return NumWindows; }
	float GetWindowLight() const;
	const APostProcessVolume* GetGrade() const { return Grade; }

	/** The comic-book ink (outlines and clean tones) over whichever look is showing. */
	bool HasInk() const { return InkMaterial != nullptr; }
	bool IsInkOn() const { return bInk; }
	void SetInk(bool bOn, bool bRemember = false);
	void ToggleInk() { SetInk(!bInk, true); }
	/** A place's own ink numbers over the usual ones: "NormalEdge=2,Smooth=5" (the names on the Ink= line; Light= scales
	 *  the brightness the tones are counted from). Returns how many were taken. */
	int32 TuneInk(const FString& Tweaks);
	const APostProcessVolume* GetInkVolume() const { return InkVolume; }
	const UMaterialInstanceDynamic* GetInkMaterial() const { return InkMaterial; }

	/** The hero has gone through a mission door: the city's sun, sky and fog are switched off until they come back out. */
	void SetIndoors(bool bIn);
	bool IsIndoors() const { return bIndoors; }
	int32 GetNumOutdoorPieces() const { return Outdoors.Num(); }

protected:
	virtual void BeginPlay() override;
	const FPWCityLookSettings& GetSettings(int32 Index) const;

	int32 Look = 0;

	bool bInk = false;

	UPROPERTY(Transient) TObjectPtr<APostProcessVolume> Grade;
	UPROPERTY(Transient) TObjectPtr<APostProcessVolume> InkVolume;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> InkMaterial;
	float InkLightScale = 1.f;
	UPROPERTY(Transient) TObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY(Transient) TObjectPtr<USkyLightComponent> SkyLight;
	UPROPERTY(Transient) TObjectPtr<UExponentialHeightFogComponent> Fog;
	UPROPERTY(Transient) TArray<TObjectPtr<ULocalLightComponent>> Lamps;
	/** Sun, sky light, sky, clouds and fog: everything that belongs to the open air. */
	UPROPERTY(Transient) TArray<TObjectPtr<USceneComponent>> Outdoors;
	bool bIndoors = false;
	bool bKeyElsewhere = false;
	float KeyTime = 0.f;
	UPROPERTY(Transient) TObjectPtr<class UPointLightComponent> KeyLamp;

	/** The buildings' materials that have rooms behind their windows: one shared copy of each, so the level still draws in batches. */
	struct FWindowLight { FName Parameter; FLinearColor Shipped; };
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> Windows;
	TArray<TArray<FWindowLight>> WindowLights;
	int32 NumWindows = 0;
	void FindWindows();

	// The level as shipped, to scale from and to go back to.
	FRotator SunRotation0 = FRotator::ZeroRotator;
	float SunIntensity0 = 1.f;
	FColor SunColor0 = FColor::White;
	float SkyIntensity0 = 1.f;
	FColor SkyColor0 = FColor::White;
	float FogDensity0 = 0.02f;
	float HazeDensity0 = 0.f;
	float HazeFalloff0 = 0.2f;
	TArray<float> LampIntensity0;
	TArray<FColor> LampColor0;
	float SunContact0 = 0.f;
	float Sharpen0 = -1.f;
};
