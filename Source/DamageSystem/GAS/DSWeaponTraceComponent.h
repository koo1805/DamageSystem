// DamageSystem - Weapon trace (서버 전용 판정 + 클라이언트 디버그 시각화)
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DSHitZoneTypes.h"
#include "DSWeaponTraceComponent.generated.h"

class USkeletalMeshComponent;
class USkinnedMeshComponent;
class UDataTable;
class UGameplayEffect;
class UBodySetup;

/** 부위 배율 계산 결과 (두 방식 모두 계산해 비교용으로 보관) */
USTRUCT(BlueprintType)
struct FDSHitZoneResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) float PhysMatMultiplier = 1.0f;
	UPROPERTY(BlueprintReadOnly) FName PhysMatZone = NAME_None;
	UPROPERTY(BlueprintReadOnly) float DataTableMultiplier = 1.0f;
	UPROPERTY(BlueprintReadOnly) FName DataTableZone = NAME_None;
	UPROPERTY(BlueprintReadOnly) FName DataTableMatchedBone = NAME_None;
	UPROPERTY(BlueprintReadOnly) float AppliedMultiplier = 1.0f;
	UPROPERTY(BlueprintReadOnly) EDSHitZoneMode AppliedMode = EDSHitZoneMode::PhysicalMaterial;
};

/**
 *  무기 스켈레탈 메시의 TraceStart~TraceEnd 소켓 사이를
 *  이전 프레임 → 현재 프레임으로 서브스텝 Sweep 하여 적의 Physics Asset 바디를 판정한다.
 *  - 판정/데미지: 서버(Authority)에서만
 *  - 디버그 시각화: 로컬 플레이어 클라이언트에서만
 *      ds.WeaponTraceDebug 1 : 칼 궤적 + 서버 히트 결과(피격 바디 강조, 두 방식 배율, 남은 HP)
 *      ds.ShowHitZones 1/2   : 적 Physics Asset 바디를 배율별 색으로 표시 (2 = 배율 텍스트 포함)
 */
UCLASS(ClassGroup=(DamageSystem), meta=(BlueprintSpawnableComponent))
class DAMAGESYSTEM_API UDSWeaponTraceComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDSWeaponTraceComponent();

	/** 공격 윈도우 시작 (AnimNotifyState Begin) */
	void BeginTrace(float InBaseDamage);

	/** 공격 윈도우 진행 (AnimNotifyState Tick) */
	void TickTrace();

	/** 공격 윈도우 종료 (AnimNotifyState End) */
	void EndTrace();

	/** 클라이언트: 서버 히트 결과 시각화 */
	void DrawHitDebug(const FDSHitDebugInfo& Info);

	/** 기본 부위 배율 방식. 콘솔변수 ds.HitZoneMode (0/1)로 런타임 덮어쓰기 가능 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hit Zone")
	EDSHitZoneMode HitZoneMode = EDSHitZoneMode::PhysicalMaterial;

	/** 방식 B에서 사용하는 본 배율 테이블 (Row: FDSBoneDamageRow) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hit Zone")
	TObjectPtr<UDataTable> BoneDamageTable;

	/** 적용할 데미지 GE */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Damage")
	TSubclassOf<UGameplayEffect> DamageEffectClass;

	/** 노티파이에서 값을 주지 않았을 때의 기본 데미지 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Damage", meta=(ClampMin=0))
	float DefaultBaseDamage = 1.0f;

	/** 무기 메시의 소켓 이름 */
	UPROPERTY(EditAnywhere, Category="Trace")
	FName TraceStartSocket = TEXT("TraceStart");

	UPROPERTY(EditAnywhere, Category="Trace")
	FName TraceEndSocket = TEXT("TraceEnd");

	/** 칼날 두께(구체 반지름) */
	UPROPERTY(EditAnywhere, Category="Trace", meta=(ClampMin=0, Units="cm"))
	float TraceRadius = 8.0f;

	/** 한 프레임 이동량을 몇 cm 단위로 쪼개 Sweep 할지 */
	UPROPERTY(EditAnywhere, Category="Trace", meta=(ClampMin=1, Units="cm"))
	float SubStepDistance = 15.0f;

	UPROPERTY(EditAnywhere, Category="Trace", meta=(ClampMin=1, ClampMax=32))
	int32 MaxSubSteps = 12;

	/** 넉백 */
	UPROPERTY(EditAnywhere, Category="Damage", meta=(Units="cm/s"))
	float KnockbackImpulse = 250.0f;

	UPROPERTY(EditAnywhere, Category="Damage", meta=(Units="cm/s"))
	float LaunchImpulse = 150.0f;

	/** 히트존 표시 거리 */
	UPROPERTY(EditAnywhere, Category="Debug", meta=(Units="cm"))
	float HitZoneDrawDistance = 3000.0f;

	/** 지정한 히트에 대해 두 방식의 배율을 모두 계산 */
	FDSHitZoneResult EvaluateHitZone(const FHitResult& Hit) const;

	/** 본 + 물리 머티리얼 기준으로 두 방식의 배율을 모두 계산 */
	FDSHitZoneResult EvaluateBone(const USkinnedMeshComponent* Mesh, FName Bone, const UPhysicalMaterial* PhysMat) const;

	USkeletalMeshComponent* GetWeaponMesh() const { return WeaponMesh.Get(); }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;

	void FindWeaponMesh();
	void SweepSegment(const FVector& Start, const FVector& End, TArray<FHitResult>& OutHits) const;
	void ProcessHit(const FHitResult& Hit);
	EDSHitZoneMode GetEffectiveMode() const;

	/** 이 컴포넌트의 소유자가 이 머신의 로컬 플레이어인지 */
	bool IsLocalViewer() const;

	void DrawHitZones() const;
	void DrawBodyShapes(const USkeletalMeshComponent* Mesh, const UBodySetup* BodySetup, const FColor& Color, float Duration, float Thickness) const;
	static FColor ColorForMultiplier(float Multiplier);

	TWeakObjectPtr<USkeletalMeshComponent> WeaponMesh;
	TSet<TWeakObjectPtr<AActor>> HitActorsThisSwing;

	// 서버 판정 상태
	FVector PrevStart = FVector::ZeroVector;
	FVector PrevEnd = FVector::ZeroVector;
	float CurrentBaseDamage = 1.0f;
	bool bTracing = false;

	// 클라이언트 디버그 궤적 상태
	FVector DebugPrevStart = FVector::ZeroVector;
	FVector DebugPrevEnd = FVector::ZeroVector;
	bool bDebugTracing = false;
};
