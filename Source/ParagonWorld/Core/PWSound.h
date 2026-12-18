#pragma once

#include "CoreMinimal.h"
#include "Core/PWAssetSettings.h"

class UAudioComponent;
class USceneComponent;

/**
 * Sound effects. The sounds are made by Tools/make_sounds.py and live in /Game/PW/Sounds. Each is asked for by a short
 * name ("HitHeavy"); the table in PWSound.cpp says how loud it is, how far it carries and how often it may play.
 * A sound of the same name in /Game/PW/SoundsLicensed (mixed from a bought library, never in the repository) is used instead.
 * Nothing here changes the game, and a missing sound is simply silent.
 */
namespace PWSound
{
	const FPWSoundSettings& Get();

	/** Plays a sound at a place. False when it was held back (too soon after the last one, out of earshot, switched off). */
	bool Play(const UObject* WorldContext, FName Key, const FVector& Where, float Loudness = 1.f, float Pitch = 1.f);

	/** Plays a sound that has no place, for rewards and buttons. */
	bool Play2D(const UObject* WorldContext, FName Key, float Loudness = 1.f, float Pitch = 1.f);

	/** The sound that belongs to one of APWPowerVisual's effects, if it has one. */
	void ForEffect(const UObject* WorldContext, FName Effect, const FVector& Where);

	/** A sound that runs on until it is stopped, silent to begin with. Attached to Parent, or everywhere when Parent is null. */
	UAudioComponent* MakeLoop(AActor* Owner, FName Key, USceneComponent* Parent);
	/** Sets how loud a loop is (0 stops it). The table's and the settings' loudness are added here. */
	void DriveLoop(UAudioComponent* Loop, FName Key, float Loudness, float Pitch);

	/** Sets the loudness of the background sounds that are part of the level. Once, when play begins. */
	void SetStreet(UWorld* World);

	/** Loads everything up front so that the first blow of a fight does not wait for its sound. */
	void Preload();

	// --- For the self-test ---
	int32 GetNumPlayed();
	int32 GetNumPlayed(FName Key);
	/** Names in the table whose sound files are missing. */
	TArray<FString> GetMissing();
	/** Names whose sound comes from the bought library instead of Tools/make_sounds.py. Empty when it is not installed. */
	TArray<FString> GetLicensed();
	/** Effects that name a sound the table does not know. */
	TArray<FString> GetUnknown();
}
