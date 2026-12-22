#pragma once

#include "CoreMinimal.h"
#include "Core/PWAssetSettings.h"

class USkeletalMeshComponent;
class UMeshComponent;

/**
 * Recolouring: the pack's character materials expose their colours (jacket leather, cloth, hair, lips...),
 * so one model can be dressed as several different people without any new art.
 */
namespace PWLook
{
	/** Clears earlier recolouring, then sets every listed colour on every part of the model that has it. Returns how many parts changed. */
	int32 Paint(USkeletalMeshComponent* Mesh, const TArray<FPWColorChange>& Colors);

	/** As Paint, on any kind of piece, and with materials swapped first and numbers set too. Returns how many parts changed. */
	int32 Tint(UMeshComponent* Piece, const TArray<FPWColorChange>& Colors, const TArray<FPWScalarChange>& Scalars, const TArray<FPWMaterialChange>& Materials);

	/**
	 * Builds a character made of parts on its main piece: the other body pieces (following its pose), what it holds,
	 * its materials and its face. Whatever an earlier call built is taken away first. Returns how many pieces were added.
	 */
	int32 Assemble(USkeletalMeshComponent* Mesh, const FPWCharacterVisual& Visual);

	/** Whether pieces that have a cloth version wear it. Off with -PWNoCloth; the look studio and the tests switch it. */
	bool IsClothOn();
	void SetClothOn(bool bOn);

	/** Leaves the listed bones' part of the model out of the picture (a gun, a backpack). Returns how many were found. */
	int32 Hide(USkeletalMeshComponent* Mesh, const TArray<FName>& Bones);

	/** Puts a whole look on: its model (when it has one and it loads), its colours, and its size on top of BaseScale. Returns the parts recoloured. */
	int32 Wear(USkeletalMeshComponent* Mesh, const FPWCostume& Look, float BaseScale);

	/** The same name always picks the same look: the one that lists the name, else one dealt by its spelling. -1 when there are none. */
	int32 PickByName(const FString& Name, const TArray<FPWCostume>& Looks);
}
