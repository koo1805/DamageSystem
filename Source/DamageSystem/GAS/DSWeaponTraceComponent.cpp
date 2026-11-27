// DamageSystem - Weapon trace (서버 전용 판정 + 클라이언트 디버그 시각화)
#include "DSWeaponTraceComponent.h"
#include "DSGameplayTags.h"
#include "DSGameplayEffect_Damage.h"
#include "DSAttributeSet.h"
#include "CombatEnemy.h"
#include "CombatCharacter.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Components/SkeletalMeshComponent.h"
#include "PhysicsEngine/BodySetup.h"
#include "PhysicsEngine/BodyInstance.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "DrawDebugHelpers.h"
#include "HAL/IConsoleManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogDSWeaponTrace, Log, All);

static TAutoConsoleVariable<int32> CVarDSHitZoneMode(
	TEXT("ds.HitZoneMode"), -1,
	TEXT("-1: 컴포넌트 설정 사용, 0: PhysicalMaterial, 1: DataTable"));

static TAutoConsoleVariable<int32> CVarDSWeaponTraceDebug(
	TEXT("ds.WeaponTraceDebug"), 0,
	TEXT("1: 칼 궤적 + 서버 히트 결과(피격 바디, 두 방식 배율, 남은 HP)를 공격자 클라이언트에 표시"));

static TAutoConsoleVariable<int32> CVarDSShowHitZones(
	TEXT("ds.ShowHitZones"), 0,
	TEXT("1: 적/플레이어 Physics Asset 바디를 배율별 색으로 표시, 2: 배율 텍스트 포함"));

namespace DSDebug
{
	static const FColor Head(255, 40, 40);       // x2.0 이상
	static const FColor Torso(255, 210, 0);      // x1.0
	static const FColor Limb(60, 220, 60);       // x0.75
	static const FColor Extremity(60, 160, 255); // x0.5 이하
	static const FColor Mismatch(255, 0, 255);   // 두 방식 배율이 다름
	static const FColor Trail(255, 140, 0);
	static const FColor HitBody(255, 255, 255);

	static const TCHAR* ModeName(EDSHitZoneMode Mode)
	{
		return Mode == EDSHitZoneMode::PhysicalMaterial ? TEXT("PhysMat") : TEXT("DataTable");
	}
}

UDSWeaponTraceComponent::UDSWeaponTraceComponent()
{
	// 디버그 시각화용 틱 (판정은 노티파이에서 구동)
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;

	DamageEffectClass = UDSGameplayEffect_Damage::StaticClass();
}

void UDSWeaponTraceComponent::BeginPlay()
{
	Super::BeginPlay();
	FindWeaponMesh();
}

void UDSWeaponTraceComponent::FindWeaponMesh()
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	ACharacter* OwnerCharacter = Cast<ACharacter>(Owner);

	TArray<USkeletalMeshComponent*> Meshes;
	Owner->GetComponents<USkeletalMeshComponent>(Meshes);

	for (USkeletalMeshComponent* Mesh : Meshes)
	{
		if (OwnerCharacter && Mesh == OwnerCharacter->GetMesh())
		{
			continue;
		}

		if (Mesh->DoesSocketExist(TraceStartSocket) && Mesh->DoesSocketExist(TraceEndSocket))
		{
			WeaponMesh = Mesh;
			return;
		}
	}

	UE_LOG(LogDSWeaponTrace, Warning, TEXT("%s: '%s'/'%s' 소켓을 가진 무기 메시를 찾지 못했습니다."),
		*GetNameSafe(Owner), *TraceStartSocket.ToString(), *TraceEndSocket.ToString());
}

bool UDSWeaponTraceComponent::IsLocalViewer() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	return Pawn && Pawn->IsLocallyControlled();
}

EDSHitZoneMode UDSWeaponTraceComponent::GetEffectiveMode() const
{
	const int32 CVarValue = CVarDSHitZoneMode.GetValueOnGameThread();
	if (CVarValue == 0) return EDSHitZoneMode::PhysicalMaterial;
	if (CVarValue == 1) return EDSHitZoneMode::DataTable;
	return HitZoneMode;
}

// ---------------------------------------------------------------------------
// 판정 (서버) + 칼 궤적 (로컬 클라이언트)
// ---------------------------------------------------------------------------

