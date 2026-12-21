#pragma once

#include "CoreMinimal.h"
#include "HeartTypes.generated.h"


/* 다른 로직들에 쓰일 기본 구조체 정의 파일*/
/** 자판기 버튼(아이템) 1개의 데이터 - 추후 아이템 추가 시 DataAsset 배열에만 추가 */
USTRUCT(BlueprintType)
struct FHeartItemData
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Item")
	FName ItemID = NAME_None;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Item")
	FText DisplayName;

	/** 클릭 시 균형 이동량 (+ 과각성 / - 침체) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Item")
	float BalanceDelta = 0.0f;

	/** 클릭 시 소모되는 여백 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Item", meta = (ClampMin = "0.0"))
	float MarginCost = 15.0f;

	/** 개별 버튼 쿨타임 (초) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Item", meta = (ClampMin = "0.0"))
	float Cooldown = 0.5f;
};

/** 매 틱 갱신되는 실시간 상태 (UI와 3D 배경은 이 구조체만 구독) */
USTRUCT(BlueprintType)
struct FHeartRuntimeState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Runtime")
	float CurrentBalance = 0.0f; // -100.0 ~ +100.0

	UPROPERTY(BlueprintReadOnly, Category = "Runtime")
	float CurrentMargin = 100.0f; // 0.0 ~ 100.0

	UPROPERTY(BlueprintReadOnly, Category = "Runtime")
	float RemainingTime = 10.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Runtime")
	float TimeSinceLastInput = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Runtime")
	int32 CurrentRound = 1;

	UPROPERTY(BlueprintReadOnly, Category = "Runtime")
	bool bIsOverloaded = false;

	UPROPERTY(BlueprintReadOnly, Category = "Runtime")
	float OverloadRemainingTime = 0.0f;

	/** 연출용 정규화 값 (-1.0 ~ +1.0, 바 기울기 매핑용) */
	UPROPERTY(BlueprintReadOnly, Category = "Visual")
	float NormalizedBalance = 0.0f;

	/** 연출용 위험도 (0.0: 안전 구간 내부 ~ 1.0: 끝단 도달, 비네팅/조명용) */
	UPROPERTY(BlueprintReadOnly, Category = "Visual")
	float DangerRatio = 0.0f;
};

/** 라운드 종료 시 CSV로 기록할 밸런싱 로그 */
USTRUCT(BlueprintType)
struct FHeartRoundLog
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Log")
	int32 RoundIndex = 1;

	UPROPERTY(BlueprintReadOnly, Category = "Log")
	bool bSurvived = false;

	UPROPERTY(BlueprintReadOnly, Category = "Log")
	float FinalBalance = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Log")
	float MinMarginReached = 100.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Log")
	int32 TotalClicks = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Log")
	int32 OverloadCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Log")
	float TimeInSafeZone = 0.0f;
};