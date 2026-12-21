#include "HeartGameMode.h"
#include "HeartLogSubsystem.h"
#include "Engine/GameInstance.h"
/// 게임 인스턴스에 로그 서브시스템을 추가하여 세션별 CSV 파일 기록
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

	if (bStartInMainMenu)
	{
		SetGamePhase(EHeartGamePhase::MainMenu);
	}
	else
	{
		StartGame();
	}
}

void AHeartGameMode::StartRound(int32 RoundNumber)
{
	if (!BalanceConfig)
	{
		return;
	}

	RuntimeState = FHeartRuntimeState();
	RuntimeState.CurrentRound = FMath::Max(1, RoundNumber);
	RuntimeState.RemainingTime = BalanceConfig->RoundDuration;
	RuntimeState.CurrentBalance = 0.0f;
	RuntimeState.CurrentMargin = 100.0f;
	RuntimeState.TimeSinceLastInput = 0.0f;
	RuntimeState.bIsOverloaded = false;
	RuntimeState.OverloadRemainingTime = 0.0f;

	CurrentRoundLog = FHeartRoundLog();
	CurrentRoundLog.RoundIndex = RuntimeState.CurrentRound;
	CurrentRoundLog.MinMarginReached = 100.0f;

	CurrentDriftDirection = FMath::RandBool() ? 1.0f : -1.0f;

	ItemCooldownMap.Empty();
	PendingActions.Empty();

	// 이상 징후 상태 초기화
	ActiveAnomalyIndex = INDEX_NONE;
	TimeUntilNextAnomaly = BalanceConfig->FirstAnomalyDelay;
	RuntimeState.AnomalyPhase = EAnomalyPhase::None;
	RuntimeState.CurrentAnomalyText = FText::GetEmpty();
	RuntimeState.AnomalyRemainingTime = 0.0f;
	RuntimeState.CurrentAnomalySound = nullptr;
	RuntimeState.PendingActionCount = 0;

	bIsRoundActive = true;

	UpdateVisualRatios();
	OnStateUpdated.Broadcast(RuntimeState);
}

void AHeartGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (CurrentPhase != EHeartGamePhase::Playing)
	{
		return;
	}

	if (!bIsRoundActive || !BalanceConfig)
	{
		return;
	}

	// 1. 쿨타임 & 지연 발동 큐 갱신
	UpdateCooldowns(DeltaSeconds);
	UpdatePendingActions(DeltaSeconds);
	if (!bIsRoundActive)
	{
		return;
	}

	// 2. 이상 징후 상태 머신 갱신 (순간 충격 포함)
	UpdateAnomaly(DeltaSeconds);
	if (!bIsRoundActive)
	{
		return;
	}

	// 3. 라운드 타이머 차감
	RuntimeState.RemainingTime = FMath::Max(0.0f, RuntimeState.RemainingTime - DeltaSeconds);

	// 4. 자연 드리프트 + 이상 징후 드리프트 오프셋 적용 (동일 방향 감쇠 & 경계 저항)
	const float BaseDrift = (BalanceConfig->BaseDriftSpeed
		+ (RuntimeState.CurrentRound - 1) * BalanceConfig->DriftEscalationPerRound)
		* CurrentDriftDirection;

	float AnomalyDriftOffset = 0.0f;
	float RecoveryMultiplier = 1.0f;

	if (RuntimeState.AnomalyPhase == EAnomalyPhase::Active
		&& BalanceConfig->Anomalies.IsValidIndex(ActiveAnomalyIndex))
	{
		const FMachineAnomalyData& ActiveAnomaly = BalanceConfig->Anomalies[ActiveAnomalyIndex];
		AnomalyDriftOffset = ActiveAnomaly.DriftVelocityOffset;
		RecoveryMultiplier = ActiveAnomaly.MarginRecoveryMultiplier;

		if ((BaseDrift * AnomalyDriftOffset > 0.0f) || (RuntimeState.CurrentBalance * AnomalyDriftOffset > 0.0f))
		{
			AnomalyDriftOffset *= AnomalySameDirDamping;
		}
	}

	float TotalDrift = BaseDrift + AnomalyDriftOffset;

	if (EdgeDampingStart < 100.0f
		&& RuntimeState.CurrentBalance * TotalDrift > 0.0f
		&& FMath::Abs(RuntimeState.CurrentBalance) > EdgeDampingStart)
	{
		const float EdgeDamping = FMath::GetMappedRangeValueClamped(
			FVector2D(EdgeDampingStart, 100.0f),
			FVector2D(1.0f, EdgeDampingMinMultiplier),
			FMath::Abs(RuntimeState.CurrentBalance)
		);
		TotalDrift *= EdgeDamping;
	}

	ApplyBalanceDelta(TotalDrift * DeltaSeconds);

	// 5. 과부하 타이머 또는 전력(여백) 자연 회복 처리
	if (RuntimeState.bIsOverloaded)
	{
		RuntimeState.OverloadRemainingTime -= DeltaSeconds;
		if (RuntimeState.OverloadRemainingTime <= 0.0f)
		{
			RuntimeState.bIsOverloaded = false;
			RuntimeState.OverloadRemainingTime = 0.0f;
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
				RuntimeState.CurrentMargin + (BalanceConfig->MarginRecoveryRate * RecoveryMultiplier * DeltaSeconds),
				0.0f,
				100.0f
			);
		}
	}

	// 6. 안전 구간 체류 시간 집계 및 상태 방송
	if (FMath::Abs(RuntimeState.CurrentBalance) <= BalanceConfig->SafeZoneHalfWidth)
	{
		CurrentRoundLog.TimeInSafeZone += DeltaSeconds;
	}
	UpdateVisualRatios();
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
	if (!bIsRoundActive || !BalanceConfig || !BalanceConfig->Items.IsValidIndex(ItemIndex))
	{
		return false;
	}

	if (RuntimeState.bIsOverloaded)
	{
		return false;
	}

	const FHeartItemData& Item = BalanceConfig->Items[ItemIndex];

	if (const float* RemainingCD = ItemCooldownMap.Find(Item.ItemID))
	{
		if (*RemainingCD > 0.0f)
		{
			return false;
		}
	}

	// 전력(여백) 소모 및 쿨타임은 클릭 즉시 적용 (이상 징후 중 양수 비용만 완화)
	float EffectiveMarginCost = Item.MarginCost;
	if (EffectiveMarginCost > 0.0f && RuntimeState.AnomalyPhase == EAnomalyPhase::Active)
	{
		EffectiveMarginCost *= AnomalyMarginCostMultiplier;
	}
	RuntimeState.CurrentMargin = FMath::Clamp(RuntimeState.CurrentMargin - EffectiveMarginCost, 0.0f, 100.0f);
	RuntimeState.TimeSinceLastInput = 0.0f;

	if (Item.Cooldown > 0.0f)
	{
		ItemCooldownMap.Add(Item.ItemID, Item.Cooldown);
	}
	CurrentRoundLog.TotalClicks++;
	CurrentRoundLog.MinMarginReached = FMath::Min(CurrentRoundLog.MinMarginReached, RuntimeState.CurrentMargin);

	// 과부하 진입 체크
	if (RuntimeState.CurrentMargin <= 0.0f)
	{
		RuntimeState.bIsOverloaded = true;
		RuntimeState.OverloadRemainingTime = BalanceConfig->OverloadPenaltyDuration;
		CurrentRoundLog.OverloadCount++;
		OnOverloadTriggered.Broadcast();
	}

	// 즉시 발동 vs 지연 발동 분기
	if (Item.ActivationDelay <= 0.0f)
	{
		ApplyBalanceDelta(Item.BalanceDelta);
	}
	else
	{
		FPendingItemAction NewAction;
		NewAction.ItemID = Item.ItemID;
		NewAction.BalanceDelta = Item.BalanceDelta;
		NewAction.RemainingDelay = Item.ActivationDelay;
		PendingActions.Add(NewAction);
		RuntimeState.PendingActionCount = PendingActions.Num();

		UE_LOG(LogTemp, Log, TEXT("[HeartGameMode] 지연 모듈 예약: %s (%.2f초 후 %.1f 적용)"),
			*Item.ItemID.ToString(), Item.ActivationDelay, Item.BalanceDelta);
	}

	UpdateVisualRatios();
	OnStateUpdated.Broadcast(RuntimeState);

	if (BalanceConfig->bInstantFailAtLimit && FMath::Abs(RuntimeState.CurrentBalance) >= 100.0f)
	{
		EndRound(false);
	}

	return true;
}

void AHeartGameMode::UpdatePendingActions(float DeltaSeconds)
{
	if (PendingActions.IsEmpty())
	{
		return;
	}

	for (int32 i = PendingActions.Num() - 1; i >= 0; --i)
	{
		PendingActions[i].RemainingDelay -= DeltaSeconds;
		if (PendingActions[i].RemainingDelay <= 0.0f)
		{
			const FPendingItemAction Executed = PendingActions[i];
			PendingActions.RemoveAtSwap(i);

			ApplyBalanceDelta(Executed.BalanceDelta);
			UE_LOG(LogTemp, Log, TEXT("[HeartGameMode] 지연 모듈 발동: %s (Delta: %.1f)"),
				*Executed.ItemID.ToString(), Executed.BalanceDelta);

			if (BalanceConfig->bInstantFailAtLimit && FMath::Abs(RuntimeState.CurrentBalance) >= 100.0f)
			{
				RuntimeState.PendingActionCount = PendingActions.Num();
				UpdateVisualRatios();
				OnStateUpdated.Broadcast(RuntimeState);
				EndRound(false);
				return;
			}
		}
	}

	RuntimeState.PendingActionCount = PendingActions.Num();
}

