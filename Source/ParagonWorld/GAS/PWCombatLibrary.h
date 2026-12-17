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
	/** Rolls to hit, then applies damage through GAS (UPWDamageEffect). Scales with the source's level. Returns false on a miss. */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	static bool ApplyDamage(AActor* Source, AActor* Target, float BaseAmount);

	UFUNCTION(BlueprintCallable, Category = "Combat")
	static bool ApplyHealing(AActor* Source, AActor* Target, float Amount);

	UFUNCTION(BlueprintPure, Category = "Combat")
	static bool AreHostile(const AActor* A, const AActor* B);

	/**
	 * True if Source may deliberately hit Target: they are hostile, or Source is the player's hero and
	 * Target is a villain the hero has turned (not a summoned pet). The turned villain does not hit back.
	 */
	static bool CanAttack(const AActor* Source, const AActor* Target);

	/** Pushes Target away from Origin. */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	static void Knockback(AActor* Target, const FVector& Origin, float Strength, float UpStrength);

	/** Living characters hostile to Source whose collision overlaps the sphere. */
	static TArray<APWCharacterBase*> GetHostilesInSphere(const AActor* Source, const FVector& Center, float Radius);

	static float GetLevelScale(const AActor* Source);

	/** Chance (0..1) that Source's attack lands on Target. Heroes 85%, villains 70%, shifted 5% per level of difference. */
	static float GetHitChance(const AActor* Source, const AActor* Target);

	/** Set by the automated self-test so scripted checks are deterministic. */
	static bool bAlwaysHit;
	/** Off in the scripted tests, whose damage sums must not drift with the hero's Resonance stacks. */
	static bool bResonance;
	/** -1 rolls the dice for critical hits; the tests set 0 (always, if there is any chance) or 1 (never). */
	static float CritRollOverride;
	/** The same for powers that only sometimes knock a villain back: 0 always, 1 never. */
	static float KnockRollOverride;
	static bool RollKnockback(float Chance) { return Chance > 0.f && (KnockRollOverride >= 0.f ? KnockRollOverride : FMath::FRand()) < Chance; }
};
