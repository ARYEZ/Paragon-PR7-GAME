#include "Core/PWFeel.h"
#include "Actors/PWPowerVisual.h"
#include "Characters/PWPlayerCharacter.h"
#include "Components/DecalComponent.h"
#include "Containers/Ticker.h"
#include "GameFramework/WorldSettings.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"

namespace
{
	int32 GFeelCracks = 0;
	int32 GFeelShakes = 0;
	int32 GFeelStops = 0;
	int32 GFeelStopNumber = 0; // which stop is the newest: an older one must not end it early
	bool bFeelStopped = false;
	TArray<TWeakObjectPtr<UDecalComponent>> GFeelCrackDecals;
}

const FPWFeelSettings& PWFeel::Get()
{
	return UPWAssetSettings::Get()->Feel;
}

void PWFeel::Shake(const UObject* WorldContext, const FVector& Where, float Strength, float Radius)
{
	APWPlayerCharacter* Hero = WorldContext ? Cast<APWPlayerCharacter>(UGameplayStatics::GetPlayerPawn(WorldContext, 0)) : nullptr;
	if (!Hero || Strength <= 0.f || Radius <= 0.f)
	{
		return;
	}
	const float Felt = Strength * FMath::Clamp(1.f - FVector::Dist(Hero->GetActorLocation(), Where) / Radius, 0.f, 1.f);
	if (Felt > 0.02f)
	{
		Hero->ShakeCamera(Felt);
		++GFeelShakes;
	}
}

void PWFeel::Kick(const UObject* WorldContext, const FVector& Where, float Strength, float Radius)
{
	APWPlayerCharacter* Hero = WorldContext ? Cast<APWPlayerCharacter>(UGameplayStatics::GetPlayerPawn(WorldContext, 0)) : nullptr;
	if (!Hero || Strength <= 0.f || Radius <= 0.f)
	{
		return;
	}
	Hero->KickCamera(Strength * FMath::Clamp(1.f - FVector::Dist(Hero->GetActorLocation(), Where) / Radius, 0.f, 1.f));
}

void PWFeel::Stop(const UObject* WorldContext, float Seconds)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	Seconds = FMath::Min(Seconds * Get().HitPause, 0.2f);
	if (!World || !World->IsGameWorld() || Seconds < 0.01f)
	{
		return;
	}
	UGameplayStatics::SetGlobalTimeDilation(World, 0.05f);
	bFeelStopped = true;
	++GFeelStops;
	const int32 Number = ++GFeelStopNumber;
	// (The ticker counts real seconds, which is what is wanted while the world's own clock crawls.)
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Weak = TWeakObjectPtr<UWorld>(World), Number](float)
	{
		if (Number == GFeelStopNumber)
		{
			bFeelStopped = false;
			if (Weak.IsValid()) { UGameplayStatics::SetGlobalTimeDilation(Weak.Get(), 1.f); }
		}
		return false;
	}), Seconds);
}

bool PWFeel::FindGround(const UObject* WorldContext, const FVector& Where, FVector& OutGround, FVector& OutNormal, float Depth)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	FHitResult Hit;
	if (!World || !World->LineTraceSingleByObjectType(Hit, Where + FVector(0.f, 0.f, 30.f), Where - FVector(0.f, 0.f, Depth),
		FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionQueryParams(SCENE_QUERY_STAT(PWFeelGround), false)))
	{
		return false;
	}
	OutGround = Hit.ImpactPoint;
	OutNormal = Hit.ImpactNormal;
	return true;
}

bool PWFeel::Crack(const UObject* WorldContext, const FVector& Where, float Radius)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	UMaterialInterface* Material = Get().Crack.LoadSynchronous();
	FVector Ground, Normal;
	if (!World || !Material || Radius < 10.f || !FindGround(WorldContext, Where, Ground, Normal) || Normal.Z < 0.6f)
	{
		return false;
	}
	GFeelCrackDecals.RemoveAll([](const TWeakObjectPtr<UDecalComponent>& D) { return !D.IsValid(); });
	while (GFeelCrackDecals.Num() >= FMath::Max(1, Get().MaxCracks))
	{
		GFeelCrackDecals[0]->DestroyComponent();
		GFeelCrackDecals.RemoveAt(0);
	}
	FRotator Facing = (-Normal).Rotation();
	Facing.Roll = FMath::FRandRange(0.f, 360.f); // the same cracks never lie the same way twice
	// Shallow, so that they stay on the ground and do not run up walls and cars.
	UDecalComponent* Decal = UGameplayStatics::SpawnDecalAtLocation(World, Material, FVector(30.f, Radius, Radius), Ground, Facing, 0.f);
	if (!Decal)
	{
		return false;
	}
	Decal->SetFadeScreenSize(0.002f);
	Decal->SetFadeOut(Get().CrackSeconds, 3.f, true);
	GFeelCrackDecals.Add(Decal);
	++GFeelCracks;
	return true;
}

void PWFeel::Dust(const UObject* WorldContext, const FVector& Where, const FVector& Normal, float Radius, int32 Puffs, float Scale)
{
	FVector Along, Across;
	Normal.FindBestAxisVectors(Along, Across);
	for (int32 i = 0; i < Puffs; ++i)
	{
		const float Angle = (i + FMath::FRandRange(-0.3f, 0.3f)) * 2.f * PI / Puffs;
		const FVector Out = Along * FMath::Cos(Angle) + Across * FMath::Sin(Angle);
		APWPowerVisual::SpawnEffect(WorldContext, TEXT("DustStep"), Where + Out * Radius * FMath::FRandRange(0.7f, 1.1f) + Normal * Scale * 20.f, Out.Rotation(), Scale * FMath::FRandRange(0.8f, 1.2f));
	}
}

void PWFeel::Preload()
{
	if (UMaterialInterface* Material = Get().Crack.LoadSynchronous())
	{
		Material->AddToRoot(); // never let go of, so it is ready for the whole game
	}
}

void PWFeel::WarmUp(const UObject* WorldContext, const FVector& Where)
{
	UMaterialInterface* Material = Get().Crack.LoadSynchronous();
	FVector Ground, Normal;
	if (Material && FindGround(WorldContext, Where, Ground, Normal))
	{
		if (UDecalComponent* Decal = UGameplayStatics::SpawnDecalAtLocation(WorldContext, Material, FVector(10.f, 2.f, 2.f), Ground, (-Normal).Rotation(), 5.f)) { Decal->SetFadeScreenSize(0.f); }
	}
}

void PWFeel::Slam(const UObject* WorldContext, const FVector& Where, float CrackRadius, float Strength)
{
	Crack(WorldContext, Where, CrackRadius);
	FVector Ground, Normal;
	if (FindGround(WorldContext, Where, Ground, Normal))
	{
		Dust(WorldContext, Ground, Normal, CrackRadius * 0.75f, 7, FMath::Clamp(CrackRadius / 130.f, 1.2f, 2.4f));
	}
	Shake(WorldContext, Where, Strength, 3500.f);
}

int32 PWFeel::GetNumCracks() { return GFeelCracks; }
int32 PWFeel::GetNumShakes() { return GFeelShakes; }
int32 PWFeel::GetNumStops() { return GFeelStops; }
bool PWFeel::IsStopped() { return bFeelStopped; }
