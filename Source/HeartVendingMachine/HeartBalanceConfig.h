#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "HeartTypes.h"
#include "HeartBalanceConfig.generated.h"

/** 자판기 균형 관련 설정 데이터 에셋 */
UCLASS(BlueprintType)
class HEARTVENDINGMACHINE_API UHeartBalanceConfig : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	// --- 라운드 및 판정 ---
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Balance|Rule", meta = (ClampMin = "1.0"))
	float RoundDuration = 10.0f;

	/** 중앙(0) 기준 안전 구간 반폭 (예: 20이면 -20 ~ +20) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Balance|Rule", meta = (ClampMin = "1.0", ClampMax = "90.0"))
	float SafeZoneHalfWidth = 20.0f;

	/** 10초 전이라도 ±100에 닿으면 즉시 실패할지 여부 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Balance|Rule")
	bool bInstantFailAtLimit = true;

	// --- 드리프트 (자연 쏠림) ---
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Balance|Drift", meta = (ClampMin = "0.0"))
	float BaseDriftSpeed = 12.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Balance|Drift", meta = (ClampMin = "0.0"))
	float DriftEscalationPerRound = 2.5f;

	// --- 여백 및 과부하 ---
	/** 마지막 클릭 후 여백 회복이 시작되기까지 대기 시간 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Balance|Margin", meta = (ClampMin = "0.0"))
	float MarginRecoveryDelay = 1.5f;

	/** 초당 여백 회복량 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Balance|Margin", meta = (ClampMin = "0.0"))
	float MarginRecoveryRate = 25.0f;

	/** 여백이 0이 되었을 때 조작 잠금 지속 시간 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Balance|Margin", meta = (ClampMin = "0.1"))
	float OverloadPenaltyDuration = 2.0f;

	// --- 시각 연출 ---
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Balance|Visual", meta = (ClampMin = "0.0", ClampMax = "45.0"))
	float MaxGaugeTiltAngle = 15.0f;

	// --- 자판기 아이템 목록 ---
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Balance|Items")
	TArray<FHeartItemData> Items;

	// --- 이상 징후(Anomaly) 설정 ---

	/** 라운드 시작 후 첫 이상 징후가 뜨기 전까지의 유예 시간 (초) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anomaly", meta = (ClampMin = "0.5"))
	float FirstAnomalyDelay = 2.0f;

	/** 이상 징후 종료 후 다음 예고까지의 최소 대기 시간 (초) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anomaly", meta = (ClampMin = "0.5"))
	float AnomalyIntervalMin = 3.0f;

	/** 이상 징후 종료 후 다음 예고까지의 최대 대기 시간 (초) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anomaly", meta = (ClampMin = "0.5"))
	float AnomalyIntervalMax = 5.0f;

	/** 라운드 중 랜덤으로 발생할 이상 징후 목록 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anomaly")
	TArray<FMachineAnomalyData> Anomalies;
};