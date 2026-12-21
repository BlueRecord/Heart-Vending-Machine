#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "HeartTypes.generated.h"

class USoundBase;

UENUM(BlueprintType)
enum class EHeartGamePhase : uint8
{
	MainMenu    UMETA(DisplayName = "메인 메뉴"),
	StageIntro  UMETA(DisplayName = "스테이지 도입"),
	Playing     UMETA(DisplayName = "플레이 중"),
	StageOutro  UMETA(DisplayName = "스테이지 종료"),
	Ending      UMETA(DisplayName = "엔딩")
};

USTRUCT(BlueprintType)
struct FHeartStageData : public FTableRowBase
{
	GENERATED_BODY()

	// 기존 RoundIndex (1~10)와 1:1 매핑
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stage")
	int32 StageIndex = 1;

	// 승강장 시계 표시 (예: "03:02 AM")
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stage")
	FText TimeLabel;

	// 방문객 이름/직함
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Visitor")
	FText VisitorName;

	// 스테이지별 방문객 3D 외형 (미지정 시 기본 메시 유지)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Visitor")
	TObjectPtr<USkeletalMesh> VisitorMesh = nullptr;

	// 플레이 시작 전 대사
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue", meta = (MultiLine = true))
	FText IntroDialogue;

	// 생존 시 결과 대사
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue", meta = (MultiLine = true))
	FText SuccessDialogue;

	// 실패 시 결과 대사
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue", meta = (MultiLine = true))
	FText FailDialogue;
};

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

	/** 클릭 시 소모되는 여백 (음수 입력 시 전력 회복 모듈로 활용 가능) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Item")
	float MarginCost = 15.0f;

	/** 개별 버튼 쿨타임 (초) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Item", meta = (ClampMin = "0.0"))
	float Cooldown = 0.5f;

	/** 버튼 클릭 후 효과가 적용되기까지의 시차 (초, 0이면 즉시 발동) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item", meta = (ClampMin = "0.0"))
	float ActivationDelay = 0.0f;

	/** 버튼 클릭(사용 성공) 시 재생할 효과음 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item|Audio")
	TObjectPtr<USoundBase> ClickSound = nullptr;
};

/** 이상 징후 진행 단계 (FHeartRuntimeState보다 먼저 선언되어야 함) */
UENUM(BlueprintType)
enum class EAnomalyPhase : uint8
{
	None    UMETA(DisplayName = "정상"),
	Warning UMETA(DisplayName = "예고 중"),
	Active  UMETA(DisplayName = "발동 중")
};

/** 이상 현상 데이터 */
USTRUCT(BlueprintType)
struct FMachineAnomalyData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anomaly")
	FName AnomalyID = NAME_None;

	/** HUD 경고 배너에 표시할 문구 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anomaly")
	FText WarningText;

	/** 예고 지속 시간 (초) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anomaly", meta = (ClampMin = "0.5"))
	float WarningDuration = 2.0f;

	/** 실제 이상 상태 지속 시간 (초) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anomaly", meta = (ClampMin = "0.1"))
	float ActiveDuration = 3.0f;

	/** Active 동안 자연 드리프트에 더해질 방향/속도 (-는 냉각, +는 과열) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anomaly")
	float DriftVelocityOffset = 0.0f;

	/** Warning 종료 후 Active 진입 순간 1회 가해지는 밸런스 충격량 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anomaly")
	float InstantBalanceImpulse = 0.0f;

	/** Active 동안 전력(Margin) 자연 회복 속도 배율 (1.0 = 정상, 0.5 = 절반) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anomaly", meta = (ClampMin = "0.0"))
	float MarginRecoveryMultiplier = 1.0f;

	/** 예고(Warning) 진입 시 1회 재생할 효과음 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anomaly|Audio")
	TObjectPtr<USoundBase> WarningSound = nullptr;

	/** 발동(Active) 진입 시 1회 재생할 효과음 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anomaly|Audio")
	TObjectPtr<USoundBase> ActiveSound = nullptr;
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

	/** 현재 자판기 이상 징후 단계 */
	UPROPERTY(BlueprintReadOnly, Category = "Runtime|Anomaly")
	EAnomalyPhase AnomalyPhase = EAnomalyPhase::None;

	/** 현재 예고/발동 중인 이상 징후 문구 */
	UPROPERTY(BlueprintReadOnly, Category = "Runtime|Anomaly")
	FText CurrentAnomalyText;

	/** 현재 단계(Warning 또는 Active)의 남은 시간 */
	UPROPERTY(BlueprintReadOnly, Category = "Runtime|Anomaly")
	float AnomalyRemainingTime = 0.0f;

	/** 지연 발동 대기 중인 모듈 개수 (UI 피드백용) */
	UPROPERTY(BlueprintReadOnly, Category = "Runtime")
	int32 PendingActionCount = 0;

	/** 현재 이상 징후 단계에서 재생할 효과음 (None이면 nullptr) */
	UPROPERTY(BlueprintReadOnly, Category = "Runtime|Anomaly")
	TObjectPtr<USoundBase> CurrentAnomalySound = nullptr;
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