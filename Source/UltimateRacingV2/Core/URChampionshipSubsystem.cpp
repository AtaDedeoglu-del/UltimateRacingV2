// Ultimate Racing V2 - offline championship.

#include "Core/URChampionshipSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "UltimateRacingV2.h"

UURChampionshipSubsystem* UURChampionshipSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UURChampionshipSubsystem>() : nullptr;
}

int32 UURChampionshipSubsystem::PointsForPosition(int32 Position)
{
	static const int32 Points[] = { 25, 18, 15, 12, 10, 8, 6, 4, 2, 1 };
	return Position >= 1 && Position <= UE_ARRAY_COUNT(Points) ? Points[Position - 1] : 0;
}

void UURChampionshipSubsystem::Start(int32 InRounds, int32 InLaps, int32 InOpponents, int32 InDifficulty)
{
	bActive = true;
	NumRounds = FMath::Clamp(InRounds, 1, 9);
	RoundsRecorded = 0;
	Laps = FMath::Clamp(InLaps, 1, 10);
	Opponents = FMath::Clamp(InOpponents, 1, 11);
	Difficulty = FMath::Clamp(InDifficulty, 0, 3);
	Table.Reset();
	FinalPlayerPosition = 0;
	FinalPlayerBonus = 0;
	UE_LOG(LogUltimateRacingV2, Log, TEXT("Championship: started, %d rounds, %d laps, %d opponents"), NumRounds, Laps, Opponents);
}

void UURChampionshipSubsystem::Cancel()
{
	bActive = false;
	Table.Reset();
	RoundsRecorded = 0;
}

FString UURChampionshipSubsystem::GetNextRoundOptions() const
{
	static const TCHAR* DifficultyNames[] = { TEXT("Easy"), TEXT("Medium"), TEXT("Hard"), TEXT("Expert") };
	return FString::Printf(TEXT("URLaps=%d?URAI=%d?URDifficulty=%s?URTrack=%d?URMode=Circuit?URChamp=1"),
		Laps, Opponents, DifficultyNames[Difficulty], GetTrackForRound(GetCurrentRound()));
}

void UURChampionshipSubsystem::RecordRound(const TArray<FString>& FinishingOrder, const TArray<bool>& Finished)
{
	if (!bActive || RoundsRecorded >= NumRounds)
	{
		return;
	}
	for (int32 Index = 0; Index < FinishingOrder.Num(); ++Index)
	{
		FURChampionshipEntry& Entry = Table.FindOrAdd(FinishingOrder[Index]);
		Entry.Name = FinishingOrder[Index];
		const bool bFinished = Finished.IsValidIndex(Index) && Finished[Index];
		Entry.Points += bFinished ? PointsForPosition(Index + 1) : 0;
		Entry.Wins += (bFinished && Index == 0) ? 1 : 0;
	}
	RoundsRecorded++;
	UE_LOG(LogUltimateRacingV2, Log, TEXT("Championship: round %d/%d recorded"), RoundsRecorded, NumRounds);
}

TArray<FURChampionshipEntry> UURChampionshipSubsystem::GetStandings() const
{
	TArray<FURChampionshipEntry> Result;
	Table.GenerateValueArray(Result);
	Result.StableSort([](const FURChampionshipEntry& A, const FURChampionshipEntry& B)
	{
		return A.Points != B.Points ? A.Points > B.Points : A.Wins > B.Wins;
	});
	return Result;
}

int32 UURChampionshipSubsystem::GetPosition(const FString& Name) const
{
	const TArray<FURChampionshipEntry> Standings = GetStandings();
	for (int32 Index = 0; Index < Standings.Num(); ++Index)
	{
		if (Standings[Index].Name == Name)
		{
			return Index + 1;
		}
	}
	return 0;
}
