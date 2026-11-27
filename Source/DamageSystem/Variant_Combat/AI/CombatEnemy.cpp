// Copyright Epic Games, Inc. All Rights Reserved.


#include "CombatEnemy.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "CombatAIController.h"
#include "Components/WidgetComponent.h"
#include "Engine/DamageEvents.h"
#include "CombatLifeBar.h"
#include "TimerManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "AbilitySystemComponent.h"
#include "DSAttributeSet.h"
#include "DSGameplayTags.h"
#include "DSHitZoneTypes.h"

ACombatEnemy::ACombatEnemy()
{
	PrimaryActorTick.bCanEverTick = true;

	// bind the attack montage ended delegate
	OnAttackMontageEnded.BindUObject(this, &ACombatEnemy::AttackMontageEnded);

	// set the AI Controller class by default
	AIControllerClass = ACombatAIController::StaticClass();

	// use an AI Controller regardless of whether we're placed or spawned
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	// ignore the controller's yaw rotation
	bUseControllerRotationYaw = false;

	// create the life bar
	LifeBar = CreateDefaultSubobject<UWidgetComponent>(TEXT("LifeBar"));
	LifeBar->SetupAttachment(RootComponent);

	// set the collision capsule size
	GetCapsuleComponent()->SetCapsuleSize(35.0f, 90.0f);

	// set the character movement properties
	GetCharacterMovement()->bUseControllerDesiredRotation = true;

	// reset HP to maximum
	CurrentHP = MaxHP;

	// GAS
	AbilitySystemComponent = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystem"));
	AbilitySystemComponent->SetIsReplicated(true);
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Minimal);

	AttributeSet = CreateDefaultSubobject<UDSAttributeSet>(TEXT("AttributeSet"));
}

void ACombatEnemy::DoAIComboAttack()
{
	// ignore if we're already playing an attack animation
	if (bIsAttacking)
	{
		return;
	}

	// raise the attacking flag
	bIsAttacking = true;

	// choose how many times we're going to attack
	TargetComboCount = FMath::RandRange(1, ComboSectionNames.Num() - 1);

	// reset the attack counter
	CurrentComboAttack = 0;

	// play the attack montage
	if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
	{
		const float MontageLength = AnimInstance->Montage_Play(ComboAttackMontage, 1.0f, EMontagePlayReturnType::MontageLength, 0.0f, true);

		// subscribe to montage completed and interrupted events
		if (MontageLength > 0.0f)
		{
			// set the end delegate for the montage
			AnimInstance->Montage_SetEndDelegate(OnAttackMontageEnded, ComboAttackMontage);

			// 클라이언트에도 같은 몽타주 재생
			MulticastPlayMontage(ComboAttackMontage);
		}
	}
}

void ACombatEnemy::DoAIChargedAttack()
{
	// ignore if we're already playing an attack animation
	if (bIsAttacking)
	{
		return;
	}

	// raise the attacking flag
	bIsAttacking = true;

	// choose how many loops are we going to charge for
	TargetChargeLoops = FMath::RandRange(MinChargeLoops, MaxChargeLoops);

	// reset the charge loop counter
	CurrentChargeLoop = 0;

	// play the attack montage
	if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
	{
		const float MontageLength = AnimInstance->Montage_Play(ChargedAttackMontage, 1.0f, EMontagePlayReturnType::MontageLength, 0.0f, true);

		// subscribe to montage completed and interrupted events
		if (MontageLength > 0.0f)
		{
			// set the end delegate for the montage
			AnimInstance->Montage_SetEndDelegate(OnAttackMontageEnded, ChargedAttackMontage);

			// 클라이언트에도 같은 몽타주 재생
			MulticastPlayMontage(ChargedAttackMontage);
		}
	}
}

void ACombatEnemy::AttackMontageEnded(UAnimMontage* Montage, bool bInterrupted)
{
	// reset the attacking flag
	bIsAttacking = false;

	// call the attack completed delegate so the StateTree can continue execution
	OnAttackCompleted.ExecuteIfBound();
}

const FVector& ACombatEnemy::GetLastDangerLocation() const
{
	return LastDangerLocation;
}

float ACombatEnemy::GetLastDangerTime() const
{
	return LastDangerTime;
}

