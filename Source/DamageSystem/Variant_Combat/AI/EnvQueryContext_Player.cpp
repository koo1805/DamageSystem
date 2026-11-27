// Copyright Epic Games, Inc. All Rights Reserved.


#include "EnvQueryContext_Player.h"
#include "Kismet/GameplayStatics.h"
#include "EnvironmentQuery/EnvQueryTypes.h"
#include "EnvironmentQuery/Items/EnvQueryItemType_Actor.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"

void UEnvQueryContext_Player::ProvideContext(FEnvQueryInstance& QueryInstance, FEnvQueryContextData& ContextData) const
{
	// 쿼리를 실행한 AI에 가장 가까운 플레이어 Pawn을 컨텍스트로 사용
	// (데디케이트 서버/멀티플레이에서도 동작하도록 전체 PlayerController 순회, Pawn이 없으면 빈 컨텍스트)
	const AActor* Querier = Cast<AActor>(QueryInstance.Owner.Get());
	UWorld* World = Querier ? Querier->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}

	AActor* ClosestPawn = nullptr;
	float ClosestDistSq = TNumericLimits<float>::Max();

	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		APawn* Pawn = PC ? PC->GetPawn() : nullptr;
		if (!Pawn)
		{
			continue;
		}

		const float DistSq = FVector::DistSquared(Pawn->GetActorLocation(), Querier->GetActorLocation());
		if (DistSq < ClosestDistSq)
		{
			ClosestDistSq = DistSq;
			ClosestPawn = Pawn;
		}
	}

	if (ClosestPawn)
	{
		// add the actor data to the context
		UEnvQueryItemType_Actor::SetContextHelper(ContextData, ClosestPawn);
	}
}
