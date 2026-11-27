// DamageSystem - GAS damage receiver interface
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "GameplayEffectTypes.h"
#include "DSDamageReceiver.generated.h"

UINTERFACE(MinimalAPI, NotBlueprintable)
class UDSDamageReceiver : public UInterface
{
	GENERATED_BODY()
};

/** AttributeSet이 데미지를 적용한 뒤(서버) 소유 액터에 알리는 인터페이스 */
class IDSDamageReceiver
{
	GENERATED_BODY()

public:
	virtual void OnGASDamageApplied(float Damage, float NewHealth, const FGameplayEffectContextHandle& Context) = 0;
};
