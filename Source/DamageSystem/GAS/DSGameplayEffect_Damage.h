// DamageSystem - Instant damage effect (SetByCaller Data.Damage -> IncomingDamage)
#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "DSGameplayEffect_Damage.generated.h"

UCLASS()
class DAMAGESYSTEM_API UDSGameplayEffect_Damage : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UDSGameplayEffect_Damage();
};
