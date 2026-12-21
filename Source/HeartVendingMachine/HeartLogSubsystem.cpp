#include "HeartLogSubsystem.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"

void UHeartLogSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// 프로젝트 Saved/HeartLogs 폴더에 세션별 타임스탬프 파일 경로 예약
	const FString LogDir = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("HeartLogs"));
	IFileManager::Get().MakeDirectory(*LogDir, true);

	const FString TimeStamp = FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S"));
	CurrentFilePath = FPaths::Combine(LogDir, FString::Printf(TEXT("HeartSession_%s.csv"), *TimeStamp));
	bHeaderWritten = false;
}

void UHeartLogSubsystem::AppendRoundLog(const FHeartRoundLog& RoundLog, const FString& ConfigName)
{
	if (CurrentFilePath.IsEmpty())
	{
		return;
	}

	FString OutputText;

	// 파일에 처음 쓸 때만 CSV 컬럼 헤더 추가
	if (!bHeaderWritten)
	{
		OutputText += TEXT("Timestamp,ConfigName,RoundIndex,Survived,FinalBalance,MinMarginReached,TotalClicks,OverloadCount,TimeInSafeZone\n");
		bHeaderWritten = true;
	}

	const FString RowTime = FDateTime::Now().ToString(TEXT("%H:%M:%S"));
	const FString SurvivedStr = RoundLog.bSurvived ? TEXT("1") : TEXT("0");

	OutputText += FString::Printf(
		TEXT("%s,%s,%d,%s,%.2f,%.2f,%d,%d,%.2f\n"),
		*RowTime,
		*ConfigName,
		RoundLog.RoundIndex,
		*SurvivedStr,
		RoundLog.FinalBalance,
		RoundLog.MinMarginReached,
		RoundLog.TotalClicks,
		RoundLog.OverloadCount,
		RoundLog.TimeInSafeZone
	);

	// 엑셀에서 한글/특수문자 깨짐 방지를 위해 UTF-8(BOM)로 이어쓰기
	const bool bSaved = FFileHelper::SaveStringToFile(
		OutputText,
		*CurrentFilePath,
		FFileHelper::EEncodingOptions::ForceUTF8,
		&IFileManager::Get(),
		FILEWRITE_Append
	);

	if (bSaved)
	{
		UE_LOG(LogTemp, Log, TEXT("[HeartLogSubsystem] CSV 기록 완료: %s"), *CurrentFilePath);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("[HeartLogSubsystem] CSV 파일 쓰기 실패: %s"), *CurrentFilePath);
	}
}