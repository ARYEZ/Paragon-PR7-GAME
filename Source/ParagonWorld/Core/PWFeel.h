#pragma once

#include "CoreMinimal.h"
#include "Core/PWAssetSettings.h"

/**
 * Weight and impact: dust, cracked ground and camera shake. Everything here is for the eye only. It never changes
 * damage, timers or the speed of time, so a fight plays out the same with all of it switched off.
 */
namespace PWFeel
{
	const FPWFeelSettings& Get();

	/** Shakes the local hero's camera: full Strength (0..1) at Where, fading to nothing at Radius. */
	void Shake(const UObject* WorldContext, const FVector& Where, float Strength, float Radius);

	/** Shoves the local hero's view back for a moment: the recoil of a shot or the slap of a blast. Strength 0..1 at Where. */
	void Kick(const UObject* WorldContext, const FVector& Where, float Strength, float Radius);

	/** The whole world holds still for a few hundredths of a second, as a comic holds a panel: only for the heaviest blows.
	 *  Everything waits alike, so nothing is gained or lost by it. */
	void Stop(const UObject* WorldContext, float Seconds);

	/** The ground under a point, if there is any within Depth. */
	bool FindGround(const UObject* WorldContext, const FVector& Where, FVector& OutGround, FVector& OutNormal, float Depth = 400.f);

	/** Cracks the ground under a point. They fade after a while, and only the newest few are kept. */
	bool Crack(const UObject* WorldContext, const FVector& Where, float Radius);

	/** A ring of dust thrown up around a point, lying flat against whatever was hit. */
	void Dust(const UObject* WorldContext, const FVector& Where, const FVector& Normal, float Radius, int32 Puffs, float Scale);

	/** Loads the crack picture at the start, so that the first hard landing does not wait for it. */
	void Preload();
	/** Draws a crack the size of a coin under a point. The graphics card needs one to practise on, or the first real one shows as a black square for a moment. */
	void WarmUp(const UObject* WorldContext, const FVector& Where);

	/** Something very heavy hits the ground: cracks, dust and a shake. */
	void Slam(const UObject* WorldContext, const FVector& Where, float CrackRadius, float Strength);

	// What has happened so far, for the self-test.
	int32 GetNumCracks();
	int32 GetNumShakes();
	int32 GetNumStops();
	bool IsStopped();
}