void UDSWeaponTraceComponent::BeginTrace(float InBaseDamage)
{
	if (!WeaponMesh.IsValid())
	{
		FindWeaponMesh();
		if (!WeaponMesh.IsValid())
		{
			return;
		}
	}

	const FVector CurStart = WeaponMesh->GetSocketLocation(TraceStartSocket);
	const FVector CurEnd = WeaponMesh->GetSocketLocation(TraceEndSocket);

	// 로컬 클라이언트: 칼 궤적 시각화 시작
	if (IsLocalViewer() && CVarDSWeaponTraceDebug.GetValueOnGameThread() > 0)
	{
		DebugPrevStart = CurStart;
		DebugPrevEnd = CurEnd;
		bDebugTracing = true;
		DrawDebugLine(GetWorld(), CurStart, CurEnd, DSDebug::Trail, false, 1.5f, 0, 2.0f);
	}

	// 서버: 판정 시작
	if (!GetOwner()->HasAuthority())
	{
		return;
	}

	HitActorsThisSwing.Reset();
	CurrentBaseDamage = InBaseDamage > 0.0f ? InBaseDamage : DefaultBaseDamage;
	PrevStart = CurStart;
	PrevEnd = CurEnd;
	bTracing = true;

	// 시작 프레임 자체도 한 번 판정
	TArray<FHitResult> Hits;
	SweepSegment(PrevStart, PrevEnd, Hits);
	for (const FHitResult& Hit : Hits)
	{
		ProcessHit(Hit);
	}
}

void UDSWeaponTraceComponent::TickTrace()
{
	if (!WeaponMesh.IsValid())
	{
		return;
	}

	const FVector CurStart = WeaponMesh->GetSocketLocation(TraceStartSocket);
	const FVector CurEnd = WeaponMesh->GetSocketLocation(TraceEndSocket);

	// 로컬 클라이언트: 칼이 지나간 면을 표시 (손잡이/칼끝 궤적 + 현재 칼날)
	if (bDebugTracing)
	{
		UWorld* World = GetWorld();
		DrawDebugLine(World, DebugPrevStart, CurStart, DSDebug::Trail, false, 1.5f, 0, 1.0f);
		DrawDebugLine(World, DebugPrevEnd, CurEnd, DSDebug::Trail, false, 1.5f, 0, 2.0f);
		DrawDebugLine(World, CurStart, CurEnd, DSDebug::Trail, false, 1.5f, 0, 1.0f);
		DebugPrevStart = CurStart;
		DebugPrevEnd = CurEnd;
	}

	if (!bTracing)
	{
		return;
	}

	// 칼끝/손잡이 중 더 많이 움직인 거리 기준으로 서브스텝 수 결정
	const float MaxMove = FMath::Max(FVector::Dist(PrevStart, CurStart), FVector::Dist(PrevEnd, CurEnd));
	const int32 Steps = FMath::Clamp(FMath::CeilToInt(MaxMove / SubStepDistance), 1, MaxSubSteps);

	TArray<FHitResult> Hits;
	for (int32 Step = 1; Step <= Steps; ++Step)
	{
		const float Alpha = static_cast<float>(Step) / Steps;
		const FVector S = FMath::Lerp(PrevStart, CurStart, Alpha);
		const FVector E = FMath::Lerp(PrevEnd, CurEnd, Alpha);

		Hits.Reset();
		SweepSegment(S, E, Hits);
		for (const FHitResult& Hit : Hits)
		{
			ProcessHit(Hit);
		}
	}

	PrevStart = CurStart;
	PrevEnd = CurEnd;
}

void UDSWeaponTraceComponent::EndTrace()
{
	bTracing = false;
	bDebugTracing = false;
	HitActorsThisSwing.Reset();
}

void UDSWeaponTraceComponent::SweepSegment(const FVector& Start, const FVector& End, TArray<FHitResult>& OutHits) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DSWeaponTrace), false, GetOwner());
	Params.bReturnPhysicalMaterial = true;

	GetWorld()->SweepMultiByChannel(OutHits, Start, End, FQuat::Identity, ECC_DSMeleeTrace,
		FCollisionShape::MakeSphere(TraceRadius), Params);
}

// ---------------------------------------------------------------------------
// 부위 배율
// ---------------------------------------------------------------------------

