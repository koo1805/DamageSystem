// DamageSystem - Health attribute set
#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "AbilitySystemComponent.h"
#include "DSAttributeSet.generated.h"

#define DS_ATTRIBUTE_ACCESSORS(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_GETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_SETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_INITTER(PropertyName)

/**
 *  Health / MaxHealth (복제) + IncomingDamage (서버 전용 meta attribute)
 *  데미지는 GE가 IncomingDamage에 기록 → PostGameplayEffectExecute에서 Health 차감
 */
UCLASS()
class DAMAGESYSTEM_API UDSAttributeSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	UDSAttributeSet();

	UPROPERTY(BlueprintReadOnly, Category="Health", ReplicatedUsing=OnRep_Health)
	FGameplayAttributeData Health;
	DS_ATTRIBUTE_ACCESSORS(UDSAttributeSet, Health)

	UPROPERTY(BlueprintReadOnly, Category="Health", ReplicatedUsing=OnRep_MaxHealth)
	FGameplayAttributeData MaxHealth;
	DS_ATTRIBUTE_ACCESSORS(UDSAttributeSet, MaxHealth)

	/** Meta attribute: 복제하지 않음 */
	UPROPERTY(BlueprintReadOnly, Category="Damage")
	FGameplayAttributeData IncomingDamage;
	DS_ATTRIBUTE_ACCESSORS(UDSAttributeSet, IncomingDamage)

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PostGameplayEffectExecute(const struct FGameplayEffectModCallbackData& Data) override;

protected:
	UFUNCTION()
	void OnRep_Health(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_MaxHealth(const FGameplayAttributeData& OldValue);
};
