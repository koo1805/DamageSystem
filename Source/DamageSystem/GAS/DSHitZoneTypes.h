// DamageSystem - Hit zone (부위 배율) types
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Engine/NetSerialization.h"
#include "DSHitZoneTypes.generated.h"

class AActor;

/** MeleeTrace 전용 트레이스 채널 (DefaultEngine.ini: GameTraceChannel1) */
#define ECC_DSMeleeTrace ECC_GameTraceChannel1

/** 부위 배율 계산 방식 */
UENUM(BlueprintType)
enum class EDSHitZoneMode : uint8
{
	/** Physics Asset 바디에 지정된 UDSPhysicalMaterial의 배율 사용 */
	PhysicalMaterial,
	/** 본 이름 → 배율 DataTable 사용 (없으면 부모 본으로 거슬러 올라가며 검색) */
	DataTable
};

/** 방식 A: Physics Asset 바디별 Physical Material */
UCLASS(BlueprintType)
class DAMAGESYSTEM_API UDSPhysicalMaterial : public UPhysicalMaterial
{
	GENERATED_BODY()

public:
	/** 이 부위에 맞았을 때 데미지 배율 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Damage", meta=(ClampMin=0))
	float DamageMultiplier = 1.0f;

	/** 로그/디버그용 부위 이름 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Damage")
	FName HitZoneName = TEXT("Body");
};

/** 방식 B: DataTable 행 (Row Name = 본 이름) */
USTRUCT(BlueprintType)
struct DAMAGESYSTEM_API FDSBoneDamageRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Damage", meta=(ClampMin=0))
	float DamageMultiplier = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Damage")
	FName HitZoneName = TEXT("Body");
};

/** 서버 → 공격자 클라이언트: 히트 디버그 정보 */
USTRUCT(BlueprintType)
struct DAMAGESYSTEM_API FDSHitDebugInfo
{
	GENERATED_BODY()

	UPROPERTY() TObjectPtr<AActor> Target = nullptr;
	UPROPERTY() FVector_NetQuantize ImpactPoint = FVector::ZeroVector;
	UPROPERTY() FName Bone = NAME_None;
	UPROPERTY() float PhysMatMultiplier = 1.0f;
	UPROPERTY() float DataTableMultiplier = 1.0f;
	UPROPERTY() EDSHitZoneMode AppliedMode = EDSHitZoneMode::PhysicalMaterial;
	UPROPERTY() float Damage = 0.0f;
	UPROPERTY() float HealthAfter = 0.0f;
	UPROPERTY() float MaxHealth = 0.0f;
};