FDSHitZoneResult UDSWeaponTraceComponent::EvaluateHitZone(const FHitResult& Hit) const
{
	return EvaluateBone(Cast<USkinnedMeshComponent>(Hit.GetComponent()), Hit.BoneName, Hit.PhysMaterial.Get());
}

FDSHitZoneResult UDSWeaponTraceComponent::EvaluateBone(const USkinnedMeshComponent* Mesh, FName Bone, const UPhysicalMaterial* PhysMat) const
{
	FDSHitZoneResult Result;

	// 방식 A: Physics Asset 바디의 Physical Material
	if (const UDSPhysicalMaterial* DSPhysMat = Cast<UDSPhysicalMaterial>(PhysMat))
	{
		Result.PhysMatMultiplier = DSPhysMat->DamageMultiplier;
		Result.PhysMatZone = DSPhysMat->HitZoneName;
	}

	// 방식 B: 본 → DataTable (없으면 부모 본으로 올라가며 검색)
	if (BoneDamageTable)
	{
		while (Bone != NAME_None)
		{
			if (const FDSBoneDamageRow* Row = BoneDamageTable->FindRow<FDSBoneDamageRow>(Bone, TEXT("DSWeaponTrace"), false))
			{
				Result.DataTableMultiplier = Row->DamageMultiplier;
				Result.DataTableZone = Row->HitZoneName;
				Result.DataTableMatchedBone = Bone;
				break;
			}
			Bone = Mesh ? Mesh->GetParentBone(Bone) : NAME_None;
		}
	}

	Result.AppliedMode = GetEffectiveMode();
	Result.AppliedMultiplier = Result.AppliedMode == EDSHitZoneMode::PhysicalMaterial
		? Result.PhysMatMultiplier : Result.DataTableMultiplier;

	return Result;
}

// ---------------------------------------------------------------------------
// 히트 처리 (서버)
// ---------------------------------------------------------------------------

void UDSWeaponTraceComponent::ProcessHit(const FHitResult& Hit)
{
	AActor* Target = Hit.GetActor();
	AActor* Owner = GetOwner();

	// 피격 대상은 적(ACombatEnemy)만, 스윙당 1회
	ACombatEnemy* Enemy = Cast<ACombatEnemy>(Target);
	if (!Enemy || Target == Owner || HitActorsThisSwing.Contains(Target))
	{
		return;
	}

	UAbilitySystemComponent* SourceASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Owner);
	UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target);
	if (!SourceASC || !TargetASC || !DamageEffectClass)
	{
		return;
	}

	HitActorsThisSwing.Add(Target);

	const FDSHitZoneResult Zone = EvaluateHitZone(Hit);
	const float FinalDamage = CurrentBaseDamage * Zone.AppliedMultiplier;

	FGameplayEffectContextHandle Context = SourceASC->MakeEffectContext();
	Context.AddInstigator(Owner, Owner);
	Context.AddSourceObject(this);
	Context.AddHitResult(Hit, true);

	FGameplayEffectSpecHandle Spec = SourceASC->MakeOutgoingSpec(DamageEffectClass, 1.0f, Context);
	if (Spec.IsValid())
	{
		Spec.Data->SetSetByCallerMagnitude(DSTags::Data_Damage, FinalDamage);
		SourceASC->ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), TargetASC);
	}

	const float HealthAfter = TargetASC->GetNumericAttribute(UDSAttributeSet::GetHealthAttribute());
	const float MaxHealth = TargetASC->GetNumericAttribute(UDSAttributeSet::GetMaxHealthAttribute());

	UE_LOG(LogDSWeaponTrace, Log,
		TEXT("[Hit] %s Bone=%s | PhysMat x%.2f (%s) | DataTable x%.2f (%s, matched=%s) | Applied[%s] x%.2f -> Damage %.2f | HP %.2f/%.2f"),
		*GetNameSafe(Target), *Hit.BoneName.ToString(),
		Zone.PhysMatMultiplier, *Zone.PhysMatZone.ToString(),
		Zone.DataTableMultiplier, *Zone.DataTableZone.ToString(), *Zone.DataTableMatchedBone.ToString(),
		DSDebug::ModeName(Zone.AppliedMode), Zone.AppliedMultiplier, FinalDamage, HealthAfter, MaxHealth);

	// 넉백 (서버에서 적용 → CharacterMovement 복제)
	const FVector Away = (Target->GetActorLocation() - Owner->GetActorLocation()).GetSafeNormal2D();
	Enemy->ApplyKnockback(Away * KnockbackImpulse + FVector::UpVector * LaunchImpulse);

	if (ACombatCharacter* Attacker = Cast<ACombatCharacter>(Owner))
	{
		Attacker->NotifyWeaponHit(FinalDamage, Hit.ImpactPoint);

		if (CVarDSWeaponTraceDebug.GetValueOnGameThread() > 0)
		{
			FDSHitDebugInfo Info;
			Info.Target = Target;
			Info.ImpactPoint = Hit.ImpactPoint;
			Info.Bone = Hit.BoneName;
			Info.PhysMatMultiplier = Zone.PhysMatMultiplier;
			Info.DataTableMultiplier = Zone.DataTableMultiplier;
			Info.AppliedMode = Zone.AppliedMode;
			Info.Damage = FinalDamage;
			Info.HealthAfter = HealthAfter;
			Info.MaxHealth = MaxHealth;
			Attacker->ClientDrawWeaponHitDebug(Info);
		}
	}
}

