// DamageSystem - Instant damage effect
#include "DSGameplayEffect_Damage.h"
#include "DSAttributeSet.h"
#include "DSGameplayTags.h"

UDSGameplayEffect_Damage::UDSGameplayEffect_Damage()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;

	FSetByCallerFloat SetByCaller;
	SetByCaller.DataTag = DSTags::Data_Damage;

	FGameplayModifierInfo Modifier;
	Modifier.Attribute = UDSAttributeSet::GetIncomingDamageAttribute();
	// IncomingDamage는 매번 0으로 리셋되는 meta attribute라 Override로 충분
	Modifier.ModifierOp = EGameplayModOp::Override;
	Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(SetByCaller);

	Modifiers.Add(Modifier);
}
