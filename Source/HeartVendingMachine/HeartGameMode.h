#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "HeartTypes.h"
#include "HeartGameMode.generated.h"

/* 게임 전체 로직*/
class UHeartBalanceConfig;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnHeartStateUpdated, const FHeartRuntimeState&, NewState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnHeartRoundEnded, const FHeartRoundLog&, RoundLog);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnHeartOverloadTriggered);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(
	FOnGamePhaseChanged,
	EHeartGamePhase, NewPhase,
	const FHeartStageData&, StageData,
	bool, bLastRoundSurvived
);

UCLASS()
class HEARTVENDINGMACHINE_API AHeartGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AHeartGameMode();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** 라운드 시작 (UI의 재시작 / 다음 라운드 버튼에서도 호출 가능) */
	UFUNCTION(BlueprintCallable, Category = "Heart|Core")
	void StartRound(int32 RoundNumber);

	/** 자판기 버튼 클릭 처리 (Config의 Items 배열 인덱스 전달) */
	UFUNCTION(BlueprintCallable, Category = "Heart|Core")
	bool TryUseItem(int32 ItemIndex);

	/** UI에서 특정 버튼의 남은 쿨타임 확인용 */
	UFUNCTION(BlueprintPure, Category = "Heart|Core")
	float GetItemRemainingCooldown(int32 ItemIndex) const;

	/** 현재 상태 및 설정 조회 */
	UFUNCTION(BlueprintPure, Category = "Heart|Core")
	const FHeartRuntimeState& GetRuntimeState() const { return RuntimeState; }

	UFUNCTION(BlueprintPure, Category = "Heart|Core")
	UHeartBalanceConfig* GetBalanceConfig() const { return BalanceConfig; }

	// --- 스테이지 / 스토리 설정 ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Heart|Stage")
	TObjectPtr<UDataTable> StageDataTable = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Heart|Stage")
	int32 MaxStages = 10;

	// 메인 메뉴 UI 완성 전 테스트용 (false로 두면 PIE 시작 시 바로 Stage 1 진입)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Heart|Stage")
	bool bStartInMainMenu = true;

	// --- 상태 조회 ---
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Heart|Stage")
	EHeartGamePhase CurrentPhase = EHeartGamePhase::MainMenu;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Heart|Stage")
	int32 CurrentStageIndex = 1;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Heart|Stage")
	bool bLastRoundSurvived = false;

	// --- 블루프린트(UI / NPC) 호출용 흐름 제어 함수 ---
	UFUNCTION(BlueprintCallable, Category = "Heart|Stage")
	void StartGame();

	UFUNCTION(BlueprintCallable, Category = "Heart|Stage")
	void BeginStagePlay();

	UFUNCTION(BlueprintCallable, Category = "Heart|Stage")
	void ProceedAfterOutro();

	UFUNCTION(BlueprintPure, Category = "Heart|Stage")
	bool GetStageData(int32 StageIndex, FHeartStageData& OutStageData) const;

	// --- 상태 전환 이벤트 (UI, NPC, 카메라 연출이 구독) ---
	UPROPERTY(BlueprintAssignable, Category = "Heart|Events")
	FOnGamePhaseChanged OnGamePhaseChanged;

public:
	/** 에디터(BP_HeartGameMode)에서 DA_HeartBalance 할당 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Heart|Config")
	TObjectPtr<UHeartBalanceConfig> BalanceConfig;

	// --- 후반부 억까 방지 밸런스 보정 ---
	/** 한쪽으로 쏠린 상태에서 같은 방향의 이상 징후 추첨 방지 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Heart|BalanceAssist")
	bool bPreventSameDirAnomaly = true;

	/** 같은 방향 이상 징후(드리프트·순간충격) 중첩 시 감쇠 배율 (0.45 = 45%만 적용) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Heart|BalanceAssist", meta = (ClampMin = "0.1", ClampMax = "1.0"))
	float AnomalySameDirDamping = 0.45f;

	/** 경계 저항이 시작되는 |Balance| 구간 (100으로 설정 시 비활성화) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Heart|BalanceAssist", meta = (ClampMin = "0.0", ClampMax = "100.0"))
	float EdgeDampingStart = 65.0f;

	/** |Balance| 100 직전에서 바깥 방향 드리프트 최소 배율 (0.5 = 최대 50% 감쇠) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Heart|BalanceAssist", meta = (ClampMin = "0.1", ClampMax = "1.0"))
	float EdgeDampingMinMultiplier = 0.5f;

	/** 이상 징후 발동 중 방어 클릭 마진 소모 배율 (0.7 = 30% 완화) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Heart|BalanceAssist", meta = (ClampMin = "0.1", ClampMax = "1.0"))
	float AnomalyMarginCostMultiplier = 0.7f;

	/** 매 틱 상태 갱신 시 방송 (UMG 게이지, 3D 조명 연동) */
	UPROPERTY(BlueprintAssignable, Category = "Heart|Events")
	FOnHeartStateUpdated OnStateUpdated;

	/** 라운드 종료 시 결과 로그와 함께 방송 */
	UPROPERTY(BlueprintAssignable, Category = "Heart|Events")
	FOnHeartRoundEnded OnRoundEnded;

	/** 과부하 진입 순간 1회 방송 (경고음·화면 흔들림 트리거) */
	UPROPERTY(BlueprintAssignable, Category = "Heart|Events")
	FOnHeartOverloadTriggered OnOverloadTriggered;

private:
	/** 지연 발동 대기 항목 (C++ 내부 전용) */
	struct FPendingItemAction
	{
		FName ItemID = NAME_None;
		float BalanceDelta = 0.0f;
		float RemainingDelay = 0.0f;
	};

	void UpdateVisualRatios();
	void UpdateCooldowns(float DeltaSeconds);
	void UpdatePendingActions(float DeltaSeconds);
	void UpdateAnomaly(float DeltaSeconds);
	void ApplyBalanceDelta(float Delta);
	void EndRound(bool bSurvived);

	UPROPERTY()
	FHeartRuntimeState RuntimeState;

	UPROPERTY()
	FHeartRoundLog CurrentRoundLog;

	bool bIsRoundActive = false;
	float CurrentDriftDirection = 1.0f;

	TMap<FName, float> ItemCooldownMap;

	/** 지연 발동 대기 큐 */
	TArray<FPendingItemAction> PendingActions;

	/** 이상 징후 상태 머신용 내부 변수 */
	float TimeUntilNextAnomaly = 0.0f;
	int32 ActiveAnomalyIndex = INDEX_NONE;

	void SetGamePhase(EHeartGamePhase NewPhase);
};