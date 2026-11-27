// DamageSystem - 무기 판정 윈도우 노티파이 스테이트
#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "AnimNotifyState_DSWeaponTrace.generated.h"

/**
 *  몽타주의 타격 구간에 배치. 서버에서만 무기 Trace를 수행한다.
 */
UCLASS(meta=(DisplayName="DS Weapon Trace"))
class DAMAGESYSTEM_API UAnimNotifyState_DSWeaponTrace : public UAnimNotifyState
{
	GENERATED_BODY()

public:
	/** 이 타격 구간의 기본 데미지 (0 이하면 컴포넌트 DefaultBaseDamage 사용) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Damage", meta=(ClampMin=0))
	float BaseDamage = 0.0f;

	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyTick(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float FrameDeltaTime, const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
	virtual FString GetNotifyName_Implementation() const override;
};
