// DamageSystem - Combo attack ability (LocalPredicted)
#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "DSGameplayAbility_Combo.generated.h"

/**
 *  콤보 몽타주의 첫 섹션을 재생하는 어빌리티.
 *  - 다음 섹션으로의 진행은 몽타주의 CheckCombo 노티파이 → ACombatCharacter::CheckCombo 에서 처리
 *  - 실제 타격 판정은 몽타주의 DS Weapon Trace 노티파이 스테이트(서버 전용)에서 처리
 */
UCLASS()
class DAMAGESYSTEM_API UDSGameplayAbility_Combo : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UDSGameplayAbility_Combo();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

protected:
	UFUNCTION()
	void OnMontageFinished();

	UFUNCTION()
	void OnMontageCancelled();
};