void AHeartGameMode::UpdateAnomaly(float DeltaSeconds)
{
	if (BalanceConfig->Anomalies.IsEmpty())
	{
		return;
	}

	switch (RuntimeState.AnomalyPhase)
	{
	case EAnomalyPhase::None:
		TimeUntilNextAnomaly -= DeltaSeconds;
		if (TimeUntilNextAnomaly <= 0.0f)
		{
			if (bPreventSameDirAnomaly)
			{
				const float DangerThreshold = FMath::Max(20.0f, BalanceConfig->SafeZoneHalfWidth);
				const float DangerSign = (FMath::Abs(RuntimeState.CurrentBalance) >= DangerThreshold)
					? FMath::Sign(RuntimeState.CurrentBalance)
					: 0.0f;

				TArray<int32> SafeCandidates;
				for (int32 i = 0; i < BalanceConfig->Anomalies.Num(); ++i)
				{
					const FMachineAnomalyData& Data = BalanceConfig->Anomalies[i];
					const float AnomalyDir = !FMath::IsNearlyZero(Data.DriftVelocityOffset)
						? FMath::Sign(Data.DriftVelocityOffset)
						: FMath::Sign(Data.InstantBalanceImpulse);

					if (FMath::IsNearlyZero(DangerSign) || (AnomalyDir * DangerSign <= 0.0f))
					{
						SafeCandidates.Add(i);
					}
				}

				ActiveAnomalyIndex = (SafeCandidates.Num() > 0)
					? SafeCandidates[FMath::RandRange(0, SafeCandidates.Num() - 1)]
					: FMath::RandRange(0, BalanceConfig->Anomalies.Num() - 1);
			}
			else
			{
				ActiveAnomalyIndex = FMath::RandRange(0, BalanceConfig->Anomalies.Num() - 1);
			}

			const FMachineAnomalyData& NextAnomaly = BalanceConfig->Anomalies[ActiveAnomalyIndex];

			RuntimeState.AnomalyPhase = EAnomalyPhase::Warning;
			RuntimeState.CurrentAnomalyText = NextAnomaly.WarningText;
			RuntimeState.AnomalyRemainingTime = NextAnomaly.WarningDuration;
			RuntimeState.CurrentAnomalySound = NextAnomaly.WarningSound;

			UE_LOG(LogTemp, Warning, TEXT("[Anomaly] WARNING: %s (%.1f초 후 발동)"),
				*NextAnomaly.AnomalyID.ToString(), NextAnomaly.WarningDuration);
		}
		break;

	case EAnomalyPhase::Warning:
		RuntimeState.AnomalyRemainingTime -= DeltaSeconds;
		if (RuntimeState.AnomalyRemainingTime <= 0.0f)
		{
			const FMachineAnomalyData& CurrentAnomaly = BalanceConfig->Anomalies[ActiveAnomalyIndex];

			RuntimeState.AnomalyPhase = EAnomalyPhase::Active;
			RuntimeState.AnomalyRemainingTime = CurrentAnomaly.ActiveDuration;
			RuntimeState.CurrentAnomalySound = CurrentAnomaly.ActiveSound;

			// 발동 순간 충격량 적용 (이미 같은 방향으로 쏠려 있으면 감쇠)
			if (!FMath::IsNearlyZero(CurrentAnomaly.InstantBalanceImpulse))
			{
				float EffectiveImpulse = CurrentAnomaly.InstantBalanceImpulse;
				if (RuntimeState.CurrentBalance * EffectiveImpulse > 0.0f)
				{
					EffectiveImpulse *= AnomalySameDirDamping;
				}
				ApplyBalanceDelta(EffectiveImpulse);
			}

			UE_LOG(LogTemp, Warning, TEXT("[Anomaly] ACTIVE: %s (지속: %.1f초, 충격: %.1f, 드리프트: %.1f)"),
				*CurrentAnomaly.AnomalyID.ToString(),
				CurrentAnomaly.ActiveDuration,
				CurrentAnomaly.InstantBalanceImpulse,
				CurrentAnomaly.DriftVelocityOffset);

			if (BalanceConfig->bInstantFailAtLimit && FMath::Abs(RuntimeState.CurrentBalance) >= 100.0f)
			{
				UpdateVisualRatios();
				OnStateUpdated.Broadcast(RuntimeState);
				EndRound(false);
				return;
			}
		}
		break;

	case EAnomalyPhase::Active:
		RuntimeState.AnomalyRemainingTime -= DeltaSeconds;
		if (RuntimeState.AnomalyRemainingTime <= 0.0f)
		{
			UE_LOG(LogTemp, Log, TEXT("[Anomaly] RESOLVED: 정상 복귀"));

			ActiveAnomalyIndex = INDEX_NONE;
			RuntimeState.AnomalyPhase = EAnomalyPhase::None;
			RuntimeState.CurrentAnomalyText = FText::GetEmpty();
			RuntimeState.AnomalyRemainingTime = 0.0f;
			RuntimeState.CurrentAnomalySound = nullptr;

			const float MinInterval = FMath::Min(BalanceConfig->AnomalyIntervalMin, BalanceConfig->AnomalyIntervalMax);
			const float MaxInterval = FMath::Max(BalanceConfig->AnomalyIntervalMin, BalanceConfig->AnomalyIntervalMax);
			TimeUntilNextAnomaly = FMath::FRandRange(MinInterval, MaxInterval);
		}
		break;
	}
}

