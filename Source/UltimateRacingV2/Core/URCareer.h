// Ultimate Racing V2 - career (chapters of events) and missions (single-goal challenges).
// Pure data + rules, no engine state, so the star maths can be unit tested.

#pragma once

#include "CoreMinimal.h"
#include "Core/URTypes.h"
#include "Race/URRaceTypes.h"

/** What an event is judged on */
enum class EURCareerGoal : uint8
{
	Position,		// finishing position, lower is better (thresholds are positions, e.g. 3 / 2 / 1)
	RaceTime,		// total time in seconds, lower is better
	BestLap,		// best lap in seconds, lower is better
	DriftScore,		// points, higher is better
	TrapSpeed,		// drag finish speed km/h, higher is better
	SpeedTrapTotal,	// sum of camera speeds km/h, higher is better
	TimeLeft		// checkpoint rush: seconds left at the flag, higher is better (0 = just made it)
};

struct FURCareerEvent
{
	FName Id;
	FString Name;
	FString Brief;
	EURRaceMode Mode = EURRaceMode::Circuit;
	int32 Track = 0;
	int32 Laps = 2;
	int32 Opponents = 5;
	EURAIDifficulty Difficulty = EURAIDifficulty::Medium;
	/** The class the event is for; the player's own car is used if it is this class, otherwise the loaner */
	EURVehicleClass CarClass = EURVehicleClass::Street;
	FName LoanerCar;
	/** Missions always use the loaner car (the challenge is tuned for it) */
	bool bFixedCar = false;
	EURCareerGoal Goal = EURCareerGoal::Position;
	/** 1, 2 and 3 star thresholds */
	float Bronze = 3.0f;
	float Silver = 2.0f;
	float Gold = 1.0f;
	/** Coins for 3 stars; 1 star pays 40 %, 2 stars 70 % (only the improvement is paid on a retry) */
	int32 Reward = 2000;
};

struct FURCareerChapter
{
	FString Name;
	FString Blurb;
	int32 StarsToUnlock = 0;
	TArray<FURCareerEvent> Events;
};

/** The numbers an event is judged on */
struct FURCareerOutcome
{
	bool bFinished = false;
	int32 Position = 0;
	float RaceTime = 0.0f;
	float BestLap = 0.0f;
	int32 DriftScore = 0;
	float TrapSpeedKmh = 0.0f;
	float SpeedTrapTotal = 0.0f;
	float TimeLeft = 0.0f;
};

struct FURCareer
{
	static const TArray<FURCareerChapter>& GetChapters();
	static const TArray<FURCareerEvent>& GetMissions();
	static const FURCareerEvent* FindEvent(FName Id);
	/** -1 if the id is a mission or unknown */
	static int32 FindChapterOf(FName Id);

	static int32 GetMaxCareerStars();
	static int32 GetMaxMissionStars();

	/** 0..3 stars. Not finishing (or being eliminated) is always 0 */
	static int32 ComputeStars(const FURCareerEvent& Event, const FURCareerOutcome& Outcome);
	/** Coins paid when the best result goes from OldStars to NewStars (0 if not improved) */
	static int32 RewardForImprovement(const FURCareerEvent& Event, int32 OldStars, int32 NewStars);
	/** Coins for having StarCount stars on an event */
	static int32 RewardForStars(const FURCareerEvent& Event, int32 StarCount);

	/** "Finish 3rd or better", "Best lap under 1:12.500" ... for the 1/2/3 star threshold */
	static FString DescribeThreshold(const FURCareerEvent& Event, int32 StarIndex);
	/** The measured value for the event's goal, formatted ("P2", "1:14.020", "12,450 pts") */
	static FString DescribeOutcome(const FURCareerEvent& Event, const FURCareerOutcome& Outcome);
	static FString StarsText(int32 Stars);

	/** Travel options for an event (mode, circuit, laps, AI, difficulty and the career id) */
	static FString MakeOptions(const FURCareerEvent& Event);
};
