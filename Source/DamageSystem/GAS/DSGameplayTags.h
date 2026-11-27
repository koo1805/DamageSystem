// DamageSystem - GAS native gameplay tags
#pragma once

#include "NativeGameplayTags.h"

namespace DSTags
{
	/** 콤보 공격 어빌리티 태그 */
	DAMAGESYSTEM_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Attack_Combo);

	/** 공격 중 상태 */
	DAMAGESYSTEM_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Attacking);

	/** 사망 상태 */
	DAMAGESYSTEM_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Dead);

	/** SetByCaller 데미지 값 */
	DAMAGESYSTEM_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Damage);
}
