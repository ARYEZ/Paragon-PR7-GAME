#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "AbilitySystemComponent.h"
#include "PWAttributeSet.generated.h"

/** Health / Endurance plus meta attributes that gameplay effects write into. */
UCLASS()
class UPWAttributeSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	UPWAttributeSet();

	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data) override;

	UPROPERTY(BlueprintReadOnly, Category = "Attributes")
	FGameplayAttributeData Health;
	ATTRIBUTE_ACCESSORS_BASIC(UPWAttributeSet, Health)

	UPROPERTY(BlueprintReadOnly, Category = "Attributes")
	FGameplayAttributeData MaxHealth;
	ATTRIBUTE_ACCESSORS_BASIC(UPWAttributeSet, MaxHealth)

	UPROPERTY(BlueprintReadOnly, Category = "Attributes")
	FGameplayAttributeData Endurance;
	ATTRIBUTE_ACCESSORS_BASIC(UPWAttributeSet, Endurance)

	UPROPERTY(BlueprintReadOnly, Category = "Attributes")
	FGameplayAttributeData MaxEndurance;
	ATTRIBUTE_ACCESSORS_BASIC(UPWAttributeSet, MaxEndurance)

	/** Meta attribute: incoming damage, converted into Health loss. */
	UPROPERTY(BlueprintReadOnly, Category = "Meta")
	FGameplayAttributeData Damage;
	ATTRIBUTE_ACCESSORS_BASIC(UPWAttributeSet, Damage)

	/** Meta attribute: incoming healing, converted into Health gain. */
	UPROPERTY(BlueprintReadOnly, Category = "Meta")
	FGameplayAttributeData Healing;
	ATTRIBUTE_ACCESSORS_BASIC(UPWAttributeSet, Healing)
};
