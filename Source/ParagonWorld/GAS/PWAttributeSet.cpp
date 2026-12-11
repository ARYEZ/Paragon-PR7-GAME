#include "GAS/PWAttributeSet.h"
#include "GameplayEffectExtension.h"
#include "Characters/PWCharacterBase.h"

UPWAttributeSet::UPWAttributeSet()
{
	InitMaxHealth(100.f);
	InitHealth(100.f);
	InitMaxEndurance(100.f);
	InitEndurance(100.f);
	InitDamage(0.f);
	InitHealing(0.f);
}

void UPWAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);

	if (Attribute == GetHealthAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxHealth());
	}
	else if (Attribute == GetEnduranceAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxEndurance());
	}
}

void UPWAttributeSet::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);

	APWCharacterBase* OwnerCharacter = Cast<APWCharacterBase>(GetOwningActor());
	AActor* Instigator = Data.EffectSpec.GetContext().GetOriginalInstigator();

	if (Data.EvaluatedData.Attribute == GetDamageAttribute())
	{
		const float Incoming = GetDamage();
		SetDamage(0.f);

		if (Incoming > 0.f && OwnerCharacter && !OwnerCharacter->IsDead())
		{
			SetHealth(FMath::Clamp(GetHealth() - Incoming, 0.f, GetMaxHealth()));
			OwnerCharacter->OnDamaged(Incoming, Instigator);

			if (GetHealth() <= 0.f)
			{
				OwnerCharacter->HandleDeath(Instigator);
			}
		}
	}
	else if (Data.EvaluatedData.Attribute == GetHealingAttribute())
	{
		const float Incoming = GetHealing();
		SetHealing(0.f);

		if (Incoming > 0.f && OwnerCharacter && !OwnerCharacter->IsDead())
		{
			SetHealth(FMath::Clamp(GetHealth() + Incoming, 0.f, GetMaxHealth()));
		}
	}
}
