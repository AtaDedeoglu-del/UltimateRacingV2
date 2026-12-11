// Ultimate Racing V2 - offline championship: a series of races across the built-in circuits with points.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "URChampionshipSubsystem.generated.h"

struct FURChampionshipEntry
{
	FString Name;
	int32 Points = 0;
	int32 Wins = 0;
};

/**
 *  Lives in the game instance, so it survives map travel between rounds.
 *  Round N is raced on built-in circuit (N-1) % 3. Points: 25-18-15-12-10-8-6-4-2-1.
 */
UCLASS()
class UURChampionshipSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	static UURChampionshipSubsystem* Get(const UObject* WorldContext);

	static int32 PointsForPosition(int32 Position);

	void Start(int32 InRounds, int32 InLaps, int32 InOpponents, int32 InDifficulty);
	void Cancel();

	bool IsActive() const { return bActive; }
	/** True once every round has been recorded (results of the final round are still shown) */
	bool IsComplete() const { return bActive && RoundsRecorded >= NumRounds; }

	/** 1-based round being raced / about to be raced */
	int32 GetCurrentRound() const { return FMath::Min(RoundsRecorded + 1, NumRounds); }
	int32 GetNumRounds() const { return NumRounds; }
	int32 GetRoundsRecorded() const { return RoundsRecorded; }
	int32 GetTrackForRound(int32 Round) const { return (FMath::Max(Round, 1) - 1) % 3; }

	/** Travel options for the next round, e.g. "URLaps=3?URAI=5?URDifficulty=Medium?URTrack=1?URChamp=1" */
	FString GetNextRoundOptions() const;

	/** Awards points for a finished round (names in finishing order; DNF entries get no points) */
	void RecordRound(const TArray<FString>& FinishingOrder, const TArray<bool>& Finished);

	/** Standings sorted by points (then wins) */
	TArray<FURChampionshipEntry> GetStandings() const;
	/** 1-based overall position of a driver, 0 if unknown */
	int32 GetPosition(const FString& Name) const;

	/** Set when the final round is recorded: the player's overall position and bonus paid */
	int32 FinalPlayerPosition = 0;
	int32 FinalPlayerBonus = 0;

private:

	bool bActive = false;
	int32 NumRounds = 3;
	int32 RoundsRecorded = 0;
	int32 Laps = 3;
	int32 Opponents = 5;
	int32 Difficulty = 1;
	TMap<FString, FURChampionshipEntry> Table;
};
