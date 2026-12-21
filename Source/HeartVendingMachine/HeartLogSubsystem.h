#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "HeartTypes.h"
#include "HeartLogSubsystem.generated.h"

UCLASS()
class HEARTVENDINGMACHINE_API UHeartLogSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** 라운드 종료 로그 1줄을 현재 세션 CSV 파일에 추가 */
	UFUNCTION(BlueprintCallable, Category = "Heart|Telemetry")
	void AppendRoundLog(const FHeartRoundLog& RoundLog, const FString& ConfigName);

	/** 현재 세션 로그 파일의 전체 경로 반환 (디버깅 확인용) */
	UFUNCTION(BlueprintPure, Category = "Heart|Telemetry")
	FString GetCurrentLogFilePath() const { return CurrentFilePath; }

private:
	FString CurrentFilePath;
	bool bHeaderWritten = false;
};