void ACombatEnemy::DoAttackTrace(FName DamageSourceBone)
{
	// 판정은 서버에서만 (클라이언트도 몽타주 노티파이가 발생하므로)
	if (!HasAuthority())
	{
		return;
	}

	// sweep for objects in front of the character to be hit by the attack
	TArray<FHitResult> OutHits;

	// start at the provided socket location, sweep forward
	const FVector TraceStart = GetMesh()->GetSocketLocation(DamageSourceBone);
	const FVector TraceEnd = TraceStart + (GetActorForwardVector() * MeleeTraceDistance);

	// enemies only affect Pawn collision objects; they don't knock back boxes
	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_Pawn);

	// use a sphere shape for the sweep
	FCollisionShape CollisionShape;
	CollisionShape.SetSphere(MeleeTraceRadius);

	// ignore self
	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(this);

	if (GetWorld()->SweepMultiByObjectType(OutHits, TraceStart, TraceEnd, FQuat::Identity, ObjectParams, CollisionShape, QueryParams))
	{
		// iterate over each object hit
		for (const FHitResult& CurrentHit : OutHits)
		{
			/** does the actor have the player tag? */
			if (CurrentHit.GetActor()->ActorHasTag(FName("Player")))
			{
				// check if the actor is damageable
				ICombatDamageable* Damageable = Cast<ICombatDamageable>(CurrentHit.GetActor());

				if (Damageable)
				{
					// knock upwards and away from the impact normal
					const FVector Impulse = (CurrentHit.ImpactNormal * -MeleeKnockbackImpulse) + (FVector::UpVector * MeleeLaunchImpulse);

					// pass the damage event to the actor
					Damageable->ApplyDamage(MeleeDamage, this, CurrentHit.ImpactPoint, Impulse);

				}
			}
		}
	}
}

void ACombatEnemy::CheckCombo()
{
	// 콤보 진행 결정은 서버에서만, 결과는 Multicast로 동기화
	if (!HasAuthority())
	{
		return;
	}

	// increase the combo counter
	++CurrentComboAttack;

	// do we still have attacks to play in this string?
	if (CurrentComboAttack < TargetComboCount)
	{
		// jump to the next attack section
		if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
		{
			AnimInstance->Montage_JumpToSection(ComboSectionNames[CurrentComboAttack], ComboAttackMontage);
		}

		MulticastJumpToSection(ComboAttackMontage, ComboSectionNames[CurrentComboAttack]);
	}
}

void ACombatEnemy::CheckChargedAttack()
{
	// 차지 루프 결정은 서버에서만, 결과는 Multicast로 동기화
	if (!HasAuthority())
	{
		return;
	}

	// increase the charge loop counter
	++CurrentChargeLoop;

	// jump to either the loop or attack section of the montage depending on whether we hit the loop target
	if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
	{
		AnimInstance->Montage_JumpToSection(CurrentChargeLoop >= TargetChargeLoops ? ChargeAttackSection : ChargeLoopSection, ChargedAttackMontage);
	}

	MulticastJumpToSection(ChargedAttackMontage, CurrentChargeLoop >= TargetChargeLoops ? ChargeAttackSection : ChargeLoopSection);
}

void ACombatEnemy::ApplyDamage(float Damage, AActor* DamageCauser, const FVector& DamageLocation, const FVector& DamageImpulse)
{
	
	// pass the damage event to the actor
	FDamageEvent DamageEvent;
	const float ActualDamage = TakeDamage(Damage, DamageEvent, nullptr, DamageCauser);

	// only process knockback and effects if we received nonzero damage
	if (ActualDamage > 0.0f)
	{
		// apply the knockback impulse
		GetCharacterMovement()->AddImpulse(DamageImpulse, true);

		// is the character ragdolling?
		if (GetMesh()->IsSimulatingPhysics())
		{
			// apply an impulse to the ragdoll
			GetMesh()->AddImpulseAtLocation(DamageImpulse * GetMesh()->GetMass(), DamageLocation);
		}

		// stop the attack montages to interrupt the attack
		if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
		{
			AnimInstance->Montage_Stop(0.1f, ComboAttackMontage);
			AnimInstance->Montage_Stop(0.1f, ChargedAttackMontage);
		}
		MulticastStopAttackMontages(0.1f);

		// pass control to BP to play effects, etc.
		ReceivedDamage(ActualDamage, DamageLocation, DamageImpulse.GetSafeNormal());
	}
}

