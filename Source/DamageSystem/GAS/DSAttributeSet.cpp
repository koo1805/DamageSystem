// DamageSystem - Health attribute set
#include "DSAttributeSet.h"
#include "DSDamageReceiver.h"
#include "GameplayEffectExtension.h"
#include "Net/UnrealNetwork.h"

UDSAttributeSet::UDSAttributeSet()
{
	InitHealth(1.0f);
	InitMaxHealth(1.0f);
	InitIncomingDamage(0.0f);
}

void UDSAttributeSet::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION_NOTIFY(UDSAttributeSet, Health, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UDSAttributeSet, MaxHealth, COND_None, REPNOTIFY_Always);
}

void UDSAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);

	if (Attribute == GetHealthAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxHealth());
	}
}

void UDSAttributeSet::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);

	if (Data.EvaluatedData.Attribute != GetIncomingDamageAttribute())
	{
		return;
	}

	const float Damage = GetIncomingDamage();
	SetIncomingDamage(0.0f);

	// 이미 사망했거나 데미지가 없으면 무시
	if (Damage <= 0.0f || GetHealth() <= 0.0f)
	{
		return;
	}

	const float NewHealth = FMath::Clamp(GetHealth() - Damage, 0.0f, GetMaxHealth());
	SetHealth(NewHealth);

	if (IDSDamageReceiver* Receiver = Cast<IDSDamageReceiver>(GetOwningActor()))
	{
		Receiver->OnGASDamageApplied(Damage, NewHealth, Data.EffectSpec.GetContext());
	}
}

void UDSAttributeSet::OnRep_Health(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UDSAttributeSet, Health, OldValue);
}

void UDSAttributeSet::OnRep_MaxHealth(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UDSAttributeSet, MaxHealth, OldValue);
}
