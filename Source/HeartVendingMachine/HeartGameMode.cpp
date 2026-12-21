#include "HeartGameMode.h"
#include "HeartBalanceConfig.h"

AHeartGameMode::AHeartGameMode()
{
	// GameModeBase는 기본적으로 Tick이 꺼져 있으므로 반드시 활성화
	PrimaryActorTick.bCanEverTick = true;
}

void AHeartGameMode::BeginPlay()
{
	Super::BeginPlay();

	if (!BalanceConfig)
	{
		UE_LOG(LogTemp, Error, TEXT("[HeartGameMode] BalanceConfig가 할당되지 않았습니다! BP_HeartGameMode에서 DA_HeartBalance를 지정하세요."));
		return;
	}

	StartRound(1);
}

void AHeartGameMode::StartRound(int32 RoundNumber)
{
	if (!BalanceConfig)
	{
		return;
	}

	// 런타임 상태 초기화
	RuntimeState = FHeartRuntimeState();
	RuntimeState.CurrentRound = FMath::Max(1, RoundNumber);
	RuntimeState.RemainingTime = BalanceConfig->RoundDuration;
	RuntimeState.CurrentBalance = 0.0f;
	RuntimeState.CurrentMargin = 100.0f;
	RuntimeState.TimeSinceLastInput = 0.0f;
	RuntimeState.bIsOverloaded = false;
	RuntimeState.OverloadRemainingTime = 0.0f;

	// 라운드 로그 초기화
	CurrentRoundLog = FHeartRoundLog();
	CurrentRoundLog.RoundIndex = RuntimeState.CurrentRound;
	CurrentRoundLog.MinMarginReached = 100.0f;

	// 라운드마다 드리프트 방향을 좌(-1) 또는 우(+1)로 랜덤 설정
	CurrentDriftDirection = FMath::RandBool() ? 1.0f : -1.0f;

	ItemCooldownMap.Empty();
	bIsRoundActive = true;

	UpdateVisualRatios();
	OnStateUpdated.Broadcast(RuntimeState);
}

void AHeartGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bIsRoundActive || !BalanceConfig)
	{
		return;
	}

	// 1. 개별 버튼 쿨타임 갱신
	UpdateCooldowns(DeltaSeconds);

	// 2. 라운드 타이머 차감
	RuntimeState.RemainingTime = FMath::Max(0.0f, RuntimeState.RemainingTime - DeltaSeconds);

	// 3. 자연 드리프트 적용
	const float DriftSpeed = BalanceConfig->BaseDriftSpeed
		+ (RuntimeState.CurrentRound - 1) * BalanceConfig->DriftEscalationPerRound;
	RuntimeState.CurrentBalance = FMath::Clamp(
		RuntimeState.CurrentBalance + (CurrentDriftDirection * DriftSpeed * DeltaSeconds),
		-100.0f,
		100.0f
	);

	// 4. 과부하 타이머 또는 여백 자연 회복 처리
	if (RuntimeState.bIsOverloaded)
	{
		RuntimeState.OverloadRemainingTime -= DeltaSeconds;
		if (RuntimeState.OverloadRemainingTime <= 0.0f)
		{
			RuntimeState.bIsOverloaded = false;
			RuntimeState.OverloadRemainingTime = 0.0f;
			// 해제 직후 재과부하 방지를 위해 최소 여유분 복구
			RuntimeState.CurrentMargin = FMath::Max(RuntimeState.CurrentMargin, 50.0f);
			RuntimeState.TimeSinceLastInput = 0.0f;
		}
	}
	else
	{
		RuntimeState.TimeSinceLastInput += DeltaSeconds;
		if (RuntimeState.TimeSinceLastInput >= BalanceConfig->MarginRecoveryDelay)
		{
			RuntimeState.CurrentMargin = FMath::Clamp(
				RuntimeState.CurrentMargin + (BalanceConfig->MarginRecoveryRate * DeltaSeconds),
				0.0f,
				100.0f
			);
		}
	}

	// 5. 안전 구간 체류 시간 집계 및 연출용 정규화 값 갱신
	if (FMath::Abs(RuntimeState.CurrentBalance) <= BalanceConfig->SafeZoneHalfWidth)
	{
		CurrentRoundLog.TimeInSafeZone += DeltaSeconds;
	}
	UpdateVisualRatios();

	// 6. 상태 방송
	OnStateUpdated.Broadcast(RuntimeState);

	// 7. 종료 조건 판정
	if (BalanceConfig->bInstantFailAtLimit && FMath::Abs(RuntimeState.CurrentBalance) >= 100.0f)
	{
		EndRound(false);
		return;
	}

	if (RuntimeState.RemainingTime <= 0.0f)
	{
		const bool bSurvived = FMath::Abs(RuntimeState.CurrentBalance) <= BalanceConfig->SafeZoneHalfWidth;
		EndRound(bSurvived);
	}
}