// ---------------------------------------------------------------------------
// 디버그 시각화 (로컬 클라이언트)
// ---------------------------------------------------------------------------

FColor UDSWeaponTraceComponent::ColorForMultiplier(float Multiplier)
{
	if (Multiplier >= 1.5f) return DSDebug::Head;
	if (Multiplier >= 0.95f) return DSDebug::Torso;
	if (Multiplier >= 0.7f) return DSDebug::Limb;
	return DSDebug::Extremity;
}

void UDSWeaponTraceComponent::DrawBodyShapes(const USkeletalMeshComponent* Mesh, const UBodySetup* BodySetup, const FColor& Color, float Duration, float Thickness) const
{
	if (!Mesh || !BodySetup)
	{
		return;
	}

	const int32 BoneIndex = Mesh->GetBoneIndex(BodySetup->BoneName);
	if (BoneIndex == INDEX_NONE)
	{
		return;
	}

	UWorld* World = GetWorld();
	const FTransform BoneTM = Mesh->GetBoneTransform(BoneIndex);
	const bool bPersistent = false;
	const float LifeTime = Duration > 0.0f ? Duration : -1.0f;

	for (const FKSphylElem& Elem : BodySetup->AggGeom.SphylElems)
	{
		const FTransform ElemTM = Elem.GetTransform() * BoneTM;
		DrawDebugCapsule(World, ElemTM.GetLocation(), Elem.Length * 0.5f + Elem.Radius, Elem.Radius, ElemTM.GetRotation(), Color, bPersistent, LifeTime, 0, Thickness);
	}

	for (const FKSphereElem& Elem : BodySetup->AggGeom.SphereElems)
	{
		DrawDebugSphere(World, BoneTM.TransformPosition(Elem.Center), Elem.Radius, 12, Color, bPersistent, LifeTime, 0, Thickness);
	}

	for (const FKBoxElem& Elem : BodySetup->AggGeom.BoxElems)
	{
		const FTransform ElemTM = Elem.GetTransform() * BoneTM;
		DrawDebugBox(World, ElemTM.GetLocation(), FVector(Elem.X, Elem.Y, Elem.Z) * 0.5f, ElemTM.GetRotation(), Color, bPersistent, LifeTime, 0, Thickness);
	}
}

