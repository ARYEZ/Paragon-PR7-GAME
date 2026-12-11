#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "PWCombatLibrary.generated.h"

class APWCharacterBase;

UCLASS()
class UPWCombatLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Applies damage through GAS (UPWDamageEffect). Scales with the source's level. */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	static bool ApplyDamage(AActor* Source, AActor* Target, float BaseAmount);

	UFUNCTION(BlueprintCallable, Category = "Combat")
	static bool ApplyHealing(AActor* Source, AActor* Target, float Amount);

	UFUNCTION(BlueprintPure, Category = "Combat")
	static bool AreHostile(const AActor* A, const AActor* B);

	/** Pushes Target away from Origin. */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	static void Knockback(AActor* Target, const FVector& Origin, float Strength, float UpStrength);

	/** Living characters hostile to Source whose collision overlaps the sphere. */
	static TArray<APWCharacterBase*> GetHostilesInSphere(const AActor* Source, const FVector& Center, float Radius);

	static float GetLevelScale(const AActor* Source);
};
