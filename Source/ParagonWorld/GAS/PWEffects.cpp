#include "GAS/PWEffects.h"
#include "GAS/PWAttributeSet.h"

const FName UPWDamageEffect::MagnitudeName(TEXT("Damage"));
const FName UPWHealEffect::MagnitudeName(TEXT("Healing"));

namespace
{
	FGameplayModifierInfo MakeSetByCallerModifier(const FGameplayAttribute& Attribute, FName DataName)
	{
		FSetByCallerFloat SetByCaller;
		SetByCaller.DataName = DataName;

		FGameplayModifierInfo Modifier;
		Modifier.Attribute = Attribute;
		Modifier.ModifierOp = EGameplayModOp::Additive;
		Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(SetByCaller);
		return Modifier;
	}
}

UPWDamageEffect::UPWDamageEffect()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;
	Modifiers.Add(MakeSetByCallerModifier(UPWAttributeSet::GetDamageAttribute(), MagnitudeName));
}

UPWHealEffect::UPWHealEffect()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;
	Modifiers.Add(MakeSetByCallerModifier(UPWAttributeSet::GetHealingAttribute(), MagnitudeName));
}