void UDSWeaponTraceComponent::DrawHitZones() const
{
	UWorld* World = GetWorld();
	const AActor* Owner = GetOwner();
	if (!World || !Owner)
	{
		return;
	}

	const int32 ShowMode = CVarDSShowHitZones.GetValueOnGameThread();
	const float MaxDistSq = FMath::Square(HitZoneDrawDistance);

	// 적(ACombatEnemy) + 플레이어(ACombatCharacter, 자신 포함) 모두 표시
	for (TActorIterator<ACharacter> It(World); It; ++It)
	{
		ACharacter* Character = *It;
		if (!Character || FVector::DistSquared(Character->GetActorLocation(), Owner->GetActorLocation()) > MaxDistSq)
		{
			continue;
		}

		const ACombatEnemy* Enemy = Cast<ACombatEnemy>(Character);
		const bool bIsPlayer = Character->IsA<ACombatCharacter>();
		if (!Enemy && !bIsPlayer)
		{
			continue;
		}

		const USkeletalMeshComponent* Mesh = Character->GetMesh();
		if (!Mesh)
		{
			continue;
		}

		// 사망(전신 래그돌) 상태는 제외
		if ((Enemy && Enemy->CurrentHP <= 0.0f) || (bIsPlayer && Mesh->IsSimulatingPhysics()))
		{
			continue;
		}

		for (const FBodyInstance* Body : Mesh->Bodies)
		{
			const UBodySetup* BodySetup = Body ? Body->GetBodySetup() : nullptr;
			if (!BodySetup)
			{
				continue;
			}

			const FDSHitZoneResult Zone = EvaluateBone(Mesh, BodySetup->BoneName, BodySetup->PhysMaterial);
			const bool bMismatch = !FMath::IsNearlyEqual(Zone.PhysMatMultiplier, Zone.DataTableMultiplier);
			const FColor Color = bMismatch ? DSDebug::Mismatch : ColorForMultiplier(Zone.AppliedMultiplier);

			DrawBodyShapes(Mesh, BodySetup, Color, 0.0f, bMismatch ? 2.0f : 0.5f);

			if (ShowMode >= 2)
			{
				const FString Label = bMismatch
					? FString::Printf(TEXT("%s PM x%.2f / DT x%.2f"), *BodySetup->BoneName.ToString(), Zone.PhysMatMultiplier, Zone.DataTableMultiplier)
					: FString::Printf(TEXT("x%.2f"), Zone.AppliedMultiplier);
				DrawDebugString(World, Mesh->GetBoneLocation(BodySetup->BoneName), Label, nullptr, Color, 0.0f, false, 0.8f);
			}
		}
	}

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(static_cast<uint64>(reinterpret_cast<UPTRINT>(this)), 0.0f, FColor::White,
			FString::Printf(TEXT("[ds.ShowHitZones] Enemies + Players  Mode=%s (ds.HitZoneMode)  RED x2.0 Head | YELLOW x1.0 Torso | GREEN x0.75 Limb | BLUE x0.5 Extremity | MAGENTA = PhysMat != DataTable"),
				DSDebug::ModeName(GetEffectiveMode())));
	}
}

void UDSWeaponTraceComponent::DrawHitDebug(const FDSHitDebugInfo& Info)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const bool bMismatch = !FMath::IsNearlyEqual(Info.PhysMatMultiplier, Info.DataTableMultiplier);
	const float Applied = Info.AppliedMode == EDSHitZoneMode::PhysicalMaterial ? Info.PhysMatMultiplier : Info.DataTableMultiplier;
	const FColor ZoneColor = ColorForMultiplier(Applied);

	// 맞은 Physics Asset 바디를 흰색으로 강조
	if (const ACombatEnemy* Enemy = Cast<ACombatEnemy>(Info.Target))
	{
		if (const USkeletalMeshComponent* Mesh = Enemy->GetMesh())
		{
			if (const FBodyInstance* Body = Mesh->GetBodyInstance(Info.Bone))
			{
				DrawBodyShapes(Mesh, Body->GetBodySetup(), DSDebug::HitBody, 2.0f, 3.0f);
			}
		}
	}

	DrawDebugSphere(World, Info.ImpactPoint, 6.0f, 12, ZoneColor, false, 2.0f, 0, 2.0f);

	const FString Label = FString::Printf(TEXT("%s  PM x%.2f | DT x%.2f  [%s]  -%.2f  HP %.2f/%.0f"),
		*Info.Bone.ToString(), Info.PhysMatMultiplier, Info.DataTableMultiplier,
		DSDebug::ModeName(Info.AppliedMode), Info.Damage, Info.HealthAfter, Info.MaxHealth);

	DrawDebugString(World, FVector(Info.ImpactPoint) + FVector(0, 0, 25), Label, nullptr, bMismatch ? DSDebug::Mismatch : ZoneColor, 2.0f, true, 1.1f);

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 5.0f, bMismatch ? DSDebug::Mismatch : ZoneColor,
			FString::Printf(TEXT("[Hit] %s %s"), *GetNameSafe(Info.Target), *Label));
	}
}

void UDSWeaponTraceComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (CVarDSShowHitZones.GetValueOnGameThread() > 0 && IsLocalViewer())
	{
		DrawHitZones();
	}
}