void ACombatEnemy::HandleDeath()
{
	if (bIsDead)
	{
		return;
	}

	// 서버: 사망 상태 태그
	if (AbilitySystemComponent)
	{
		AbilitySystemComponent->AddLooseGameplayTag(DSTags::State_Dead);
	}

	// 모든 머신에서 사망 연출
	MulticastDeath();

	// call the died delegate to notify any subscribers
	OnEnemyDied.Broadcast();

	// set up the death timer
	GetWorld()->GetTimerManager().SetTimer(DeathTimer, this, &ACombatEnemy::RemoveFromLevel, DeathRemovalTime);
}

void ACombatEnemy::MulticastDeath_Implementation()
{
	bIsDead = true;

	// hide the life bar
	LifeBar->SetHiddenInGame(true);

	// disable the collision capsule to avoid being hit again while dead
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// 시체는 더 이상 무기 판정을 받지 않음
	GetMesh()->SetCollisionResponseToChannel(ECC_DSMeleeTrace, ECR_Ignore);

	// disable character movement
	GetCharacterMovement()->DisableMovement();

	// enable full ragdoll physics
	GetMesh()->SetSimulatePhysics(true);
}

void ACombatEnemy::OnGASDamageApplied(float Damage, float NewHealth, const FGameplayEffectContextHandle& Context)
{
	CurrentHP = NewHealth;

	const FHitResult* Hit = Context.GetHitResult();
	const FVector ImpactPoint = Hit ? FVector(Hit->ImpactPoint) : GetActorLocation();
	const FName HitBone = Hit ? Hit->BoneName : NAME_None;

	FVector Direction = FVector::ForwardVector;
	if (const AActor* DamageInstigator = Context.GetInstigator())
	{
		Direction = (GetActorLocation() - DamageInstigator->GetActorLocation()).GetSafeNormal2D();
	}

	// 공격 중이면 끊기 (적 몽타주는 서버에서 재생)
	if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
	{
		AnimInstance->Montage_Stop(0.1f, ComboAttackMontage);
		AnimInstance->Montage_Stop(0.1f, ChargedAttackMontage);
	}
	MulticastStopAttackMontages(0.1f);

	if (NewHealth <= 0.0f)
	{
		HandleDeath();
	}
	else
	{
		MulticastHitReact(Damage, ImpactPoint, Direction, HitBone);
	}
}

void ACombatEnemy::MulticastHitReact_Implementation(float Damage, FVector_NetQuantize ImpactPoint, FVector_NetQuantizeNormal Direction, FName HitBone)
{
	if (bIsDead)
	{
		return;
	}

	// enable partial ragdoll physics, but keep the pelvis vertical (템플릿과 동일)
	GetMesh()->SetPhysicsBlendWeight(0.5f);
	GetMesh()->SetBodySimulatePhysics(PelvisBoneName, false);

	// pass control to BP to play effects, etc.
	ReceivedDamage(Damage, ImpactPoint, Direction);
}

void ACombatEnemy::MulticastPlayMontage_Implementation(UAnimMontage* Montage)
{
	// 서버는 이미 재생 중
	if (HasAuthority() || !Montage)
	{
		return;
	}

	if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
	{
		AnimInstance->Montage_Play(Montage, 1.0f, EMontagePlayReturnType::MontageLength, 0.0f, true);
	}
}

void ACombatEnemy::MulticastJumpToSection_Implementation(UAnimMontage* Montage, FName Section)
{
	if (HasAuthority() || !Montage)
	{
		return;
	}

	if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
	{
		AnimInstance->Montage_JumpToSection(Section, Montage);
	}
}

void ACombatEnemy::MulticastStopAttackMontages_Implementation(float BlendOutTime)
{
	if (HasAuthority())
	{
		return;
	}

	if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
	{
		AnimInstance->Montage_Stop(BlendOutTime, ComboAttackMontage);
		AnimInstance->Montage_Stop(BlendOutTime, ChargedAttackMontage);
	}
}

void ACombatEnemy::ApplyKnockback(const FVector& Impulse)
{
	if (!bIsDead)
	{
		GetCharacterMovement()->AddImpulse(Impulse, true);
	}
}

