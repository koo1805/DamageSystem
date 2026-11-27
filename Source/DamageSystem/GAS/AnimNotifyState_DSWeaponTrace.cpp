// DamageSystem - 무기 판정 윈도우 노티파이 스테이트
#include "AnimNotifyState_DSWeaponTrace.h"
#include "DSWeaponTraceComponent.h"
#include "Components/SkeletalMeshComponent.h"

// 판정은 컴포넌트 내부에서 Authority일 때만, 칼 궤적 디버그는 로컬 플레이어일 때만 수행
static UDSWeaponTraceComponent* GetTraceComponent(USkeletalMeshComponent* MeshComp)
{
	AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr;
	return Owner ? Owner->FindComponentByClass<UDSWeaponTraceComponent>() : nullptr;
}

void UAnimNotifyState_DSWeaponTrace::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);

	if (UDSWeaponTraceComponent* Trace = GetTraceComponent(MeshComp))
	{
		Trace->BeginTrace(BaseDamage);
	}
}

void UAnimNotifyState_DSWeaponTrace::NotifyTick(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float FrameDeltaTime, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyTick(MeshComp, Animation, FrameDeltaTime, EventReference);

	if (UDSWeaponTraceComponent* Trace = GetTraceComponent(MeshComp))
	{
		Trace->TickTrace();
	}
}

void UAnimNotifyState_DSWeaponTrace::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	if (UDSWeaponTraceComponent* Trace = GetTraceComponent(MeshComp))
	{
		Trace->EndTrace();
	}

	Super::NotifyEnd(MeshComp, Animation, EventReference);
}

FString UAnimNotifyState_DSWeaponTrace::GetNotifyName_Implementation() const
{
	return TEXT("DS Weapon Trace");
}