bool AHeartGameMode::TryUseItem(int32 ItemIndex)
{
	if (!bIsRoundActive || !BalanceConfig)
	{
		return false;
	}

	if (!BalanceConfig->Items.IsValidIndex(ItemIndex))
	{
		return false;
	}

	// 과부하 상태에서는 모든 버튼 잠금
	if (RuntimeState.bIsOverloaded)
	{
		return false;
	}

	const FHeartItemData& Item = BalanceConfig->Items[ItemIndex];

	// 개별 버튼 쿨타임 확인
	if (const float* RemainingCD = ItemCooldownMap.Find(Item.ItemID))
	{
		if (*RemainingCD > 0.0f)
		{
			return false;
		}
	}

	// 효과 적용
	RuntimeState.CurrentBalance = FMath::Clamp(RuntimeState.CurrentBalance + Item.BalanceDelta, -100.0f, 100.0f);
	RuntimeState.CurrentMargin = FMath::Clamp(RuntimeState.CurrentMargin - Item.MarginCost, 0.0f, 100.0f);
	RuntimeState.TimeSinceLastInput = 0.0f;

	// 쿨타임 및 로그 갱신
	if (Item.Cooldown > 0.0f)
	{
		ItemCooldownMap.Add(Item.ItemID, Item.Cooldown);
	}
	CurrentRoundLog.TotalClicks++;
	CurrentRoundLog.MinMarginReached = FMath::Min(CurrentRoundLog.MinMarginReached, RuntimeState.CurrentMargin);

	// 여백 고갈 시 과부하 진입
	if (RuntimeState.CurrentMargin <= 0.0f)
	{
		RuntimeState.bIsOverloaded = true;
		RuntimeState.OverloadRemainingTime = BalanceConfig->OverloadPenaltyDuration;
		CurrentRoundLog.OverloadCount++;
		OnOverloadTriggered.Broadcast();
	}

	UpdateVisualRatios();
	OnStateUpdated.Broadcast(RuntimeState);

	// 클릭 결과로 끝단에 도달한 경우도 즉시 실패 체크
	if (BalanceConfig->bInstantFailAtLimit && FMath::Abs(RuntimeState.CurrentBalance) >= 100.0f)
	{
		EndRound(false);
	}

	return true;
}

float AHeartGameMode::GetItemRemainingCooldown(int32 ItemIndex) const
{
	if (!BalanceConfig || !BalanceConfig->Items.IsValidIndex(ItemIndex))
	{
		return 0.0f;
	}

	const FName& ItemID = BalanceConfig->Items[ItemIndex].ItemID;
	if (const float* RemainingCD = ItemCooldownMap.Find(ItemID))
	{
		return FMath::Max(0.0f, *RemainingCD);
	}

	return 0.0f;
}

void AHeartGameMode::UpdateVisualRatios()
{
	RuntimeState.NormalizedBalance = FMath::Clamp(RuntimeState.CurrentBalance / 100.0f, -1.0f, 1.0f);

	const float AbsBalance = FMath::Abs(RuntimeState.CurrentBalance);
	const float SafeWidth = BalanceConfig ? BalanceConfig->SafeZoneHalfWidth : 20.0f;

	if (AbsBalance <= SafeWidth)
	{
		RuntimeState.DangerRatio = 0.0f;
	}
	else
	{
		const float DangerSpan = FMath::Max(1.0f, 100.0f - SafeWidth);
		RuntimeState.DangerRatio = FMath::Clamp((AbsBalance - SafeWidth) / DangerSpan, 0.0f, 1.0f);
	}
}

void AHeartGameMode::UpdateCooldowns(float DeltaSeconds)
{
	for (auto It = ItemCooldownMap.CreateIterator(); It; ++It)
	{
		It.Value() -= DeltaSeconds;
		if (It.Value() <= 0.0f)
		{
			It.RemoveCurrent();
		}
	}
}

void AHeartGameMode::EndRound(bool bSurvived)
{
	bIsRoundActive = false;

	CurrentRoundLog.bSurvived = bSurvived;
	CurrentRoundLog.FinalBalance = RuntimeState.CurrentBalance;

	UE_LOG(LogTemp, Log, TEXT("[HeartGameMode] Round %d Ended | Survived: %s | FinalBalance: %.1f | Clicks: %d | Overloads: %d"),
		CurrentRoundLog.RoundIndex,
		bSurvived ? TEXT("YES") : TEXT("NO"),
		CurrentRoundLog.FinalBalance,
		CurrentRoundLog.TotalClicks,
		CurrentRoundLog.OverloadCount
	);

	// CSV 로거에 기록 위임
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UHeartLogSubsystem* LogSubsystem = GI->GetSubsystem<UHeartLogSubsystem>())
		{
			const FString ConfigName = BalanceConfig ? BalanceConfig->GetName() : TEXT("None");
			LogSubsystem->AppendRoundLog(CurrentRoundLog, ConfigName);
		}
	}

	OnRoundEnded.Broadcast(CurrentRoundLog);
}