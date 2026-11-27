// DamageSystem - Combo attack ability
#include "DSGameplayAbility_Combo.h"
#include "DSGameplayTags.h"
#include "CombatCharacter.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"

UDSGameplayAbility_Combo::UDSGameplayAbility_Combo()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;

	FGameplayTagContainer Tags;
	Tags.AddTag(DSTags::Ability_Attack_Combo);
	SetAssetTags(Tags);

	ActivationOwnedTags.AddTag(DSTags::State_Attacking);
	ActivationBlockedTags.AddTag(DSTags::State_Dead);

	// 다른 슬롯의 콤보가 재생 중이면 시작하지 않음
	ActivationBlockedTags.AddTag(DSTags::State_Attacking);
}

void UDSGameplayAbility_Combo::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// 슬롯 = 스펙의 InputID (0 = 좌클릭 기본 콤보, 1 = 우클릭 ...)
	const FGameplayAbilitySpec* Spec = GetCurrentAbilitySpec();
	const int32 Slot = Spec ? FMath::Max(Spec->InputID, 0) : 0;

	ACombatCharacter* Character = Cast<ACombatCharacter>(ActorInfo->AvatarActor.Get());
	UAnimMontage* Montage = Character ? Character->GetComboAttackMontage(Slot) : nullptr;

	if (!Montage)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	Character->OnComboAbilityStarted(Slot);

	UAbilityTask_PlayMontageAndWait* Task = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
		this, NAME_None, Montage, 1.0f, Character->GetComboSectionName(Slot, 0), true);

	Task->OnBlendOut.AddDynamic(this, &UDSGameplayAbility_Combo::OnMontageFinished);
	Task->OnCompleted.AddDynamic(this, &UDSGameplayAbility_Combo::OnMontageFinished);
	Task->OnInterrupted.AddDynamic(this, &UDSGameplayAbility_Combo::OnMontageCancelled);
	Task->OnCancelled.AddDynamic(this, &UDSGameplayAbility_Combo::OnMontageCancelled);
	Task->ReadyForActivation();
}

void UDSGameplayAbility_Combo::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (ACombatCharacter* Character = ActorInfo ? Cast<ACombatCharacter>(ActorInfo->AvatarActor.Get()) : nullptr)
	{
		Character->OnComboAbilityEnded(bWasCancelled);
	}

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UDSGameplayAbility_Combo::OnMontageFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UDSGameplayAbility_Combo::OnMontageCancelled()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
}