void ACombatEnemy::OnHealthAttributeChanged(const FOnAttributeChangeData& Data)
{
	CurrentHP = Data.NewValue;

	if (LifeBarWidget && MaxHP > 0.0f)
	{
		LifeBarWidget->SetLifePercentage(FMath::Clamp(Data.NewValue / MaxHP, 0.0f, 1.0f));
	}
}

void ACombatEnemy::ApplyHealing(float Healing, AActor* Healer)
{
	// stub
}

void ACombatEnemy::NotifyDanger(const FVector& DangerLocation, AActor* DangerSource)
{
	// ensure we're being attacked by the player
	if (DangerSource && DangerSource->ActorHasTag(FName("Player")))
	{
		// save the danger location and game time
		LastDangerLocation = DangerLocation;
		LastDangerTime = GetWorld()->GetTimeSeconds();
	}
}

void ACombatEnemy::RemoveFromLevel()
{
	// destroy this actor
	Destroy();
}

float ACombatEnemy::TakeDamage(float Damage, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	// only process damage if the character is still alive
	if (CurrentHP <= 0.0f)
	{
		return 0.0f;
	}

	// reduce the current HP
	CurrentHP -= Damage;

	// 기존(비 GAS) 데미지 경로도 GAS Health와 동기화
	if (HasAuthority() && AbilitySystemComponent)
	{
		AbilitySystemComponent->SetNumericAttributeBase(UDSAttributeSet::GetHealthAttribute(), FMath::Max(CurrentHP, 0.0f));
	}

	// have we run out of HP?
	if (CurrentHP <= 0.0f)
	{
		// die
		HandleDeath();
	}
	else
	{
		// update the life bar
		LifeBarWidget->SetLifePercentage(CurrentHP / MaxHP);

		// enable partial ragdoll physics, but keep the pelvis vertical
		GetMesh()->SetPhysicsBlendWeight(0.5f);
		GetMesh()->SetBodySimulatePhysics(PelvisBoneName, false);
	}

	// return the received damage amount
	return Damage;
}

void ACombatEnemy::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);

	// is the character still alive?
	if (CurrentHP >= 0.0f)
	{
		// disable ragdoll physics
		GetMesh()->SetPhysicsBlendWeight(0.0f);
	}

	// call the landed Delegate for StateTree
	OnEnemyLanded.ExecuteIfBound();
}

void ACombatEnemy::BeginPlay()
{
	// reset HP to maximum
	CurrentHP = MaxHP;

	// we top the HP before BeginPlay so StateTree picks it up at the right value
	Super::BeginPlay();

	// get the life bar widget from the widget comp
	LifeBarWidget = Cast<UCombatLifeBar>(LifeBar->GetUserWidgetObject());
	check(LifeBarWidget);

	// fill the life bar
	LifeBarWidget->SetLifePercentage(1.0f);

	// GAS 초기화
	if (AbilitySystemComponent)
	{
		AbilitySystemComponent->InitAbilityActorInfo(this, this);

		if (HasAuthority())
		{
			AbilitySystemComponent->SetNumericAttributeBase(UDSAttributeSet::GetMaxHealthAttribute(), MaxHP);
			AbilitySystemComponent->SetNumericAttributeBase(UDSAttributeSet::GetHealthAttribute(), MaxHP);
		}

		AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(UDSAttributeSet::GetHealthAttribute())
			.AddUObject(this, &ACombatEnemy::OnHealthAttributeChanged);
	}

	// 무기 판정: 캡슐은 무시, Physics Asset 바디(메시)만 Block
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_DSMeleeTrace, ECR_Ignore);
	if (GetMesh()->GetCollisionEnabled() == ECollisionEnabled::NoCollision)
	{
		GetMesh()->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	}
	GetMesh()->SetCollisionResponseToChannel(ECC_DSMeleeTrace, ECR_Block);

	// 데디케이트 서버에서도 Physics Asset 바디가 애니메이션을 따라가도록
	if (HasAuthority())
	{
		GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	}
}

void ACombatEnemy::EndPlay(EEndPlayReason::Type EndPlayReason)
{
	Super::EndPlay(EndPlayReason);

	// clear the death timer
	GetWorld()->GetTimerManager().ClearTimer(DeathTimer);
}