void AHeartGameMode::ApplyBalanceDelta(float Delta)
{
	RuntimeState.CurrentBalance = FMath::Clamp(RuntimeState.CurrentBalance + Delta, -100.0f, 100.0f);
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
	bLastRoundSurvived = bSurvived;
	SetGamePhase(EHeartGamePhase::StageOutro);
}

void AHeartGameMode::StartGame()
{
	CurrentStageIndex = 1;
	bLastRoundSurvived = false;
	SetGamePhase(EHeartGamePhase::StageIntro);
}

void AHeartGameMode::BeginStagePlay()
{
	if (CurrentPhase != EHeartGamePhase::StageIntro && CurrentPhase != EHeartGamePhase::StageOutro)
	{
		return;
	}

	SetGamePhase(EHeartGamePhase::Playing);
	StartRound(CurrentStageIndex); // 기존 라운드 시작 함수명과 다르면 맞춰서 호출
}

void AHeartGameMode::ProceedAfterOutro()
{
	if (CurrentPhase != EHeartGamePhase::StageOutro)
	{
		return;
	}

	if (bLastRoundSurvived)
	{
		if (CurrentStageIndex >= MaxStages)
		{
			SetGamePhase(EHeartGamePhase::Ending);
		}
		else
		{
			CurrentStageIndex++;
			SetGamePhase(EHeartGamePhase::StageIntro);
		}
	}
	else
	{
		// 실패 시에는 입장 연출 생략하고 바로 재도전
		BeginStagePlay();
	}
}

bool AHeartGameMode::GetStageData(int32 StageIndex, FHeartStageData& OutStageData) const
{
	if (StageDataTable)
	{
		TArray<FHeartStageData*> AllRows;
		StageDataTable->GetAllRows<FHeartStageData>(TEXT("HeartGameMode::GetStageData"), AllRows);

		for (const FHeartStageData* Row : AllRows)
		{
			if (Row && Row->StageIndex == StageIndex)
			{
				OutStageData = *Row;
				return true;
			}
		}
	}

	// DataTable 미할당 또는 행 누락 시 안전한 기본값 폴백
	OutStageData = FHeartStageData();
	OutStageData.StageIndex = StageIndex;
	OutStageData.TimeLabel = FText::FromString(FString::Printf(TEXT("03:%02d AM"), StageIndex * 5));
	OutStageData.VisitorName = FText::FromString(TEXT("익명의 승객"));
	OutStageData.IntroDialogue = FText::FromString(TEXT("...음료 하나만 뽑아갈게요."));
	OutStageData.SuccessDialogue = FText::FromString(TEXT("고맙습니다."));
	OutStageData.FailDialogue = FText::FromString(TEXT("...기계가 고장 났나 보네요."));
	return false;
}

void AHeartGameMode::SetGamePhase(EHeartGamePhase NewPhase)
{
	CurrentPhase = NewPhase;

	FHeartStageData StageData;
	GetStageData(CurrentStageIndex, StageData);

	UE_LOG(LogTemp, Log, TEXT("[HeartGameMode] Phase Changed -> %d | Stage: %d | LastSurvived: %s"),
		static_cast<int32>(NewPhase),
		CurrentStageIndex,
		bLastRoundSurvived ? TEXT("YES") : TEXT("NO"));

	OnGamePhaseChanged.Broadcast(NewPhase, StageData, bLastRoundSurvived);
}