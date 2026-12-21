#pragma once

#include "HeartLogSubsystem.h"
#include "Engine/GameInstance.h"
/// 게임 인스턴스에 로그 서브시스템을 추가하여 세션별 CSV 파일 기록
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "HeartTypes.h"
#include "HeartGameMode.generated.h"

/* 게임 전체 로직*/
class UHeartBalanceConfig;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnHeartStateUpdated, const FHeartRuntimeState&, NewState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnHeartRoundEnded, const FHeartRoundLog&, RoundLog);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnHeartOverloadTriggered);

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

public:
	/** 에디터(BP_HeartGameMode)에서 DA_HeartBalance 할당 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Heart|Config")
	TObjectPtr<UHeartBalanceConfig> BalanceConfig;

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
	void UpdateVisualRatios();
	void UpdateCooldowns(float DeltaSeconds);
	void EndRound(bool bSurvived);

	UPROPERTY()
	FHeartRuntimeState RuntimeState;

	UPROPERTY()
	FHeartRoundLog CurrentRoundLog;

	bool bIsRoundActive = false;
	float CurrentDriftDirection = 1.0f; // +1.0 또는 -1.0

	/** ItemID별 남은 쿨타임 추적 */
	TMap<FName, float> ItemCooldownMap;
};